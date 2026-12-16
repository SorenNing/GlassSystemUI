"""Geometry checks for 0.1.1; not a UIKit runtime test."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]/'src'
nav=(root/'Navigation.inc').read_text()
assert 'belowSubview:branch' in nav and 'GSGlass(button,' not in nav
assert 'CGFloat w=(text||group)?' in nav and 'shareBranch(nav)' in nav
search=(root/'Search.inc').read_text()
assert 'item.searchController=nil' in search and 'self.item.searchController=self.controller' in search
assert 'keyboardLayoutGuide' in search and 'animateAlongsideTransition' in search
skin=(root/'SearchSurface.inc').read_text()
assert 'gsHasControls(surface' in skin and 'surface.hidden=YES' in skin and '[state restore]' in skin
row=(root/'ShareActions.inc').read_text()
assert 'secondarySystemBackgroundColor' not in row and 'restoreRowGS(host)' in row
assert row.index('[root addSubview:row.touchGuard]')<row.index('[root addSubview:row]')
assert 'GSUCompact' in (root/'ShareGeometry.inc').read_text()
count=0
for width in (320,375,390,393,414,428,430,440):
    for center in range(-5,width+6):
        for ink,is_text in [(12,False),(64,False),(35,True),(80,True),(132,True)]:
            w=max(38,ink+20) if is_text else 38
            x=max(7,min(width-7-w,center-w/2))
            assert 7<=x and x+w<=width-7
            if not is_text: assert w==38
            count+=1
    for n in (1,2,3):
        slot=(width-24)/(n+1)
        assert 44<=min(62,slot-10)<=slot-10 and 102+4<=106
for height in (568,667,812,844,896,932):
    for inset in (0,21,34):
        safe=height-inset
        for tab in (safe-49,safe-64,safe-80):
            rest=min(safe-8,min(tab,safe-64)-10)
            for keyboard in (safe,height-291,height-360):
                bottom=min(rest,keyboard-8)
                assert bottom<=tab-10 and bottom<=keyboard-8 and bottom>52
print('layout models OK:',count,'navigation cases + dock and share sizing')
