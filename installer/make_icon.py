"""Draws the Voice Lab icon (petrol tile with a white microphone) into voicelab.ico.

Run: python installer/make_icon.py   (needs Pillow)
"""
from pathlib import Path

from PIL import Image, ImageDraw

ACCENT_TOP = (28, 128, 150)
ACCENT_BOTTOM = (14, 88, 106)
WHITE = (255, 255, 255, 255)


def tile(size: int) -> Image.Image:
    k = 4  # supersampling
    n = size * k
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    # vertical gradient clipped by a rounded square
    grad = Image.new("RGBA", (n, n))
    gd = ImageDraw.Draw(grad)
    for y in range(n):
        t = y / max(1, n - 1)
        c = tuple(round(a + (b - a) * t) for a, b in zip(ACCENT_TOP, ACCENT_BOTTOM))
        gd.line([(0, y), (n, y)], fill=c + (255,))
    mask = Image.new("L", (n, n), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, n - 1, n - 1], radius=int(n * 0.24), fill=255)
    img.paste(grad, (0, 0), mask)

    d = ImageDraw.Draw(img)
    s = n / 256
    w = max(1, int(14 * s))
    # capsule
    d.rounded_rectangle([102 * s, 50 * s, 154 * s, 146 * s], radius=26 * s, fill=WHITE)
    # holder arc
    d.arc([76 * s, 82 * s, 180 * s, 178 * s], start=0, end=180, fill=WHITE, width=w)
    # stem and base
    d.line([(128 * s, 178 * s), (128 * s, 204 * s)], fill=WHITE, width=w)
    d.rounded_rectangle([96 * s, 198 * s, 160 * s, 198 * s + w], radius=w / 2, fill=WHITE)
    return img.resize((size, size), Image.LANCZOS)


def main() -> None:
    out = Path(__file__).with_name("voicelab.ico")
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    big = tile(256)
    big.save(out, sizes=[(s, s) for s in sizes], append_images=[tile(s) for s in sizes[:-1]])
    tile(512).save(out.with_name("voicelab_preview.png"))
    print(out)


if __name__ == "__main__":
    main()
