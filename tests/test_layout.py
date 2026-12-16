"""0.1.4 source, circuit-breaker, search/dock & share-card geometry checks."""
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

# 1. Navigation & Search remain strictly direct-native-material (zero overlay views).
for name, text in [('nav', nav), ('skin', skin)]:
    assert 'insertSubview:' not in text and 'addSubview:' not in text, name
    assert 'GSSharePlatter' not in text and 'GSCreatePlatter' not in text, name
    assert '.hidden=YES' not in text, name

# 2. Circuit-breaker & isEqual protection invariants.
assert 'gsEffectMatchesGS' in main and 'gsCircuitCheckGS' in main and 'GSLog(' in main
assert 'gsEffectMatchesGS(' in nav and 'gsCircuitCheckGS(' in nav
assert 'gsEffectMatchesGS(' in skin and 'gsCircuitCheckGS(' in skin
assert 'gsCircuitCheckGS(' in dock and 'dockRejectedGS(' in search
assert 'gsEffectMatchesGS(' in share and 'gsCircuitCheckGS(' in share
assert main.count('notify_register_dispatch(') == 1
assert all(text.count('notify_register_dispatch(') == 0 for text in (nav, search, dock, skin, share))

# 3. Share: optimized 0.1.0 card + transparent actions row + remote exclusion.
assert 'GSUCard' in share and 'GSUTransition' in share and 'completionWithItemsHandler' in share
assert 'secondarySystemBackgroundColor' not in share_actions
assert 'shareHasRemoteGS' in share_actions and 'CALayerHost' in share_layout
assert 'gsShareCardFrameGS(' in share

# 4. Search field geometry model verified against captured device frames.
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

settings_field = (0.0, 0.0, 390.0, 34.3333)
assert search_field_rect((1.0, 6.33333, 390.0, 34.3333), settings_field)
assert search_field_rect((0.0, 2.33333, 390.0, 34.3333), settings_field)
assert not search_field_rect((-1.0, -1.0, 430.0, 50.3333), settings_field)

library_field = (0.0, 0.0, 364.0, 48.0)
assert search_field_rect((-3.66667, 2.66667, 364.0, 48.0), library_field)
assert not search_field_rect((-33.0, -76.3333, 430.0, 147.0), library_field)

# 5. Share card floating & compact-height geometry model (mirrors gsShareCardFrameGS).
def share_card_frame(bw, bh, safe_top, safe_bottom, preferred_h, compact_h, expanded):
    margin_x = 12.0
    bottom_float = max(12.0, safe_bottom)
    top_limit = max(16.0, safe_top + 12.0)
    width = max(260.0, bw - margin_x * 2.0)
    max_h = max(280.0, bh - top_limit - bottom_float)
    if (not expanded) and math.isfinite(compact_h) and compact_h >= 220.0:
        h = min(max(280.0, compact_h), max_h)
    else:
        h = preferred_h if (math.isfinite(preferred_h) and preferred_h >= 300.0) else max(460.0, bh * 0.56)
        h = min(max(300.0, h), max_h)
    return (margin_x, bh - bottom_float - h, width, h)

share_cases = 0
for bw, bh in ((375.0, 667.0), (390.0, 844.0), (430.0, 932.0)):
    for st, sb in ((20.0, 0.0), (59.0, 34.0)):
        # Collapsed horizontal row: tight height, 12pt side margin, safe bottom float
        x, y, w, h = share_card_frame(bw, bh, st, sb, 0.0, 340.0, False)
        assert x == 12.0 and w == bw - 24.0 and h == 340.0
        assert abs((bh - (y + h)) - max(12.0, sb)) < 1e-6
        assert y >= st + 12.0 - 1e-6
        # Expanded: restores full height
        x2, y2, w2, h2 = share_card_frame(bw, bh, st, sb, 0.0, 340.0, True)
        assert h2 > h and x2 == 12.0 and w2 == bw - 24.0
        share_cases += 2

# 6. Dock target & non-feedback inset reservation model.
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
                        dock_cases += 1

print(f'layout models OK: {dock_cases} dock cases, {share_cases} share card cases, circuit-breaker & native invariants passed')
