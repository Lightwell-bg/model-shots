"""Generate asymmetric test models for Model Shots render checks (stdlib only).

Geometry is defined in a Z-up frame where the model front faces -Y and the
viewer's right side (R = U x F) is +X:

  base   x 0..60, y 0..20 + x 0..30, y 20..30, z 0..10   L-shaped slab
  pole   x 56..60, y 0..4, z 0..80   front-right vertical control pole (tallest)
  tower  x 0..20, y 15..30, z 0..30  back-left block

Expected silhouettes: front view -> pole on the right, tower on the left;
side (right) view -> pole on the left, tower on the right.

Outputs (into the given directory):
  asym_zup.stl        binary STL, Z up, front -Y
  asym_yup.obj        OBJ, Y up, front +Z (mapped (x, y, z) -> (x, z, -y))
  asym_colors.ply     ASCII PLY, Z up, per-vertex colours (blue base, red pole, green tower)
  asym_colors.obj/.mtl  OBJ + MTL, Y up, Kd per box
  asym_colors.gltf    glTF 2.0, Y up, material per box
  asym_colors.3mf     3MF, Z up, m:colorgroup per box (p1, p2, p3 set on every triangle)
  asym_colors_transformed.glb  binary glTF, Y up, root node translation (100,0,0) + scale 2
  asym_glb_transformed.obj     reference OBJ with the transformed coordinates (for check_renders)
  asym_colors.dae     COLLADA 1.4.1, Y up, lambert colour per box
  asym_colors.usda    USD ASCII, Y up, UsdGeomMesh per box with constant primvars:displayColor
  asym_colors.usdz    the same model as a stored, 64-byte aligned USDZ archive
  broken.stl          truncated garbage for error-path tests
  model_meta.json     boxes and frames, consumed by tools/check_renders.py

Usage: python tools/make_test_models.py <output_dir>
"""

import json
import struct
import sys
from pathlib import Path

# The base is L-shaped (back-right corner x 30..60, y 20..30 missing) so that top and
# bottom silhouettes reveal mirroring. Must match tests/testmodels.h.
BOXES = {
    "base": ((0, 0, 0), (60, 20, 10)),
    "base_back": ((0, 20, 0), (30, 30, 10)),
    "pole": ((56, 0, 0), (60, 4, 80)),
    "tower": ((0, 15, 0), (20, 30, 30)),
}


def box_triangles(lo, hi):
    """Return 12 outward-facing triangles of an axis-aligned box."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    v = [
        (x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
        (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1),
    ]
    quads = [
        (0, 3, 2, 1),  # bottom (-Z)
        (4, 5, 6, 7),  # top (+Z)
        (0, 1, 5, 4),  # front (-Y)
        (2, 3, 7, 6),  # back (+Y)
        (1, 2, 6, 5),  # right (+X)
        (3, 0, 4, 7),  # left (-X)
    ]
    tris = []
    for a, b, c, d in quads:
        tris.append((v[a], v[b], v[c]))
        tris.append((v[a], v[c], v[d]))
    return tris


def normal(t):
    (ax, ay, az), (bx, by, bz), (cx, cy, cz) = t
    ux, uy, uz = bx - ax, by - ay, bz - az
    vx, vy, vz = cx - ax, cy - ay, cz - az
    n = (uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx)
    length = sum(c * c for c in n) ** 0.5 or 1.0
    return tuple(c / length for c in n)


def zup_to_yup(p):
    x, y, z = p
    return (x, z, -y)


def all_triangles():
    tris = []
    for lo, hi in BOXES.values():
        tris.extend(box_triangles(lo, hi))
    return tris


def write_stl(path, tris):
    with open(path, "wb") as f:
        f.write(b"ModelShots asymmetric test model".ljust(80, b"\0"))
        f.write(struct.pack("<I", len(tris)))
        for t in tris:
            f.write(struct.pack("<3f", *normal(t)))
            for p in t:
                f.write(struct.pack("<3f", *p))
            f.write(struct.pack("<H", 0))


def write_obj(path, tris):
    lines = ["# ModelShots asymmetric test model, Y up, front +Z"]
    for t in tris:
        for p in t:
            lines.append("v %g %g %g" % p)
    for i in range(len(tris)):
        lines.append("f %d %d %d" % (3 * i + 1, 3 * i + 2, 3 * i + 3))
    Path(path).write_text("\n".join(lines) + "\n", encoding="ascii")


# Colour per box (must match tests/testmodels.h): blue base, red pole, green tower.
BOX_COLORS = {
    "base": (0x30, 0x60, 0xD0),
    "base_back": (0x30, 0x60, 0xD0),
    "pole": (0xD0, 0x30, 0x30),
    "tower": (0x30, 0xB0, 0x40),
}


def indexed_box(lo, hi, base=0):
    """8 vertices + 12 triangles (indices offset by `base`) with the winding of box_triangles."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    v = [
        (x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
        (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1),
    ]
    quads = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (2, 3, 7, 6), (1, 2, 6, 5), (3, 0, 4, 7)]
    tris = []
    for a, b, c, d in quads:
        tris.append((base + a, base + b, base + c))
        tris.append((base + a, base + c, base + d))
    return v, tris


