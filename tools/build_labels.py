"""Draws the original packaging art. One 512x512 tile per product, 8 per row, in catalogue order.
Left 384 px of a tile is the front of the pack, right 128 px is the side."""
import math, random, re, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter

SRC, OUT = sys.argv[1], sys.argv[2]
F = "C:/Windows/Fonts/"
S = 2  # supersample

def font(name, size): return ImageFont.truetype(F + name, int(size * S))
FACES = ["trebucbd.ttf", "georgiab.ttf", "segoeuib.ttf", "bahnschrift.ttf"]

rows = re.findall(r'\{"([^"]+)", "([^"]+)", (\d), Fix::(\w+), Shape::(\w+), \{[^}]*\}, \d+, \d+, \d+, \d+, \d+, \d+, 0x([0-9A-F]{6})\}', open(SRC, encoding="utf8").read())
CREAM, NAVY = (250, 242, 224), (28, 46, 66)

def mix(a, b, t): return tuple(int(x + (y - x) * t) for x, y in zip(a, b))
def lum(c): return (.3 * c[0] + .59 * c[1] + .11 * c[2]) / 255

def fit_text(d, text, box, face, fill, stroke=None, sw=0, maxsize=90):
    x0, y0, x1, y1 = [v * S for v in box]
    size = maxsize
    while size > 8:
        f = font(face, size)
        words, lines = text.split(), [""]
        for w in words:
            t = (lines[-1] + " " + w).strip()
            if d.textlength(t, font=f) <= x1 - x0 or not lines[-1]: lines[-1] = t
            else: lines.append(w)
        h = sum(f.getmetrics()) * .92
        if len(lines) * h <= y1 - y0 and all(d.textlength(l, font=f) <= x1 - x0 for l in lines): break
        size -= 2
    y = (y0 + y1) / 2 - len(lines) * h / 2
    for l in lines:
        d.text(((x0 + x1) / 2, y + h / 2), l, font=f, fill=fill, anchor="mm", stroke_width=sw * S, stroke_fill=stroke)
        y += h

def P(*pts): return [(x * S, y * S) for x, y in pts]
def disc(d, x, y, r, c, ry=None): ry = ry or r; d.ellipse([(x - r) * S, (y - ry) * S, (x + r) * S, (y + ry) * S], fill=c)
def blob(d, x, y, r, c, n=7, seed=1):
    g = random.Random(seed); d.polygon(P(*[(x + math.cos(i / n * 6.283) * r * g.uniform(.85, 1.1), y + math.sin(i / n * 6.283) * r * g.uniform(.85, 1.1)) for i in range(n)]), fill=c)

