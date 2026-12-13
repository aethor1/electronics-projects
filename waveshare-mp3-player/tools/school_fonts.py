from pathlib import Path
import argparse
from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser(description='Builds the extra math and accent glyphs from DejaVuSans.ttf')
parser.add_argument('font', type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
extra = ('²³¹⁰⁴⁵⁶⁷⁸⁹⁺⁻₀₁₂₃₄₅₆₇₈₉√πθ·×÷±≤≥≠≈∞∠△∥⊥≅∼¬∧∨⊕→←↔′″−–—‘’“”…'
         '¡¿«»½¼¾ΔΣαβλμφω')
chars = sorted(set(map(ord, extra)) | set(range(0xC0, 0x100)))
parts = ['#include <lvgl.h>\n']
for size, line, base in ((12, 15, 3), (14, 16, 3), (16, 18, 3), (20, 22, 4)):
    font = ImageFont.truetype(str(args.font), size * 0.95)
    bits, rows = [], ['{.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0}']
    for code in chars:
        canvas = Image.new('L', (size * 4, size * 4))
        ImageDraw.Draw(canvas).text((size, size * 2), chr(code), font=font, fill=255, anchor='ls')
        box = canvas.getbbox()
        glyph = canvas.crop(box)
        w, h = glyph.size
        start = len(bits)
        nibbles = [round(v / 17) for v in glyph.tobytes()]
        nibbles += [0] * (len(nibbles) % 2)
        bits += [a << 4 | b for a, b in zip(nibbles[::2], nibbles[1::2])]
        rows.append(f'{{.bitmap_index = {start}, .adv_w = {round(font.getlength(chr(code)) * 16)}, .box_w = {w}, '
                    f'.box_h = {h}, .ofs_x = {box[0] - size}, .ofs_y = {size * 2 - box[3]}}}')
    name = f'school_font_{size}'
    data = ',\n    '.join(', '.join(f'0x{b:02x}' for b in bits[i:i + 20]) for i in range(0, len(bits), 20))
    codes = ', '.join(f'0x{c - chars[0]:x}' for c in chars)
    glyphs = ',\n    '.join(rows)
    parts.append(f'''
static const uint8_t bits_{size}[] = {{
    {data}
}};
static const lv_font_fmt_txt_glyph_dsc_t glyphs_{size}[] = {{
    {glyphs}
}};
static const uint16_t codes_{size}[] = {{{codes}}};
static const lv_font_fmt_txt_cmap_t maps_{size}[] = {{{{
    .range_start = {chars[0]}, .range_length = {chars[-1] - chars[0] + 1}, .glyph_id_start = 1,
    .unicode_list = codes_{size}, .glyph_id_ofs_list = NULL, .list_length = {len(chars)},
    .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
}}}};
static lv_font_fmt_txt_glyph_cache_t cache_{size};
static const lv_font_fmt_txt_dsc_t data_{size} = {{
    .glyph_bitmap = bits_{size}, .glyph_dsc = glyphs_{size}, .cmaps = maps_{size}, .kern_dsc = NULL,
    .kern_scale = 0, .cmap_num = 1, .bpp = 4, .kern_classes = 0, .bitmap_format = 0, .cache = &cache_{size}
}};
const lv_font_t {name} = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {line}, .base_line = {base}, .subpx = LV_FONT_SUBPX_NONE,
    .underline_position = -1, .underline_thickness = 1, .dsc = &data_{size}, .fallback = &lv_font_montserrat_{size}
}};
''')
    print(size, len(chars), 'glyphs', len(bits), 'bytes')
(root / 'src/school/Fonts.c').write_text(''.join(parts), encoding='utf-8', newline='\n')
