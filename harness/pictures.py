#!/usr/bin/env python3
"""Made-up large Civilopedia pictures for a test's game folder
(CIV2_TEST_PICTURES=1, tools/native-run.sh; src/game/pedia_pictures.cpp):
the usual two sizes, one too large (shown smaller) and one damaged (the page
as without a picture).

  harness/pictures.py FOLDER
"""
import os, sys
from PIL import Image, ImageDraw

SIZES = {'05tech': (242, 195), '08tech': (178, 200), '32build': (242, 195), '02build': (178, 200), '09build': (600, 480),
         '56wonder': (242, 195), '41wonder': (178, 200), '39unit': (242, 195), '04unit': (178, 200)}


def picture(name, w, h):
    im = Image.new('RGB', (w, h))
    im.putdata([(255 * x // w, 255 * y // h, 160 if (x // 16 + y // 16) % 2 else 60) for y in range(h) for x in range(w)])
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, w - 1, h - 1), outline=(255, 255, 0))
    d.ellipse((w // 4, h // 4, 3 * w // 4, 3 * h // 4), fill=(200, 40 + 20 * (len(name) % 8), 40))
    return im.quantize(256, dither=Image.Dither.NONE)


def main():
    folder = os.path.join(sys.argv[1], 'Pictures')
    os.makedirs(folder, exist_ok=True)
    for name, (w, h) in SIZES.items():
        picture(name, w, h).save(os.path.join(folder, name + '.gif'))
    with open(os.path.join(folder, '32build.gif'), 'rb') as f:
        whole = f.read()
    with open(os.path.join(folder, '10build.gif'), 'wb') as f:
        f.write(whole[:20])


if __name__ == '__main__':
    main()
