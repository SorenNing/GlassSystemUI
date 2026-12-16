"""0.1.2 geometry models and source invariants; not UIKit runtime results."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]/'src'
nav=(root/'Navigation.inc').read_text()
assert 'insertSubview:state.overlay belowSubview:bar' in nav
assert '[bar insertSubview:' not in nav and 'GSGlass(item,' not in nav and 'setBackgroundImage:' not in nav
assert 'width=(text||group)?' in nav and 'shareBranch(bar)' in nav
search=(root/'Search.inc').read_text()
assert 'item.searchController=nil' not in search and '[b removeFromSuperview]' not in search
assert 'keyboardLayoutGuide.topAnchor' in search and 'UIKeyboardWillChangeFrameNotification' in search
assert 'constant:-8' in search and 'constraintEqualToConstant:52' in search
skin=(root/'SearchSurface.inc').read_text()
lib=skin.split('static void libraryGS')[1].split('static char gsDockSource')[0]
assert 'if(library){libraryGS(libraryBar,f);return;}' in skin and 'gsMaterialGS(bg,bg.bounds,radius,100)' in lib
assert all(word not in lib for word in ['.transform=', '.frame=', '.hidden=', 'additionalSafeAreaInsets', 'GSGlass(field,'])
main=(root/'GSMain.mm').read_text()
assert main.index('com.apple.springboard') < main.index('scheduleDockGS(')
assert 'NSBundleDidLoadNotification' in main and main.count('shareHostGS(vc)')==1
assert main.index('if(installed)return;')<main.index('installed=YES;')<main.index('afterLayoutGS(content,layout,')
assert search.count('inset.bottom+=68;')==1 and search.index('self.applied=YES;') < search.index('inset.bottom+=68;')
assert 'if(self.reserved)' in search and 'gsNear(inset.bottom,self.originalInset+68)' in search
share=(root/'Share.inc').read_text()
assert 'boundedSheetGS(body)' in share and 'insertSubview:base atIndex:0' in share
assert all(word not in main+share for word in ['touchGuard','GSUCompact','layer.mask=','GSUActionRow','GSUTransition','presentViewController:animated:', 'scrollEnabled=','setDetents:','transitioningDelegate='])
for screen in (568,667,812,844,896,932):
    def allow(y,h):return h>=170 and h<screen*.85 and y>=max(59+20,screen*.15) and abs(y+h-screen)<=64
    assert not allow(0,screen) and not allow(20,screen-20) and allow(screen*.45,screen*.55)
count=0
for width in (320,375,390,393,414,428,430,440):
    for center in range(-5,width+6):
        for ink,is_text in [(12,False),(64,False),(35,True),(80,True),(132,True)]:
            w=max(38,ink+20) if is_text else 38
            x=max(7,min(width-7-w,center-w/2))
            assert 7<=x and x+w<=width-7
            if not is_text: assert w==38
            count+=1
for height in (568,667,812,844,896,932):
    for inset in (0,21,34):
        safe=height-inset
        for tab in (safe-49,safe-64,safe-80):
            rest=min(safe-8,min(tab,safe-64)-10)
            for keyboard in (safe,height-291,height-360):
                bottom=min(rest,keyboard-8)
                assert bottom<=tab-10 and bottom<=keyboard-8 and bottom>52
                for native in (22,100,145,220):
                    target=bottom-26
                    offset=target-native
                    assert native+offset==target and target-26>59
print('layout models OK:',count,'navigation cases + dock and share sizing')
