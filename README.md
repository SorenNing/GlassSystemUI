# GlassSystemUI · 0.1.1

Ning · iOS 17+ · experimental source. Changes based on 0.1.0 device feedback; 0.1.1 needs device validation.

- Search: native UISearchTextField glass. Move eligible iPhone navigation search bars and direct table headers to a keyboard-aware dock. Search tabs are detected heuristically. Photos, App Store, Safari, SpringBoard and Spotlight retain placement. Test focus, cancellation, header spacing, custom tab bars and navigation restoration on device.
- Navigation: decorate UIKit navigation bar buttons, optionally joining adjacent controls. No standalone custom controls.
- Share: eligible iPhone UIActivityViewController presentations use centered scale + alpha (250/200 ms). Existing custom transitions stay native. Preview, suggestions and application rows remain system-managed. Only accessible local UIActivityActionCell instances with matching owner, labels and icons support shortcut projection. More reveals the original list for this presentation. Remote content is not reconstructed; opaque system layers may mask the material. Verify cancellation callbacks and scrolling before deployment.
- PreferenceLoader: module switches, material controls, comma-separated excluded bundle IDs. Cross-process preference visibility depends on sandbox and jailbreak. Reopen the app after changing settings.

GlassPlatter baseline df6eca8 preserved under Vendor. Adapted rounded geometry and manual packaging from SorenNing/liquid-3D 81f5ec5. Header references: iOS 17.2 (21C62) ShareSheet, UIKitCore, SpringBoardHome. `python3 tests/test_contracts.py` checks source only. Manual dispatch only, separate authorization required for each dual build.
