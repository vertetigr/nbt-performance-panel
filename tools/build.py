"""Rebuild both artifacts using link-only stubs. No network or vehicle access."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT/'app'
PACKAGE = 'PerformancePanel.zip'


def run(project):
    subprocess.run(['nbt-builder','build',project,'--stubs'],check=True)
    subprocess.run(['nbt-builder','verify',project],check=True)
    return project/'build/nbt'/PACKAGE


def main():
    if len(sys.argv)!=2:
        sys.exit('Usage: python tools/build.py /path/to/NotoSans-Bold.ttf')
    subprocess.run([sys.executable,ROOT/'tools/render.py',sys.argv[1]],check=True)
    out=ROOT/'build'
    out.mkdir(exist_ok=True)
    shutil.copyfile(run(APP),out/PACKAGE)
    with tempfile.TemporaryDirectory() as tmp:
        probe=Path(tmp)/'trial'
        shutil.copytree(APP,probe,ignore=shutil.ignore_patterns('build'))
        config=probe/'nbt.json'
        c=json.loads(config.read_text())
        worker=c['workers']['panel_values']
        worker['sources']=['diagnostics/check_most.cpp']
        worker['defines']=['PANEL_KNOCK']
        config.write_text(json.dumps(c))
        with zipfile.ZipFile(run(probe)) as z:
            (out/'check_most').write_bytes(z.read('PerformancePanel/panel_values'))
    for name in (PACKAGE,'check_most'):
        print(hashlib.sha256((out/name).read_bytes()).hexdigest(), name)


if __name__=='__main__':
    main()
