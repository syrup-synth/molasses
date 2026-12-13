#!/usr/bin/env python3
"""
Bake pre-rendered 3D-shaded Ulm hardware sprites into src/sprites.h
(palette-indexed u8 arrays, index 0 = transparent, zero libc runtime cost on Old 2DS & WASM).

Usage:
  python3 tools/gen_sprites.py              # procedurally raytraced 8x-SSAA Ulm sprites + exact SVG logo
  python3 tools/gen_sprites.py --preview    # also write 4x zoomed preview PNGs to build/tests/
  python3 tools/gen_sprites.py --knob path.png --cap path.png --logo path.png
"""
import argparse, math, os
import numpy as np
from PIL import Image, ImageDraw

BG_PANEL = (0x22, 0x21, 0x1F)
BG_ROWSH = (0x2A, 0x29, 0x26)


def srgb_to_hex(rgb):
    return (int(rgb[0]) << 16) | (int(rgb[1]) << 8) | int(rgb[2])


def quantize_sprite(rgba, max_colors=31, bg=BG_PANEL, alpha_cut=0.14):
    """Quantize RGBA numpy array (H,W,4) into palette[0..K] + index array (0 = transparent)."""
    h, w, _ = rgba.shape
    alpha = rgba[:, :, 3].astype(np.float32) / 255.0
    rgb = rgba[:, :, :3].astype(np.float32)

    # Premultiply anti-aliased edge pixels against panel bg; discard whisper-thin shadow tails so textured chassis shows cleanly
    mask = alpha >= alpha_cut
    comp = np.zeros((h, w, 3), dtype=np.uint8)
    for c in range(3):
        v = rgb[:, :, c] * alpha + bg[c] * (1.0 - alpha)
        comp[:, :, c] = np.clip(np.round(v), 0, 255).astype(np.uint8)

    if not mask.any():
        return [0], np.zeros((h, w), dtype=np.uint8)

    # Quantize only opaque/visible pixels using Pillow MEDIANCUT on a 1D strip
    vis_rgb = comp[mask]
    strip = Image.fromarray(vis_rgb.reshape(1, -1, 3), mode="RGB")
    q = strip.quantize(colors=max_colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    raw_pal = q.getpalette()
    q_idx = np.array(q, dtype=np.uint8).reshape(-1)

    used = sorted(set(int(x) for x in q_idx))
    remap = {old: i + 1 for i, old in enumerate(used)}
    pal = [0] + [srgb_to_hex((raw_pal[u * 3], raw_pal[u * 3 + 1], raw_pal[u * 3 + 2])) for u in used]

    out = np.zeros((h, w), dtype=np.uint8)
    mapped = np.array([remap[int(x)] for x in q_idx], dtype=np.uint8)
    out[mask] = mapped
    return pal, out


def render_knob(size, radius, ss=8):
    """
    Physically-lit 3D Ulm matte-black rotary knob (orthographic top-down view):
      - grounded soft directional drop shadow (offset down-right)
      - dark outer skirt with subtle top-left studio rim light (#4A4945 -> #242320)
      - chamfered bezel bevel catching key light
      - matte anodized black top cap (#0E0D0C) with micro-radial concavity & subtle specular rolloff
    """
    H = size * ss
    W = size * ss
    cx = (W - 1) * 0.5
    cy = (H - 1) * 0.5 - 0.5 * ss  # leave room at bottom for grounded drop shadow
    R = radius * ss

    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    dx = xx - cx
    dy = yy - cy
    r = np.sqrt(dx * dx + dy * dy)

    # Normalized lighting direction: studio key light from top-left (-0.55, -0.72, 0.42)
    lx, ly, lz = -0.55, -0.72, 0.42
    ln = math.sqrt(lx * lx + ly * ly + lz * lz)
    lx, ly, lz = lx / ln, ly / ln, lz / ln

    rgba = np.zeros((H, W, 4), dtype=np.float32)

    # 1. Grounded drop shadow (offset down 1.6 px, soft radial falloff)
    sdx = xx - cx
    sdy = yy - (cy + 1.55 * ss)
    sr = np.sqrt(sdx * sdx + sdy * sdy)
    shad_edge = np.clip((R + 1.1 * ss - sr) / (1.8 * ss), 0.0, 1.0)
    shad_a = (shad_edge * shad_edge) * 0.72
    rgba[:, :, 0] = 0x09
    rgba[:, :, 1] = 0x08
    rgba[:, :, 2] = 0x07
    rgba[:, :, 3] = shad_a * 255.0

    # 2. Knob body (anti-aliased edge)
    body_a = np.clip((R + 0.5 - r), 0.0, 1.0)
    in_body = body_a > 0.0

    rn = r / R  # 0 at centre, 1 at outer rim
    inv_r = np.where(r > 1e-4, 1.0 / np.maximum(r, 1e-4), 0.0)
    ux = dx * inv_r
    uy = dy * inv_r

    # Surface normal of a Dieter Rams cylindrical knob with outer chamfer + recessed inner cap groove
    nx = np.zeros_like(r)
    ny = np.zeros_like(r)
    nz = np.ones_like(r)

    # Outer 1px-ish rim + chamfer (rn in 0.84..1.0): tilts outward smoothly
    cham = np.clip((rn - 0.84) / 0.16, 0.0, 1.0)
    tilt = cham * 0.88
    nx = ux * tilt
    ny = uy * tilt
    nz = np.sqrt(np.maximum(0.05, 1.0 - tilt * tilt))

    # Subtle recessed ring seam around cap (rn ~ 0.76)
    seam = np.exp(-((rn - 0.76) / 0.032) ** 2)
    # Very gentle matte dome/dish on the black cap
    cap_tilt = -0.08 * np.clip(rn / 0.74, 0.0, 1.0) * (rn < 0.76)
    nx = nx + ux * cap_tilt
    ny = ny + uy * cap_tilt

    # Normalize
    nlen = np.sqrt(nx * nx + ny * ny + nz * nz)
    nx /= nlen
    ny /= nlen
    nz /= nlen

    # Diffuse + subtle matte Blinn-Phong specular
    ndotl = np.maximum(0.0, nx * lx + ny * ly + nz * lz)
    # Halfway vector with view = (0, 0, 1)
    hx, hy, hz = lx, ly, lz + 1.0
    hn = math.sqrt(hx * hx + hy * hy + hz * hz)
    hx, hy, hz = hx / hn, hy / hn, hz / hn
    ndoth = np.maximum(0.0, nx * hx + ny * hy + nz * hz)
    spec = (ndoth ** 18.0) * 0.22

    # Base matte-black albedo (#0E0D0C) lifted slightly on the machined outer bevel
    base_r = 14.0 + 18.0 * cham
    base_g = 13.0 + 17.5 * cham
    base_b = 12.0 + 16.5 * cham

    # Ambient + key light + crisp outer rim highlight matching #4A4945 on lit side, #32312D on shadow side (reads cleanly on 2DS TN LCD)
    rim = np.clip((rn - 0.90) / 0.10, 0.0, 1.0)
    rim_dir = np.clip(0.62 + 0.38 * (ux * (-0.6) + uy * (-0.8)), 0.35, 1.0)

    shade = 0.58 + 0.62 * ndotl
    kr = base_r * shade + spec * 185.0 + rim * (56.0 * rim_dir) - seam * 6.0
    kg = base_g * shade + spec * 182.0 + rim * (55.0 * rim_dir) - seam * 6.0
    kb = base_b * shade + spec * 176.0 + rim * (52.0 * rim_dir) - seam * 5.5

    # Slight extra darkening on the bottom-right outer skirt for crisp separation
    kr = np.clip(kr, 6.0, 96.0)
    kg = np.clip(kg, 6.0, 94.0)
    kb = np.clip(kb, 5.0, 90.0)

    # Composite knob body over drop shadow
    dst_a = rgba[:, :, 3] / 255.0
    out_a = body_a + dst_a * (1.0 - body_a)
    safe_a = np.maximum(out_a, 1e-5)
    rgba[:, :, 0] = (kr * body_a + rgba[:, :, 0] * dst_a * (1.0 - body_a)) / safe_a
    rgba[:, :, 1] = (kg * body_a + rgba[:, :, 1] * dst_a * (1.0 - body_a)) / safe_a
    rgba[:, :, 2] = (kb * body_a + rgba[:, :, 2] * dst_a * (1.0 - body_a)) / safe_a
    rgba[:, :, 3] = np.clip(out_a * 255.0, 0.0, 255.0)

    # Box-filter downsample ss x ss -> size x size
    small = rgba.reshape(size, ss, size, ss, 4).mean(axis=(1, 3))
    return np.clip(np.round(small), 0, 255).astype(np.uint8)


def render_fader_cap(w, h, base_rgb, ss=8):
    """
    Physically-lit 3D machined Ulm mixer fader cap (w x h px, with 1px grounded shadow at bottom):
      - rounded rectangle (1.5px radius)
      - subtle top chamfer highlight + brushed matte face + recessed horizontal center groove + dark bottom bevel
    """
    W, H = w * ss, h * ss
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)

    cap_h = (h - 1.5) * ss
    rad = 1.6 * ss

    def sd_round_box(px, py, bx, by, r):
        qx = np.abs(px) - bx + r
        qy = np.abs(py) - by + r
        return np.sqrt(np.maximum(qx, 0.0) ** 2 + np.maximum(qy, 0.0) ** 2) + np.minimum(np.maximum(qx, qy), 0.0) - r

    cx = (W - 1) * 0.5
    cy = (cap_h - 1) * 0.5

    rgba = np.zeros((H, W, 4), dtype=np.float32)

    # Drop shadow offset down 1.3 px
    sd_s = sd_round_box(xx - cx, yy - (cy + 1.3 * ss), cx - 0.3 * ss, cy, rad)
    sa = np.clip((0.8 * ss - sd_s) / (1.5 * ss), 0.0, 1.0) * 0.72
    rgba[:, :, 0] = 0x09
    rgba[:, :, 1] = 0x08
    rgba[:, :, 2] = 0x07
    rgba[:, :, 3] = sa * 255.0

    # Cap body
    sd = sd_round_box(xx - cx, yy - cy, cx - 0.2 * ss, cy - 0.1 * ss, rad)
    ba = np.clip(0.5 - sd, 0.0, 1.0)

    # Vertical profile v in [0..1] top to bottom
    v = np.clip(yy / max(cap_h, 1.0), 0.0, 1.0)
    # Bevel shading: bright top chamfer, gentle concave scoop toward center groove, darker underside bevel
    shade = np.ones_like(v)
    shade += np.clip((0.18 - v) / 0.18, 0.0, 1.0) * 0.24          # top chamfer highlight
    shade -= np.clip((v - 0.78) / 0.22, 0.0, 1.0) * 0.32          # bottom bevel shadow
    # Subtle concave scoop toward middle
    shade -= 0.06 * (1.0 - np.abs(v - 0.5) * 2.0)
    # Subtle left/right edge bevel
    u = np.clip(xx / max(W, 1.0), 0.0, 1.0)
    shade += np.clip((0.08 - u) / 0.08, 0.0, 1.0) * 0.08
    shade -= np.clip((u - 0.92) / 0.08, 0.0, 1.0) * 0.12

    cr = np.clip(base_rgb[0] * shade, 0.0, 255.0)
    cg = np.clip(base_rgb[1] * shade, 0.0, 255.0)
    cb = np.clip(base_rgb[2] * shade, 0.0, 255.0)

    dst_a = rgba[:, :, 3] / 255.0
    out_a = ba + dst_a * (1.0 - ba)
    safe_a = np.maximum(out_a, 1e-5)
    rgba[:, :, 0] = (cr * ba + rgba[:, :, 0] * dst_a * (1.0 - ba)) / safe_a
    rgba[:, :, 1] = (cg * ba + rgba[:, :, 1] * dst_a * (1.0 - ba)) / safe_a
    rgba[:, :, 2] = (cb * ba + rgba[:, :, 2] * dst_a * (1.0 - ba)) / safe_a
    rgba[:, :, 3] = np.clip(out_a * 255.0, 0.0, 255.0)

    small = rgba.reshape(h, ss, w, ss, 4).mean(axis=(1, 3))
    return np.clip(np.round(small), 0, 255).astype(np.uint8)