def write_ply_colors(path):
    """ASCII PLY, Z up, per-vertex RGB, every box has its own vertices."""
    verts, cols, faces = [], [], []
    for name, (lo, hi) in BOXES.items():
        v, t = indexed_box(lo, hi, len(verts))
        verts += v
        cols += [BOX_COLORS[name]] * len(v)
        faces += t
    lines = ["ply", "format ascii 1.0", "element vertex %d" % len(verts),
             "property float x", "property float y", "property float z",
             "property uchar red", "property uchar green", "property uchar blue",
             "element face %d" % len(faces), "property list uchar int vertex_indices", "end_header"]
    for p, c in zip(verts, cols):
        lines.append("%g %g %g %d %d %d" % (p + c))
    for t in faces:
        lines.append("3 %d %d %d" % t)
    Path(path).write_text("\n".join(lines) + "\n", encoding="ascii")


def write_obj_mtl(path):
    """OBJ (Y up, front +Z) + .mtl next to it: one material (Kd) per box."""
    path = Path(path)
    mtl_path = path.with_suffix(".mtl")
    obj = ["# coloured test model, Y up, front +Z", "mtllib " + mtl_path.name]
    mtl = ["# materials of the coloured test model"]
    index = 1
    for name, (lo, hi) in BOXES.items():
        c = [x / 255.0 for x in BOX_COLORS[name]]
        mtl += ["newmtl mat_" + name, "Ka %g %g %g" % tuple(c), "Kd %g %g %g" % tuple(c),
                "Ks 0 0 0", "d 1", "illum 1"]
        obj += ["o " + name, "usemtl mat_" + name]
        for t in box_triangles(lo, hi):
            for p in t:
                obj.append("v %g %g %g" % zup_to_yup(p))
            obj.append("f %d %d %d" % (index, index + 1, index + 2))
            index += 3
    path.write_text("\n".join(obj) + "\n", encoding="ascii")
    mtl_path.write_text("\n".join(mtl) + "\n", encoding="ascii")


def srgb_to_linear(c8):
    c = c8 / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def transform_point(p):
    """Root node transform of the transformed GLB: uniform scale 2, then translation (100,0,0)."""
    return (2 * p[0] + 100, 2 * p[1], 2 * p[2])


def write_obj_glb_transformed(path):
    """OBJ (Y up, front +Z) with the coordinates of the transformed GLB baked in."""
    tris = [tuple(transform_point(zup_to_yup(p)) for p in t) for t in all_triangles()]
    write_obj(path, tris)


