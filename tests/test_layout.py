"""0.1.3 direct-native-material source & geometry checks (not UIKit runtime)."""
from pathlib import Path
import math

root = Path(__file__).resolve().parents[1] / 'src'
main = (root / 'GSMain.mm').read_text()
nav = (root / 'Navigation.inc').read_text()
search = (root / 'Search.inc').read_text()
dock = (root / 'SearchDock.inc').read_text()
skin = (root / 'SearchSurface.inc').read_text()
share = (root / 'Share.inc').read_text()
share_layout = (root / 'ShareLayout.inc').read_text()
share_actions = (root / 'ShareActions.inc').read_text()
share_geo = (root / 'ShareGeometry.inc').read_text()
all_src = '\n'.join([main, nav, search, dock, skin, share, share_layout, share_actions, share_geo])

# 1. No-overlay, direct native mutation invariants across all modules.
for forbidden in [
    'GSGlass(', 'gsMaterialGS(', 'GSCreatePlatter', 'GSConfigurePlatter',
    'GSUNavOverlay', 'GSULibrarySurface', 'GSUShareSurface', 'GSUShareCard',
    'GSUShareAnimator', 'GSUShareListState', 'GSUShareCompletion',
    'GSUActionRow', 'GSUCompact', 'GSUTransition', 'touchGuard',
    'setBackgroundImage:', 'layer.mask=', 'scrollEnabled=', 'setDetents:',
    'object_setClass(', 'UIModalPresentationCustom', '.hidden=YES',
    'backgroundColor=UIColor.clearColor', 'item.searchController=nil',
    '.transform=', 'hitTest:', 'unclipped', 'OBJC_ASSOCIATION_ASSIGN',
    'presentViewController:animated:completion:',
]:
    if forbidden == 'backgroundColor=UIColor.clearColor':
        # Only layout-only GSUDockHost sets its own container transparent.
        for name, text in [('nav', nav), ('skin', skin), ('share', share), ('share_actions', share_actions), ('share_geo', share_geo)]:
            assert forbidden not in text, (name, forbidden)
    else:
        assert forbidden not in all_src, forbidden

# 2. Targeted hook & lifecycle invariants.
assert 'claimHookGS' in main
assert 'installLibraryGS();return;' in main
assert 'installPhotoNavGS()' in main and 'PXCuratedLibraryOverlayButton' in main
assert 'NSClassFromString(@"_UIBarBackground")' in main
assert 'NSClassFromString(@"UIActivityActionGroupCell")' in main
assert 'NSClassFromString(@"UIActivityActionCell")' in main
assert 'NSBundleDidLoadNotification' in main
assert 'navSettingsChangedGS();' in main and 'gsSearchSettingsChangedGS();' in main and 'shareSettingsChangedGS();' in main
assert main.count('notify_register_dispatch(') == 1
assert all(text.count('notify_register_dispatch(') == 0 for text in (nav, search, dock, skin, share))

# 3. Navigation: only existing _UIBarBackground and Photos _UISystemBackgroundView.
assert '_UIBarBackground' in nav and '_UISystemBackgroundView' in nav
assert 'view.effect==material.applied' in nav and 'view.effect=material.original' in nav
assert 'gsNativeBlurEffectGS()' in nav and 'NSThread.isMainThread' in nav
assert 'insertSubview:' not in nav and 'addSubview:' not in nav

# 4. Search & App Library: direct native material + layout-only dock host.
assert 'GSUNativeSearchState' in skin and 'gsNativeBlurEffectGS()' in skin
assert 'SBHLibrarySearchController' in skin and 'dewey-search-bar' in skin and 'dewey-search-field' in skin
assert 'insertSubview:' not in skin and 'addSubview:' not in skin
assert 'GSUDockHost' in dock and 'gsDockTargetGS(' in dock and 'gsDockInsetBaseGS(' in dock
assert 'UIKeyboardWillChangeFrameNotification' in search
assert 'root.keyboardLayoutGuide.layoutFrame' in dock
assert 'UIEdgeInsetsInsetRect(w.bounds,w.safeAreaInsets)' in dock
assert 'root.safeAreaLayoutGuide' not in dock and '[self releaseInset]' in dock

# 5. Share: pure native effect replacement with remote/CALayerHost exclusion.
assert 'sharePureEffectGS' in share and 'CALayerHost' in share_layout
assert 'shareRemoteGS' in share and 'shareRemoteGS' in share_actions
assert '_UIActivityContentCollectionView' in share_layout
assert 'UIActivityActionGroupCell' in share_layout
assert 'insertSubview:' not in share + share_layout + share_actions + share_geo
assert 'addSubview:' not in share + share_layout + share_actions + share_geo

# 6. Search field geometry model verified against captured device frames.
def search_field_rect(r, field):
    rx, ry, rw, rh = r
    fx, fy, fw, fh = field
    if not all(math.isfinite(v) for v in (*r, *field)) or rw <= 0 or rh <= 0 or fw <= 0 or fh <= 0:
        return False
    return (
        abs(rw - fw) <= 4
        and abs(rh - fh) <= 4
        and abs((rx + rw / 2) - (fx + fw / 2)) <= 8
        and abs((ry + rh / 2) - (fy + fh / 2)) <= 10
    )