def render_butter_logo(w=30, h=18, ss=8):
    """
    Exact 8x-supersampled isometric rasterization of the SVG logo in docs/design/ulm/Main.dc.html:
    ceramic plate, golden waffle with isometric grid grooves, two 3D butter pats with dark lettering marks.
    SVG viewBox: -44 -26.5 88 54.1
    """
    W, H = w * ss, h * ss
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(img)

    # Map SVG viewBox (-44..44, -26.5..27.6) into W x H preserving aspect ratio
    vx0, vy0, vw, vh = -44.0, -26.5, 88.0, 54.1
    scale = min(W / vw, H / vh)
    ox = (W - vw * scale) * 0.5 - vx0 * scale
    oy = (H - vh * scale) * 0.5 - vy0 * scale

    def pt(x, y):
        return (ox + x * scale, oy + y * scale)

    def poly(pts, fill):
        dr.polygon([pt(x, y) for x, y in pts], fill=fill)

    def ell(cx, cy, rx, ry, fill):
        x0, y0 = pt(cx - rx, cy - ry)
        x1, y1 = pt(cx + rx, cy + ry)
        dr.ellipse([x0, y0, x1, y1], fill=fill)

    # Ceramic plate
    ell(0, 1.6, 41.64, 24.04, (0xB8, 0xB4, 0xAA, 255))
    ell(0, 0.0, 41.64, 24.04, (0xD9, 0xD6, 0xCE, 255))
    ell(0, 0.0, 31.84, 18.38, (0xC9, 0xC5, 0xBB, 255))

    # Isometric waffle sides (shaded left #86560F, lit right #9C6519) + top
    poly([(-34.64, 0), (0, 20), (0, 15), (-34.64, -5)], (0x86, 0x56, 0x0F, 255))
    poly([(34.64, 0), (0, 20), (0, 15), (34.64, -5)], (0x9C, 0x65, 0x19, 255))
    poly([(0, -25), (34.64, -5), (0, 15), (-34.64, -5)], (0xC9, 0x8B, 0x2E, 255))

    # Waffle grid lines
    gw = max(1, int(round(1.4 * scale)))
    grid_lines = [
        (4.33, -22.5, -30.31, -2.5), (-4.33, -22.5, 30.31, -2.5),
        (8.66, -20.0, -25.98, 0.0),  (-8.66, -20.0, 25.98, 0.0),
        (12.99, -17.5, -21.65, 2.5), (-12.99, -17.5, 21.65, 2.5),
        (17.32, -15.0, -17.32, 5.0), (-17.32, -15.0, 17.32, 5.0),
        (21.65, -12.5, -12.99, 7.5), (-21.65, -12.5, 12.99, 7.5),
        (25.98, -10.0, -8.66, 10.0), (-25.98, -10.0, 8.66, 10.0),
        (30.31, -7.5, -4.33, 12.5),  (-30.31, -7.5, 4.33, 12.5),
    ]
    for x0, y0, x1, y1 in grid_lines:
        dr.line([pt(x0, y0), pt(x1, y1)], fill=(0x9C, 0x65, 0x19, 255), width=gw)

    # Mirrored isometric pats: lettered faces face bottom-right (sloping uphill), shaded sides on the left,
    # reading BUT (lower-left) -> TER (upper-right) left-to-right. Draw back pat (TER) first, front pat (BUT) second.
    # Back pat ("TER", upper-right)
    poly([(-1.73, -8.0), (7.79, -2.5), (7.79, -11.5), (-1.73, -17.0)], (0xDD, 0xAE, 0x2A, 255))    # shaded left face
    poly([(7.79, -2.5), (20.78, -10.0), (20.78, -19.0), (7.79, -11.5)], (0xF4, 0xCD, 0x45, 255))   # lettered bottom-right face (uphill)
    poly([(11.26, -24.5), (-1.73, -17.0), (7.79, -11.5), (20.78, -19.0)], (0xFB, 0xE3, 0x8A, 255)) # top face
    dr.line([pt(9.6, -8.3), pt(18.8, -13.6)], fill=(0x8A, 0x5D, 0x0A, 255), width=max(1, int(round(1.6 * scale))))

    # Front pat ("BUT", lower-left)
    poly([(-18.19, 1.5), (-8.66, 7.0), (-8.66, -2.0), (-18.19, -7.5)], (0xDD, 0xAE, 0x2A, 255))    # shaded left face
    poly([(-8.66, 7.0), (4.33, -0.5), (4.33, -9.5), (-8.66, -2.0)], (0xF4, 0xCD, 0x45, 255))       # lettered bottom-right face (uphill)
    poly([(-5.20, -15.0), (-18.19, -7.5), (-8.66, -2.0), (4.33, -9.5)], (0xFB, 0xE3, 0x8A, 255))   # top face
    dr.line([pt(-6.8, 1.2), pt(2.3, -4.1)], fill=(0x8A, 0x5D, 0x0A, 255), width=max(1, int(round(1.6 * scale))))

    arr = np.array(img, dtype=np.float32)
    small = arr.reshape(h, ss, w, ss, 4).mean(axis=(1, 3))
    return np.clip(np.round(small), 0, 255).astype(np.uint8)


