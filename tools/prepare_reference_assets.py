"""Extract the visual panel and rotating knob artwork from the supplied reference.

Requires Pillow. Purely visual; no embedded controls or parameter behaviour.
Run from the repository root. The original reference remains unmodified.
"""
from pathlib import Path
from PIL import Image, ImageDraw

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
panel.save(out / "reference_panel.jpg", quality=94, subsampling=0, optimize=True)
for name, cx, cy, radius in (("large_knob", 450, 222, 97), ("small_knob", 166, 389, 47)):
    size = 2 * radius
    image = panel.crop((cx-radius, cy-radius, cx+radius, cy+radius)).convert("RGBA")
    mask = Image.new("L", (size*4, size*4), 0)
    ImageDraw.Draw(mask).ellipse((2, 2, size*4-3, size*4-3), fill=255)
    image.putalpha(mask.resize((size, size), Image.Resampling.LANCZOS))
    image.save(out / (name + ".png"), optimize=True)
