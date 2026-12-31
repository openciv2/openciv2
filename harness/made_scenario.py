#!/usr/bin/env python3
"""A made-up scenario with files of its own, for a test's game folder
(CIV2_TEST_SCENARIO=1, tools/native-run.sh; docs/EXTRAS.md, "A scenario's own
pictures, videos and music"): Scenario\\Made\\MADE.SCN, the original's ROME.SCN,
and in its EXTRA_FILES the game's own files changed so that a test sees whose
is shown: the pictures of its libraries and CITY.GIF upside down, each video
another of the game's; its terrain (TERRAIN1.GIF), dotted, and large
Civilopedia pictures (pictures.py).
Made from the player's copy of the game as the test runs: nothing of it is in
the repository.

  harness/made_scenario.py FOLDER
"""
import io, os, shutil, struct, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pictures

LIBRARIES = ('Tiles.dll', 'mk.dll', 'cv.dll', 'pv.dll')
# the scenario's video: the game's it is
VIDEOS = {'VIDEO/WONDER05.AVI': 'VIDEO/WONDER01.AVI', 'VIDEO/COUNCIL0.AVI': 'VIDEO/COUNCIL1.AVI',
          'VIDEO/COUNCIL1.AVI': 'VIDEO/COUNCIL2.AVI', 'VIDEO/COUNCIL2.AVI': 'VIDEO/COUNCIL0.AVI'}


def find(folder, rel):
    """The file rel of folder in any case, or None."""
    for part in rel.split('/'):
        names = {n.lower(): n for n in os.listdir(folder)} if os.path.isdir(folder) else {}
        if part.lower() not in names:
            return None
        folder = os.path.join(folder, names[part.lower()])
    return folder


def gifs(path):
    """{id: bytes}: a library's GIFS resources."""
    b = open(path, 'rb').read()
    u16 = lambda o: struct.unpack_from('<H', b, o)[0]
    u32 = lambda o: struct.unpack_from('<I', b, o)[0]
    pe = u32(0x3c)
    opt, rva = pe + 24, u32(pe + 24 + 96 + 16)
    for i in range(u16(pe + 6)):
        s = opt + u16(pe + 20) + 40 * i
        if u32(s + 12) <= rva < u32(s + 12) + max(u32(s + 8), u32(s + 16)):
            va, raw = u32(s + 12), u32(s + 20)
    base = raw + rva - va

    def entries(d):
        d += base
        return [(u32(d + 16 + 8 * i), u32(d + 20 + 8 * i) & 0x7fffffff) for i in range(u16(d + 12) + u16(d + 14))]
    out = {}
    for name, sub in entries(0):
        if name >> 31:
            o = base + (name & 0x7fffffff)
            if b[o + 2:o + 2 + 2 * u16(o)].decode('utf-16le').upper() == 'GIFS':
                for ident, langs in entries(sub):
                    data = base + entries(langs)[0][1]
                    o = raw + u32(data) - va
                    out[ident] = b[o:o + u32(data + 4)]
    return out