BTN_C = 6                 # 9-slice corner size (px); reference keycap is (2C+1) x (2C+1) + 2 shadow rows
BTN_N = 2 * BTN_C + 1
FCAP_C = 3                # small fader-cap keycap corner size


def render_button_maps(pressed, ss=8, C=BTN_C, rad=3.2, bev=2.4, height=1.6):
    """
    Physically-lit 3D Ulm keycap, sculpted as a height field and baked as tint-free 9-slice light maps
    (so any button size / face colour reuses one render). Returns u8 arrays (BTN_N+2, BTN_N):
      A = body coverage, S = drop-shadow alpha, L = diffuse multiplier (128 = 1.0), H = additive highlight.
    Raised cap: convex 2.4 px bevel, key light from top-left catches the top lip, grounded shadow below.
    Pressed cap: sits 1 px lower, concave dish (top lip in shade, bottom lip catches light), no shadow.
    """
    N = 2 * C + 1
    W, H = N * ss, (N + 2) * ss
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    yy = (yy + 0.5) / ss
    xx = (xx + 0.5) / ss
    off = 1.0 if pressed else 0.0           # pressed caps travel 1 px down
    cx, cy, hx, hy = N * 0.5, N * 0.5 + off, N * 0.5 - 0.05, N * 0.5 - 0.05 - off * 0.5

    def sd_round_box(px, py):
        qx = np.abs(px) - hx + rad
        qy = np.abs(py) - hy + rad
        return np.sqrt(np.maximum(qx, 0) ** 2 + np.maximum(qy, 0) ** 2) + np.minimum(np.maximum(qx, qy), 0) - rad

    cy2 = cy - off * 0.5
    d = -sd_round_box(xx - cx, yy - cy2)                     # inside distance (px)
    cov = np.clip(d * ss / ss + 0.5, 0, 1)                    # AA coverage at subsample level
    t = np.clip(d / bev, 0, 1)
    prof = t * t * (3 - 2 * t)                                 # smoothstep bevel
    z = (1.0 - prof) if pressed else prof                      # concave dish vs convex cap
    z = z * height
    gy, gx = np.gradient(z * ss, axis=(0, 1))                  # per-pixel slope
    nx, ny, nz = -gx, -gy, np.ones_like(z)
    nl = np.sqrt(nx * nx + ny * ny + nz * nz)
    nx, ny, nz = nx / nl, ny / nl, nz / nl
    lx, ly, lz = -0.45, -0.78, 0.44
    ln = math.sqrt(lx * lx + ly * ly + lz * lz); lx, ly, lz = lx / ln, ly / ln, lz / ln
    ndl = np.clip(nx * lx + ny * ly + nz * lz, 0, 1)
    amb = 0.55
    diff = (amb + (1 - amb) * ndl) / (amb + (1 - amb) * lz)    # 1.0 on the flat face
    hxv, hyv, hzv = lx, ly, lz + 1.0
    hn = math.sqrt(hxv * hxv + hyv * hyv + hzv * hzv)
    ndh = np.clip((nx * hxv + ny * hyv + nz * hzv) / hn, 0, 1)
    spec = ndh ** 10
    spec_flat = ((lz + 1.0) / hn) ** 10
    spec = np.clip(spec - spec_flat, 0, None) * (70.0 if not pressed else 40.0)
    # thin machined rim: the outermost 0.6 px edge catches a hairline of light on the lit side
    rim = np.clip(1.0 - np.abs(d - 0.6) / 0.6, 0, 1) * np.clip(-(ny * 0.85 + nx * 0.35), 0, 1) * 30.0
    if pressed:
        diff = diff * 0.86
    hi = np.minimum(spec + rim + np.clip(diff - 1.0, 0, None) * 55.0, 52.0)      # lit bevel adds light even to a black cap
    # drop shadow: soft, offset down 1.4 px (raised only)
    if pressed:
        sh = np.zeros_like(z)
    else:
        ds = -sd_round_box(xx - cx, yy - (cy + 1.4))
        sh = np.clip((ds + 0.9) / 1.6, 0, 1) ** 2 * 0.78

    def down(a):
        return a.reshape(N + 2, ss, N, ss).mean(axis=(1, 3))
    A = down(cov)
    # light maps averaged over covered subsamples only (avoids edge darkening from empty samples)
    wsum = np.maximum(A, 1e-4)
    Lm = down(diff * cov) / wsum
    Hm = down(hi * cov) / wsum
    S = down(sh)
    q = lambda a, k: np.clip(np.round(a * k), 0, 255).astype(np.uint8)
    return q(A, 255), q(S, 255), q(Lm, 128), q(np.clip(Hm, 0, 255), 1)


