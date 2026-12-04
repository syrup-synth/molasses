#!/usr/bin/env python3
"""
Bake the UI font, Inter Tight Medium (tools/fonts/InterTight.ttf, SIL OFL),
into src/font_ui.h as 4-bit (16-level) antialiased proportional bitmaps
(zero libc; integer blending on Old 2DS & WASM).

Two sizes:
  - FUI_SM: 9 pt Helvetica Neue Medium (~7 px cap height, baseline-aligned to
            legacy 8x8 y-coords so all existing layouts align cleanly)
  - FUI_LG: 19 pt Helvetica Neue Medium (~14 px cap height, for top-screen
            floating value HUD overlay)

Run:
  python3 tools/gen_fonts.py
"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_H = os.path.join(ROOT, "src", "font_ui.h")
FONT_PATH = os.path.join(ROOT, "tools", "fonts", "InterTight.ttf")
WEIGHT = os.environ.get("FONT_WEIGHT", "SemiBold").encode()
MONO = os.environ.get("FONT_MONO", "0") == "1"
GAMMA = float(os.environ.get("FONT_GAMMA", "2.4"))   # >1 = crisper, more solid strokes


def load(size):
    f = ImageFont.truetype(FONT_PATH, size)
    f.set_variation_by_name(WEIGHT)
    return f


def quant4(arr):
    """0..255 coverage -> 0..15."""
    a = np.clip(arr.astype(np.float32) / 255.0 * GAMMA, 0.0, 1.0)
    return np.round(a * 15).astype(np.uint8)


def pack4(q):
    """Pack 4-bit pixels (high nibble first, 2 px per byte) row-major."""
    flat = q.reshape(-1)
    if len(flat) & 1:
        flat = np.concatenate([flat, np.zeros(1, dtype=np.uint8)])
    return bytes(((flat[0::2] << 4) | flat[1::2]).tolist())


def make_note_glyph_sm():
    """Crisp 7x7 eighth-note glyph for 0x0E (BPM note icon), 2-bit alpha."""
    pat = [
        "..FFFF.",
        "..F55F.",
        "..F..F.",
        "..F..F.",
        ".FF.FF.",
        "FFFFFF.",
        ".FF.FF.",
    ]
    h, w = len(pat), len(pat[0])
    q = np.zeros((h, w), dtype=np.uint8)
    for r, row in enumerate(pat):
        for c, ch in enumerate(row):
            if ch != ".":
                q[r, c] = int(ch, 16)
    return q, 0, 0, w + 1


def cap_of(size):
    f = load(size)
    buf = Image.new("L", (size * 3, size * 3), 0)
    ImageDraw.Draw(buf).text((size // 2, size // 2), "H", fill=255, font=f)
    rows = np.where(np.array(buf).max(axis=1) > 96)[0]
    return int(rows[-1] - rows[0] + 1)


def size_for_cap(cap):
    return min((s for s in range(6, 40) if cap_of(s) >= cap), key=lambda s: abs(cap_of(s) - cap))


def rasterize_font(cap, target_cap_top=0, tab_digit_adv=None, add_note=False):
    size = size_for_cap(cap)
    font = load(size)

    # Measure capital 'H' to align cap-top cleanly to target_cap_top
    canvas_sz = size * 3
    ox, oy = size // 2, size // 2

    def render_char(ch):
        buf = Image.new("L", (canvas_sz, canvas_sz), 0)
        dr = ImageDraw.Draw(buf)
        if MONO and size < 16:
            dr.fontmode = "1"   # FreeType hinted monochrome: every pixel fully on or off (sharpest at small sizes)
        dr.text((ox, oy), ch, fill=255, font=font)
        return quant4(np.array(buf))

    hq = render_char("H")
    h_rows = np.where(hq.max(axis=1) > 5)[0]
    cap_top = int(h_rows[0])
    cap_bot = int(h_rows[-1])
    cap_h = cap_bot - cap_top + 1

    # Measure max digit width for tabular alignment
    max_dig_w = 0
    for d in "0123456789":
        dq = render_char(d)
        cols = np.where(dq.max(axis=0) > 0)[0]
        if len(cols):
            max_dig_w = max(max_dig_w, int(cols[-1] - cols[0] + 1))
    dig_adv = tab_digit_adv if tab_digit_adv is not None else (max_dig_w + 1)

    glyphs = []
    data = bytearray()

    chars = [chr(c) for c in range(32, 127)]
    for ch in chars:
        if ch == " ":
            sp_adv = max(2, int(round(size * 0.30)))
            glyphs.append((0, 0, 0, 0, 0, sp_adv))
            continue
        q = render_char(ch)
        rows = np.where(q.max(axis=1) > 0)[0]
        cols = np.where(q.max(axis=0) > 0)[0]
        if len(rows) == 0 or len(cols) == 0:
            glyphs.append((0, 0, 0, 0, 0, max(2, size // 3)))
            continue
        r0, r1 = int(rows[0]), int(rows[-1])
        c0, c1 = int(cols[0]), int(cols[-1])
        sub = q[r0 : r1 + 1, c0 : c1 + 1]
        gw, gh = int(sub.shape[1]), int(sub.shape[0])
        yoff = r0 - cap_top + target_cap_top
        # Keep symbols nicely centered within cap box
        if yoff < -2:
            yoff = -2
        if "0" <= ch <= "9":
            adv = max(dig_adv, gw + 1)
            xoff = (adv - 1 - gw) // 2
        else:
            # use the font's own spacing (side bearings + advance), so letters sit evenly
            xoff = c0 - ox
            adv = max(gw + xoff, int(round(font.getlength(ch)))) + (1 if size < 16 else 0)   # +1 px tracking at small size
            if ch in (".", ",", ":", ";", "'", "|", "!"):
                adv = gw + 1
        off = len(data)
        data.extend(pack4(sub))
        glyphs.append((off, gw, gh, xoff, yoff, adv))

    if add_note:
        nq, nxo, nyo, nadv = make_note_glyph_sm()
        off = len(data)
        data.extend(pack4(nq))
        glyphs.append((off, int(nq.shape[1]), int(nq.shape[0]), nxo, nyo, nadv))

    return glyphs, bytes(data), cap_h


def emit_font(lines, prefix, glyphs, data):
    lines.append(f"static const UiGlyph {prefix}_GLYPH[{len(glyphs)}] = {{")
    for i, (off, w, h, xo, yo, adv) in enumerate(glyphs):
        ch = chr(32 + i) if i < 95 else "note"
        if ch == "\\":
            ch = "backslash"
        elif ch == "*/":
            ch = "star"
        lines.append(f"\t{{{off}, {w}, {h}, {xo}, {yo}, {adv}}},   // {i}: {ch}")
    lines.append("};")
    lines.append(f"static const unsigned char {prefix}_DATA[{len(data)}] = {{")
    for i in range(0, len(data), 16):
        chunk = ",".join(f"0x{b:02X}" for b in data[i : i + 16])
        lines.append(f"\t{chunk},")
    lines.append("};")
    lines.append("")


def main():
    sm_g, sm_d, sm_cap = rasterize_font(int(os.environ.get("FONT_SMCAP", "7")), target_cap_top=0, tab_digit_adv=5, add_note=True)
    lg_g, lg_d, lg_cap = rasterize_font(14, target_cap_top=0, tab_digit_adv=11, add_note=False)

    lines = [
        "// Auto-generated by tools/gen_fonts.py (Inter Tight Medium, 4-bit antialiased proportional).",
        "// Zero libc: 16-level integer blending (0 = skip, 15 = solid) for Old 2DS & WASM.",
        "#pragma once",
        "",
        "typedef struct { unsigned short off; unsigned char w, h; signed char xo, yo; unsigned char adv; } UiGlyph;",
        "",
        f"#define FUI_SM_CAP {sm_cap}",
        f"#define FUI_LG_CAP {lg_cap}",
        "",
    ]
    emit_font(lines, "FUI_SM", sm_g, sm_d)
    emit_font(lines, "FUI_LG", lg_g, lg_d)

    with open(OUT_H, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))

    tot = len(sm_d) + len(lg_d) + (len(sm_g) + len(lg_g)) * 8
    print(f"Wrote {OUT_H}: SM cap={sm_cap} ({len(sm_d)} B), LG cap={lg_cap} ({len(lg_d)} B), total ~{tot} B")


if __name__ == "__main__":
    main()
