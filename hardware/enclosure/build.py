"""Build a D39-based two-piece keyboard case in millimetres.
Copyright 2026 CyberBrain. SPDX-License-Identifier: CERN-OHL-S-2.0
"""
import argparse
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import numpy as np
import manifold3d as mf

HERE = Path(__file__).resolve().parent
SEAT = float(np.float32(3.45))  # match binary STL precision
TRI = np.dtype([("normal", "<f4", 3), ("xyz", "<f4", (3, 3)), ("attr", "<u2")])


def box(x, y, z, X, Y, Z):
    return mf.Manifold.cube((X-x, Y-y, Z-z)).translate((x, y, z))


def check(m, name):
    if (m.status() != mf.Error.NoError or m.is_empty() or
            m.volume() <= 0 or len(m.decompose()) != 1):
        raise ValueError(f"{name} must be one closed, outward-facing solid")
    return m


def read(path):
    data = path.read_bytes()
    n = int.from_bytes(data[80:84], "little")
    if not n or len(data) != 84 + n*50:
        raise ValueError(f"Expected binary STL in mm at {path}")
    pts = np.frombuffer(data, offset=84, dtype=TRI)["xyz"].reshape(-1, 3)
    v, f = np.unique(pts, axis=0, return_inverse=True)
    mesh = mf.Mesh64(v.astype(float), f.reshape(-1, 3).astype(np.uint64))
    mesh.merge()
    return check(mf.Manifold(mesh), path.name)


def write(m, path):
    mesh = check(m, path.name).to_mesh64()
    p = mesh.vert_properties[mesh.tri_verts].astype("f4").astype(float)
    normal = np.cross(p[:, 1]-p[:, 0], p[:, 2]-p[:, 0])
    length = np.linalg.norm(normal, axis=1)
    if np.any(length == 0):
        raise ValueError("Degenerate triangles after STL rounding. Clean the exterior.")
    rows = np.zeros(len(p), dtype=TRI)
    rows["xyz"], rows["normal"] = p, normal / length[:, None]
    path.write_bytes(bytes(80) + len(p).to_bytes(4, "little") + rows.tobytes())
    return read(path)


def plate(path, pieces):
    # Store assembly coordinates and move copies onto a generic plate.
    core = 'http://schemas.microsoft.com/3dmanufacturing/core/2015/02'
    xml = [f'<model unit="millimeter" xml:lang="en-US" xmlns="{core}"><resources>']
    items = []
    y0 = 10
    for idx, (label, m) in enumerate(pieces, 1):
        x, y, z, X, Y, Z = m.bounding_box()
        mesh = m.to_mesh64()
        xml.append(f'<object id="{idx}" name="{label}" type="model"><mesh><vertices>')
        xml.extend(f'<vertex x="{a:.10g}" y="{b:.10g}" z="{c:.10g}"/>'
                   for a, b, c in mesh.vert_properties)
        xml.append('</vertices><triangles>')
        xml.extend(f'<triangle v1="{a}" v2="{b}" v3="{c}"/>'
                   for a, b, c in mesh.tri_verts)
        xml.append('</triangles></mesh></object>')
        pose = f'1 0 0 0 1 0 0 0 1 {10-x} {y0-y} {-z}'
        items.append(f'<item objectid="{idx}" transform="{pose}"/>')
        y0 += Y-y+10
    with ZipFile(path, 'w', ZIP_DEFLATED) as zf:
        zf.writestr('[Content_Types].xml',
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>')
        zf.writestr('_rels/.rels',
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
        zf.writestr('3D/3dmodel.model', ''.join(xml + ['</resources><build>'] + items + ['</build></model>']))


def build(square=False, body=None):
    base = read(HERE / 'base.stl')
    cutter = read(HERE / 'cavity.stl')
    front = -47.5 if square else -9.5
    stock = box(-8, front, SEAT, 68, 28.5, 26)
    a = np.radians(14)
    normal = np.array([0, -np.sin(a), np.cos(a)])
    height = 17.6 + normal @ [0, 4.45, -2.297287573]
    upper = stock.trim_by_plane(tuple(-normal), -height)
    if square:
        # Grow toward the user. Leave the USB wall in its original position.
        upper += box(-8, front, SEAT, 68, 0, 12.3)
        base += box(-8, front, 0, 68, -8.5, SEAT)
    if body is not None:
        # Add only external material. Preserve the entire original frame,
        # the through opening, underside reliefs and rear cable approach.
        _, _, z, _, _, Z = body.bounding_box()
        if z < -0.001 or Z <= SEAT:
            raise ValueError('Align the body with its foot at Z=0 and top above the seam')
        outside = body - box(-7.9, front+.1, -1, 67.9, 28.4, Z+1)
        outside -= box(10, 28.35, -1, 31, max(30, body.bounding_box()[4]+1), Z+1)
        top, bottom = outside.split_by_plane((0, 0, 1), SEAT)
        upper += top
        base += bottom.trim_by_plane((0, 0, 1), 0)
    return upper - cutter, base


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--body', type=Path, help='Aligned, watertight exterior binary STL')
    cli.add_argument('--out', type=Path, default=Path('out'))
    args = cli.parse_args()
    out = args.out.resolve()
    if out == HERE:
        cli.error('Choose a separate build folder to protect the masters')
    out.mkdir(parents=True, exist_ok=True)
    for name in (['custom'] if args.body else ['compact', 'square']):
        upper, base = build(name == 'square', read(args.body) if args.body else None)
        upper = write(upper, out / (name+'-upper.stl'))
        base = write(base, out / (name+'-base.stl'))
        plate(out / (name+'.3mf'), [('Upper', upper), ('Base', base)])
        print(name, 'upper and base volumes in mm^3', round(upper.volume()), round(base.volume()))


if __name__ == '__main__':
    main()
