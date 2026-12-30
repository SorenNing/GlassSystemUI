#!/usr/bin/env python3
"""MANUAL ONLY. Requires explicit authorization.
Builds native rootless arm64 or RootHide arm64e dylibs and .deb on macOS/Xcode.
"""
from pathlib import Path
import argparse, os, platform, shutil, subprocess

P = Path(__file__).resolve().parents[1]


def main():
    a = argparse.ArgumentParser()
    a.add_argument('--authorization', required=True, choices=['I_HAVE_NEW_EXPLICIT_BUILD_PERMISSION'])
    a.add_argument('--scheme', required=True, choices=['rootless', 'roothide'])
    args = a.parse_args()
    if (os.environ.get('CI') or os.environ.get('GITHUB_ACTIONS')) and os.environ.get('GITHUB_EVENT_NAME') != 'workflow_dispatch':
        raise SystemExit('CI builds are manual workflow_dispatch only; push and PR refused')
    arch = 'arm64' if args.scheme == 'rootless' else 'arm64e'
    architecture = 'iphoneos-' + arch
    prefix = 'var/jb' if args.scheme == 'rootless' else ''
    if platform.system() != 'Darwin':
        raise SystemExit('macOS + full Xcode required; no Linux substitutes')
    out = P / ('build/manual-' + args.scheme)
    if out.exists():
        raise SystemExit('Refuse overwriting existing output; archive it manually first')
    out.mkdir(parents=True)

    def run(cmd):
        subprocess.run([str(x) for x in cmd], cwd=P, check=True)

    sdk = subprocess.check_output(['xcrun', '--sdk', 'iphoneos', '--show-sdk-path'], text=True).strip()
    tool = lambda n: ['xcrun', '--sdk', 'iphoneos', n]
    target = ['-target', arch + '-apple-ios17.0', '-isysroot', sdk]

    stage = out / 'stage'
    dylibs = stage / prefix / 'Library/MobileSubstrate/DynamicLibraries'
    dylibs.mkdir(parents=True)
    obj = out / 'GSMain.o'
    run(tool('clang++') + target + [
        '-O2', '-fPIC', '-fblocks', '-fobjc-arc', '-std=c++17',
        '-Wall', '-Wextra', '-Werror', '-fno-ptrauth-objc-class-ro',
        '-c', P / 'src/GSMain.mm', '-o', obj,
    ])
    dest = dylibs / 'GlassSystemUI.dylib'
    swift = tool('swiftc') + ['-target', arch + '-apple-ios17.0', '-sdk', sdk,
        '-swift-version', '5', '-O', '-whole-module-optimization', '-emit-library',
        '-module-name', 'GlassSystemUIPlatter', '-Xlinker', '-install_name',
        '-Xlinker', '@rpath/GlassSystemUI.dylib', '-lc++']
    for framework in ('Foundation', 'CoreFoundation', 'UIKit', 'QuartzCore', 'CoreGraphics', 'Accelerate', 'Metal'):
        swift += ['-framework', framework]
    if args.scheme == 'roothide':
        swift += ['-L' + str(P / 'packaging/stubs'), '-Xlinker', '-needed-lroothide']
    render = P / 'src/Rendering'
    air = out / 'LiquidGlass.air'
    metallib = out / 'GlassSystemUI.metallib'
    run(tool('metal') + ['-std=ios-metal2.3', '-miphoneos-version-min=17.0',
        '-I', render, '-c', render / 'LiquidGlass.metal', '-o', air])
    run(tool('metallib') + [air, '-o', metallib])
    # Keep resource lookup image-local and sandbox-independent; no installed engine.
    swift += ['-import-objc-header', render / 'GSOptics-Bridging-Header.h',
        '-Xlinker', '-sectcreate', '-Xlinker', '__TEXT', '-Xlinker', '__gsui_metal',
        '-Xlinker', metallib]
    sources = [P / 'src/GSGlassPlatterView.swift', P / 'src/GSMaterial.swift']
    sources += sorted(render.glob('*.swift'))
    surface_helper = out / 'GSUISurfaceFilter.o'
    run(tool('clang++') + target + [
        '-O2', '-fPIC', '-fblocks', '-fobjc-arc', '-std=c++17',
        '-Wall', '-Wextra', '-Werror', '-fno-ptrauth-objc-class-ro',
        '-c', P / 'src/Backboard/GSUISurfaceFilter.mm', '-o', surface_helper,
    ])
    run(swift + sources + [obj, surface_helper, '-o', dest])
    run(['codesign', '--force', '--sign', '-', '--timestamp=none', dest])
    run(['codesign', '--verify', '--strict', dest])
    shutil.copyfile(P / 'src/Filter.plist', dylibs / 'GlassSystemUI.plist')

    # Same native compositor route as the integrated glass, isolated to this package.
    # Embed the exact same compiled shader in both the UI and backboardd images.
    blob = metallib.read_bytes()
    if blob[:4] != b'MTLB':
        raise SystemExit('Expected a real compiled Metal library')
    rows = [','.join(str(b) for b in blob[i:i + 20]) for i in range(0, len(blob), 20)]
    (out / 'LNTheseusMetallib.inc').write_text(
        '#pragma once\n#include <stddef.h>\n#include <stdint.h>\n'
        f'static const size_t kGSUITheseusMetallibSize = {len(blob)}U;\n'
        'static const uint8_t kGSUITheseusMetallibBytes[] = {\n' + ',\n'.join(rows) + '\n};\n')
    bb = P / 'src/Backboard'
    bb_flags = ['-O2', '-fPIC', '-fblocks', '-fobjc-arc', '-std=c++17',
                '-Wall', '-Wextra', '-Werror', '-fvisibility=hidden',
                '-fno-ptrauth-objc-class-ro', '-I' + str(out),
                '-I' + str(render), '-I' + str(bb)]
    bb_objs = []
    for source in [bb / n for n in ('LNBackboardRegister.mm', 'GFBackboardResolver.mm',
                                    'GFBackboardRender.mm', 'GFTheseusClearRenderer.mm')] + [render / 'LGBackboardClearRenderer.mm']:
        objfile = out / (source.stem + '.o')
        run(tool('clang++') + target + bb_flags + ['-c', source, '-o', objfile])
        bb_objs.append(objfile)
    backboard = dylibs / 'GlassSystemUIBackboard.dylib'
    bb_link = ['-dynamiclib', '-lc++', '-Wl,-undefined,error', '-Wl,-twolevel_namespace',
               '-Wl,-install_name,@rpath/GlassSystemUIBackboard.dylib',
               '-Wl,-sectcreate,__TEXT,__gsui_metal,' + str(metallib)]
    if args.scheme == 'roothide':
        bb_link += ['-L' + str(P / 'packaging/stubs'), '-Wl,-needed-lroothide']
    for framework in ('Foundation', 'CoreFoundation', 'Metal', 'QuartzCore', 'CoreGraphics'):
        bb_link += ['-framework', framework]
    run(tool('clang++') + target + bb_link + bb_objs + ['-o', backboard])
    run(['codesign', '--force', '--sign', '-', '--timestamp=none', backboard])
    run(['codesign', '--verify', '--strict', backboard])
    shutil.copyfile(bb / 'Filter.plist', dylibs / 'GlassSystemUIBackboard.plist')

    prefs = P / 'Prefs'
    bundle = stage / prefix / 'Library/PreferenceBundles/GlassSystemUIPrefs.bundle'
    loader = stage / prefix / 'Library/PreferenceLoader/Preferences'
    bundle.mkdir(parents=True)
    loader.mkdir(parents=True)
    executable = bundle / 'GlassSystemUIPrefs'
    link = ['-L' + str(P / 'packaging/stubs'), '-Wl,-needed-lroothide'] if args.scheme == 'roothide' else []
    run(tool('clang') + target + [
        '-O2', '-fblocks', '-fobjc-arc', '-std=c99', '-Wall', '-Wextra', '-Werror',
        '-fno-ptrauth-objc-class-ro', '-bundle',
        '-F' + str(prefs / 'Stubs'), '-framework', 'Preferences', '-framework', 'UIKit',
        '-framework', 'Foundation', '-framework', 'CoreFoundation', '-framework', 'CoreGraphics',
        prefs / 'GlassSystemUIPrefsController.m', '-o', executable,
    ] + link)
    run(['codesign', '--force', '--sign', '-', '--timestamp=none', executable])
    run(['codesign', '--verify', '--strict', executable])
    for resource in ('Info.plist', 'Root.plist'):
        shutil.copyfile(prefs / 'Resources' / resource, bundle / resource)
    shutil.copyfile(prefs / 'entry.plist', loader / 'GlassSystemUI.plist')

    metadata = stage / 'DEBIAN'
    metadata.mkdir()
    control = (P / 'control').read_text().replace('Architecture: iphoneos-arm64\n', 'Architecture: ' + architecture + '\n')
    if args.scheme == 'roothide':
        control = control.replace(', preferenceloader\n', ', preferenceloader, roothide (>= 0.0.1)\n')
    docs = stage / prefix / 'usr/share/doc/com.ning.glasssystemui'
    docs.mkdir(parents=True)
    shutil.copyfile(P / 'Vendor/GlassPlatter/NOTICE', docs / 'NOTICE')
    shutil.copyfile(P / 'Vendor/GlassPlatter/LICENSE', docs / 'GlassPlatter-LICENSE')
    shutil.copyfile(P / 'packaging/OPTICS-NOTICE.md', docs / 'OPTICS-NOTICE.md')
    shutil.copyfile(P / 'packaging/optics-provenance.json', docs / 'optics-provenance.json')
    if args.scheme == 'roothide':
        shutil.copyfile(P / 'packaging/include/roothide/LICENSE', docs / 'RootHide-LICENSE')

    total = sum(f.stat().st_size for f in stage.rglob('*') if f.is_file() and metadata not in f.parents)
    (metadata / 'control').write_text(control + 'Installed-Size: ' + str(max(1, (total + 1023) // 1024)) + '\n')
    version = dict(line.split(': ', 1) for line in control.splitlines() if ': ' in line)['Version']
    deb = out / ('com.ning.glasssystemui_' + version + '_' + architecture + '.deb')
    import mkdeb
    mkdeb.build(stage, deb, int(os.environ.get('SOURCE_DATE_EPOCH', '0')))
    run(['python3', P / 'tools/verify-package.py', '--scheme', args.scheme, '--deb', deb])
    print('Native local package built and verified.')


if __name__ == '__main__':
    main()