SLOT_C = 2                # fader channel 9-slice corner size; maps are (2C+1) x (2C+1)


def render_slot_maps(ss=8, C=SLOT_C):
    """
    Milled fader channel sunk into the panel, as tint-free 9-slice light maps (L x/128, H additive) over the
    channel floor colour (dark slot, or the level fill). Walls 1.4 px deep with a rounded floor edge: the
    top / left walls face away from the key light and cast a soft shadow onto the floor, the bottom / right
    walls face it and catch a lit lip. Opaque (the channel fills its whole rect).
    """
    N = 2 * C + 1
    W = N * ss
    yy, xx = np.mgrid[0:W, 0:W].astype(np.float32)
    yy = (yy + 0.5) / ss
    xx = (xx + 0.5) / ss
    c, hb, rad = N * 0.5, N * 0.5, 1.2
    qx = np.abs(xx - c) - hb + rad
    qy = np.abs(yy - c) - hb + rad
    d = -(np.sqrt(np.maximum(qx, 0) ** 2 + np.maximum(qy, 0) ** 2) + np.minimum(np.maximum(qx, qy), 0) - rad)
    wall = 1.4
    t = np.clip(d / wall, 0, 1)
    z = -(t * t * (3 - 2 * t)) * 1.5                  # sinks into the panel
    gy, gx = np.gradient(z * ss, axis=(0, 1))
    nx, ny, nz = -gx, -gy, np.ones_like(z)
    nl = np.sqrt(nx * nx + ny * ny + nz * nz)
    nx, ny, nz = nx / nl, ny / nl, nz / nl
    lx, ly, lz = -0.45, -0.78, 0.44
    ln = math.sqrt(lx * lx + ly * ly + lz * lz); lx, ly, lz = lx / ln, ly / ln, lz / ln
    ndl = np.clip(nx * lx + ny * ly + nz * lz, 0, 1)
    amb = 0.5
    diff = (amb + (1 - amb) * ndl) / (amb + (1 - amb) * lz)
    # cast shadow from the top / left walls onto the floor near them
    occ = np.clip(1.0 - (yy - 0.0) / 2.2, 0, 1) * 0.35 + np.clip(1.0 - (xx - 0.0) / 2.0, 0, 1) * 0.15
    diff = diff * (1.0 - occ)
    hi = np.clip(diff - 1.0, 0, None) * 60.0
    # catchlight: the bottom / right lip of the cut
    lip = np.clip(1.0 - np.abs(d - 0.35) / 0.45, 0, 1) * np.clip(ny * 0.85 + nx * 0.35, 0, 1) * 46.0
    hi = np.minimum(hi + lip, 60.0)
    down = lambda a: a.reshape(N, ss, N, ss).mean(axis=(1, 3))
    q = lambda a, k: np.clip(np.round(a * k), 0, 255).astype(np.uint8)
    return q(down(diff), 128), q(down(hi), 1)


