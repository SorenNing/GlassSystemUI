# Integrated SystemGlass optical source port

Port author/maintainer: Ning.
Source: SorenNing/iOS27GlassKit, commit
74905304d006a86283400e794442c38f8e3424a9.
Exact original input hashes and ported output hashes are recorded in
`optics-provenance.json` (repository paths are relative to iOS27Animations).

- `LiquidGlassEngine.swift`, `LiquidGlass.metal`, `LGShaderTypes.h`: byte-identical
  integrated optical recipes, shader, and uniforms; no hand-authored optical values.
- `GSGlassPlatterView.swift`: integrated SystemGlass wrapper, standalone class name
  and corrected descriptive comments only; same geometry/configuration behavior.
- `LGGlassSurface.swift`: integrated native compositor bridge and in-process
  fallback. Only unrelated tab/controls capture callbacks are removed; standalone
  local capture guards replace them. Native readiness/filter/group strings are
  isolated to com.ning.gsui.* to avoid consuming another package's backend.
- `src/Backboard/` and `LGBackboardClearRenderer.h/.mm`: minimal standalone native
  filter-registration and exact integrated optical renderer, with isolated
  channels/symbols. Registration scaffolding was adapted from this repository's
  abbaf520e163c3f60a5e0cfae0fb37aca3c38ef3 backend; its original input hashes are
  recorded separately in the nativeTemplate section of the provenance manifest.
  This is a rendering dependency, not notification UI hooks.
- `LGMetalContext.swift`: integrated capture, upload, pooling; local capture guard
  replaces I27TB calls, own-view identification replaces unrelated module checks,
  and embedded library lookup replaces integrated resource search paths.
- `LGOpticalSupport.swift`: only `lgClamp` and `LGFingerLight` from integrated
  LiquidGlassPhysics.swift; no motion/controls features.
- `LUI27Config.swift`: independent integrated defaults Regular/Auto. No integrated
  preference files, libSandy, controls settings, Objective-C singleton name, or
  unrelated feature modules. Swift module qualification isolates internal types.
- `GSOptics-Bridging-Header.h`: uniform ABI only.

The baseline calls its optics a port of @glass-hq/liquid-glass. This notice records
provenance, not a new license grant. No separate license for LiquidGlassCore was
present in the checked-out integrated source root/core; redistribution rights for
that port should be confirmed by the repository owner. Existing GlassPlatter MIT
license/NOTICE and RootHide MIT license are retained separately and are not
represented as licensing LiquidGlassCore.

The native renderer uses the same baseline route and optical coefficients;
source parity is not a guarantee of device/runtime equivalence. See the README
for static validation boundaries and manual activation requirements.
