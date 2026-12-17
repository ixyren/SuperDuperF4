"""
Generate SuperDuperF4 Blue-Shell Thug Life Bowser icons from the original
SuperF4 Bowser sprites (media/bowser-orig.png and media/bowser-orig-red.png).

Uses only Python standard library (os, struct, zlib) so anyone can re-run it
without external dependencies.
"""

import os
import struct
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MEDIA = os.path.join(ROOT, "media")


def decode_png(path):
    with open(path, "rb") as f:
        data = f.read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"Not a PNG: {path}"
    pos = 8
    idat = b""
    w = h = 0
    while pos < len(data):
        length, ctype = struct.unpack(">I4s", data[pos : pos + 8])
        chunk = data[pos + 8 : pos + 8 + length]
        if ctype == b"IHDR":
            w, h, bitdepth, colortype = struct.unpack(">IIBB", chunk[:10])
            assert bitdepth == 8 and colortype == 6, "Expected 8-bit RGBA PNG"
        elif ctype == b"IDAT":
            idat += chunk
        pos += 12 + length
    raw = zlib.decompress(idat)
    bpp = 4
    stride = w * bpp
    prev = bytearray(stride)
    idx = 0
    pixels = []
    for _ in range(h):
        ftype = raw[idx]
        idx += 1
        row = bytearray(raw[idx : idx + stride])
        idx += stride
        for x in range(stride):
            a = row[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if ftype == 1:
                row[x] = (row[x] + a) & 0xFF
            elif ftype == 2:
                row[x] = (row[x] + b) & 0xFF
            elif ftype == 3:
                row[x] = (row[x] + ((a + b) >> 1)) & 0xFF
            elif ftype == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                row[x] = (row[x] + pr) & 0xFF
        prev = row
        pixels.append([tuple(row[x : x + 4]) for x in range(0, stride, 4)])
    return w, h, pixels


def encode_png(w, h, pixels):
    def chunk(ctype, payload):
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    raw = bytearray()
    for y in range(h):
        raw.append(0)
        for x in range(w):
            r, g, b, a = pixels[y][x]
            raw.extend((r, g, b, a))

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw), 9)
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", idat)
        + chunk(b"IEND", b"")
    )


def save_png(path, w, h, pixels):
    with open(path, "wb") as f:
        f.write(encode_png(w, h, pixels))


