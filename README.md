# GlassSystemUI · 0.1.2

Ning · iOS 17+ · experimental stability build

- Search: reposition supported stacked navigation searches using a keyboard-aware guide. The original controller, search bar and responder chain stay connected. The glass capsule is at least 52 pt when docked. Incompatible containers keep native placement. Verify typing, focus, cancel, scrolling, top space, orientation and returning to the page on device.
- SpringBoard: no floating logic. Only an edge treatment on an identifiable App Library background; keep the original blur, location and scrolling. Unknown backgrounds remain native.
- Navigation: use a passive sibling underneath the bar, never insert glass among button content. Opaque bars can obscure the decoration. Check icons, labels and native gestures.
- Sharing: 0.1.1's action replacement, modal transition override, clipping and custom detents are retired. UIKit owns layout, animation and callbacks. Glass is added behind a positively identified, bounded content sheet only. Native fallback for unknown, full-screen and proxy contexts. Test multiple opens, AirDrop, extension selection and cancellation.
- Reopen affected applications after upgrading. No automatic installation or restart.

GlassPlatter baseline df6eca8 preserved under Vendor. Adapted rounded geometry and manual packaging from SorenNing/liquid-3D 81f5ec5. Header references: iOS 17.2 (21C62) ShareSheet, UIKitCore, SpringBoardHome. `python3 tests/test_contracts.py` checks source only. Manual dispatch only, separate authorization required for each dual build.
