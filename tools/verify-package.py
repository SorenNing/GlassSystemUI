#!/usr/bin/env python3
"""Inspect an existing GlassSystemUI .deb package."""
from pathlib import Path, PurePosixPath
import argparse, hashlib, io, json, platform, plistlib, struct, subprocess, tarfile, tempfile


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def macho(raw, arch, expected_filetype=6):
    require(len(raw) >= 32, 'Truncated Mach-O')
    magic, cpu, subtype, filetype, count, size, flags, reserved = struct.unpack_from('<8I', raw)
    require(magic == 0xfeedfacf and cpu == 0x100000c and filetype == expected_filetype,
            f'Unexpected Mach-O header (filetype={filetype}, expected={expected_filetype})')
    require(subtype == {'rootless': 0, 'roothide': 0x80000002}[arch], 'Wrong genuine CPU subtype')
    require(32 + size <= len(raw), 'Load commands exceed file')
    pos = 32
    dependencies = []
    signature = False
    embedded_optics = None
    for _ in range(count):
        require(pos + 8 <= 32 + size, 'Truncated load command')
        cmd, cmdsize = struct.unpack_from('<II', raw, pos)
        require(cmdsize >= 8 and pos + cmdsize <= 32 + size, 'Invalid load command size')
        if cmd in (0xc, 0x80000018, 0x8000001f, 0x80000023):
            require(cmdsize >= 24, 'Short dylib command')
            offset = struct.unpack_from('<I', raw, pos + 8)[0]
            require(24 <= offset < cmdsize, 'Invalid dylib name offset')
            dependencies.append(raw[pos + offset:pos + cmdsize].split(b'\0')[0].decode())
        if cmd == 0x19:  # LC_SEGMENT_64; section_64 is 80 bytes.
            require(cmdsize >= 72, 'Short segment command')
            section_count = struct.unpack_from('<I', raw, pos + 64)[0]
            require(72 + section_count * 80 <= cmdsize, 'Truncated sections')
            for section in range(section_count):
                off = pos + 72 + section * 80
                sectname = raw[off:off + 16].split(b'\0')[0]
                segname = raw[off + 16:off + 32].split(b'\0')[0]
                if (segname, sectname) != (b'__TEXT', b'__gsui_metal'):
                    continue
                require(embedded_optics is None, 'Duplicate embedded optical library')
                length = struct.unpack_from('<Q', raw, off + 40)[0]
                start = struct.unpack_from('<I', raw, off + 48)[0]
                require(length > 4 and start + length <= len(raw), 'Truncated optical library')
                library = raw[start:start + length]
                require(library[:4] == b'MTLB', 'Embedded optics are not a real metallib')
                for entry in (b'lgVertexPassthrough', b'lgBlurPyramidFragment', b'lgGlassFragment'):
                    require(entry in library, 'Missing optical shader entry: ' + entry.decode())
                embedded_optics = {'section': '__TEXT,__gsui_metal', 'bytes': length,
                                   'sha256': digest(library)}
        if cmd == 0x1d:
            require(cmdsize >= 16, 'Short signature command')
            off, length = struct.unpack_from('<II', raw, pos + 8)
            require(length > 0 and off + length <= len(raw), 'Invalid signature region')
            require(raw[off:off + 4] == b'\xfa\xde\x0c\xc0', 'Missing embedded signature superblob')
            signature = True
        pos += cmdsize
    require(pos == 32 + size, 'Load command size mismatch')
    require(signature, 'Missing LC_CODE_SIGNATURE')
    require((embedded_optics is not None) == (expected_filetype == 6),
            'Main dylib must embed optics; Preferences bundle must not')
    root = '@loader_path/.jbroot/usr/lib/libroothide.dylib'
    require((root in dependencies) == (arch == 'roothide'), 'RootHide dependency isolation failed')
    return {
        'cpuType': hex(cpu),
        'cpuSubtype': hex(subtype),
        'fileType': {6: 'MH_DYLIB', 8: 'MH_BUNDLE'}.get(filetype, str(filetype)),
        'embeddedSignature': True,
        'embeddedOptics': embedded_optics,
        'dependencies': dependencies,
    }


def ar_members(raw):
    require(raw.startswith(b'!<arch>\n'), 'Not Debian ar')
    pos = 8
    members = {}
    while pos < len(raw):
        require(pos + 60 <= len(raw), 'Truncated ar')
        header = raw[pos:pos + 60]
        require(header[58:60] == b'`\n', 'Bad ar header')
        name = header[:16].decode().strip().rstrip('/')
        length = int(header[48:58])
        require(name not in members and length >= 0, 'Duplicate or invalid ar member')
        pos += 60
        require(pos + length <= len(raw), 'Truncated ar content')
        members[name] = raw[pos:pos + length]
        pos += length + (length % 2)
    require(pos == len(raw), 'Invalid ar padding')
    return members


