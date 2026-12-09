"""Extract the visual panel and rotating knob artwork from the supplied reference.

Requires Pillow. Purely visual; no embedded controls or parameter behaviour.
Run from the repository root. The original reference remains unmodified.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

root = Path(__file__).resolve().parents[1]
source = Image.open(root / "visual-reference/vintage-shifter-concept-01.png")
# Coordinates in the 1568-wide displayed version of the reference.
scale = source.width / 1568
box = tuple(round(v * scale) for v in (243, 150, 1325, 919))
panel = source.crop(box).convert("RGB").resize((900, 640), Image.Resampling.LANCZOS)
# Remove the reference's decorative preset / window controls from the
# texture itself. Reconstruct the brushed header from clean pixels to either
# side and feather all four edges. Real buttons are drawn separately in JUCE.
# This avoids the hard rectangular plate that previously surrounded them.
pixels = panel.load()
for y in range(15, 59):
    vertical = min(1.0, max(0.0, (y - 15) / 6), max(0.0, (58 - y) / 6))
    left = pixels[510, y]
    right = pixels[855, y]
    for x in range(520, 856):
        horizontal = min(1.0, max(0.0, (x - 520) / 15), max(0.0, (855 - x) / 12))
        strength = vertical * horizontal
        t = max(0.0, min(1.0, (x - 510) / 345))
        original = pixels[x, y]
        target = tuple(round(left[c] * (1-t) + right[c] * t) for c in range(3))
        pixels[x, y] = tuple(round(original[c] * (1-strength) + target[c] * strength) for c in range(3))
out = root / "plugin/assets"
out.mkdir(parents=True, exist_ok=True)
# Extract only the physical knob faces from the untouched reference, *before*
# removing the painted controls. The outer reference ticks and their fixed
# yellow indicators must not rotate with the live controls.
for name, cx, cy, radius in (("large_knob", 450, 222, 70), ("small_knob", 166, 389, 41)):
    size = 2 * radius
    image = panel.crop((cx-radius, cy-radius, cx+radius, cy+radius)).convert("RGBA")
    mask = Image.new("L", (size*4, size*4), 0)
    ImageDraw.Draw(mask).ellipse((2, 2, size*4-3, size*4-3), fill=255)
    image.putalpha(mask.resize((size, size), Image.Resampling.LANCZOS))
    image.save(out / (name + ".png"), optimize=True)

# The original artwork also contains fake controls beneath the live ones.
# They become visible when a live component is repainted or rotated and look
# like second pointers. Remove each complete control and its static scale;
# the editor draws the real scale, indicator and hover separately.
for cx, cy, rx, ry, left_x, right_x in (
        (450, 222, 122, 120, 321, 579),  # pitch
        (734, 205, 64, 63, 662, 806),     # mix
        (734, 389, 65, 64, 662, 806),     # character
        (166, 389, 64, 64, 94, 238)):    # formant
    replacement = panel.copy()
    src = panel.load()
    dst = replacement.load()
    for y in range(cy-ry-4, cy+ry+5):
        # Near the sloped pitch-plate border, fixed outside columns are in a
        # different (lighter) panel. Move the sampling positions inward.
        blend = min(1.0, max(0.0, (y-285)/15)) if cx == 450 else 0.0
        lx = round(left_x*(1-blend)+350*blend)
        rx_sample = round(right_x*(1-blend)+550*blend)
        left, right = src[lx, y], src[rx_sample, y]
        for x in range(cx-rx-4, cx+rx+5):
            t = max(0.0, min(1.0, (x-lx)/(rx_sample-lx)))
            dst[x, y] = tuple(round(left[c]*(1-t)+right[c]*t) for c in range(3))
    mask = Image.new("L", panel.size, 0)
    ImageDraw.Draw(mask).ellipse((cx-rx, cy-ry, cx+rx, cy+ry), fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(2))
    panel = Image.composite(replacement, panel, mask)
# Erase printed reference lettering so every visible label can use the same
# embedded, editable font. Sample clean texture just outside each text area.
for x0, y0, x1, y1 in (
        (50, 27, 285, 75),  # brand and subtitle
        (416, 79, 484, 97), # pitch
        (134, 110, 199, 126), # meter labels
        (711, 270, 758, 288), # mix
        (122, 453, 214, 472), # formant
        (681, 453, 787, 472)): # character
    replacement = panel.copy()
    src, dst = panel.load(), replacement.load()
    lx, rx = x0-8, x1+8
    for y in range(y0-3, y1+4):
        left, right = src[lx, y], src[rx, y]
        for x in range(x0-3, x1+4):
            t = (x-lx)/(rx-lx)
            dst[x, y] = tuple(round(left[c]*(1-t)+right[c]*t) for c in range(3))
    mask = Image.new("L", panel.size, 0)
    ImageDraw.Draw(mask).rectangle((x0,y0,x1,y1),fill=255)
    panel = Image.composite(replacement,panel,mask.filter(ImageFilter.GaussianBlur(1.5)))
# Remove the reference's baked-in +3 st value. The live label owns this area.
ImageDraw.Draw(panel).rounded_rectangle((395, 327, 505, 372), radius=5,
                                         fill=(16, 14, 11), outline=(75, 57, 40), width=1)
panel.save(out / "reference_panel.jpg", quality=94, subsampling=0, optimize=True)
