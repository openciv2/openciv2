"""An MP3 made for tests (no encoder needed): a steady tone of about 420 Hz,
44100 Hz mono, 128 kbit/s, after an ID3 tag as music files have.

    python3 tests/make_mp3.py OUT.mp3 [SECONDS]
"""
import sys


def frame():
    bits = []

    def put(v, n):
        bits.extend((v >> i) & 1 for i in range(n - 1, -1, -1))
    put(0, 9 + 5 + 4)                       # main data here, no scale factors shared
    for _ in range(2):                      # two granules: 6 pairs of table 1
        put(8, 12); put(6, 9); put(202, 8)  # its bits, pairs, gain
        put(0, 4); put(0, 1)                # no scale factors, a long block
        put(1, 5); put(1, 5); put(1, 5)
        put(0, 4); put(0, 3); put(0, 3)
    for _ in range(2):
        put(0b11111, 5); put(0b01, 2); put(0, 1)    # five pairs of 0, then (+1, 0)
    bits += [0] * (-len(bits) % 8)
    body = bytes(int(''.join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))
    return (b'\xff\xfb\x90\xc0' + body).ljust(417, b'\0')


def mp3(seconds):
    tag = b'\xff\xfb\x90\xc0' * 100          # (what looks like frames in a tag is not played)
    n = len(tag)
    head = b'ID3\x03\0\0' + bytes([n >> 21 & 127, n >> 14 & 127, n >> 7 & 127, n & 127])
    return head + tag + frame() * int(seconds * 44100 / 1152 + 1)


if __name__ == '__main__':
    open(sys.argv[1], 'wb').write(mp3(float(sys.argv[2]) if len(sys.argv) > 2 else 5))
