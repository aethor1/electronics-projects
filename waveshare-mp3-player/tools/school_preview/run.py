from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import struct
import subprocess
import sys
import zlib

sys.stdout.reconfigure(encoding='utf-8')
root = Path(__file__).resolve().parents[2]
here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument('app', choices=['geometry', 'calc', 'cards'])
parser.add_argument('--out', type=Path)
args = parser.parse_args()
args.out = args.out or root / 'docs/school' / args.app
sources = {'geometry': ['Geometry.cpp'], 'calc': ['Moles.cpp', 'Units.cpp', 'Atoms.cpp'], 'cards': ['Flashcards.cpp']}[args.app]

build = root / 'logs/school_preview' / args.app
objects = build / 'obj'
objects.mkdir(parents=True, exist_ok=True)
lvgl = root / 'lib/lvgl'
if not (lvgl / 'lvgl.h').exists():
    raise SystemExit('LVGL missing: run python prepare_vendor.py first')

probe = subprocess.run(['gcc', '-m32', '-x', 'c', '-', '-o', str(build / 'probe')],
                       input='int main(){return 0;}', text=True, capture_output=True)
bits = ['-m32'] if probe.returncode == 0 else []
if not bits:
    print('note: no -m32 toolchain; 64-bit build overstates LVGL heap use about 2x')

stubs = root / 'tools/ui_preview/stubs'
flags = [*bits, '-O1', '-DLV_CONF_INCLUDE_SIMPLE', f'-I{stubs}', f'-I{root / "include"}',
         f'-I{root / "src"}', f'-I{lvgl}']
config = root / 'include/lv_conf.h'


def compile_c(source):
    out = objects / (source.relative_to(lvgl).as_posix().replace('/', '_') + '.o')
    if not out.exists() or out.stat().st_mtime < max(source.stat().st_mtime, config.stat().st_mtime):
        subprocess.run(['gcc', '-c', '-w', *flags, str(source), '-o', str(out)], check=True)
    return out


with ThreadPoolExecutor() as pool:
    lib = list(pool.map(compile_c, sorted((lvgl / 'src').rglob('*.c'))))

font = objects / 'school_fonts.o'
subprocess.run(['gcc', '-c', *flags, str(root / 'src/school/Fonts.c'), '-o', str(font)], check=True)
binary = build / 'preview'
listing = build / 'objects.rsp'
listing.write_text('\n'.join(f'"{path.as_posix()}"' for path in lib), encoding='utf-8')
subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-Wno-unused-function', *flags,
                f'-I{here}', str(here / f'{args.app}.cpp'), str(root / 'src/school/Kit.cpp'),
                *[str(root / 'src/school' / name) for name in sources],
                str(font), f'@{listing}', '-o', str(binary)], check=True)

args.out.mkdir(parents=True, exist_ok=True)
raw = build / 'frames'
raw.mkdir(exist_ok=True)
for old in raw.glob('*.rgb'):
    old.unlink()
result = subprocess.run([str(binary), str(raw)], capture_output=True, text=True, encoding='utf-8')
print(result.stdout, end='')
if result.returncode:
    raise SystemExit(f'preview failed: {result.returncode} {result.stderr}')


def write_png(path, width, height, rows):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    body = b''.join(b'\0' + row for row in rows)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>2I5B', width, height, 8, 2, 0, 0, 0)) +
                     chunk(b'IDAT', zlib.compress(body, 9)) + chunk(b'IEND', b''))


def doubled(frame):
    rows = []
    for y in range(320):
        line = frame[y * 720:(y + 1) * 720]
        wide = b''.join(line[x:x + 3] * 2 for x in range(0, 720, 3))
        rows += [wide, wide]
    return rows


frames = sorted(raw.glob('*.rgb'))
cols = 4
rows_n = (len(frames) + cols - 1) // cols
gap, pad, background = 20, 20, bytes((0x2A, 0x2E, 0x2C))
sheet_w = pad * 2 + cols * 480 + (cols - 1) * gap
sheet_h = pad * 2 + rows_n * 640 + (rows_n - 1) * gap
sheet = [bytearray(background * sheet_w) for _ in range(sheet_h)]
for i, path in enumerate(frames):
    img = doubled(path.read_bytes())
    write_png(args.out / (path.stem + '.png'), 480, 640, img)
    gx = i % cols
    gy = i // cols
    ox = (pad + gx * (480 + gap)) * 3
    oy = pad + gy * (640 + gap)
    for y, row in enumerate(img):
        sheet[oy + y][ox:ox + len(row)] = row
write_png(args.out / 'overview.png', sheet_w, sheet_h, [bytes(r) for r in sheet])
print(f'{len(frames)} screens -> {args.out}')
