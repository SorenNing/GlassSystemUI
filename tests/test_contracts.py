from pathlib import Path
import plistlib, hashlib, ast, runpy, re

root = Path(__file__).resolve().parents[1]
assert hashlib.sha256((root/'Vendor/GlassPlatter/GlassPlatterView.swift').read_bytes()).hexdigest() == '9a0daa5bb42a79b21cfab489edbe44d7e22297fc9646f073b844d5a54ae984d9'
for p in root.glob('tools/*.py'):
    ast.parse(p.read_text())
for p in root.rglob('*.plist'):
    plistlib.loads(p.read_bytes())

src = '\n'.join(p.read_text() for p in sorted((root/'src').rglob('*')) if p.suffix in ['.mm', '.inc', '.swift', '.m'])
for item in plistlib.loads((root/'Prefs/Resources/Root.plist').read_bytes())['items']:
    if 'key' in item:
        assert ('@"' + item['key'] + '"') in src or ('"' + item['key'] + '"') in src, item['key']

for marker in [
    'GSPlatterApply',
    'GSPlatterRemove',
    'backgroundEffects',
    'gsCircuitCheckGS',
    'GSLog(',
    'DiagnosticLogs',
    '_UIBarBackground',
    'PXCuratedLibraryOverlayButton',
    'SBHLibrarySearchController',
    'SBHSearchBar',
    'SBHSearchTextField',
    'dewey-search-bar',
    'dewey-search-field',
    'keyboardLayoutGuide',
    'com.apple.AppStore',
    'com.apple.mobileslideshow',
    'GSUDockHost',
    'GSUNavMaterial',
    'GSUNativeSearchState',
    'SPUIHeaderBlurView',
    'installSpotlightGS',
    'gsIsHardExcludedBundleGS',
    'com.tencent.xin',
    'com.tencent.mqq',
    'com.unionpay.chsp',
    'detachedFromItem',
    'heldController',
    'gsDockVCEditingGS',
    'gsDockCollectToolbarsGS',
    'toolbarGS',
    'ensureToolbarPillsHostGS',
    'gsToolbarHasControlDescendantGS',
    'toolbarSettleQueued',
    'dispatch_once',
    'UIAccessibilityIsReduceTransparencyEnabled',
]:
    assert marker in src, marker

filter_bundles = plistlib.loads((root/'src/Filter.plist').read_bytes())['Filter']['Bundles']
assert filter_bundles == ['com.apple.springboard', 'com.apple.UIKit'], filter_bundles
assert 'var useScrubbedBlur: Bool = true' in (root/'src/GSGlassPlatterView.swift').read_text()

for forbidden in [
    'UIAlertController',
    'MakeTranslation',
    'GSGlass(',
    'gsMaterialGS(',
    'GSUNavOverlay',
    'GSULibrarySurface',
    'GSUShareSurface',
    'GSUShareCard',
    'GSUShareAnimator',
    'GSUShareListState',
    'GSUShareCompletion',
    'GSUShareMaterial',
    'GSUShareState',
    'GSUCard',
    'GSUTransition',
    'UIActivityViewController',
    'UIActivityContentViewController',
    'UIActivityActionGroupCell',
    'com.apple.sharinguiservice',
    'field.background=nil',
    'secondarySystemBackgroundColor',
    'object_setClass(',
    '.hidden=YES',
    'layer.mask=',
]:
    assert forbidden not in src, forbidden

workflow = (root/'.github/workflows/build-manual.yml').read_text()
assert 'workflow_dispatch:' in workflow and 'push:' not in workflow and 'pull_request:' not in workflow
print('GlassSystemUI source contracts OK')

runpy.run_path(str(root/'tests/test_layout.py'))

main = (root/'src/GSMain.mm').read_text()
for _ in range(3):
    main = re.sub(r'#include "([\w.]+\.inc)"', lambda m: (root/'src'/m[1]).read_text(), main)
for name in re.findall(r'(?m)^static [\w *]+?\b(\w+)\(', main):
    first = next(line for line in main.splitlines() if re.search(r'\b' + name + r'\(', line))
    assert first.startswith('static '), f'{name}: {first}'
print('Static function ordering OK')
