from pathlib import Path
import plistlib, hashlib, ast
root = Path(__file__).resolve().parents[1]
assert hashlib.sha256((root/'Vendor/GlassPlatter/GlassPlatterView.swift').read_bytes()).hexdigest()=='9a0daa5bb42a79b21cfab489edbe44d7e22297fc9646f073b844d5a54ae984d9'
for p in root.glob('tools/*.py'): ast.parse(p.read_text())
for p in root.rglob('*.plist'): plistlib.loads(p.read_bytes())
src='\n'.join(p.read_text() for p in (root/'src').glob('*') if p.suffix in ['.mm','.inc'])
for item in plistlib.loads((root/'Prefs/Resources/Root.plist').read_bytes())['items']:
    if 'key' in item: assert '@"'+item['key']+'"' in src
for marker in ['keyboardLayoutGuide','com.apple.AppStore','com.apple.mobileslideshow','SBHSearchBar','UIActivityViewController.class','CGAffineTransformMakeScale(.05,.05)','live!=original','dispatch_once','UIAccessibilityIsReduceMotionEnabled']:
    assert marker in src, marker
assert 'UIAlertController' not in src and 'MakeTranslation' not in src
workflow=(root/'.github/workflows/build-manual.yml').read_text()
assert 'workflow_dispatch:' in workflow and 'push:' not in workflow and 'pull_request:' not in workflow
print('GlassSystemUI source contracts OK')
