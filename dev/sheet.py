"""Contact sheet of screenshots: sheet.py out.png a.png b.png ... (3 columns)"""

import sys
from PIL import Image, ImageDraw

files = sys.argv[2:]
W, H = 420, 240
cols = 3
rows = (len(files) + cols - 1) // cols
sh = Image.new("RGB", (W * cols, H * rows))
for i, f in enumerate(files):
    try:
        im = Image.open(f).convert("RGB").resize((W, H))
    except OSError:
        im = Image.new("RGB", (W, H))
    ImageDraw.Draw(im).text((4, 4), f.split("/")[-1], fill=(255, 255, 0))
    sh.paste(im, ((i % cols) * W, (i // cols) * H))
sh.save(sys.argv[1])
