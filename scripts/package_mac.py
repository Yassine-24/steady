"""Build a relocatable Apple Silicon preview. Pass build directory, Qt root, destination."""
from pathlib import Path
import os
import plistlib
import shutil
import subprocess as sp
import sys
import tempfile

build, qt, target = (Path(a).resolve() for a in sys.argv[1:])
identity = os.environ.get('STEADY_SIGN_IDENTITY', '').strip() or '-'
adhoc = identity == '-'
bundle_id = 'org.steadyapp.Steady.adhoc' if adhoc else 'org.steadyapp.Steady'
ui = Path(__file__).resolve().parents[1] / 'ui'
if target.exists():
    sys.exit(f"Choose a fresh destination. {target} exists.")
def run(*args):
    sp.run(args, check=True)

with tempfile.TemporaryDirectory() as temp:
    app = Path(temp)/'Steady.app'
    shutil.copytree(build/'Steady.app',app,symlinks=True)
    run(qt/'bin/macdeployqt', app, f'-qmldir={ui}', '-no-plugins', '-no-codesign')
    contents = app/'Contents'
    # An ad-hoc rebuild has a new code requirement. Keep disposable copies
    # separate from both the build tree and the signed app's privacy entry.
    plist = contents/'Info.plist'
    info = plistlib.loads(plist.read_bytes())
    info['CFBundleIdentifier'] = bundle_id
    if adhoc:
        info['CFBundleDisplayName'] = info['CFBundleName'] = 'Steady (Ad Hoc)'
    plist.write_bytes(plistlib.dumps(info))
    plugins = contents/'PlugIns'
    resources = contents/'Resources'
    (resources/'qt.conf').write_text('[Paths]\nPlugins = PlugIns\nQmlImports = Resources/qml\n')
    for plugin in ['platforms/libqcocoa.dylib','iconengines/libqsvgicon.dylib',
                   'imageformats/libqsvg.dylib','styles/libqmacstyle.dylib']:
        (plugins/plugin).parent.mkdir(exist_ok=True)
        shutil.copy(qt/'plugins'/plugin, plugins/plugin)
    # Include only the imported Qt Quick modules and one control style.
    paths = ['QtQml','QML','QtQml/Models','QtQml/WorkerScript','QtQuick',
             'QtQuick/Layouts','QtQuick/Shapes','QtQuick/Controls','QtQuick/Controls/Basic',
             'QtQuick/Controls/Basic/impl','QtQuick/Controls/impl','QtQuick/Templates','QtQuick/Window']
    root = resources/'qml'
    for child in sorted(root.rglob('*'),key=lambda p:len(p.parts),reverse=True):
        if child.is_dir() and str(child.relative_to(root)) not in paths:
            shutil.rmtree(child)
    used = {link.name for link in root.rglob('*.dylib')}
    for plugin in (plugins/'quick').glob('*.dylib'):
        if plugin.name not in used:
            plugin.unlink()
    # Resolve the actual @rpath graph rather than shipping database and designer modules.
    frameworks = contents/'Frameworks'
    needed = set()
    work = list(plugins.rglob('*.dylib'))+[contents/'MacOS/Steady']
    for binary in work:
        archs=sp.check_output(['lipo','-archs',binary],text=True).strip()
        if archs!='arm64':
            run('lipo',binary,'-thin','arm64','-output',binary)
        for line in sp.check_output(['otool','-L',binary],text=True).splitlines()[1:]:
            path=line.strip().split(' (compatibility')[0]
            if path.startswith(('/System/','/usr/lib/')):
                continue
            if not path.startswith('@rpath/') or not (frameworks/path[7:]).exists():
                sys.exit(f'Unresolved dependency in {binary}: {path}')
            name=path.split('/')[1]
            if name not in needed:
                needed.add(name)
                work.append(frameworks/path[7:])
    for fw in frameworks.glob('*.framework'):
        if fw.name not in needed:
            shutil.rmtree(fw)
    inventory = resources/'Dependencies'
    inventory.mkdir(exist_ok=True)
    (inventory/'Qt-modules.txt').write_text(
        'Frameworks and plugins in this build\n\n' +
        '\n'.join(sorted(needed)) + '\n' +
        '\n'.join(sorted(str(p.relative_to(plugins)) for p in plugins.rglob('*.dylib'))) +
        '\n\nThe accompanying Qt SDK inventories also describe components outside this app.\n')
    for module in ('qtbase', 'qtdeclarative', 'qtsvg'):
        for manifest in (qt/'sbom').glob(f'{module}-*.spdx.json'):
            shutil.copy(manifest,inventory)
    for link in contents.rglob('*'):
        if link.is_symlink() and not link.exists():
            sys.exit(f'Broken link: {link}')
    for item in [*frameworks.glob('*.framework'),*plugins.rglob('*.dylib'),app]:
        run('codesign','--force','--timestamp=none','--sign',identity,item)
    run('codesign','--verify','--deep','--strict',app)
    run(contents/'MacOS/Steady','--check')
    shutil.copytree(app,target,symlinks=True)
    run('codesign','--verify','--deep','--strict','-R',f'=identifier "{bundle_id}"',target)
    print(f'Verified {bundle_id}')
    if adhoc:
        print("Ad-hoc preview only. Set STEADY_SIGN_IDENTITY for a consistent identity across updates.")
