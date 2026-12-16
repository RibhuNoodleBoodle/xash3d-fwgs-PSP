#!/usr/bin/env python3
"""Generate PSP EBOOT.PBP ICON0.PNG (144x80) and PIC1.PNG (480x272) from PC Half-Life assets."""

import argparse
import io
import os
import struct
import sys

try:
    from PIL import Image, ImageChops, ImageEnhance
except ImportError:
    Image = None


def _load_tiled_layout(gamedir, layout_rel):
    layout_path = os.path.join(gamedir, layout_rel)
    if not os.path.isfile(layout_path):
        return None
    tiles = []
    width, height = 800, 600
    with open(layout_path, 'r', encoding='utf-8', errors='ignore') as f:
        for line in f:
            parts = line.strip().split()
            if not parts:
                continue
            if parts[0] == 'resolution' and len(parts) >= 3:
                width, height = int(parts[1]), int(parts[2])
            elif len(parts) >= 4 and parts[0].startswith('resource/'):
                tiles.append((parts[0], int(parts[2]), int(parts[3])))
    if not tiles:
        return None
    canvas = Image.new('RGB', (width, height), (0, 0, 0))
    for rel, x, y in tiles:
        tile_path = os.path.join(gamedir, rel)
        if not os.path.isfile(tile_path):
            return None
        tile = Image.open(tile_path).convert('RGB')
        canvas.paste(tile, (x, y))
    # Reject all-black placeholder layouts (e.g. 800_* tiles in 25th Anniversary builds)
    extrema = canvas.getextrema()
    if all(hi == 0 for _, hi in extrema):
        return None
    return canvas


def _load_conback_lmp(gamedir):
    path = os.path.join(gamedir, 'gfx', 'conback.lmp')
    if not os.path.isfile(path):
        return None
    with open(path, 'rb') as f:
        data = f.read()
    if len(data) < 12:
        return None
    w, h = struct.unpack('<II', data[:8])
    needed = 8 + w * h + 2 + 768
    if w == 0 or h == 0 or len(data) < needed:
        return None
    px = data[8:8 + w * h]
    pal = data[8 + w * h + 2:needed]
    im = Image.frombytes('P', (w, h), px)
    im.putpalette(pal)
    return im.convert('RGB')


def _load_pc_background(gamedir):
    bg = _load_tiled_layout(gamedir, os.path.join('resource', 'HD_BackgroundLayout.txt'))
    if bg is not None:
        w, h = bg.size
        target_w = min(w, int(round(h * 480.0 / 272.0)))
        return bg.crop((0, 0, target_w, h)).resize((480, 272), Image.Resampling.LANCZOS)

    bg = _load_tiled_layout(gamedir, os.path.join('resource', 'BackgroundLayout.txt'))
    if bg is None:
        bg = _load_conback_lmp(gamedir)
    if bg is None:
        return None
    return bg.resize((480, 272), Image.Resampling.LANCZOS)


def _load_pc_icon(gamedir):
    icns_path = os.path.join(gamedir, 'game.icns')
    if os.path.isfile(icns_path):
        with open(icns_path, 'rb') as f:
            data = f.read()
        pos = 8
        best = {}
        while pos + 8 <= len(data):
            typ = data[pos:pos + 4]
            length = struct.unpack('>I', data[pos + 4:pos + 8])[0]
            if length < 8 or pos + length > len(data):
                break
            chunk = data[pos + 8:pos + length]
            if chunk.startswith(b'\x89PNG'):
                best[typ] = chunk
            pos += length
        for key in (b'ic09', b'ic08', b'ic07'):
            if key in best:
                return Image.open(io.BytesIO(best[key])).convert('RGB'), False

    tga_path = os.path.join(gamedir, 'game.tga')
    if os.path.isfile(tga_path):
        return Image.open(tga_path).convert('RGBA'), True

    ico_path = os.path.join(gamedir, 'game.ico')
    if os.path.isfile(ico_path):
        return Image.open(ico_path).convert('RGBA'), True

    return None, False


def generate_eboot_assets(gamedir, outdir):
    if Image is None:
        return None, None
    if not gamedir or not os.path.isdir(gamedir):
        return None, None

    pic1_img = _load_pc_background(gamedir)
    icon_src, has_alpha = _load_pc_icon(gamedir)
    if pic1_img is None or icon_src is None:
        return None, None

    os.makedirs(outdir, exist_ok=True)
    pic1_path = os.path.join(outdir, 'PIC1.PNG')
    icon0_path = os.path.join(outdir, 'ICON0.PNG')

    pic1_img.save(pic1_path, format='PNG')

    # Pick a clean dark textured 144x80 crop from PIC1 avoiding large text on the left
    icon_bg = pic1_img.crop((160, 110, 160 + 144, 110 + 80)).convert('RGB')
    icon_bg = ImageEnhance.Brightness(icon_bg).enhance(1.25)

    lam_size = 64
    pos_x = (144 - lam_size) // 2
    pos_y = (80 - lam_size) // 2
    if has_alpha:
        lam = icon_src.resize((lam_size, lam_size), Image.Resampling.LANCZOS)
        icon_rgba = icon_bg.convert('RGBA')
        icon_rgba.alpha_composite(lam, (pos_x, pos_y))
    else:
        lam = icon_src.resize((lam_size, lam_size), Image.Resampling.LANCZOS)
        lam_canvas = Image.new('RGB', (144, 80), (0, 0, 0))
        lam_canvas.paste(lam, (pos_x, pos_y))
        icon_rgba = ImageChops.lighter(icon_bg, lam_canvas).convert('RGBA')

    icon_rgba.save(icon0_path, format='PNG')
    return icon0_path, pic1_path


def find_gamedir(root_dir):
    for rel in ('game/valve', 'staging/valve'):
        cand = os.path.join(root_dir, rel)
        if os.path.isdir(cand):
            return cand
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--gamedir', default=None, help='Path to PC valve/ game directory')
    parser.add_argument('--outdir', required=True, help='Output directory for ICON0.PNG and PIC1.PNG')
    args = parser.parse_args()

    gamedir = args.gamedir or find_gamedir(os.getcwd())
    icon0, pic1 = generate_eboot_assets(gamedir, args.outdir)
    if icon0 and pic1:
        print('Generated PSP EBOOT assets:', icon0, pic1)
        return 0
    print('Skipped PSP EBOOT asset generation (PC assets or Pillow unavailable)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