def emblem(d, name, cx, cy, r, main):
    """A small drawn picture of what is inside."""
    dark, light = mix(main, NAVY, .45), mix(main, (255, 255, 255), .55)
    n = name.lower()
    if any(k in n for k in ("oats", "flour")):
        for a in (-24, 0, 24):
            sx = cx + a * 1.5
            d.line(P((sx, cy + r * .8), (cx + a * 2.6, cy - r * .7)), fill=(176, 125, 48), width=5 * S)
            for k in range(6):
                t = k / 6; px, py = sx + (cx + a * 2.6 - sx) * (.35 + t * .7), cy + r * .8 - r * 1.5 * (.35 + t * .7)
                for s in (-1, 1): disc(d, px + s * 9, py, 8, (232, 182, 84), 12)
    elif "hoops" in n:
        g = random.Random(4)
        for _ in range(16):
            x, y = cx + g.uniform(-r, r) * .85, cy + g.uniform(-.2, .8) * r
            disc(d, x, y, 17, (214, 150, 58)); disc(d, x, y, 6, (120, 76, 30))
        d.pieslice([(cx - r) * S, (cy - r * .1) * S, (cx + r) * S, (cy + r * 1.3) * S], 0, 180, fill=CREAM)
    elif "pasta" in n:
        for i, (x, y) in enumerate([(-40, 10), (35, -5), (0, 45), (-5, -40), (55, 45), (-60, 55)]):
            d.pieslice([(cx + x - 32) * S, (cy + y - 28) * S, (cx + x + 32) * S, (cy + y + 28) * S], 180 + i * 20, 380 + i * 20, fill=(244, 206, 120))
            for k in range(5): d.arc([(cx + x - 32 + k * 5) * S, (cy + y - 28 + k * 5) * S, (cx + x + 32 - k * 5) * S, (cy + y + 28 - k * 5) * S], 190 + i * 20, 370 + i * 20, fill=(206, 158, 70), width=2 * S)
    elif "rice" in n:
        disc(d, cx, cy - 5, 46, (255, 214, 120)); d.rectangle(P((cx - 14, cy - 66), (cx + 14, cy - 50)), fill=NAVY); d.rectangle(P((cx - 22, cy + 38), (cx + 22, cy + 52)), fill=NAVY)
        for k in (-1, 0, 1): d.line(P((cx + k * 22, cy - 46), (cx + k * 26, cy + 36)), fill=NAVY, width=4 * S)
    elif "beans" in n:
        g = random.Random(2)
        for _ in range(16): x, y = cx + g.uniform(-r, r) * .8, cy + g.uniform(-.7, .8) * r; disc(d, x, y, 18, (196, 92, 40), 12); disc(d, x - 4, y - 3, 6, (228, 140, 80), 3)
    elif "tomato" in n:
        disc(d, cx - 26, cy + 8, 46, (206, 44, 38), 42); disc(d, cx + 36, cy + 20, 38, (226, 66, 48), 34); blob(d, cx - 26, cy - 30, 20, (74, 132, 62), 9, 3); blob(d, cx + 36, cy - 10, 15, (74, 132, 62), 9, 5)
    elif any(k in n for k in ("cola", "fizz", "water")):
        for k in range(3):
            y = cy - 30 + k * 34
            d.line(P(*[(cx - r + i * 6, y + math.sin(i * .55 + k) * 12) for i in range(int(r / 3))]), fill=light if k % 2 else CREAM, width=12 * S, joint="curve")
        for x, y, q in ((-30, -52, 9), (22, -62, 6), (48, -44, 11)): d.ellipse([(cx + x - q) * S, (cy + y - q) * S, (cx + x + q) * S, (cy + y + q) * S], outline=CREAM, width=3 * S)
    elif any(k in n for k in ("milk", "yoghurt", "cream")):
        disc(d, cx, cy, 56, CREAM); disc(d, cx + 22, cy - 14, 48, main); [disc(d, cx + x, cy + y, q, CREAM) for x, y, q in ((40, -20, 5), (58, 14, 4), (28, 24, 3))]
        d.pieslice([(cx - r) * S, (cy + 20) * S, (cx + r) * S, (cy + 120) * S], 180, 360, fill=CREAM)
    elif "butter" in n and "biscuit" not in n: d.polygon(P((cx - 60, cy + 30), (cx - 40, cy - 20), (cx + 66, cy - 20), (cx + 50, cy + 30)), fill=(255, 226, 130)); d.polygon(P((cx - 40, cy - 20), (cx + 66, cy - 20), (cx + 50, cy - 34), (cx - 26, cy - 34)), fill=(255, 240, 180))
    elif "cheddar" in n: d.polygon(P((cx - 66, cy + 36), (cx + 66, cy + 36), (cx + 66, cy - 6), (cx - 30, cy - 40), (cx - 66, cy - 2)), fill=(250, 190, 70)); [disc(d, cx + x, cy + y, q, (214, 146, 40)) for x, y, q in ((-30, 12, 9), (20, 18, 12), (44, 2, 6))]
    elif "eggs" in n: [disc(d, cx + x, cy + 8, 26, c, 34) for x, c in ((-48, (226, 184, 142)), (0, (246, 222, 190)), (48, (214, 160, 118)))]
    elif "juice" in n: disc(d, cx, cy, 58, (240, 130, 30)); disc(d, cx, cy, 50, (255, 190, 90)); [d.line(P((cx, cy), (cx + math.cos(a * .785) * 50, cy + math.sin(a * .785) * 50)), fill=(240, 130, 30), width=4 * S) for a in range(8)]
    elif "coffee" in n: disc(d, cx, cy, 44, (108, 66, 38), 58); d.arc([(cx - 30) * S, (cy - 58) * S, (cx + 30) * S, (cy + 58) * S], 60, 300, fill=(52, 30, 18), width=7 * S)
    elif "tea" in n: [d.polygon(P((cx, cy + 50), (cx + s * 50, cy - 6), (cx + s * 30, cy - 50), (cx + s * 4, cy - 10)), fill=c) for s, c in ((-1, (112, 164, 92)), (1, (150, 196, 116)))]
    elif "honey" in n: [d.regular_polygon(((cx + x) * S, (cy + y) * S, 28 * S), 6, fill=c) for x, y, c in ((-26, -26, (255, 206, 84)), (26, -26, (240, 176, 40)), (0, 20, (255, 220, 120)), (52, 20, (232, 160, 30)), (-52, 20, (240, 176, 40)))]
    elif any(k in n for k in ("jam", "gums")): [disc(d, cx + x, cy + y, 17, c) for x, y, c in ((-30, -20, (130, 40, 90)), (0, -30, (170, 54, 110)), (30, -18, (120, 36, 84)), (-16, 6, (180, 66, 120)), (16, 8, (140, 44, 96)), (0, 34, (170, 54, 110)))]
    elif "oil" in n: [d.pieslice([(cx - 60) * S, (cy - 60) * S, (cx + 60) * S, (cy + 60) * S], a, a + 14, fill=(255, 208, 60)) for a in range(0, 360, 24)]; disc(d, cx, cy, 26, (96, 60, 30))
    elif "crisps" in n: [d.ellipse([(cx + x - 40) * S, (cy + y - 24) * S, (cx + x + 40) * S, (cy + y + 24) * S], fill=c, outline=(206, 150, 50), width=3 * S) for x, y, c in ((-30, -20, (248, 206, 104)), (34, -8, (255, 222, 130)), (-6, 26, (244, 194, 88)))]
    elif "biscuit" in n: [(d.rounded_rectangle([(cx + x - 34) * S, (cy - 34) * S, (cx + x + 34) * S, (cy + 34) * S], 8 * S, fill=(226, 172, 96)), [disc(d, cx + x + i * 18, cy + j * 18, 3, (170, 116, 54)) for i in (-1, 0, 1) for j in (-1, 0, 1)]) for x in (-42, 42)]
    elif "caramel" in n: [d.rounded_rectangle([(cx + x - 30) * S, (cy - 26) * S, (cx + x + 26) * S, (cy + 26) * S], 5 * S, fill=c) for x, c in ((-34, (120, 72, 34)), (32, (206, 132, 56)))]
    elif "fish" in n and "pie" not in n: d.ellipse(P((cx - 60, cy - 28), (cx + 36, cy + 28)), fill=CREAM); d.polygon(P((cx + 26, cy), (cx + 66, cy - 30), (cx + 66, cy + 30)), fill=CREAM); disc(d, cx - 38, cy - 6, 6, NAVY)
    elif "pie" in n: d.pieslice(P((cx - 64, cy - 50), (cx + 64, cy + 60)), 180, 360, fill=(230, 176, 96)); d.rectangle(P((cx - 64, cy + 4), (cx + 64, cy + 26)), fill=(196, 136, 62)); [d.line(P((cx + x, cy - 30), (cx + x * .7, cy - 6)), fill=(170, 110, 44), width=5 * S) for x in (-26, 0, 26)]
    elif "peas" in n: d.ellipse(P((cx - 72, cy - 26), (cx + 72, cy + 30)), fill=(66, 128, 54)); [disc(d, cx + x, cy, 17, (150, 206, 92)) for x in (-44, -15, 15, 44)]
    elif "soap" in n: [d.ellipse([(cx + x - q) * S, (cy + y - q) * S, (cx + x + q) * S, (cy + y + q) * S], fill=light, outline=CREAM, width=4 * S) for x, y, q in ((-26, 12, 34), (26, -18, 26), (36, 30, 18), (-10, -42, 14))]
    elif "towel" in n: d.rectangle(P((cx - 34, cy - 46), (cx + 34, cy + 46)), fill=(150, 184, 206)); disc(d, cx, cy - 46, 34, (196, 216, 228), 12); disc(d, cx, cy - 46, 12, (150, 120, 90), 5)
    elif "wash" in n: [d.line(P((cx, cy), (cx + math.cos(a * .785) * (62 if a % 2 else 40), cy + math.sin(a * .785) * (62 if a % 2 else 40))), fill=CREAM, width=14 * S) for a in range(8)]; disc(d, cx, cy, 24, (255, 214, 80))
    elif "candle" in n: d.rectangle(P((cx - 22, cy - 12), (cx + 22, cy + 52)), fill=CREAM); d.polygon(P((cx, cy - 62), (cx + 16, cy - 28), (cx, cy - 14), (cx - 16, cy - 28)), fill=(250, 170, 50))
    else: disc(d, cx, cy, 40, light)

