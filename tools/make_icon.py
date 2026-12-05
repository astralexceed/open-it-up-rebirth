# The icon of Open It UP Rebirth: "RB" in black block letters with a purple outline and a
# white one around it, on rgb(41, 93, 210) that fades to black by the middle (the style of the
# other games' icons). Own artwork.
# Run from assets/icons: python3 ../../tools/make_icon.py
import struct, io
from PIL import Image, ImageDraw
BLUE = (41, 93, 210)
BLACK = (0, 0, 0)
PURPLE = (150, 60, 230)
WHITE = (255, 255, 255)
OUT = 14          # Width of the purple outline, in units of the 1000 x 1000 icon.
OUT2 = 10         # Width of the white outline around it (both, 24 as the other icons' one).
TOP = 260         # Letters of 230 x 480 with strokes of 70, 85 apart.
def at(x0, pts): return [(x0 + x, TOP + y) for x, y in pts]
# Each letter: its outer contour and its holes.
LETTERS = [
    (at(227, [(0,0),(230,0),(230,230),(195,265),(230,300),(230,480),(160,480),(160,300),(70,300),(70,480),(0,480)]),
     [at(227, [(70,70),(160,70),(160,170),(70,170)])]),
    (at(542, [(0,0),(195,0),(230,35),(230,205),(195,240),(230,275),(230,445),(195,480),(0,480)]),
     [at(542, [(70,70),(160,70),(160,170),(70,170)]), at(542, [(70,310),(160,310),(160,410),(70,410)])]),
]
def hexc(c): return '#%02x%02x%02x' % c
def path(poly): return 'M' + ' L'.join('%d,%d' % p for p in poly) + ' Z'
def svg():
    d = lambda outer, holes: ' '.join(path(p) for p in [outer] + holes)
    letters = ''.join('<path d="%s" fill="%s" fill-rule="evenodd" stroke="%s" stroke-width="%d" stroke-linejoin="miter"/>'
                      % (d(outer, holes), hexc(WHITE), hexc(WHITE), 2 * (OUT + OUT2)) for outer, holes in LETTERS)
    letters += ''.join('<path d="%s" fill="%s" fill-rule="evenodd" stroke="%s" stroke-width="%d" stroke-linejoin="miter" paint-order="stroke"/>'
                       % (d(outer, holes), hexc(BLACK), hexc(PURPLE), 2 * OUT) for outer, holes in LETTERS)
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 1000">'
            '<defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1">'
            '<stop offset="0" stop-color="%s"/><stop offset="0.5" stop-color="%s"/></linearGradient></defs>' % (hexc(BLUE), hexc(BLACK)) +
            '<rect width="1000" height="1000" rx="140" fill="url(#g)"/>' + letters + '</svg>')
def letter_mask(big, k, dx=0, dy=0):
    m = Image.new('L', (big, big), 0); d = ImageDraw.Draw(m)
    for outer, holes in LETTERS:
        d.polygon([(x * k + dx, y * k + dy) for x, y in outer], fill=255)
        for h in holes: d.polygon([(x * k + dx, y * k + dy) for x, y in h], fill=0)
    return m
def render(size):
    s = 4; big = size * s; k = big / 1000
    mask = Image.new('L', (big, big), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0,0,big-1,big-1), radius=int(140*k), fill=255)
    bg = Image.new('RGBA', (big, big), BLACK + (255,)); dg = ImageDraw.Draw(bg)
    half = big // 2
    for y in range(half):
        f = y / half
        dg.line((0, y, big, y), fill=tuple(round(c * (1 - f)) for c in BLUE) + (255,))
    im = Image.new('RGBA', (big, big), (0,0,0,0)); im.paste(bg, (0,0), mask)
    # The outlines: the letters grown by OUT + OUT2 (white) and by OUT (purple), a square's
    # worth for square corners.
    def grown(width):
        g = Image.new('L', (big, big), 0); r = width * k; steps = 8
        for i in range(-steps, steps + 1):
            for j in range(-steps, steps + 1):
                g.paste(255, (0, 0), letter_mask(big, k, r * i / steps, r * j / steps))
        return g
    im.paste(Image.new('RGBA', (big, big), WHITE + (255,)), (0, 0), grown(OUT + OUT2))
    im.paste(Image.new('RGBA', (big, big), PURPLE + (255,)), (0, 0), grown(OUT))
    im.paste(Image.new('RGBA', (big, big), BLACK + (255,)), (0, 0), letter_mask(big, k))
    return im.resize((size,size), Image.LANCZOS)
cache = {}
def png(size):
    if size not in cache:
        b = io.BytesIO(); render(size).save(b, 'PNG'); cache[size] = b.getvalue()
    return cache[size]
open('icon.svg','w').write(svg())
open('icon.png','wb').write(png(1024))
# .ico with PNGs inside, 6 sizes
sizes = [16,32,48,64,128,256]; data = [png(z) for z in sizes]
out = struct.pack('<HHH',0,1,len(sizes)); off = 6 + 16*len(sizes)
for z,b in zip(sizes,data):
    out += struct.pack('<BBBBHHII', z%256, z%256, 0, 0, 1, 32, len(b), off); off += len(b)
open('icon.ico','wb').write(out + b''.join(data))
# .icns with PNGs inside
ents = [(b'icp4',16),(b'icp5',32),(b'icp6',64),(b'ic07',128),(b'ic08',256),(b'ic09',512),(b'ic10',1024),
        (b'ic11',32),(b'ic12',64),(b'ic13',256),(b'ic14',512)]
body = b''.join(t + struct.pack('>I', 8+len(p)) + p for t,p in ((t,png(z)) for t,z in ents))
open('icon.icns','wb').write(b'icns' + struct.pack('>I', 8+len(body)) + body)
print(svg())