def library(found):
    """A library (no code in it) with the GIFS resources found."""
    ids, n = sorted(found), len(found)
    names = 16 + 8                          # the types: GIFS
    langs = names + 16 + 8 * n              # its ids, then each one's language, then its data's entry
    datas = langs + 24 * n
    text = datas + 16 * n
    at = (text + 2 + 8 + 15) & ~15
    va = 0x1000
    head = struct.pack('<IIHHHH', 0, 0, 0, 0, 1, 0) + struct.pack('<II', text | 1 << 31, names | 1 << 31)
    head += struct.pack('<IIHHHH', 0, 0, 0, 0, 0, n)
    head += b''.join(struct.pack('<II', ident, (langs + 24 * i) | 1 << 31) for i, ident in enumerate(ids))
    head += b''.join(struct.pack('<IIHHHHII', 0, 0, 0, 0, 0, 1, 1033, datas + 16 * i) for i in range(n))
    blob = b''
    for ident in ids:
        head += struct.pack('<IIII', va + at + len(blob), len(found[ident]), 0, 0)
        blob += found[ident] + b'\0' * (-len(found[ident]) % 16)
    rsrc = (head + struct.pack('<H', 4) + 'GIFS'.encode('utf-16le')).ljust(at, b'\0') + blob
    dirs = [(0, 0)] * 16
    dirs[2] = (va, len(rsrc))
    opt = struct.pack('<HBBIIIIIIIIIHHHHHHIIIIHHIIIIII', 0x10b, 0, 0, 0, len(rsrc), 0, 0, 0, 0, 0x10000000, 0x1000, 0x200,
                      4, 0, 0, 0, 4, 0, 0, va + len(rsrc), 0x200, 0, 2, 0, 0, 0, 0, 0, 0, 16)
    opt += b''.join(struct.pack('<II', *d) for d in dirs)
    section = struct.pack('<8sIIIIIIHHI', b'.rsrc', len(rsrc), va, len(rsrc), 0x200, 0, 0, 0, 0, 0x40000040)
    pe = b'PE\0\0' + struct.pack('<HHIIIHH', 0x14c, 1, 0, 0, 0, len(opt), 0x210e) + opt + section
    return (b'MZ'.ljust(0x3c, b'\0') + struct.pack('<I', 0x40) + pe).ljust(0x200, b'\0') + rsrc


def turned(data):
    """A GIF upside down, in the same colours; not interlaced: the game reads none."""
    im = Image.open(io.BytesIO(data))
    out = io.BytesIO()
    im.transpose(Image.Transpose.FLIP_TOP_BOTTOM).save(out, 'GIF', optimize=False, interlace=False)
    return out.getvalue()


def main():
    game = sys.argv[1]
    made = os.path.join(game, 'Scenario', 'Made')
    extra = os.path.join(made, 'EXTRA_FILES')
    os.makedirs(extra, exist_ok=True)
    scn = find(game, 'ROME.SCN')
    if not scn:
        sys.exit('made_scenario.py: no ROME.SCN in ' + game)
    shutil.copyfile(scn, os.path.join(made, 'MADE.SCN'))
    # its terrain: dotted with one of its own colours, where it is terrain
    # (10 to 245: not the frames, the shadows' and the see-through colours)
    im = Image.open(find(game, 'TERRAIN1.GIF'))
    w, px = im.size[0], im.tobytes()
    dot = max(range(10, 246), key=px.count)
    im.putdata([dot if 10 <= c < 246 and (i % w + i // w) % 4 == 0 else c for i, c in enumerate(px)])
    im.save(os.path.join(made, 'TERRAIN1.GIF'), optimize=False, interlace=False)
    for name in LIBRARIES:
        found = gifs(find(game, name))
        with open(os.path.join(extra, name), 'wb') as f:
            f.write(library({ident: turned(data) for ident, data in found.items()}))
    with open(find(game, 'CITY.GIF'), 'rb') as f, open(os.path.join(extra, 'City.gif'), 'wb') as g:
        g.write(turned(f.read()))
    for rel, of in VIDEOS.items():
        source = find(game, of)
        if source:
            os.makedirs(os.path.dirname(os.path.join(extra, rel)), exist_ok=True)
            shutil.copyfile(source, os.path.join(extra, rel))
    heralds = find(game, 'KINGS')
    names = sorted(n for n in os.listdir(heralds) if n.lower().startswith('hrld')) if heralds else []
    if names:
        os.makedirs(os.path.join(extra, 'KINGS'), exist_ok=True)
        for name, of in zip(names, names[1:] + names[:1]):
            shutil.copyfile(os.path.join(heralds, of), os.path.join(extra, 'KINGS', name))
    sys.argv[1] = made
    pictures.main()


if __name__ == '__main__':
    main()
