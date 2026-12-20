"""Compile and run the portable C++ tests on the build host."""
import json
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]/'app'
flags=['-D'+k for k in json.loads((root/'nbt.json').read_text())['plugin']['defines']]
with tempfile.TemporaryDirectory() as tmp:
    for source in ['telemetry/test_plugin.cpp','diagnostics/test_consumer.cpp','diagnostics/test_most.cpp']:
        program=Path(tmp)/'test'
        subprocess.run(['clang++','-std=c++11','-O2','-Wall','-Wextra','-Werror',
                        *flags,root/source,'-o',program],check=True)
        subprocess.run([program],check=True,stdin=subprocess.DEVNULL)
        print(source,'OK')