def write_gltf_colors(path, glb=False, transformed=False):
    """glTF 2.0 (Y up): one primitive + material per box.

    glb=False: single-file glTF with a base64 buffer. glb=True: binary container (12-byte
    header, JSON chunk padded with spaces, BIN chunk padded with zeros). transformed=True puts
    translation (100,0,0) and uniform scale 2 on the root node.
    """
    import base64

    buffer = bytearray()
    views, accessors, primitives, materials = [], [], [], []
    for name, (lo, hi) in BOXES.items():
        pos, nrm = bytearray(), bytearray()
        mn, mx = [1e30] * 3, [-1e30] * 3
        count = 0
        for t in box_triangles(lo, hi):
            t = [zup_to_yup(p) for p in t]
            n = normal(tuple(t))
            for p in t:
                pos += struct.pack("<3f", *p)
                nrm += struct.pack("<3f", *n)
                mn = [min(a, b) for a, b in zip(mn, p)]
                mx = [max(a, b) for a, b in zip(mx, p)]
                count += 1
        views.append({"buffer": 0, "byteOffset": len(buffer), "byteLength": len(pos), "target": 34962})
        buffer += pos
        views.append({"buffer": 0, "byteOffset": len(buffer), "byteLength": len(nrm), "target": 34962})
        buffer += nrm
        acc = len(accessors)
        accessors.append({"bufferView": len(views) - 2, "componentType": 5126, "count": count,
                          "type": "VEC3", "min": mn, "max": mx})
        accessors.append({"bufferView": len(views) - 1, "componentType": 5126, "count": count,
                          "type": "VEC3"})
        primitives.append({"attributes": {"POSITION": acc, "NORMAL": acc + 1},
                           "material": len(materials), "mode": 4})
        c = [srgb_to_linear(x) for x in BOX_COLORS[name]] + [1.0]
        materials.append({"name": name, "pbrMetallicRoughness": {
            "baseColorFactor": c, "metallicFactor": 0.0, "roughnessFactor": 0.6}})
    node = {"mesh": 0}
    if transformed:
        node["translation"] = [100.0, 0.0, 0.0]
        node["scale"] = [2.0, 2.0, 2.0]
    buf = {"byteLength": len(buffer)}
    if not glb:
        buf["uri"] = ("data:application/octet-stream;base64," +
                      base64.b64encode(bytes(buffer)).decode("ascii"))
    doc = {
        "asset": {"version": "2.0", "generator": "ModelShots tests"},
        "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [node],
        "meshes": [{"primitives": primitives}], "materials": materials,
        "accessors": accessors, "bufferViews": views, "buffers": [buf],
    }
    if not glb:
        Path(path).write_text(json.dumps(doc, indent=1), encoding="ascii")
        return
    js = json.dumps(doc, separators=(",", ":")).encode("ascii")
    js += b" " * (-len(js) % 4)
    bn = bytes(buffer) + b"\0" * (-len(buffer) % 4)
    total = 12 + 8 + len(js) + 8 + len(bn)
    with open(path, "wb") as f:
        f.write(b"glTF" + struct.pack("<II", 2, total))
        f.write(struct.pack("<I", len(js)) + b"JSON" + js)
        f.write(struct.pack("<I", len(bn)) + b"BIN\0" + bn)


def write_dae_colors(path):
    """COLLADA 1.4.1 (Y up): one geometry per box, each with its own lambert diffuse colour."""
    effects, materials, geometries, nodes = [], [], [], []
    for name, (lo, hi) in BOXES.items():
        v, t = indexed_box(lo, hi, 0)
        pos = " ".join("%g %g %g" % zup_to_yup(p) for p in v)
        idx = " ".join("%d %d %d" % tri for tri in t)
        r, g, b = (c / 255.0 for c in BOX_COLORS[name])
        effects.append('  <effect id="fx_%s"><profile_COMMON><technique sid="common"><lambert>'
                       '<diffuse><color>%g %g %g 1</color></diffuse></lambert></technique>'
                       '</profile_COMMON></effect>' % (name, r, g, b))
        materials.append('  <material id="mat_%s" name="mat_%s"><instance_effect url="#fx_%s"/>'
                         '</material>' % (name, name, name))
        geometries.append(
            '  <geometry id="geo_%(n)s" name="%(n)s"><mesh>\n'
            '   <source id="geo_%(n)s_pos"><float_array id="geo_%(n)s_arr" count="%(c)d">%(pos)s'
            '</float_array><technique_common><accessor source="#geo_%(n)s_arr" count="%(v)d" '
            'stride="3"><param name="X" type="float"/><param name="Y" type="float"/>'
            '<param name="Z" type="float"/></accessor></technique_common></source>\n'
            '   <vertices id="geo_%(n)s_vtx"><input semantic="POSITION" source="#geo_%(n)s_pos"/>'
            '</vertices>\n'
            '   <triangles material="sym_%(n)s" count="%(t)d"><input semantic="VERTEX" '
            'source="#geo_%(n)s_vtx" offset="0"/><p>%(idx)s</p></triangles>\n  </mesh></geometry>'
            % {"n": name, "c": len(v) * 3, "pos": pos, "v": len(v), "t": len(t), "idx": idx})
        nodes.append('   <node id="node_%(n)s" name="%(n)s"><instance_geometry url="#geo_%(n)s">'
                     '<bind_material><technique_common><instance_material symbol="sym_%(n)s" '
                     'target="#mat_%(n)s"/></technique_common></bind_material></instance_geometry>'
                     '</node>' % {"n": name})
    doc = "\n".join(
        ['<?xml version="1.0" encoding="UTF-8"?>',
         '<COLLADA xmlns="http://www.collada.org/2005/11/COLLADASchema" version="1.4.1">',
         ' <asset><created>2020-01-01T00:00:00Z</created><modified>2020-01-01T00:00:00Z</modified>'
         '<unit name="meter" meter="1"/><up_axis>Y_UP</up_axis></asset>',
         ' <library_effects>'] + effects + [' </library_effects>', ' <library_materials>'] +
        materials + [' </library_materials>', ' <library_geometries>'] + geometries +
        [' </library_geometries>', ' <library_visual_scenes><visual_scene id="Scene" name="Scene">'] +
        nodes + [' </visual_scene></library_visual_scenes>',
                 ' <scene><instance_visual_scene url="#Scene"/></scene>', '</COLLADA>']) + "\n"
    Path(path).write_text(doc, encoding="ascii")


