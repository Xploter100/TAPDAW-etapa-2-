# TAPDAW - por TAPELAB
# Genera Assets/TAPDAW.ico (disco de vinilo) con el mismo diseño que VinylLogo.h.
# Uso:  python tools/make_icon.py      (necesita:  pip install pillow)
import math, os
from PIL import Image, ImageDraw

S = 1024                      # lienzo de trabajo (se reduce para cada tamaño)
WHITE = (244, 245, 249)
DISC = (7, 8, 11)
PANEL = (38, 38, 40)

def layer():
    return Image.new("RGBA", (S, S), (0, 0, 0, 0))

def rgba(c, a):
    return (c[0], c[1], c[2], int(255 * a))

def render():
    margin = S * 0.03
    R = S / 2 - margin
    cx = cy = S / 2
    img = layer()

    # disco
    d = ImageDraw.Draw(img)
    d.ellipse([cx - R, cy - R, cx + R, cy + R], fill=DISC + (255,))

    # borde, surcos
    ov = layer(); o = ImageDraw.Draw(ov)
    o.ellipse([cx - R + 3, cy - R + 3, cx + R - 3, cy + R - 3], outline=rgba(WHITE, .55), width=max(2, int(R * .045)))
    k, rr = 0, R * .42
    while rr < R * .93:
        o.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], outline=rgba(WHITE, .17 if k % 3 == 0 else .08), width=max(2, int(R * .012)))
        rr += R * .055; k += 1
    img = Image.alpha_composite(img, ov)

    # reflejos (arcos fijos)
    for i in range(2):
        sh = layer(); s = ImageDraw.Draw(sh)
        a0 = -0.95 + i * math.pi
        rad = R * .68
        s.arc([cx - rad, cy - rad, cx + rad, cy + rad],
              math.degrees(a0) - 90, math.degrees(a0 + 0.9) - 90,
              fill=rgba(WHITE, .16), width=int(R * .30))
        img = Image.alpha_composite(img, sh)

    # etiqueta, anillo, muesca, agujero
    d = ImageDraw.Draw(img)
    lr = R * .34
    d.ellipse([cx - lr, cy - lr, cx + lr, cy + lr], fill=WHITE + (255,))
    r2 = lr * .74
    d.ellipse([cx - r2, cy - r2, cx + r2, cy + r2], outline=DISC + (255,), width=max(2, int(R * .02)))
    ang = 0.6; nr = lr * .13
    nx, ny = cx + math.cos(ang) * lr * .52, cy + math.sin(ang) * lr * .52
    d.ellipse([nx - nr, ny - nr, nx + nr, ny + nr], fill=DISC + (255,))
    hr = R * .065
    d.ellipse([cx - hr, cy - hr, cx + hr, cy + hr], fill=PANEL + (255,))
    return img

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "..", "Assets")
    os.makedirs(out, exist_ok=True)
    big = render()
    big.resize((512, 512), Image.LANCZOS).save(os.path.join(out, "TAPDAW.png"))
    big.save(os.path.join(out, "TAPDAW.ico"), format="ICO",
             sizes=[(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (24, 24), (16, 16)])
    print("Iconos generados en", os.path.abspath(out))
