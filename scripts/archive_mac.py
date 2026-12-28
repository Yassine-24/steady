"""Build and round-trip a local test disk image and ZIP from a packaged Steady.app."""

import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def run(*args):
    subprocess.run(args, check=True)


def check(app, executable):
    run('codesign', '--verify', '--deep', '--strict', app)
    binary = app / 'Contents/MacOS/Steady'
    if binary.read_bytes() != executable:
        raise RuntimeError(f'Executable mismatch in {app}')
    run(binary, '--check')


def archive(app, destination):
    stem = 'Steady-macOS-arm64'
    files = [f'{stem}.dmg', f'{stem}.zip', f'{stem}.sha256']
    destination.mkdir(exist_ok=True, parents=True)
    if any((destination / f).exists() for f in files):
        sys.exit('Choose a destination without existing Steady archives.')
    executable = (app / 'Contents/MacOS/Steady').read_bytes()
    check(app, executable)
    with tempfile.TemporaryDirectory(prefix='steady-archive-') as directory:
        base = Path(directory)
        image, zipped, sums = (base / f for f in files)
        payload = base / 'image'
        payload.mkdir()
        shutil.copytree(app, payload / 'Steady.app', symlinks=True)
        (payload / 'Applications').symlink_to('/Applications', target_is_directory=True)
        shutil.copy(Path(__file__).with_name('macOS-Start.txt'), payload / 'Start here.txt')
        run('hdiutil', 'create', '-volname', 'Steady', '-srcfolder', payload,
            '-format', 'UDZO', '-fs', 'HFS+', image)
        run('hdiutil', 'verify', image)
        mount = base / 'mounted'
        mount.mkdir()
        run('hdiutil', 'attach', '-readonly', '-nobrowse', '-mountpoint', mount, image)
        try:
            check(mount / 'Steady.app', executable)
        finally:
            run('hdiutil', 'detach', mount)
        run('ditto', '-c', '-k', '--sequesterRsrc', '--keepParent', payload / 'Steady.app', zipped)
        run('ditto', '-x', '-k', zipped, base / 'unzipped')
        check(base / 'unzipped/Steady.app', executable)
        sums.write_text(''.join(f'{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.name}\n'
                                for f in (image, zipped)))
        for file in (image, zipped, sums):
            shutil.copy(file, destination)
        print(sums.read_text())


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit('Usage: python3 scripts/archive_mac.py path/to/Steady.app destination')
    archive(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