def unpack(raw):
    files = {}
    modes = {}
    with tarfile.open(fileobj=io.BytesIO(raw), mode='r:gz') as archive:
        for member in archive.getmembers():
            path = PurePosixPath(member.name)
            require(not path.is_absolute() and '..' not in path.parts, 'Unsafe archive path')
            require(member.uid == 0 and member.gid == 0, 'Non-root package ownership')
            require(member.isfile() or member.isdir(), 'Unexpected link/special member')
            if not member.isfile():
                continue
            key = str(path)
            require(key not in files, 'Duplicate archive path')
            files[key] = archive.extractfile(member).read()
            modes[key] = member.mode
    return files, modes


def verify(deb, scheme):
    raw = deb.read_bytes()
    members = ar_members(raw)
    require(set(members) == {'debian-binary', 'control.tar.gz', 'data.tar.gz'}, 'Unexpected deb members')
    require(members['debian-binary'] == b'2.0\n', 'Not Debian 2.0')
    controls, _ = unpack(members['control.tar.gz'])
    files, modes = unpack(members['data.tar.gz'])
    require(set(controls) == {'control', 'md5sums'}, 'Unexpected maintainer scripts or metadata')
    control = dict(line.split(': ', 1) for line in controls['control'].decode().splitlines() if line)
    require(control.get('Architecture') == ('iphoneos-arm64' if scheme == 'rootless' else 'iphoneos-arm64e'), 'Wrong architecture')
    require(control.get('Name') == 'GlassSystemUI' and control.get('Package') == 'com.ning.glasssystemui', 'Wrong package identity')
    require(control.get('Author') == 'Ning' and control.get('Maintainer') == 'Ning', 'Wrong authorship')
    require(control.get('Version') == '0.1.43', 'Wrong version')
    depends = 'mobilesubstrate, firmware (>= 17.0), preferenceloader' + (', roothide (>= 0.0.1)' if scheme == 'roothide' else '')
    require(control.get('Depends') == depends and int(control.get('Installed-Size', '0')) > 0, 'Wrong dependencies or size')
    prefix = 'var/jb/' if scheme == 'rootless' else ''
    base = prefix + 'Library/MobileSubstrate/DynamicLibraries/GlassSystemUI'
    docs = prefix + 'usr/share/doc/com.ning.glasssystemui/'
    path = base + '.dylib'
    backboard = base + 'Backboard.dylib'
    backboard_filter = base + 'Backboard.plist'
    expected = {path, base + '.plist', backboard, backboard_filter,
                docs + 'NOTICE', docs + 'GlassPlatter-LICENSE',
                docs + 'OPTICS-NOTICE.md', docs + 'optics-provenance.json'}
    project = Path(__file__).resolve().parents[1]
    for notice in ('OPTICS-NOTICE.md', 'optics-provenance.json'):
        require(files.get(docs + notice) == (project / 'packaging' / notice).read_bytes(),
                'Wrong optical provenance: ' + notice)
    if scheme == 'roothide': expected.add(docs + 'RootHide-LICENSE')
    bundle = prefix + 'Library/PreferenceBundles/GlassSystemUIPrefs.bundle/'
    loader = prefix + 'Library/PreferenceLoader/Preferences/GlassSystemUI.plist'
    prefs = bundle + 'GlassSystemUIPrefs'
    expected.update({prefs, bundle + 'Info.plist', bundle + 'Root.plist', loader})
    require(set(files) == expected, 'Unexpected package payload')
    require(modes[prefs] == 0o755, 'Preferences executable mode')
    source = Path(__file__).resolve().parents[1] / 'Prefs'
    for dst, src in [(loader, 'entry.plist'), (bundle + 'Info.plist', 'Resources/Info.plist'),
                     (bundle + 'Root.plist', 'Resources/Root.plist')]:
        require(files[dst] == (source / src).read_bytes(), 'Wrong preference resource: ' + dst)
    entry = plistlib.loads(files[loader])['entry']
    manifest = plistlib.loads(files[bundle + 'Info.plist'])
    require(manifest['CFBundleVersion'] == manifest['CFBundleShortVersionString'] == control['Version']
            and manifest['CFBundleExecutable'] == entry['bundle'] == 'GlassSystemUIPrefs'
            and manifest['NSPrincipalClass'] == entry['detail'] == 'GlassSystemUIPrefsController', 'Invalid bundle metadata')
    items = [i for i in plistlib.loads(files[bundle + 'Root.plist'])['items'] if 'key' in i]
    require(len(items)==8 and {i['key']:i['default'] for i in items}=={'Enabled': True, 'Search': True, 'Floating': True, 'Library': True, 'Spotlight': True, 'Navigation': True, 'Diagnostics': False, 'Exclude': ''}, 'Wrong preferences')
    md5 = dict((k,v) for v,k in (line.split('  ', 1) for line in controls['md5sums'].decode().splitlines()))
    require(md5 == {k:hashlib.md5(v).hexdigest() for k,v in files.items()}, 'Payload hash mismatch')
    expected_filter = plistlib.loads((Path(__file__).resolve().parents[1] / 'src/Filter.plist').read_bytes())
    pkg_filter = plistlib.loads(files[base + '.plist'])
    require(pkg_filter == expected_filter and pkg_filter == {'Filter': {'Bundles': ['com.apple.springboard', 'com.apple.UIKit']}}, 'Wrong process filter')
    require(modes[path] & 0o111 and modes[backboard] & 0o111, 'Dylib not executable')
    require(plistlib.loads(files[backboard_filter]) == plistlib.loads((project / 'src/Backboard/Filter.plist').read_bytes()),
            'Wrong backboardd process filter')
    require(b'com.ning.gsui.backboard.ready' in files[backboard], 'Missing standalone native ready channel')
    require(b'com.ning.gsui.' in files[backboard] and b'com.ning.lgui.' not in files[backboard],
            'Native filter namespace is not isolated')
    binary = files[path]
    for marker in (b'GSCreatePlatter', b'GSGlassPlatterView', b'GSUNavMaterial', b'GSUNavState', b'GSUNativeSearchState', b'GSUDockHost', b'GSUBreakerState', b'DiagnosticLogs', b'_UIBarBackground', b'PXCuratedLibraryOverlayButton', b'SBHSearchTextField', b'SPUIHeaderBlurView'):
        require(marker in binary, 'Missing system UI integration')
    require(not any(k in binary for k in (b'GSUActionRow',b'GSUCompact',b'GSUNavOverlay',b'GSULibrarySurface',b'GSUShareSurface',b'GSUShareCard',b'GSUShareAnimator',b'GSUShareListState',b'GSUShareCompletion',b'GSUShareMaterial',b'GSUShareState',b'GSUCard',b'GSUTransition',b'UIActivityViewController',b'com.apple.sharinguiservice')), 'Old overlay or share code present')
    require(b'GSUISurfaceFilter' in binary and b'com.ning.gsui.backboard.ready' in binary,
            'Missing UI-side standalone native filter bridge')
    bins = []
    require(platform.system() == 'Darwin', 'Strict codesign verification requires macOS')
    with tempfile.TemporaryDirectory(prefix='l3-verify-') as temp:
        for name, kind in ((path, 6), (backboard, 6), (prefs, 8)):
            data = files[name]
            info = macho(data, scheme, kind)
            if kind == 8:
                require('/System/Library/PrivateFrameworks/Preferences.framework/Preferences' in info['dependencies']
                        and b'GlassSystemUIPrefsController' in data, 'Missing Preferences implementation')
            target = Path(temp) / PurePosixPath(name).name
            target.write_bytes(data)
            target.chmod(0o755)
            result = subprocess.run(['codesign', '--verify', '--strict', '--verbose=4', str(target)], capture_output=True, text=True)
            require(result.returncode == 0, 'codesign strict verification failed: ' + result.stderr)
            info.update({'path': name, 'sha256': digest(data), 'codesignStrictPassed': True})
            bins.append(info)
    require(bins[0]['embeddedOptics'] == bins[1]['embeddedOptics'],
            'UI and backboardd optical libraries must be byte-identical')
    report = {
        'scheme': scheme,
        'deb': deb.name,
        'bytes': len(raw),
        'sha256': digest(raw),
        'control': control,
        'binaries': bins,
        'files': {name: digest(data) for name, data in sorted(files.items())},
        'passed': True,
    }
    output = deb.with_name(deb.stem + '-verification.json')
    output.write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(report, ensure_ascii=False, indent=2))
    return report


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--scheme', choices=['rootless', 'roothide'], required=True)
    p.add_argument('--deb', type=Path, required=True)
    a = p.parse_args()
    verify(a.deb, a.scheme)


if __name__ == '__main__':
    main()
