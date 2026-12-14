from pathlib import Path
import argparse
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description="Compile and run the pure C++17 game cores.")
parser.add_argument("--compiler", default=shutil.which("g++") or shutil.which("clang++") or shutil.which("cl"))
args = parser.parse_args()
if not args.compiler:
    parser.error("Put a C++17 compiler on PATH or provide one via --compiler.")

logs = root / "logs"
logs.mkdir(exist_ok=True)
out = logs / "game-tests.exe"
source = root / "tests/test_games.cpp"
compiler = [args.compiler]
name = Path(args.compiler).stem.lower()
if name == "cl":
    flags = ["/nologo", "/std:c++17", "/EHsc", "/O2", "/W4", f"/I{root / 'src'}",
             f"/Fo{logs / 'test_games.obj'}", f"/Fe{out}", str(source)]
else:
    if name == "zig":
        compiler.append("c++")
    flags = ["-std=c++17", "-O2", "-g", "-Wall", "-Wextra", f"-I{root / 'src'}",
             str(source), "-o", str(out)]
subprocess.run(compiler + flags, cwd=logs, check=True)
result = subprocess.run([str(out)], cwd=logs, capture_output=True, text=True)
print(result.stdout, end="")
(logs / "game-tests.txt").write_text(result.stdout, encoding="utf-8")
raise SystemExit(result.returncode)