def preview_buttons(path):
    """Composite raised / pressed keycaps at several sizes and face colours on the panel, 4x zoom."""
    maps = [render_button_maps(p) for p in (0, 1)]
    faces = [(0x0E, 0x0D, 0x0C), (0x3A, 0x17, 0x12), (0x5A, 0x3E, 0x18)]
    sizes = [(78, 22), (40, 22), (21, 21), (62, 16)]
    Wd, Hd = 8 + sum(w + 8 for w, _ in sizes), 8 + 2 * len(faces) * 32
    img = np.zeros((Hd, Wd, 3), np.float32); img[:] = BG_PANEL
    C, N = BTN_C, BTN_N
    for pi, (A, S, L, Hh) in enumerate(maps):
        for fi, face in enumerate(faces):
            y0 = 8 + (pi * len(faces) + fi) * 32; x0 = 8
            for w, h in sizes:
                for j in range(h + 2):
                    sj = j if j < C else (j - (h - C) + C + 1 if j >= h - C else C)
                    for i in range(w):
                        si = i if i < C else (i - (w - C) + C + 1 if i >= w - C else C)
                        a, s = A[sj, si] / 255.0, S[sj, si] / 255.0
                        bg = img[y0 + j, x0 + i] * (1 - s) + np.array((5, 4, 4)) * s
                        col = np.clip(np.array(face) * L[sj, si] / 128.0 + Hh[sj, si], 0, 255)
                        img[y0 + j, x0 + i] = bg * (1 - a) + col * a
                x0 += w + 8
    im = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).resize((Wd * 4, Hd * 4), Image.Resampling.NEAREST)
    im.save(path)


