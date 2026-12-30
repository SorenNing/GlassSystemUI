from pathlib import Path
import ast, hashlib, json, plistlib, re, runpy, struct

root = Path(__file__).resolve().parents[1]
render = root / 'src/Rendering'
manifest = json.loads((root / 'packaging/optics-provenance.json').read_text())
for path, digest in manifest['ported'].items():
    assert hashlib.sha256((root / path).read_bytes()).hexdigest() == digest, path
for name in ('LiquidGlassEngine.swift', 'LiquidGlass.metal', 'LGShaderTypes.h'):
    assert manifest['ported']['src/Rendering/' + name] == manifest['upstream']['LiquidGlassCore/' + name], name
native_optics = (render / 'LGBackboardClearRenderer.mm').read_text().replace('GSUILGBackboard', 'LGBackboard')
assert hashlib.sha256(native_optics.encode()).hexdigest() == manifest['upstream']['LiquidGlassCore/LGBackboardClearRenderer.mm']
assert set(p.name for p in render.iterdir()) == {
    'LiquidGlassEngine.swift', 'LiquidGlass.metal', 'LGShaderTypes.h',
    'LGGlassSurface.swift', 'LGMetalContext.swift', 'LGOpticalSupport.swift',
    'LUI27Config.swift', 'GSOptics-Bridging-Header.h',
    'LGBackboardClearRenderer.h', 'LGBackboardClearRenderer.mm'}
wrapper = (root / 'src/GSGlassPlatterView.swift').read_text()
for marker in ('LGGlassSurface(frame: .zero)', 'surface.featureModule = .systemGlass',
               'surface.nativeBackboardEnabled = true', 'surface.paddingPt = 12.0', 'surface.autoLiveBackdrop = true',
               'surface.useSharedWindowBackdrop = true', 'surface.alpha = 1.0',
               'surface.cornerRadiusValue = -1.0', 'surface.excludedBar = host'):
    assert marker in wrapper, marker
assert 'UIBlurEffect' not in wrapper and 'edgeGlowLayer' not in wrapper
core = '\n'.join(p.read_text() for p in render.glob('*.swift'))
for forbidden in ('I27TBSystemTab', 'LGControlsHooks', '@objc(LUI27Config)',
                  'com.ning.ios2627anims', 'makeDefaultLibrary',
                  'com.ning.lgui.', 'com.ning.liquidnotification.'):
    assert forbidden not in core, forbidden
native = '\n'.join(p.read_text() for p in (root / 'src/Backboard').glob('*') if p.is_file())
for forbidden in ('com.ning.lgui.', 'com.ning.liquidnotification.'):
    assert forbidden not in native, forbidden
assert 'com.ning.gsui.backboard.ready' in core
assert 'com.ning.gsui.backboard.ready' in native
assert 'com.ning.gsui.glass' in core
assert plistlib.loads((root / 'src/Backboard/Filter.plist').read_bytes()) == {'Filter': {'Bundles': ['com.apple.backboardd']}}
for marker in ('getsectiondata(header, "__TEXT", "__gsui_metal", &size)',
               'device.makeLibrary(data: data)', 'GSOpticsImageAnchor',
               'systemGlassMaterialMode = 0', 'systemGlassAppearanceMode = 0'):
    assert marker in core, marker
build = (root / 'tools/build-manual.py').read_text()
assert "tool('metal')" in build and "'-c', render / 'LiquidGlass.metal'" in build
assert "'-sectcreate'" in build and "'__gsui_metal'" in build
assert "'-fno-ptrauth-objc-class-ro'" in build
assert 'kGSUITheseusMetallibSize' in build and 'kGSUITheseusMetallibBytes' in build
assert 'GSUIGF_TESTING' not in build
assert 'GSUISurfaceFilter.mm' in build and 'GlassSystemUIBackboard.dylib' in build
assert "'arm64e'" in build and "arch + '-apple-ios17.0'" in build
workflow = (root / '.github/workflows/build-manual.yml').read_text()
assert 'rootless' not in workflow and 'DUAL_BUILD' not in workflow
assert 'macos-15\n' in workflow and 'ONE_AUTHORIZED_ROOTHIDE_BUILD' in workflow
assert workflow.count('python3 tools/build-manual.py --scheme roothide') == 1
version = '0.1.43'
control = dict(line.split(': ', 1) for line in (root / 'control').read_text().splitlines())
info = plistlib.loads((root / 'Prefs/Resources/Info.plist').read_bytes())
config = json.loads((root / 'packaging/config.json').read_text())
assert control['Version'] == info['CFBundleVersion'] == info['CFBundleShortVersionString'] == config['version'] == version
assert control['Author'] == control['Maintainer'] == config['author'] == 'Ning'
# Minimal parser fixtures only: NOT built binaries or package/runtime proof.
verify = runpy.run_path(str(root / 'tools/verify-package.py'))
def fixture(subtype=0x80000002, library=None, rootdep=True):
    cmds = []
    if rootdep:
        name = b'@loader_path/.jbroot/usr/lib/libroothide.dylib\0'
        size = (24 + len(name) + 7) // 8 * 8
        cmds.append(struct.pack('<6I', 0xc, size, 24, 0, 0, 0) + name + b'\0' * (size - 24 - len(name)))
    if library is not None:
        cmd = bytearray(152)
        struct.pack_into('<II', cmd, 0, 0x19, 152)
        struct.pack_into('<I', cmd, 64, 1)
        cmd[72:88] = b'__gsui_metal'.ljust(16, b'\0')
        cmd[88:104] = b'__TEXT'.ljust(16, b'\0')
        struct.pack_into('<Q', cmd, 112, len(library))
        struct.pack_into('<I', cmd, 120, 1024)
        cmds.append(bytes(cmd))
    cmds.append(struct.pack('<4I', 0x1d, 16, 2048, 4))
    result = bytearray(2052)
    struct.pack_into('<8I', result, 0, 0xfeedfacf, 0x100000c, subtype, 6, len(cmds), sum(map(len, cmds)), 0, 0)
    result[32:32 + sum(map(len, cmds))] = b''.join(cmds)
    if library is not None: result[1024:1024 + len(library)] = library
    result[2048:] = b'\xfa\xde\x0c\xc0'
    return bytes(result)
entries = b'MTLB lgVertexPassthrough lgBlurPyramidFragment lgGlassFragment'
assert verify['macho'](fixture(library=entries), 'roothide')['cpuSubtype'] == '0x80000002'
for bad in (fixture(library=None), fixture(subtype=2, library=entries),
            fixture(library=entries, rootdep=False), fixture(library=b'MTLB wrong'),
            fixture(library=entries.replace(b'MTLB', b'FAKE'))):
    try:
        verify['macho'](bad, 'roothide')
        raise AssertionError('Malformed optical/RootHide Mach-O accepted')
    except ValueError:
        pass
# Assert existing functional source files are still at the baseline hashes.
for name, digest in manifest['unchangedStandalone'].items():
    assert hashlib.sha256((root / name).read_bytes()).hexdigest() == digest, name
print('Integrated optics provenance, standalone isolation, RootHide workflow and parser contracts OK')
