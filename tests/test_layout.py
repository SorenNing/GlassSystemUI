"""0.1.18 GlassPlatter replacement, circuit-breaker, navigation & search/dock checks."""
from pathlib import Path
import math

root = Path(__file__).resolve().parents[1] / 'src'
main = (root / 'GSMain.mm').read_text()
nav = (root / 'Navigation.inc').read_text()
search = (root / 'Search.inc').read_text()
dock = (root / 'SearchDock.inc').read_text()
skin = (root / 'SearchSurface.inc').read_text()

# 0. ShareSheet module is completely removed.
for gone in ('Share.inc', 'ShareActions.inc', 'ShareGeometry.inc', 'ShareLayout.inc'):
    assert not (root / gone).exists(), gone

# 1. Unified GlassPlatter + reversible native suppression (never .hidden=YES, never field.background=nil).
for name, text in [('nav', nav), ('skin', skin)]:
    assert '.hidden=YES' not in text, name
    assert 'GSPlatterApply(' in text, name
assert 'field.background=nil' not in skin
assert 'backgroundEffects' in nav and 'setBackgroundEffects:' in nav
assert 'gsNavButtonPlatterRectGS(' in nav and '_UIButtonBarButton' in nav and '_UINavigationBarContentView' in nav
assert 'GSPlatterRemove(' in nav and 'GSPlatterRemove(' in skin

# 2. Circuit-breaker & diagnostic invariants.
assert 'gsCircuitCheckGS(' in nav and 'gsCircuitCheckGS(' in skin
assert 'gsCircuitCheckGS(' in dock and 'dockRejectedGS(' in search
assert 'GSLog(' in main
assert main.count('notify_register_dispatch(') == 1
assert all(text.count('notify_register_dispatch(') == 0 for text in (nav, search, dock, skin))

# 3. Search field geometry model verified against captured device frames.
def search_field_rect(r, field):
    rx, ry, rw, rh = r
    fx, fy, fw, fh = field
    if not all(math.isfinite(v) for v in (*r, *field)) or rw <= 0 or rh <= 0 or fw <= 0 or fh <= 0:
        return False
    width_ok = abs(rw - fw) <= 6
    height_ok = abs(rh - fh) <= 6 or (rh >= 18 and rh <= fh + 6)
    center_ok = abs((rx + rw / 2) - (fx + fw / 2)) <= 8 and abs((ry + rh / 2) - (fy + fh / 2)) <= 12
    return width_ok and height_ok and center_ok

settings_field = (0.0, 0.0, 390.0, 34.3333)
assert search_field_rect((1.0, 6.33333, 390.0, 34.3333), settings_field)
assert search_field_rect((0.0, 2.33333, 390.0, 21.0), settings_field)
assert not search_field_rect((-1.0, -1.0, 430.0, 50.3333), settings_field)

library_field = (0.0, 0.0, 364.0, 48.0)
assert search_field_rect((-3.66667, 2.66667, 364.0, 48.0), library_field)
assert not search_field_rect((-33.0, -76.3333, 430.0, 147.0), library_field)

# 4. Dock target model.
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

print(f'layout models OK: {dock_cases} dock cases, GlassPlatter & nav/search invariants passed')