def write_3mf_colors(path):
    """3MF (Z up): materials-extension <m:colorgroup> colour per box, per-triangle pid/p1.

    Assimp (used by F3D for 3MF) ignores per-triangle <basematerials> (everything gets one
    colour), but it reads <m:colorgroup> correctly.
    """
    import zipfile

    verts, tris, mats = [], [], []
    for index, (name, (lo, hi)) in enumerate(BOXES.items()):
        v, t = indexed_box(lo, hi, len(verts))
        verts += v
        r, g, b = BOX_COLORS[name]
        mats.append('   <m:color color="#%02X%02X%02XFF"/>' % (r, g, b))
        # p1, p2 and p3 are all set: assimp colours only the first vertex when just p1 is given.
        tris += ['    <triangle v1="%d" v2="%d" v3="%d" pid="1" p1="%d" p2="%d" p3="%d"/>'
                 % (a, b_, c, index, index, index) for a, b_, c in t]
    model = "\n".join(
        ['<?xml version="1.0" encoding="UTF-8"?>',
         '<model unit="millimeter" xml:lang="en-US" '
         'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" '
         'xmlns:m="http://schemas.microsoft.com/3dmanufacturing/material/2015/02">',
         ' <resources>', '  <m:colorgroup id="1">'] + mats +
        ['  </m:colorgroup>', '  <object id="2" type="model">', '   <mesh>',
         '   <vertices>'] +
        ['    <vertex x="%g" y="%g" z="%g"/>' % p for p in verts] +
        ['   </vertices>', '   <triangles>'] + tris +
        ['   </triangles>', '   </mesh>', '  </object>', ' </resources>',
         ' <build>', '  <item objectid="2"/>', ' </build>', '</model>']) + "\n"
    types = ('<?xml version="1.0" encoding="UTF-8"?>\n'
             '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">\n'
             ' <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>\n'
             ' <Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>\n'
             '</Types>\n')
    rels = ('<?xml version="1.0" encoding="UTF-8"?>\n'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n'
            ' <Relationship Target="/3D/3dmodel.model" Id="rel0" '
            'Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>\n'
            '</Relationships>\n')
    with zipfile.ZipFile(path, "w", zipfile.ZIP_STORED) as z:
        z.writestr("[Content_Types].xml", types)
        z.writestr("_rels/.rels", rels)
        z.writestr("3D/3dmodel.model", model)


