from pathlib import Path
import argparse
import shutil
import subprocess
import sys

sys.stdout.reconfigure(encoding='utf-8')
root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--compiler', default=shutil.which('g++') or shutil.which('clang++'))
args = parser.parse_args()
if not args.compiler:
    parser.error('Provide a C++17 compiler via --compiler')
compiler = Path(args.compiler)
command = [str(compiler)]
if compiler.stem == 'zig':
    command.append('c++')
logs = root / 'logs'
logs.mkdir(exist_ok=True)
out = logs / 'geometry-tests.exe'
subprocess.run(command + ['-std=c++17', '-O1', '-g', '-Wall', '-Wextra',
    '-I' + str(root / 'src'),
    str(root / 'tests/test_geometry.cpp'),
    '-o', str(out)], check=True, cwd=root)
result = subprocess.run([str(out)], cwd=root, capture_output=True, text=True, encoding='utf-8')
print(result.stdout, end='')
(logs / 'geometry-tests.txt').write_text(result.stdout, encoding='utf-8')
raise SystemExit(result.returncode)