def upscale_nearest(w, h, pixels, scale):
    nw, nh = w * scale, h * scale
    out = []
    for y in range(nh):
        sy = y // scale
        row = [pixels[sy][x // scale] for x in range(nw)]
        out.append(row)
    return nw, nh, out


def downscale_box(w, h, pixels, target):
    """Clean area-averaged downscale from 32x32 to smaller icon sizes (16/24)."""
    out = []
    for ty in range(target):
        y0 = (ty * h) / target
        y1 = ((ty + 1) * h) / target
        row = []
        for tx in range(target):
            x0 = (tx * w) / target
            x1 = ((tx + 1) * w) / target
            r_sum = g_sum = b_sum = a_sum = weight_sum = 0.0
            for sy in range(int(y0), min(h, int(y1) + 1)):
                wy = min(y1, sy + 1) - max(y0, sy)
                if wy <= 0:
                    continue
                for sx in range(int(x0), min(w, int(x1) + 1)):
                    wx = min(x1, sx + 1) - max(x0, sx)
                    if wx <= 0:
                        continue
                    wt = wx * wy
                    r, g, b, a = pixels[sy][sx]
                    r_sum += r * a * wt
                    g_sum += g * a * wt
                    b_sum += b * a * wt
                    a_sum += a * wt
                    weight_sum += wt
            if a_sum > 0 and weight_sum > 0:
                a_out = int(round(a_sum / weight_sum))
                r_out = int(round(r_sum / a_sum))
                g_out = int(round(g_sum / a_sum))
                b_out = int(round(b_sum / a_sum))
                # Keep crisp alpha edges for small icons
                if a_out < 48:
                    row.append((0, 0, 0, 0))
                else:
                    row.append((min(255, r_out), min(255, g_out), min(255, b_out), min(255, a_out)))
            else:
                row.append((0, 0, 0, 0))
        out.append(row)
    return target, target, out


def apply_thug_life_glasses(pixels):
    """Draw iconic 8-bit 'Deal With It / Thug Life' sunglasses over Bowser's eyes."""
    p = [list(row) for row in pixels]
    K = (12, 12, 16, 255)      # Deep jet-black pixel frame
    W = (255, 255, 255, 255)   # Crisp white lens glare

    # Temple arm connecting from Bowser's side head/horn (row 6, cols 17..21)
    for x in range(17, 22):
        p[6][x] = K

    # Top bar across brow/eye line (row 5, cols 22..29)
    for x in range(22, 30):
        p[5][x] = K

    # Main lens body (rows 6..7, cols 22..29)
    for y in (6, 7):
        for x in range(22, 30):
            p[y][x] = K

    # Stepped lower lens rims with nose-bridge notch at cols 25..26
    for x in (22, 23, 24, 27, 28, 29):
        p[8][x] = K
    # Bridge highlight / snout separation so the two lenses read unmistakably
    p[8][25] = (255, 255, 0, 255)
    p[8][26] = (128, 128, 0, 255)

    # Diagonal pixel glare on both lenses (classic Thug Life 2-step shine)
    p[6][23] = W
    p[7][24] = W
    p[6][27] = W
    p[7][28] = W
    return p


def build_ico(entries):
    """
    Build a Windows .ico from [(size, png_bytes), ...].
    Modern Windows (Vista+) natively supports PNG-compressed entries inside ICO,
    including 16x16 through 256x256, preserving full 32-bit alpha.
    """
    count = len(entries)
    header = struct.pack("<HHH", 0, 1, count)
    dir_entries = bytearray()
    payload = bytearray()
    offset = 6 + count * 16
    for size, png_bytes in entries:
        dim = 0 if size == 256 else size
        dir_entries.extend(
            struct.pack(
                "<BBBBHHII",
                dim,            # bWidth
                dim,            # bHeight
                0,              # bColorCount
                0,              # bReserved
                1,              # wPlanes
                32,             # wBitCount
                len(png_bytes), # dwBytesInRes
                offset,         # dwImageOffset
            )
        )
        payload.extend(png_bytes)
        offset += len(png_bytes)
    return header + bytes(dir_entries) + bytes(payload)


def make_multi_size_ico(pixels_32, sizes):
    entries = []
    for sz in sizes:
        if sz == 32:
            png_bytes = encode_png(32, 32, pixels_32)
        elif sz > 32 and sz % 32 == 0:
            nw, nh, up = upscale_nearest(32, 32, pixels_32, sz // 32)
            png_bytes = encode_png(nw, nh, up)
        elif sz == 48:
            # 3x upscale to 96x96 then 2x box downscale to 48x48 keeps crisp pixels
            _, _, up = upscale_nearest(32, 32, pixels_32, 3)
            nw, nh, dn = downscale_box(96, 96, up, 48)
            png_bytes = encode_png(nw, nh, dn)
        else:
            nw, nh, dn = downscale_box(32, 32, pixels_32, sz)
            # Re-stamp crisp 16x16 glasses glare so the Thug Life shades pop even at 16px tray size!
            if sz == 16:
                K = (12, 12, 16, 255)
                W = (255, 255, 255, 255)
                for x in range(9, 15):
                    dn[3][x] = K
                dn[3][11] = W
                dn[3][13] = W
                dn[4][11] = K
                dn[4][12] = K
                dn[4][14] = K
            png_bytes = encode_png(nw, nh, dn)
        entries.append((sz, png_bytes))
    return build_ico(entries)


def main():
    w, h, orig = decode_png(os.path.join(MEDIA, "bowser-orig.png"))
    _, _, orig_red = decode_png(os.path.join(MEDIA, "bowser-orig-red.png"))
    assert (w, h) == (32, 32)

    # Recolor shell pixels (identified by exact diff between orig and orig_red)
    # to a vibrant Mario Blue Shell while keeping Bowser's green head intact.
    blue_base = [list(row) for row in orig]
    for y in range(h):
        for x in range(w):
            if orig[y][x] != orig_red[y][x]:
                r, g, b, a = orig[y][x]
                if (r, g, b) == (0, 255, 0):
                    blue_base[y][x] = (56, 188, 255, a)   # Electric cyan shell highlight
                else:
                    # Preserve darker shade pixels if any existed in red variant
                    if orig_red[y][x][:3] == (128, 0, 45):
                        blue_base[y][x] = (0, 48, 160, a)
                    else:
                        blue_base[y][x] = (0, 82, 224, a)  # Vivid royal blue shell

    blue_thug = apply_thug_life_glasses(blue_base)
    red_thug = apply_thug_life_glasses(orig_red)

    # Save 32x32 sprites
    save_png(os.path.join(MEDIA, "bowser-blue.png"), 32, 32, blue_thug)
    save_png(os.path.join(MEDIA, "bowser-disabled.png"), 32, 32, red_thug)

    # Save crisp 256x256 showcase PNGs
    nw, nh, blue_256 = upscale_nearest(32, 32, blue_thug, 8)
    save_png(os.path.join(MEDIA, "bowser-blue-256.png"), nw, nh, blue_256)
    nw, nh, red_256 = upscale_nearest(32, 32, red_thug, 8)
    save_png(os.path.join(MEDIA, "bowser-disabled-256.png"), nw, nh, red_256)

    # Save tray-size comparison preview (16x16 upscaled 8x next to 32x32 upscaled 4x)
    _, _, b16 = downscale_box(32, 32, blue_thug, 16)
    K = (12, 12, 16, 255)
    W = (255, 255, 255, 255)
    for x in range(9, 15):
        b16[3][x] = K
    b16[3][11] = W
    b16[3][13] = W
    b16[4][11] = K
    b16[4][12] = K
    b16[4][14] = K
    _, _, b16_up = upscale_nearest(16, 16, b16, 8)
    _, _, r16 = downscale_box(32, 32, red_thug, 16)
    for x in range(9, 15):
        r16[3][x] = K
    r16[3][11] = W
    r16[3][13] = W
    r16[4][11] = K
    r16[4][12] = K
    r16[4][14] = K
    _, _, r16_up = upscale_nearest(16, 16, r16, 8)

    pw, ph = 128 * 2 + 16, 128
    preview = [[(40, 44, 52, 255) for _ in range(pw)] for _ in range(ph)]
    for y in range(128):
        for x in range(128):
            if b16_up[y][x][3] > 0:
                preview[y][x] = b16_up[y][x]
            if r16_up[y][x][3] > 0:
                preview[y][x + 144] = r16_up[y][x]
    save_png(os.path.join(MEDIA, "bowser-tray-preview.png"), pw, ph, preview)

    # Save multi-resolution Windows .ico files
    with open(os.path.join(MEDIA, "icon.ico"), "wb") as f:
        f.write(make_multi_size_ico(blue_thug, [16, 24, 32, 48, 64, 256]))
    with open(os.path.join(MEDIA, "tray-enabled.ico"), "wb") as f:
        f.write(make_multi_size_ico(blue_thug, [16, 24, 32, 48]))
    with open(os.path.join(MEDIA, "tray-disabled.ico"), "wb") as f:
        f.write(make_multi_size_ico(red_thug, [16, 24, 32, 48]))

    print("Generated all SuperDuperF4 icons successfully.")


if __name__ == "__main__":
    main()