def write_buttons_h(path):
    parts = [
        "// Auto-generated by tools/gen_sprites.py — sculpted 3D Ulm keycaps as tint-free 9-slice light maps.",
        "// A = cap coverage, S = drop-shadow alpha, L = diffuse x/128, H = additive highlight. UP = raised, DN = latched / pressed.",
        "#pragma once",
        "",
        f"#define SP_BTN_C {BTN_C}   // corner size; maps are SP_BTN_N wide x SP_BTN_N + 2 tall (2 shadow rows)",
        f"#define SP_BTN_N {BTN_N}",
    ]
    total = 0
    for st, nm in ((0, "UP"), (1, "DN")):
        for tag, arr in zip("ASLH", render_button_maps(st)):
            parts.append(fmt_c_array(f"SP_BTN_{nm}_{tag}", arr, is_u32=False, per_line=BTN_N))
            total += arr.size
    parts.append("")
    parts.append(f"#define SP_FCAP_C {FCAP_C}   // small sculpted fader cap (7+ px tall): same keycap, tighter bevel")
    parts.append(f"#define SP_FCAP_N {2 * FCAP_C + 1}")
    for tag, arr in zip("ASLH", render_button_maps(0, C=FCAP_C, rad=1.6, bev=1.4, height=1.2)):
        parts.append(fmt_c_array(f"SP_FCAP_{tag}", arr, is_u32=False, per_line=2 * FCAP_C + 1))
        total += arr.size
    parts.append("")
    parts.append(f"#define SP_SLOT_C {SLOT_C}   // milled fader channel: L / H light maps over the floor colour")
    parts.append(f"#define SP_SLOT_N {2 * SLOT_C + 1}")
    for tag, arr in zip("LH", render_slot_maps()):
        parts.append(fmt_c_array(f"SP_SLOT_{tag}", arr, is_u32=False, per_line=2 * SLOT_C + 1))
        total += arr.size
    parts.append("")
    with open(path, "w") as f:
        f.write("\n".join(parts))
    print(f"Wrote {path} ({total} bytes)")


