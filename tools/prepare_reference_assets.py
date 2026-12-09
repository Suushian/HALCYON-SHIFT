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
out = root / "plugin/assets"
out.mkdir(parents=True, exist_ok=True)
panel.save(out / "reference-panel.jpg", quality=94, subsampling=0, optimize=True)
for name, cx, cy, radius in (("large-knob", 450, 222, 97), ("small-knob", 166, 389, 47)):
    size = 2 * radius
    image = panel.crop((cx-radius, cy-radius, cx+radius, cy+radius)).convert("RGBA")
    mask = Image.new("L", (size*4, size*4), 0)
    ImageDraw.Draw(mask).ellipse((2, 2, size*4-3, size*4-3), fill=255)
    image.putalpha(mask.resize((size, size), Image.Resampling.LANCZOS))
    image.save(out / (name + ".png"), optimize=True)
