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
        '-Wall', '-Wextra', '-Werror', '-c', P / 'src/GSMain.mm', '-o', obj,
    ])
    dest = dylibs / 'GlassSystemUI.dylib'
    swift = tool('swiftc') + ['-target', arch + '-apple-ios17.0', '-sdk', sdk,
        '-swift-version', '5', '-O', '-whole-module-optimization', '-emit-library',
        '-module-name', 'GlassSystemUIPlatter', '-Xlinker', '-install_name',
        '-Xlinker', '@rpath/GlassSystemUI.dylib', '-lc++']
    for framework in ('Foundation', 'CoreFoundation', 'UIKit', 'QuartzCore', 'CoreGraphics', 'Accelerate', 'Metal', 'MetalKit', 'CoreVideo', 'IOSurface'):
        swift += ['-framework', framework]
    if args.scheme == 'roothide':
        swift += ['-L' + str(P / 'packaging/stubs'), '-Xlinker', '-needed-lroothide']
    core = P / 'src/LiquidGlassCore'
    swift += ['-import-objc-header', str(core / 'LGShaderTypes.h')]
    # Full LiquidGlassCore engine (ported from iOS27GlassKit): every Swift file
    # in src/LiquidGlassCore plus the controls bootstrap (also provides the
    # I27TBSystemTabCapture* stubs; the TabBar feature itself is not ported).
    boot = out / 'LGControlsBootstrap.o'
    run(tool('clang') + target + [
        '-O2', '-fPIC', '-fblocks', '-fobjc-arc', '-std=c99',
        '-Wall', '-Wextra', '-Werror', '-c', core / 'LGControlsBootstrap.m', '-o', boot,
    ])
    swift_srcs = sorted(core.glob('*.swift'))
    run(swift + [P / 'src/GSGlassPlatterView.swift', P / 'src/GSMaterial.swift',
                 *swift_srcs, obj, boot, '-o', dest])
    # Compile the ported @glass-hq/liquid-glass Metal shader (from iOS27GlassKit
    # LiquidGlassCore) into LiquidGlass.metallib; LGMetalContext.locateMetallibURL
    # looks for it under Library/Application Support/GlassSystemUI/.
    air = out / 'LiquidGlass.air'
    run(tool('metal') + ['-target', 'air64-apple-ios17.0', '-isysroot', sdk,
                         '-std=ios-metal2.4', '-O2', '-I' + str(core),
                         core / 'LiquidGlass.metal', '-o', air])
    metallib_dir = stage / prefix / 'Library/Application Support/GlassSystemUI'
    metallib_dir.mkdir(parents=True)
    run(tool('metallib') + [air, '-o', metallib_dir / 'LiquidGlass.metallib'])
    run(['codesign', '--force', '--sign', '-', '--timestamp=none', dest])
    run(['codesign', '--verify', '--strict', dest])
    shutil.copyfile(P / 'src/Filter.plist', dylibs / 'GlassSystemUI.plist')

    # Backboardd renderer (second dylib, injected into com.apple.backboardd):
    # registers the com.ning.lgui.* CAFilter route table so LGGlassSurface can
    # use the native backboardd 120Hz path; metallib is embedded as a C array
    # (LNTheseusMetallib.inc) exactly like the integrated package.
    blob = (metallib_dir / 'LiquidGlass.metallib').read_bytes()
    inc = out / 'LNTheseusMetallib.inc'
    rows = [','.join(str(b) for b in blob[i:i + 20]) for i in range(0, len(blob), 20)]
    inc.write_text('#pragma once\n#include <stddef.h>\n#include <stdint.h>\n'
                   f'static const size_t kLNTheseusMetallibSize = {len(blob)}U;\n'
                   'static const uint8_t kLNTheseusMetallibBytes[] = {\n' + ',\n'.join(rows) + '\n};\n')
    bb = P / 'src/Backboard'
    bb_flags = ['-O2', '-fPIC', '-fblocks', '-fobjc-arc', '-std=c++17', '-Wall', '-Wextra', '-Werror']
    bb_link = ['-dynamiclib', '-lc++', '-Wl,-undefined,error', '-Wl,-twolevel_namespace']
    if args.scheme == 'roothide':
        bb_flags.append('-fno-ptrauth-objc-class-ro')
        bb_link += ['-L' + str(P / 'packaging/stubs'), '-Wl,-needed-lroothide']
    bb_objs = []
    for src in ('LNBackboardRegister.mm', 'GFBackboardResolver.mm', 'GFBackboardRender.mm', 'GFTheseusClearRenderer.mm'):
        o = out / (src[:-3] + '.o')
        run(tool('clang++') + target + bb_flags + ['-I' + str(out), '-I' + str(core), '-I' + str(bb), '-c', bb / src, '-o', o])
        bb_objs.append(o)
    o = out / 'LGBackboardClearRenderer.o'
    run(tool('clang++') + target + bb_flags + ['-I' + str(core), '-c', core / 'LGBackboardClearRenderer.mm', '-o', o])
    bb_objs.append(o)
    bb_dest = dylibs / 'GlassSystemUIBackboard.dylib'
    run(tool('clang++') + target + bb_link + [
        '-Wl,-install_name,@rpath/GlassSystemUIBackboard.dylib',
        '-framework', 'Foundation', '-framework', 'CoreFoundation',
        '-framework', 'Metal', '-framework', 'QuartzCore', '-framework', 'CoreGraphics',
        *bb_objs, '-o', bb_dest,
    ])
    run(['codesign', '--force', '--sign', '-', '--timestamp=none', bb_dest])
    run(['codesign', '--verify', '--strict', bb_dest])
    shutil.copyfile(bb / 'Filter.plist', dylibs / 'GlassSystemUIBackboard.plist')
    sandy = stage / prefix / 'Library/libSandy'
    sandy.mkdir(parents=True)
    shutil.copyfile(P / 'packaging/libSandy/GlassSystemUI_ReadConfig.plist', sandy / 'GlassSystemUI_ReadConfig.plist')

    prefs = P / 'Prefs'
    bundle = stage / prefix / 'Library/PreferenceBundles/GlassSystemUIPrefs.bundle'
    loader = stage / prefix / 'Library/PreferenceLoader/Preferences'
    bundle.mkdir(parents=True)
    loader.mkdir(parents=True)
    executable = bundle / 'GlassSystemUIPrefs'
    link = ['-L' + str(P / 'packaging/stubs'), '-Wl,-needed-lroothide'] if args.scheme == 'roothide' else []
    run(tool('clang') + target + [
        '-O2', '-fblocks', '-fobjc-arc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-bundle',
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