# Settings screenshot photo_C42F72E5: UISearchBarTextField (390, 34.3333), two backgrounds.
settings_field = (0.0, 0.0, 390.0, 34.3333)
assert search_field_rect((1.0, 6.33333, 390.0, 34.3333), settings_field)
assert search_field_rect((0.0, 2.33333, 390.0, 34.3333), settings_field)
assert not search_field_rect((-1.0, -1.0, 430.0, 50.3333), settings_field)
assert not search_field_rect((0.0, -59.0, 430.0, 205.333), settings_field)
assert not search_field_rect((0.0, 0.0, 337.333, 26.3333), settings_field)

# App Library screenshot photo_AE793AAE: SBHSearchTextField (364, 48), inner MTMaterialView vs 430x147 feather.
library_field = (0.0, 0.0, 364.0, 48.0)
assert search_field_rect((-3.66667, 2.66667, 364.0, 48.0), library_field)
assert not search_field_rect((-33.0, -76.3333, 430.0, 147.0), library_field)

# 7. Dock target & non-feedback inset reservation model (mirrors gsDockTargetGS / gsDockInsetBaseGS).
def dock_inset_base(current, base, added):
    if abs(current - (base + added)) < 0.01:
        return base
    return current - added if current >= added else current

def rect_intersect(a, b):
    x1 = max(a[0], b[0])
    y1 = max(a[1], b[1])
    x2 = min(a[0] + a[2], b[0] + b[2])
    y2 = min(a[1] + a[3], b[1] + b[3])
    return (x1, y1, max(0.0, x2 - x1), max(0.0, y2 - y1))

def dock_target(root_r, safe_r, tab_r, kb_r):
    safe = rect_intersect(root_r, safe_r)
    if safe[2] <= 0 or safe[3] <= 0:
        return None
    left = safe[0] + 16.0
    right = safe[0] + safe[2] - 16.0
    boundary = safe[1] + safe[3]
    gap = 8.0
    if tab_r[2] > 0 and tab_r[3] > 0:
        ti = rect_intersect(tab_r, root_r)
        if ti[2] > 0 and ti[3] > 0 and tab_r[1] > root_r[1] + root_r[3] / 2.0:
            boundary = min(boundary, tab_r[1])
            gap = 10.0
    resting = (left, boundary - gap - 52.0, right - left, 52.0)
    if kb_r[2] > 0 and kb_r[3] > 0:
        ov = rect_intersect(kb_r, root_r)
        if ov[2] > 0 and ov[3] > 0 and ov[0] + ov[2] > left and ov[0] < right and ov[1] + ov[3] > resting[1] and ov[1] < boundary:
            boundary = min(boundary, ov[1])
            gap = 8.0
    target = (left, boundary - gap - 52.0, right - left, 52.0)
    reserve = 52.0 + gap
    if target[2] < 160.0 or target[1] < safe[1] + 4.0:
        return None
    return target, reserve

dock_cases = 0
inset_loops = 0
for width in (320, 375, 390, 414, 430):
    for height in (568, 667, 812, 844, 896, 932):
        root_r = (0.0, 0.0, float(width), float(height))
        for safe_top in (20.0, 59.0):
            for safe_bottom in (0.0, 21.0, 34.0):
                safe_r = (0.0, safe_top, float(width), height - safe_top - safe_bottom)
                for tab_h in (0.0, 49.0, 64.0, 80.0):
                    tab_r = (0.0, height - safe_bottom - tab_h, float(width), tab_h) if tab_h else (0.0, 0.0, 0.0, 0.0)
                    for kb_h in (0.0, 216.0, 291.0, 360.0):
                        kb_r = (0.0, height - kb_h, float(width), kb_h) if kb_h else (0.0, 0.0, 0.0, 0.0)
                        res = dock_target(root_r, safe_r, tab_r, kb_r)
                        assert res is not None
                        target, reserve = res
                        assert target[2] == width - 32.0 and target[3] == 52.0
                        if tab_h:
                            assert target[1] + target[3] <= tab_r[1] - 10.0 + 1e-6 or (kb_h and target[1] + target[3] <= kb_r[1] - 8.0 + 1e-6)
                        if kb_h:
                            assert target[1] + target[3] <= kb_r[1] - 8.0 + 1e-6
                        dock_cases += 1

for saved in (0.0, 10.0, 34.0, 68.0):
    for extra in (60.0, 62.0, 78.0):
        cur = saved
        base = saved
        for _ in range(24):
            cur = base + extra
            base = dock_inset_base(cur, base, extra)
            assert abs(base - saved) < 1e-6
            cur = base
            inset_loops += 1
    # App overrides bottom inset downward to 12 while extra=60 was active: never negative.
    assert dock_inset_base(12.0, saved, 60.0) == 12.0
    # App adds +8 on top of base+extra: preserves +8 on release.
    assert abs(dock_inset_base(saved + 60.0 + 8.0, saved, 60.0) - (saved + 8.0)) < 1e-6

print(f'layout models OK: {dock_cases} dock cases, {inset_loops} inset cycles, device frame & no-overlay invariants passed')
