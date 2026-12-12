"""Build an R09 inset case. All dimensions are in assembled millimetres.
Copyright 2026 CyberBrain. SPDX-License-Identifier: CERN-OHL-S-2.0
"""
import argparse
from pathlib import Path
import sys

import manifold3d as mf
import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from build import box, check, plate, read, write


def blank():
    """A rounded exterior with a 14 degree deck. The base sits inside it."""
    points = []
    faces = []
    count = 160
    angle = np.arange(count) * (2 * np.pi / count)

    def arc(a):
        return np.sign(a) * np.abs(a) ** (2 / 3.15)

    # Ease the bottom into the sides. Keep the outside independent of the tray.
    for row, z in enumerate([0, 0.25, 0.6, 1, 1.5, 2, 2.6, 3.4, 4.4, 5.6, 7, 28]):
        inset = 2.1 * max(0, 1 - z / 7) ** 2
        x = 30 + (43 - inset) * arc(np.cos(angle))
        y = 18 + (25.6 - inset) * arc(np.sin(angle))
        points.extend(zip(x, y, np.full(count, z)))
        if row:
            for j in range(count):
                a = (row - 1) * count + j
                b = (row - 1) * count + (j + 1) % count
                faces.extend([(a, b, b + count), (a, b + count, a + count)])
    top = len(points) - count
    for j in range(1, count - 1):
        faces.extend([(0, j + 1, j), (top, top + j, top + j + 1)])
    outer = mf.Manifold(mf.Mesh64(np.array(points, dtype=float),
                                  np.array(faces, dtype=np.uint64)))
    slope = np.radians(14)
    normal = np.array([0, -np.sin(slope), np.cos(slope)])
    plane = 17.6 + normal @ [0, 4.45, -2.297287573]
    return check(outer.trim_by_plane(tuple(-normal), -plane), 'exterior')


def verify(upper, base):
    # Check the seat separately from the intentional friction fits.
    pads = [box(a, 7, 3.2, b, 13.3, 5.2)
            for a, b in [(-6.1, -5.88), (65.88, 66.1)]]
    contact = upper ^ base
    interference = [(contact ^ pad).volume() for pad in pads]
    if any(not 0.49 < v < 0.57 for v in interference):
        raise ValueError('Expected both R09 end ribs. Check alignment and scale.')
    clear = upper - pads[0] - pads[1]
    for dz in np.linspace(0, 10, 101):
        if (clear ^ base.translate((0, 0, -float(dz)))).volume() > 0.001:
            raise ValueError(f'Unexpected collision with the base at offset {dz:g} mm')
    print('Base path clear outside the two ribs. Check physical fit and wall thickness.')


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--body', type=Path, help='Solid exterior, aligned binary STL in mm')
    cli.add_argument('--out', type=Path, default=Path('out'))
    args = cli.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    files = [out / n for n in ('upper.stl', 'base.stl', 'inset.3mf')]
    if out in (HERE, HERE.parent) or any(f.exists() for f in files):
        cli.error('Choose a fresh output directory to protect existing parts.')
    exterior = read(args.body) if args.body else blank()
    if abs(exterior.bounding_box()[2]) > 0.001:
        cli.error('Align the bottom of the solid exterior to Z = 0.')
    base = read(HERE / 'base.stl')
    upper = check(exterior - read(HERE / 'cavity.stl'), 'cut shell')
    verify(upper, base)
    upper = write(upper, files[0])
    files[1].write_bytes((HERE / 'base.stl').read_bytes())
    plate(files[2], [('R09 upper', upper), ('R09 base', base)])


if __name__ == '__main__':
    main()