def usda_text():
    """USD ASCII (Y up, metersPerUnit 1): one UsdGeomMesh per box (no subdivision).

    The colour is a constant-interpolation primvars:displayColor per mesh (F3D 4.0.1 renders it).
    """
    lines = ['#usda 1.0', '(', '    defaultPrim = "Root"', '    metersPerUnit = 1',
             '    upAxis = "Y"', ')', '', 'def Xform "Root"', '{']
    for name, (lo, hi) in BOXES.items():
        v, t = indexed_box(lo, hi, 0)
        pts = ", ".join("(%g, %g, %g)" % zup_to_yup(p) for p in v)
        idx = ", ".join("%d, %d, %d" % tri for tri in t)
        r, g, b = (c / 255.0 for c in BOX_COLORS[name])
        lines += ['    def Mesh "%s"' % name, '    {',
                  '        int[] faceVertexCounts = [%s]' % ", ".join("3" for _ in t),
                  '        int[] faceVertexIndices = [%s]' % idx,
                  '        point3f[] points = [%s]' % pts,
                  '        uniform token subdivisionScheme = "none"',
                  '        uniform bool doubleSided = true',
                  '        color3f[] primvars:displayColor = [(%g, %g, %g)] (' % (r, g, b),
                  '            interpolation = "constant"', '        )', '    }']
    lines += ['}', '']
    return "\n".join(lines)


def write_usda_colors(path):
    """USD ASCII (Y up), colour per box via primvars:displayColor."""
    Path(path).write_text(usda_text(), encoding="ascii")


def write_usdz_colors(path):
    """USDZ: stored (uncompressed) ZIP whose first entry is the .usda, data 64-byte aligned.

    The alignment is made with an extra field in the local file header, as the USDZ spec asks.
    """
    import zipfile

    name = "asym_colors.usda"
    pad = (-(30 + len(name))) % 64
    if pad < 4:
        pad += 64
    info = zipfile.ZipInfo(name, date_time=(2020, 1, 1, 0, 0, 0))
    info.compress_type = zipfile.ZIP_STORED
    info.extra = struct.pack("<HH", 0x1986, pad - 4) + b"\0" * (pad - 4)
    with zipfile.ZipFile(path, "w", zipfile.ZIP_STORED) as z:
        z.writestr(info, usda_text().encode("ascii"))


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    tris = all_triangles()
    write_stl(out / "asym_zup.stl", tris)
    write_obj(out / "asym_yup.obj", [tuple(zup_to_yup(p) for p in t) for t in tris])
    write_ply_colors(out / "asym_colors.ply")
    write_obj_mtl(out / "asym_colors.obj")
    write_gltf_colors(out / "asym_colors.gltf")
    write_3mf_colors(out / "asym_colors.3mf")
    write_gltf_colors(out / "asym_colors_transformed.glb", glb=True, transformed=True)
    write_obj_glb_transformed(out / "asym_glb_transformed.obj")
    write_dae_colors(out / "asym_colors.dae")
    write_usda_colors(out / "asym_colors.usda")
    write_usdz_colors(out / "asym_colors.usdz")
    (out / "broken.stl").write_bytes(b"solid broken\nfacet normal 0 0 1\n outer loop\n vertex 1 2")
    meta = {
        "boxes_zup": BOXES,
        "models": {
            "asym_zup.stl": {"up": "+Z", "front": "-Y", "yup_mapped": False},
            "asym_yup.obj": {"up": "+Y", "front": "+Z", "yup_mapped": True},
            "asym_colors.ply": {"up": "+Z", "front": "-Y", "yup_mapped": False},
            "asym_colors.obj": {"up": "+Y", "front": "+Z", "yup_mapped": True},
            "asym_colors.gltf": {"up": "+Y", "front": "+Z", "yup_mapped": True},
            "asym_colors.3mf": {"up": "+Z", "front": "-Y", "yup_mapped": False},
            "asym_colors_transformed.glb": {"up": "+Y", "front": "+Z", "yup_mapped": True,
                                            "reference": "asym_glb_transformed.obj"},
            "asym_colors.dae": {"up": "+Y", "front": "+Z", "yup_mapped": True},
            "asym_colors.usda": {"up": "+Y", "front": "+Z", "yup_mapped": True},
            "asym_colors.usdz": {"up": "+Y", "front": "+Z", "yup_mapped": True},
        },
    }
    (out / "model_meta.json").write_text(json.dumps(meta, indent=2), encoding="utf-8")
    print("written to", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