def gen_panel_texture(size=64, seed=42):
    """
    Seamless 64x64 matte bead-blasted / micro-brushed anodized chassis grain (levels 0..7).
    Periodic in both X and Y (zero tiling seams), restrained amplitude for Old 2DS LCD legibility.
    """
    rng = np.random.default_rng(seed)
    # Fine isotropic powder-coat speckle + subtle horizontal brushed-metal micro-streaks (periodic wrap)
    speckle = rng.normal(0.0, 1.0, (size, size)).astype(np.float32)
    # Mild horizontal blur (wrap-around) for brushed anodized aluminum feel
    brushed = (
        0.50 * speckle
        + 0.20 * np.roll(speckle, 1, axis=1)
        + 0.20 * np.roll(speckle, -1, axis=1)
        + 0.05 * np.roll(speckle, 2, axis=1)
        + 0.05 * np.roll(speckle, -2, axis=1)
    )
    # Mix 65% fine bead-blast speckle + 35% micro-brushed horizontal grain
    grain = 0.65 * speckle + 0.35 * brushed
    # Normalize to [-1, 1] and quantize into 8 subtle levels (0..7)
    g = np.clip(grain / (np.std(grain) * 2.2), -1.0, 1.0)
    idx = np.clip(np.round((g * 0.5 + 0.5) * 7.0), 0, 7).astype(np.uint8)

    def make_pal(base_rgb, amp=4.0):
        out = []
        for k in range(8):
            d = (k / 7.0 - 0.5) * 2.0 * amp
            rgb = [int(np.clip(round(base_rgb[c] + d), 0, 255)) for c in range(3)]
            out.append(srgb_to_hex(rgb))
        return out

    return idx, make_pal(BG_PANEL, amp=4.2), make_pal(BG_RAIL, amp=4.5)


BG_RAIL = (0x2B, 0x2A, 0x27)
def load_or_render(path, target_w, target_h, fallback_fn):
    if path:
        im = Image.open(path).convert("RGBA")
        if im.size != (target_w, target_h):
            im = im.resize((target_w, target_h), Image.Resampling.LANCZOS)
        return np.array(im, dtype=np.uint8)
    return fallback_fn()


