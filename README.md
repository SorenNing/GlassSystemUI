# GlassSystemUI · 0.1.43

Ning · iOS 17+ · standalone SystemGlass rendering

## Rendering correction

`GSGlassPlatterView` now uses the integrated iOS27GlassKit SystemGlass wrapper
and `LGGlassSurface`, not the old UltraThinMaterial/custom edge/shadow renderer.
Baseline: `SorenNing/iOS27GlassKit` commit
`74905304d006a86283400e794442c38f8e3424a9`.

The 71-field recipes (`LiquidGlassEngine.swift`), Metal shader
(`LiquidGlass.metal`), and shared ABI (`LGShaderTypes.h`) are byte-identical to
that baseline. The wrapper retains `.systemGlass`, 12pt padding,
`autoLiveBackdrop = true`, `useSharedWindowBackdrop = true`, alpha 1, trait-based
appearance, capsule detection, host exclusion, and resize/invalidation behavior.
Legacy transparency/glow/shade/shadow arguments remain ABI-compatible but do not
retune the optics, exactly as in the integrated wrapper. Configuration is the
integrated default **Regular / Auto**; integrated custom preference overrides
are not imported or exposed as new controls.

Only the required renderer closure is ported under `src/Rendering/` and
`src/Backboard/`. Swift types are isolated in the `GlassSystemUIPlatter` module;
no global integrated configuration singleton, TabBar/controls hooks, or integrated
settings are imported. Metal is compiled natively and embedded in
`__TEXT,__gsui_metal` of both signed dylibs. UI resource lookup is image-local and
sandbox-independent; no host-app default library, loose resource path, libSandy
profile, or separately installed LiquidGlass engine is needed.

The same native `CABackdropLayer`/backboardd route is included as
`GlassSystemUIBackboard.dylib`. Its filter, notification, and group channels use
`com.ning.gsui.*`, independent of the integrated package. This avoids substituting
an app snapshot for the compositor route that produces the integrated effect.
The integrated in-process Metal path remains a fallback when the native route is
unavailable. That fallback retains its sampling limitations; it is not proof of
120Hz or pixel-identical output over protected/remote/GPU surfaces. Recipe and
shader parity are source-verified; actual appearance, performance, and native
backend availability still require device testing. No automatic process restart
is performed; activating a newly installed backboardd payload requires the user's
normal manual userspace restart.

## Existing features stay intact

Navigation, toolbar/Safari styling, native search lifecycle, floating search,
App Library, Spotlight, exclusions, accessibility/circuit-breaker handling,
restoration, and diagnostics retain the existing standalone logic. No ShareSheet,
controls, tab bar, or desktop feature is added. `src/*.inc`, `GSMaterial.swift`,
preferences controls, and process filter are unchanged. `GSMain.mm` changes only
the diagnostic version. Author and maintainer remain Ning.

Version 0.1.43 is intentional: a previously successful temporary build used
0.1.42, so 0.1.40 would have been a downgrade. No temporary build's feature
expansions were imported. Reopen affected applications after upgrading.

## Static checks (no build)

```sh
python3 tests/test_contracts.py
git diff --check
```

Tests cover existing source/geometry/function-declaration-order contracts,
version coherence, exact recipe/shader/ABI hashes, minimal dependency boundaries,
embedded-library build wiring, RootHide-only manual workflow, and Mach-O parser
rejection cases. They are not a Swift/Metal compiler or UIKit runtime test.

## Authorized native macOS build — RootHide arm64e only

Full Xcode with iPhoneOS SDK **and Metal toolchain** is required. The manual
workflow uses `macos-15` and builds once, with no rootless job, retry, or automatic
push/PR trigger. A missing Metal toolchain must fail rather than substitute a
fake shader. Local command, only after separate explicit authorization:

```sh
python3 tools/build-manual.py --scheme roothide --authorization I_HAVE_NEW_EXPLICIT_BUILD_PERMISSION
```

Workflow dispatch inputs are the exact synchronized 40-character commit and
`authorization=ONE_AUTHORIZED_ROOTHIDE_BUILD`. The workflow rejects reruns and
mismatched commits. Existing low-level rootless source compatibility is retained
but is not part of this delivery or workflow.

Output: `build/manual-roothide/com.ning.glasssystemui_0.1.43_iphoneos-arm64e.deb`
and its `-verification.json`. Compilation targets genuine
`arm64e-apple-ios17.0`; both dylibs and the preferences bundle must have CPU
subtype `0x80000002`, strict embedded codesigning, and the real RootHide load
command. No architecture-byte patching. The verifier additionally checks the
actual `MTLB` section, required shader entry names, exact payload, ownership,
preference resources, author/version/dependencies, and hashes. Output directories
are never silently overwritten.

All required source/build inputs are in this repository: existing `src`, new
`src/Rendering`, `Prefs` and its Preferences link stub, `packaging` (RootHide link
stub/header/license, optical notice/provenance), `tools`, tests, control, and
retained Vendor notices. RootHide runtime remains the normal package dependency;
its checked-in TBD is only a link interface, never a replacement engine. The
legacy GlassPlatter vendor baseline is retained unmodified for provenance, not
compiled. See `packaging/OPTICS-NOTICE.md` for port boundaries and licensing.