def tile(i, name, brand, shape, rgb):
    main = tuple(int(rgb[k:k + 2], 16) for k in (0, 2, 4)); g = random.Random(i * 7 + 3)
    im = Image.new("RGB", (512 * S, 512 * S), main); d = ImageDraw.Draw(im)
    dark, pale = mix(main, NAVY, .5), mix(main, (255, 255, 255), .82)
    if shape in ("Round", "Leafy"):  # loose produce: just skin with speckle and a lighter shoulder
        for y in range(512 * S): d.line([(0, y), (512 * S, y)], fill=mix(mix(main, (255, 240, 200), .18), mix(main, (40, 20, 10), .25), y / (512 * S)))
        for _ in range(900): x, y, q = g.uniform(0, 512), g.uniform(0, 512), g.uniform(.6, 2.6); disc(d, x, y, q, mix(main, (255, 245, 210) if g.random() < .6 else (70, 40, 20), g.uniform(.15, .4)))
        if shape == "Leafy":
            for k in range(26): a = k / 26 * 512; d.line(P((a, 512), (a + g.uniform(-40, 40), 0)), fill=mix(main, (240, 250, 200), .45), width=int(g.uniform(2, 6) * S))
        return im.resize((512, 512), Image.LANCZOS)
    style = i % 5
    ink = CREAM if lum(main) < .62 else NAVY
    if style == 0:  # rising sun rays
        for a in range(0, 180, 15): d.pieslice([(192 - 460) * S, (330 - 460) * S, (192 + 460) * S, (330 + 460) * S], 180 + a, 187.5 + a, fill=mix(main, (255, 255, 255), .13))
    elif style == 1:  # rope stripes
        for k in range(-10, 30): d.polygon(P((k * 34, 0), (k * 34 + 14, 0), (k * 34 - 186, 512), (k * 34 - 200, 512)), fill=mix(main, dark, .22))
    elif style == 2:  # scalloped waves
        for r in range(6):
            for k in range(-1, 9): disc(d, k * 52 + (r % 2) * 26, 512 - r * 26, 30, mix(main, dark, .18 + .06 * (r % 2)), 30); disc(d, k * 52 + (r % 2) * 26, 516 - r * 26, 20, mix(main, dark, .05), 20)
    elif style == 3: d.rectangle(P((0, 250), (384, 512)), fill=pale); d.line(P((0, 250), (384, 250)), fill=dark, width=8 * S)
    else:
        for x in range(12, 384, 32):
            for y in range(12, 512, 32): disc(d, x + (y // 32 % 2) * 16, y, 4, mix(main, (255, 255, 255), .22))
    d.rectangle(P((384, 0), (512, 512)), fill=mix(main, dark, .25))  # side panel
    disc(d, 192, 322, 108, dark); disc(d, 192, 322, 100, mix(pale, main, .12)); emblem(d, name, 192, 322, 78, main)
    face = FACES[(i * 3) % 4]
    d.rounded_rectangle(P((22, 34), (362, 122)), 16 * S, fill=dark if style != 3 else NAVY)
    fit_text(d, brand.upper(), (34, 38, 350, 118), face, CREAM, maxsize=64)
    fit_text(d, name, (24, 128, 360, 212), FACES[(i * 3 + 1) % 4], ink, maxsize=44)
    fit_text(d, "Net 1 litre" if shape in ("Bottle", "Carton") else ["Net 400 g", "Quayside made", "Good and fresh", "Packed by hand", "Small batch"][i % 5], (60, 446, 324, 488), "trebucbd.ttf", NAVY if style == 3 else ink, maxsize=24)
    # side: brand, a contents table and a made-up barcode
    side = Image.new("RGB", (460 * S, 100 * S), mix(main, dark, .25)); sd = ImageDraw.Draw(side); fit_text(sd, brand + "  " + name, (6, 6, 454, 94), face, CREAM, maxsize=40)
    im.paste(side.rotate(90, expand=True).resize((62 * S, 270 * S), Image.LANCZOS), (417 * S, 16 * S))
    d.rectangle(P((398, 300), (498, 408)), fill=CREAM)
    for k in range(7): d.line(P((404, 314 + k * 14), (404 + g.randint(40, 86), 314 + k * 14)), fill=NAVY, width=3 * S)
    d.rectangle(P((398, 424), (498, 492)), fill=(255, 255, 255)); x = 404
    while x < 490: w = g.choice((2, 3, 5)); d.rectangle(P((x, 430), (x + w - 1, 486)), fill=(20, 20, 20)); x += w + g.choice((2, 3, 4))
    return im.resize((512, 512), Image.LANCZOS)

assert len(rows) == 39, f"parsed {len(rows)} products"
from concurrent.futures import ThreadPoolExecutor
with ThreadPoolExecutor(8) as ex: tiles = list(ex.map(lambda a: tile(a[0], a[1][0], a[1][1], a[1][4], a[1][5]), enumerate(rows)))
sheet = Image.new("RGB", (4096, 2560), CREAM)
for i, t in enumerate(tiles): sheet.paste(t, (i % 8 * 512, i // 8 * 512))
sheet.save(OUT); sheet.resize((1600, 1000), Image.LANCZOS).save(sys.argv[3]); print("labels", len(tiles))
