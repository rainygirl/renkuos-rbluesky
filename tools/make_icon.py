#!/usr/bin/env python3
"""Write the vector_icon resource of RBluesky.rdef.

Same design as R Twitter's icon: a thin isometric box with the logo printed
on its lid. The butterfly outline comes from src/Icons.h (kLogomark,
social-app's Logomark.tsx, viewBox 61x54), sampled into a polygon and
projected onto the lid.
"""
import io
import os
import re


def tokens(path):
    return re.findall(r"[A-Za-z]|[-+]?(?:\d*\.\d+|\d+\.?)(?:[eE][-+]?\d+)?", path)


def sample_path(path, steps=6):
    toks = tokens(path)
    i = 0
    x = y = 0.0
    start = (0.0, 0.0)
    last_control = None
    command = None
    points = []

    def num():
        nonlocal i
        value = float(toks[i])
        i += 1
        return value

    def cubic(x0, y0, x1, y1, x2, y2, x3, y3):
        for s in range(1, steps + 1):
            t = s / float(steps)
            u = 1 - t
            points.append((u ** 3 * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2
                           + t ** 3 * x3,
                           u ** 3 * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2
                           + t ** 3 * y3))

    while i < len(toks):
        if toks[i].isalpha():
            command = toks[i]
            i += 1
            if command in "Zz":
                x, y = start
                last_control = None
                continue
        rel = command.islower()
        c = command.upper()
        bx, by = (x, y) if rel else (0.0, 0.0)
        if c == "M":
            x, y = bx + num(), by + num()
            start = (x, y)
            points.append(start)
            command = "l" if rel else "L"
            last_control = None
        elif c == "L":
            x, y = bx + num(), by + num()
            points.append((x, y))
            last_control = None
        elif c == "H":
            x = (x if rel else 0) + num()
            points.append((x, y))
            last_control = None
        elif c == "V":
            y = (y if rel else 0) + num()
            points.append((x, y))
            last_control = None
        elif c in "CS":
            if c == "C":
                x1, y1 = bx + num(), by + num()
            else:
                x1, y1 = ((2 * x - last_control[0], 2 * y - last_control[1])
                          if last_control else (x, y))
            x2, y2 = bx + num(), by + num()
            x3, y3 = bx + num(), by + num()
            cubic(x, y, x1, y1, x2, y2, x3, y3)
            last_control = (x2, y2)
            x, y = x3, y3
        else:
            raise SystemExit("unsupported SVG command " + command)
    return points


def coord(value):
    # Two-byte HVIF coordinate: ((b0 & 0x7f) << 8 | b1) / 102 - 128.
    encoded = int(round((value + 128.0) * 102))
    return bytes([0x80 | (encoded >> 8), encoded & 0xFF])


def polygon(points):
    unique = []
    for p in points:
        if (not unique or abs(unique[-1][0] - p[0]) > 0.05
                or abs(unique[-1][1] - p[1]) > 0.05):
            unique.append(p)
    if len(unique) > 255:
        raise SystemExit("too many points: %d" % len(unique))
    data = bytearray([0x02 | 0x08, len(unique)])   # closed, no curves
    for px, py in unique:
        data += coord(px) + coord(py)
    return data


def butterfly(here):
    icons = io.open(os.path.join(here, "src", "Icons.h"), encoding="utf-8").read()
    logo = re.search(r'kLogomark =\s*"([^"]*)"', icons).group(1)
    projected = []
    # Inset on the lid, then the same isometric projection as R Twitter's box.
    # The butterfly is wider than tall, so keep its aspect inside the square.
    for px, py in sample_path(logo):
        u = 0.18 + (px / 61.0) * 0.64
        v = 0.18 + ((py + 3.5) / 61.0) * 0.64
        projected.append((32.0 + 26.0 * u - 26.0 * v, 9.0 + 13.0 * u + 13.0 * v))
    return projected


def build(here):
    styles = [
        (224, 235, 242, 255),  # bright top
        (112, 153, 181, 255),  # left side
        (62, 103, 132, 255),   # right side
        (17, 133, 254, 255),   # Bluesky butterfly #1185FE
        (38, 66, 84, 255),     # lower rim shadow
    ]
    far, right, near, left = (32, 9), (58, 22), (32, 35), (6, 22)
    depth = 7
    shapes = [
        (4, [(7, 24), (32, 37), (57, 24), (57, 31), (32, 44), (7, 31)]),
        (1, [left, near, (32, near[1] + depth), (left[0], left[1] + depth)]),
        (2, [right, near, (32, near[1] + depth), (right[0], right[1] + depth)]),
        (0, [far, right, near, left]),
        (3, butterfly(here)),
    ]

    data = bytearray(b"ncif")
    data.append(len(styles))
    for color in styles:
        data.append(1)
        data += bytes(color)
    data.append(len(shapes))
    for _, points in shapes:
        data += polygon(points)
    data.append(len(shapes))
    for index, (style, _) in enumerate(shapes):
        data += bytes([0x0A, style, 1, index, 0])
    return bytes(data)


def main():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    path = os.path.join(here, "RBluesky.rdef")
    text = io.open(path, encoding="utf-8").read()
    data = build(here)
    value = "".join("%02X" % b for b in data)
    block = "resource vector_icon {\n" + "".join(
        '\t$"%s"\n' % value[i:i + 64] for i in range(0, len(value), 64)) + "};\n"
    text = re.sub(r"resource vector_icon \{.*?\};\n", lambda _: block, text,
                  flags=re.S)
    io.open(path, "w", encoding="utf-8").write(text)
    # The same bytes as a file, for the BEOS:ICON attribute the Makefile writes.
    assets = os.path.join(here, "assets")
    if not os.path.isdir(assets):
        os.makedirs(assets)
    with open(os.path.join(assets, "RBluesky.hvif"), "wb") as f:
        f.write(data)
    print("RBluesky.rdef, assets/RBluesky.hvif: wrote %d-byte HVIF" % len(data))


if __name__ == "__main__":
    main()
