from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import os
import shutil
import struct
import subprocess
import zlib

root = Path(__file__).resolve().parents[2]
here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description="Render and exercise the five games using the firmware's LVGL.")
parser.add_argument("--out", type=Path, default=root / "docs/games")
parser.add_argument("--cc", default=shutil.which("gcc") or shutil.which("cl"))
parser.add_argument("--cxx", default=shutil.which("g++") or shutil.which("cl"))
args = parser.parse_args()
if not args.cc or not args.cxx:
    parser.error("Put gcc/g++ on PATH or run from a Visual Studio developer prompt.")

lvgl = root / "lib/lvgl"
if not (lvgl / "lvgl.h").exists():
    raise SystemExit("Restore the repository's LVGL vendor sources first.")

msvc = Path(args.cc).stem.lower() == "cl"
arch = os.environ.get("VSCMD_ARG_TGT_ARCH", "host") if msvc else "host"
build = root / "logs/games_preview" / f"{Path(args.cc).stem}-{arch}"
objects = build / "objects"
objects.mkdir(parents=True, exist_ok=True)
includes = [here.parent / "ui_preview/stubs", root / "include", root / "src", lvgl]
headers = [root / "include/lv_conf.h", *includes[0].glob("*.h"), *lvgl.rglob("*.h"), Path(__file__)]
header_time = max(p.stat().st_mtime for p in headers)
binary = build / "preview.exe" if os.name == "nt" else build / "preview"

def compile_c(source):
    out = objects / (source.relative_to(lvgl).as_posix().replace("/", "_") + ".obj")
    if out.exists() and out.stat().st_mtime >= max(source.stat().st_mtime, header_time):
        return out
    if msvc:
        cmd = [args.cc, "/nologo", "/c", "/TC", "/std:c11", "/O2", "/w",
               "/DLV_CONF_INCLUDE_SIMPLE", *[f"/I{p}" for p in includes], f"/Fo{out}", str(source)]
    else:
        cmd = [args.cc, "-c", "-O2", "-w", "-DLV_CONF_INCLUDE_SIMPLE",
               *[f"-I{p}" for p in includes], str(source), "-o", str(out)]
    result = subprocess.run(cmd, cwd=build, capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(f"{source.name}\n{result.stdout}{result.stderr}")
    return out

with ThreadPoolExecutor(max_workers=min(os.cpu_count() or 1, 8)) as pool:
    library = list(pool.map(compile_c, sorted((lvgl / "src").rglob("*.c"))))

listing = build / "objects.rsp"
listing.write_text("\n".join(f'"{p.as_posix()}"' for p in library), encoding="utf-8")
games = [root / "src/games" / f"{name}Game.cpp" for name in ("Chess", "Dots", "Four", "TicTac", "Pong")]
sources = [str(here / "preview.cpp"), *map(str, games)]
if msvc:
    cmd = [args.cxx, "/nologo", "/std:c++17", "/EHsc", "/O2", "/W4", "/DLV_CONF_INCLUDE_SIMPLE",
           *[f"/I{p}" for p in includes], f"/Fe{binary}", *sources, f"@{listing}"]
else:
    cmd = [args.cxx, "-std=c++17", "-Wall", "-Wextra", "-O2", "-DLV_CONF_INCLUDE_SIMPLE",
           *[f"-I{p}" for p in includes], *sources, f"@{listing}", "-o", str(binary)]
subprocess.run(cmd, cwd=build, check=True)
raw = build / "frames"
raw.mkdir(exist_ok=True)
subprocess.run([str(binary), str(raw)], cwd=build, check=True)
args.out.mkdir(parents=True, exist_ok=True)

def png(path, width, height, rows):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    data = b"".join(b"\0" + row for row in rows)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(data, 9)) + chunk(b"IEND", b""))

games = ["chess", "dots", "four", "tictac", "pong"]
states = ["start", "mid", "result"]
width, height, gap = 240, 320, 12
sheet_w = width * len(states) + gap * (len(states) + 1)
sheet_h = height * len(games) + gap * (len(games) + 1)
sheet = [bytearray(bytes((34, 24, 49)) * sheet_w) for _ in range(sheet_h)]
for row, game in enumerate(games):
    for col, state in enumerate(states):
        name = f"{game}-{state}"
        data = (raw / f"{name}.rgb").read_bytes()
        assert len(data) == width * height * 3
        doubled = []
        for y in range(height):
            line = data[y * width * 3:(y + 1) * width * 3]
            sx, sy = (gap + col * (width + gap)) * 3, gap + row * (height + gap) + y
            sheet[sy][sx:sx + len(line)] = line
            wide = b"".join(line[x:x + 3] * 2 for x in range(0, len(line), 3))
            doubled.extend((wide, wide))
        png(args.out / f"{name}.png", width * 2, height * 2, doubled)
png(args.out / "overview.png", sheet_w, sheet_h, sheet)
print(f"15 screens and an overview -> {args.out}")