def fmt_c_array(name, data, is_u32=False, per_line=16):
    lines = []
    if is_u32:
        lines.append(f"static const u32 {name}[{len(data)}] = {{")
        for i in range(0, len(data), 8):
            chunk = ", ".join(f"0x{v:06X}" for v in data[i:i + 8])
            lines.append(f"\t{chunk},")
        lines.append("};")
    else:
        flat = data.reshape(-1)
        lines.append(f"static const u8 {name}[{len(flat)}] = {{")
        for i in range(0, len(flat), per_line):
            chunk = ",".join(f"{int(v):2d}" for v in flat[i:i + per_line])
            lines.append(f"\t{chunk},")
        lines.append("};")
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--knob", help="Optional custom 49x50 knob PNG (e.g. from Blender)")
    ap.add_argument("--knob-sm", help="Optional custom 25x26 small knob PNG")
    ap.add_argument("--cap", help="Optional custom 25x11 mixer fader cap PNG")
    ap.add_argument("--cap-mstr", help="Optional custom 26x11 master fader cap PNG")
    ap.add_argument("--cap-mac", help="Optional custom 27x11 macro fader cap PNG")
    ap.add_argument("--logo", help="Optional custom 30x18 butter logo PNG")
    ap.add_argument("--buttons-only", action="store_true", help="Only rebake src/btn3d.h (keeps the checked-in sprites.h, e.g. Blender knobs)")
    ap.add_argument("--preview", action="store_true", help="Write 4x preview sheet to build/tests/sprites_preview.png")
    args = ap.parse_args()
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    if args.buttons_only:
        write_buttons_h(os.path.join(root, "src", "btn3d.h"))
        if args.preview:
            os.makedirs(os.path.join(root, "build", "tests"), exist_ok=True)
            p = os.path.join(root, "build", "tests", "buttons_preview.png")
            preview_buttons(p)
            print(f"Wrote preview {p}")
        return

    # Fixed Ulm hardware dimensions matching src/cockpit.inc & src/ui.c
    knob_lg_rgba = load_or_render(args.knob, 49, 49, lambda: render_knob(49, 23.2, ss=8))
    # Pad height to 50 for full bottom shadow clearance? render_knob(49) already centers cy - 0.5px, fits inside 49x49 cleanly!
    knob_sm_rgba = load_or_render(args.knob_sm, 25, 25, lambda: render_knob(25, 11.4, ss=8))
    cap_mix_rgba = load_or_render(args.cap, 25, 11, lambda: render_fader_cap(25, 11, (0xB8, 0xB4, 0xAA), ss=8))
    cap_mstr_rgba = load_or_render(args.cap_mstr, 26, 11, lambda: render_fader_cap(26, 11, (0xF2, 0xEF, 0xE8), ss=8))
    cap_mac_rgba = load_or_render(args.cap_mac, 27, 11, lambda: render_fader_cap(27, 11, (0xB8, 0xB4, 0xAA), ss=8))
    logo_rgba = load_or_render(args.logo, 30, 18, lambda: render_butter_logo(30, 18, ss=8))

    sprites = [
        ("SP_KNOB49", 49, 49, *quantize_sprite(knob_lg_rgba[:49, :49], max_colors=28)),
        ("SP_KNOB25", 25, 25, *quantize_sprite(knob_sm_rgba, max_colors=24)),
        ("SP_CAP25",  25, 11, *quantize_sprite(cap_mix_rgba, max_colors=20)),
        ("SP_CAP26",  26, 11, *quantize_sprite(cap_mstr_rgba, max_colors=20)),
        ("SP_CAP27",  27, 11, *quantize_sprite(cap_mac_rgba, max_colors=20)),
        ("SP_LOGO",   30, 18, *quantize_sprite(logo_rgba, max_colors=30)),
    ]

    tex_idx, tex_panel_pal, tex_rail_pal = gen_panel_texture(64)

    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_h = os.path.join(root, "src", "sprites.h")

    total_bytes = sum(w * h + len(pal) * 4 for _, w, h, pal, _ in sprites) + tex_idx.size + 16 * 4
    parts = [
        "// Auto-generated by tools/gen_sprites.py — pre-rendered 3D-shaded Ulm hardware sprites (0 = transparent).",
        f"// Total footprint: ~{total_bytes} bytes in ROM, zero libc, fast indexed blit for Old 2DS & WebAssembly.",
        "#pragma once",
        "",
    ]
    for name, w, h, pal, idx in sprites:
        parts.append(f"#define {name}_W {w}")
        parts.append(f"#define {name}_H {h}")
        parts.append(fmt_c_array(f"{name}_PAL", pal, is_u32=True))
        parts.append(fmt_c_array(f"{name}_PX", idx, is_u32=False, per_line=24))
        parts.append("")

    parts.append("#define SP_TEX_SZ 64")
    parts.append(fmt_c_array("SP_TEX_PANEL_PAL", tex_panel_pal, is_u32=True))
    parts.append(fmt_c_array("SP_TEX_RAIL_PAL", tex_rail_pal, is_u32=True))
    parts.append(fmt_c_array("SP_TEX_PX", tex_idx, is_u32=False, per_line=32))
    parts.append("")

    with open(out_h, "w") as f:
        f.write("\n".join(parts))
    print(f"Wrote {out_h} ({total_bytes} bytes total across {len(sprites)} sprites)")

    write_buttons_h(os.path.join(root, "src", "btn3d.h"))

    if args.preview:
        os.makedirs(os.path.join(root, "build", "tests"), exist_ok=True)
        # Render a 4x zoomed preview sheet on #22211F panel background
        sheet_w = sum(w + 10 for _, w, _, _, _ in sprites) + 16
        sheet = Image.new("RGB", (sheet_w, 76), BG_PANEL)
        x = 8
        for name, w, h, pal, idx in sprites:
            for j in range(h):
                for i in range(w):
                    k = int(idx[j, i])
                    if k:
                        c = pal[k]
                        sheet.putpixel((x + i, 12 + j), ((c >> 16) & 255, (c >> 8) & 255, c & 255))
            x += w + 10
        zoomed = sheet.resize((sheet.width * 4, sheet.height * 4), Image.Resampling.NEAREST)
        p = os.path.join(root, "build", "tests", "sprites_preview.png")
        zoomed.save(p)
        print(f"Wrote preview {p}")
        p = os.path.join(root, "build", "tests", "buttons_preview.png")
        preview_buttons(p)
        print(f"Wrote preview {p}")


if __name__ == "__main__":
    main()
