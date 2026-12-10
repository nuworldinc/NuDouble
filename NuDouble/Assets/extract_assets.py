#!/usr/bin/env python3
"""NuDouble face assets EXTRACTED FROM THE APPROVED ARTWORK (Victor).

Per the Polish Rule / NuLevel face method, the metalwork is not drawn or
procedurally approximated: every finish asset below is cropped at native
resolution from the approved stills themselves
  live:     face--nudouble-v1.png           (1920x1280)
  bypassed: face--nudouble-v1--bypassed.png (1920x1280, same geometry)
Live elements (voice traces, stereo glow, meters, chips, readouts, knob
pointer lines, mode pills) stay code-drawn from real engine state on top.

Assets:
  knob.png / knob_grey.png
      AMOUNT knob, centre (520,1095), r=64 circular crop (knob centres
      measured from the art: x = 520/735/960/1165/1393, y = 1095 — all
      five knobs share the same machined crop, radially symmetric).
  screw.png / screw_grey.png
      Top-left corner screw, centre (68,166), r=27 circular crop.
  face_bg.png / face_bg_grey.png
      Brushed black-metal face texture: clean 360x110 patch
      (x 80..440, y 22..132 — plain brushed header metal), mirror-tiled
      to 2048x1280 so no seam shows.
  panel_tex.png / panel_tex_grey.png
      Trace-panel black bevel surface: strip x 300..700, y 168..196
      from the approved panel's top bevel.
"""
from PIL import Image, ImageDraw, ImageFilter

SRC = "/home/hatch/workspace/your_files/pro-tools-plugin/new-faces-design/"
OUT = __file__.rsplit("/", 1)[0] + "/"

live = Image.open(SRC + "face--nudouble-v1.png").convert("RGB")
grey = Image.open(SRC + "face--nudouble-v1--bypassed.png").convert("RGB")
assert live.size == grey.size == (1920, 1280)


def save(img, name):
    img.save(OUT + name)
    print(name, img.size)


def circle_crop(img, cx, cy, r, pad=3):
    S = (r + pad) * 2
    crop = img.crop((cx - r - pad, cy - r - pad, cx + r + pad, cy + r + pad)).convert("RGBA")
    mask = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(mask)
    d.ellipse([pad, pad, pad + 2 * r, pad + 2 * r], fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(1.2))
    crop.putalpha(mask)
    return crop


save(circle_crop(live, 520, 1095, 64), "knob.png")
save(circle_crop(grey, 520, 1095, 64), "knob_grey.png")
save(circle_crop(live, 68, 166, 27), "screw.png")
save(circle_crop(grey, 68, 166, 27), "screw_grey.png")


def face_bg(img):
    patch = img.crop((80, 22, 440, 132))
    W, H = 2048, 1280
    out = Image.new("RGB", (W, H))
    tile = patch.resize((512, 160))
    flip_x = tile.transpose(Image.FLIP_LEFT_RIGHT)
    flip_y = tile.transpose(Image.FLIP_TOP_BOTTOM)
    flip_xy = tile.transpose(Image.ROTATE_180)
    # Proper 2x2 mirror tiling: the variant at each block is chosen by
    # (column parity, row parity), so EVERY tile boundary is a mirror
    # edge and the plate is one continuous brushed surface with no seam.
    # (The old linear k%4 sequence mismatched at the centre boundary,
    # which showed as a vertical seam down the middle of the face.)
    for by, ty in enumerate(range(0, H, 160)):
        for bx, tx in enumerate(range(0, W, 512)):
            if bx % 2 == 0 and by % 2 == 0:
                t = tile
            elif bx % 2 == 1 and by % 2 == 0:
                t = flip_x
            elif bx % 2 == 0:
                t = flip_y
            else:
                t = flip_xy
            out.paste(t, (tx, ty))
    return out.convert("RGBA")


save(face_bg(live), "face_bg.png")
save(face_bg(grey), "face_bg_grey.png")
save(live.crop((300, 168, 700, 196)).convert("RGBA"), "panel_tex.png")
save(grey.crop((300, 168, 700, 196)).convert("RGBA"), "panel_tex_grey.png")
print("done")
