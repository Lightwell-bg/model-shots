#pragma once

// Test model helpers. Geometry matches tools/make_test_models.py:
// Z-up boxes base L = (0,0,0)-(60,20,10) + (0,20,0)-(30,30,10), pole (56,0,0)-(60,4,80), tower (0,15,0)-(20,30,30).
// The OBJ variant maps (x, y, z) -> (x, z, -y).

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QTemporaryDir>

#include <stdlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace tmod {

using P3 = std::array<float, 3>;
using Tri = std::array<P3, 3>;

inline std::vector<Tri> boxTriangles(P3 lo, P3 hi) {
    const float x0 = lo[0], y0 = lo[1], z0 = lo[2], x1 = hi[0], y1 = hi[1], z1 = hi[2];
    const P3 v[8] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0},
                     {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}};
    const int quads[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
                             {2, 3, 7, 6}, {1, 2, 6, 5}, {3, 0, 4, 7}};
    std::vector<Tri> out;
    for (const auto& q : quads) {
        out.push_back({v[q[0]], v[q[1]], v[q[2]]});
        out.push_back({v[q[0]], v[q[2]], v[q[3]]});
    }
    return out;
}

// All 48 triangles of the four boxes, Z-up. The base is L-shaped (back-right corner
// x 30..60, y 20..30 is missing) so top/bottom silhouettes reveal mirroring; the overall
// bounding box stays (0,0,0)-(60,30,80). Must match tools/make_test_models.py.
inline std::vector<Tri> modelTriangles(bool yUp = false) {
    std::vector<Tri> all;
    for (const auto& t : boxTriangles({0, 0, 0}, {60, 20, 10})) all.push_back(t);
    for (const auto& t : boxTriangles({0, 20, 0}, {30, 30, 10})) all.push_back(t);
    for (const auto& t : boxTriangles({56, 0, 0}, {60, 4, 80})) all.push_back(t);
    for (const auto& t : boxTriangles({0, 15, 0}, {20, 30, 30})) all.push_back(t);
    if (yUp) {
        for (Tri& t : all)
            for (P3& p : t) p = {p[0], p[2], -p[1]};
    }
    return all;
}

// Unicode-safe setenv for the process (and children). qputenv would go through the ANSI code page.
inline void setEnv(const char* name, const QString& value) {
#ifdef _WIN32
    _wputenv_s(QString::fromLatin1(name).toStdWString().c_str(), value.toStdWString().c_str());
#else
    qputenv(name, value.toUtf8());
#endif
}

inline bool writeBytes(const QString& path, const QByteArray& bytes) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    return f.write(bytes) == bytes.size();
}

inline QByteArray binaryStlBytes(const std::vector<Tri>& tris) {
    QByteArray b(80, '\0');
    b.replace(0, 5, "Model");
    const uint32_t n = uint32_t(tris.size());
    b.append(reinterpret_cast<const char*>(&n), 4);
    for (const Tri& t : tris) {
        const float normal[3] = {0, 0, 1};
        b.append(reinterpret_cast<const char*>(normal), 12);
        for (const P3& p : t) b.append(reinterpret_cast<const char*>(p.data()), 12);
        b.append(2, '\0');
    }
    return b;
}

inline bool writeBinaryStl(const QString& path, bool yUp = false) {
    return writeBytes(path, binaryStlBytes(modelTriangles(yUp)));
}

inline bool writeAsciiStl(const QString& path) {
    QByteArray b = "solid test\n";
    for (const Tri& t : modelTriangles()) {
        b += "facet normal 0 0 1\n outer loop\n";
        for (const P3& p : t)
            b += "  vertex " + QByteArray::number(double(p[0]), 'g', 9) + " " +
                 QByteArray::number(double(p[1]), 'g', 9) + " " +
                 QByteArray::number(double(p[2]), 'g', 9) + "\n";
        b += " endloop\nendfacet\n";
    }
    b += "endsolid test\n";
    return writeBytes(path, b);
}

inline bool writeObj(const QString& path) {
    QByteArray b = "# test model, Y up, front +Z\n";
    const auto tris = modelTriangles(true);
    for (const Tri& t : tris)
        for (const P3& p : t)
            b += "v " + QByteArray::number(double(p[0]), 'g', 9) + " " +
                 QByteArray::number(double(p[1]), 'g', 9) + " " +
                 QByteArray::number(double(p[2]), 'g', 9) + "\n";
    for (size_t i = 0; i < tris.size(); ++i)
        b += "f " + QByteArray::number(int(3 * i + 1)) + " " + QByteArray::number(int(3 * i + 2)) +
             " " + QByteArray::number(int(3 * i + 3)) + "\n";
    return writeBytes(path, b);
}

// ---- Coloured variants (asym_colors.*): same four boxes, one colour per box. ----
// Colours must match tools/make_test_models.py: base/base_back #3060D0 (blue), pole #D03030
// (red), tower #30B040 (green).

struct Rgb8 {
    int r, g, b;
};

struct ColoredBox {
    const char* name;
    P3 lo, hi;
    Rgb8 color;
};

inline const std::array<ColoredBox, 4>& coloredBoxes() {
    static const std::array<ColoredBox, 4> boxes{{
        {"base", {0, 0, 0}, {60, 20, 10}, {0x30, 0x60, 0xD0}},
        {"base_back", {0, 20, 0}, {30, 30, 10}, {0x30, 0x60, 0xD0}},
        {"pole", {56, 0, 0}, {60, 4, 80}, {0xD0, 0x30, 0x30}},
        {"tower", {0, 15, 0}, {20, 30, 30}, {0x30, 0xB0, 0x40}},
    }};
    return boxes;
}

inline P3 mapPoint(P3 p, bool yUp) { return yUp ? P3{p[0], p[2], -p[1]} : p; }

inline QByteArray num9(double v) { return QByteArray::number(v, 'g', 9); }

// Indexed box: appends 8 vertices to `verts` and 12 triangles (indices into `verts`) to `tris`.
inline void indexedBox(const ColoredBox& b, bool yUp, std::vector<P3>& verts,
                       std::vector<std::array<int, 3>>& tris) {
    const int base = int(verts.size());
    const float x0 = b.lo[0], y0 = b.lo[1], z0 = b.lo[2], x1 = b.hi[0], y1 = b.hi[1], z1 = b.hi[2];
    const P3 v[8] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0},
                     {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}};
    for (const P3& p : v) verts.push_back(mapPoint(p, yUp));
    const int quads[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
                             {2, 3, 7, 6}, {1, 2, 6, 5}, {3, 0, 4, 7}};
    for (const auto& q : quads) {
        tris.push_back({base + q[0], base + q[1], base + q[2]});
        tris.push_back({base + q[0], base + q[2], base + q[3]});
    }
}

// ASCII PLY, Z up, per-vertex RGB; every box has its own vertices.
inline bool writePly(const QString& path) {
    std::vector<P3> verts;
    std::vector<std::array<int, 3>> tris;
    std::vector<Rgb8> cols;
    for (const ColoredBox& b : coloredBoxes()) {
        indexedBox(b, false, verts, tris);
        for (int i = 0; i < 8; ++i) cols.push_back(b.color);
    }
    QByteArray o = "ply\nformat ascii 1.0\nelement vertex " + QByteArray::number(int(verts.size())) +
                   "\nproperty float x\nproperty float y\nproperty float z\n"
                   "property uchar red\nproperty uchar green\nproperty uchar blue\n"
                   "element face " + QByteArray::number(int(tris.size())) +
                   "\nproperty list uchar int vertex_indices\nend_header\n";
    for (size_t i = 0; i < verts.size(); ++i)
        o += num9(verts[i][0]) + " " + num9(verts[i][1]) + " " + num9(verts[i][2]) + " " +
             QByteArray::number(cols[i].r) + " " + QByteArray::number(cols[i].g) + " " +
             QByteArray::number(cols[i].b) + "\n";
    for (const auto& t : tris)
        o += "3 " + QByteArray::number(t[0]) + " " + QByteArray::number(t[1]) + " " +
             QByteArray::number(t[2]) + "\n";
    return writeBytes(path, o);
}

// OBJ (Y up) + MTL next to it: one material (Kd) per box. `path` ends with ".obj".
inline bool writeObjWithMtl(const QString& path) {
    const QString mtlPath = path.left(path.size() - 4) + QStringLiteral(".mtl");
    QByteArray obj = "# coloured test model, Y up, front +Z\nmtllib " +
                     QFileInfo(mtlPath).fileName().toUtf8() + "\n";
    QByteArray mtl = "# materials of the coloured test model\n";
    int index = 1;
    for (const ColoredBox& b : coloredBoxes()) {
        const QByteArray name = QByteArray("mat_") + b.name;
        mtl += "newmtl " + name + "\nKa " + num9(b.color.r / 255.0) + " " + num9(b.color.g / 255.0) +
               " " + num9(b.color.b / 255.0) + "\nKd " + num9(b.color.r / 255.0) + " " +
               num9(b.color.g / 255.0) + " " + num9(b.color.b / 255.0) + "\nKs 0 0 0\nd 1\nillum 1\n";
        obj += "o " + QByteArray(b.name) + "\nusemtl " + name + "\n";
        for (const Tri& t : boxTriangles(b.lo, b.hi)) {
            for (const P3& p : t) {
                const P3 m = mapPoint(p, true);
                obj += "v " + num9(m[0]) + " " + num9(m[1]) + " " + num9(m[2]) + "\n";
            }
            obj += "f " + QByteArray::number(index) + " " + QByteArray::number(index + 1) + " " +
                   QByteArray::number(index + 2) + "\n";
            index += 3;
        }
    }
    return writeBytes(path, obj) && writeBytes(mtlPath, mtl);
}

inline double srgbToLinear(int c8) {
    const double c = c8 / 255.0;
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

inline void putLe32(QByteArray& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.append(char((v >> (8 * i)) & 0xFF));
}

// glTF 2.0 (Y up), one primitive + material per box. `glb` = binary container instead of a
// base64 data-URI buffer; `transformed` puts a node transform on the root node:
// translation (100,0,0) and uniform scale 2 (p' = 2 * p + (100,0,0)).
inline bool writeGltfImpl(const QString& path, bool glb, bool transformed) {
    QByteArray buffer;
    QJsonArray bufferViews, accessors, primitives, materials;
    for (const ColoredBox& b : coloredBoxes()) {
        QByteArray pos, nrm;
        float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
        int count = 0;
        for (const Tri& t : boxTriangles(b.lo, b.hi)) {
            const P3 a = mapPoint(t[0], true), bb = mapPoint(t[1], true), c = mapPoint(t[2], true);
            const double ux = bb[0] - a[0], uy = bb[1] - a[1], uz = bb[2] - a[2];
            const double vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
            double n[3] = {uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
            const double len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            const float nf[3] = {float(n[0] / len), float(n[1] / len), float(n[2] / len)};
            for (const P3& p : {a, bb, c}) {
                pos.append(reinterpret_cast<const char*>(p.data()), 12);
                nrm.append(reinterpret_cast<const char*>(nf), 12);
                for (int k = 0; k < 3; ++k) {
                    mn[k] = std::min(mn[k], p[k]);
                    mx[k] = std::max(mx[k], p[k]);
                }
                ++count;
            }
        }
        const int posView = int(bufferViews.size());
        bufferViews.append(QJsonObject{{"buffer", 0}, {"byteOffset", int(buffer.size())},
                                       {"byteLength", int(pos.size())}, {"target", 34962}});
        buffer += pos;
        const int nrmView = int(bufferViews.size());
        bufferViews.append(QJsonObject{{"buffer", 0}, {"byteOffset", int(buffer.size())},
                                       {"byteLength", int(nrm.size())}, {"target", 34962}});
        buffer += nrm;
        const int posAcc = int(accessors.size());
        accessors.append(QJsonObject{{"bufferView", posView}, {"componentType", 5126},
                                     {"count", count}, {"type", "VEC3"},
                                     {"min", QJsonArray{mn[0], mn[1], mn[2]}},
                                     {"max", QJsonArray{mx[0], mx[1], mx[2]}}});
        accessors.append(QJsonObject{{"bufferView", nrmView}, {"componentType", 5126},
                                     {"count", count}, {"type", "VEC3"}});
        primitives.append(QJsonObject{
            {"attributes", QJsonObject{{"POSITION", posAcc}, {"NORMAL", posAcc + 1}}},
            {"material", int(materials.size())}, {"mode", 4}});
        materials.append(QJsonObject{
            {"name", QString::fromLatin1(b.name)},
            {"pbrMetallicRoughness",
             QJsonObject{{"baseColorFactor", QJsonArray{srgbToLinear(b.color.r), srgbToLinear(b.color.g),
                                                        srgbToLinear(b.color.b), 1.0}},
                         {"metallicFactor", 0.0}, {"roughnessFactor", 0.6}}}});
    }
    QJsonObject node{{"mesh", 0}};
    if (transformed) {
        node.insert("translation", QJsonArray{100.0, 0.0, 0.0});
        node.insert("scale", QJsonArray{2.0, 2.0, 2.0});
    }
    QJsonObject bufferObj{{"byteLength", int(buffer.size())}};
    if (!glb)
        bufferObj.insert("uri", QString::fromLatin1("data:application/octet-stream;base64,") +
                                    QString::fromLatin1(buffer.toBase64()));
    const QJsonObject root{
        {"asset", QJsonObject{{"version", "2.0"}, {"generator", "ModelShots tests"}}},
        {"scene", 0},
        {"scenes", QJsonArray{QJsonObject{{"nodes", QJsonArray{0}}}}},
        {"nodes", QJsonArray{node}},
        {"meshes", QJsonArray{QJsonObject{{"primitives", primitives}}}},
        {"materials", materials},
        {"accessors", accessors},
        {"bufferViews", bufferViews},
        {"buffers", QJsonArray{bufferObj}}};
    if (!glb) return writeBytes(path, QJsonDocument(root).toJson(QJsonDocument::Indented));

    // GLB: 12-byte header, JSON chunk padded with spaces, BIN chunk padded with zeros.
    QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Compact);
    while (json.size() % 4) json.append(' ');
    QByteArray bin = buffer;
    while (bin.size() % 4) bin.append('\0');
    QByteArray out;
    out.append("glTF", 4);
    putLe32(out, 2);
    putLe32(out, uint32_t(12 + 8 + json.size() + 8 + bin.size()));
    putLe32(out, uint32_t(json.size()));
    out.append("JSON", 4);
    out += json;
    putLe32(out, uint32_t(bin.size()));
    out.append("BIN\0", 4);
    out += bin;
    return writeBytes(path, out);
}

inline bool writeGltf(const QString& path) { return writeGltfImpl(path, false, false); }

// Binary glTF; `transformed` adds the root node transform described at writeGltfImpl().
inline bool writeGlb(const QString& path, bool transformed) {
    return writeGltfImpl(path, true, transformed);
}

// OBJ (Y up, front +Z) with the coordinates of the transformed GLB baked in: p' = 2p + (100,0,0).
// Reference geometry for tools/check_renders.py.
inline bool writeObjGlbTransformed(const QString& path) {
    QByteArray b = "# test model after the GLB root node transform, Y up, front +Z\n";
    const auto tris = modelTriangles(true);
    for (const Tri& t : tris)
        for (const P3& p : t)
            b += "v " + num9(2.0 * double(p[0]) + 100.0) + " " + num9(2.0 * double(p[1])) + " " +
                 num9(2.0 * double(p[2])) + "\n";
    for (size_t i = 0; i < tris.size(); ++i)
        b += "f " + QByteArray::number(int(3 * i + 1)) + " " + QByteArray::number(int(3 * i + 2)) +
             " " + QByteArray::number(int(3 * i + 3)) + "\n";
    return writeBytes(path, b);
}

// COLLADA 1.4.1 (Y up): one geometry per box, each with its own lambert diffuse colour.
inline bool writeDae(const QString& path) {
    QByteArray effects, materials, geometries, nodes;
    for (const ColoredBox& b : coloredBoxes()) {
        const QByteArray n = b.name;
        std::vector<P3> verts;
        std::vector<std::array<int, 3>> tris;
        indexedBox(b, true, verts, tris);
        QByteArray pos, idx;
        for (const P3& p : verts) pos += num9(p[0]) + " " + num9(p[1]) + " " + num9(p[2]) + " ";
        for (const auto& t : tris)
            idx += QByteArray::number(t[0]) + " " + QByteArray::number(t[1]) + " " +
                   QByteArray::number(t[2]) + " ";
        const QByteArray colour = num9(b.color.r / 255.0) + " " + num9(b.color.g / 255.0) + " " +
                                  num9(b.color.b / 255.0) + " 1";
        effects += "  <effect id=\"fx_" + n + "\"><profile_COMMON><technique sid=\"common\"><lambert>"
                   "<diffuse><color>" + colour + "</color></diffuse></lambert></technique>"
                   "</profile_COMMON></effect>\n";
        materials += "  <material id=\"mat_" + n + "\" name=\"mat_" + n + "\"><instance_effect url=\"#fx_" +
                     n + "\"/></material>\n";
        geometries += "  <geometry id=\"geo_" + n + "\" name=\"" + n + "\"><mesh>\n"
                      "   <source id=\"geo_" + n + "_pos\"><float_array id=\"geo_" + n + "_arr\" count=\"" +
                      QByteArray::number(int(verts.size() * 3)) + "\">" + pos + "</float_array>"
                      "<technique_common><accessor source=\"#geo_" + n + "_arr\" count=\"" +
                      QByteArray::number(int(verts.size())) + "\" stride=\"3\">"
                      "<param name=\"X\" type=\"float\"/><param name=\"Y\" type=\"float\"/>"
                      "<param name=\"Z\" type=\"float\"/></accessor></technique_common></source>\n"
                      "   <vertices id=\"geo_" + n + "_vtx\"><input semantic=\"POSITION\" source=\"#geo_" +
                      n + "_pos\"/></vertices>\n"
                      "   <triangles material=\"sym_" + n + "\" count=\"" +
                      QByteArray::number(int(tris.size())) + "\"><input semantic=\"VERTEX\" source=\"#geo_" +
                      n + "_vtx\" offset=\"0\"/><p>" + idx + "</p></triangles>\n  </mesh></geometry>\n";
        nodes += "   <node id=\"node_" + n + "\" name=\"" + n + "\"><instance_geometry url=\"#geo_" + n +
                 "\"><bind_material><technique_common><instance_material symbol=\"sym_" + n +
                 "\" target=\"#mat_" + n + "\"/></technique_common></bind_material></instance_geometry>"
                 "</node>\n";
    }
    const QByteArray doc =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<COLLADA xmlns=\"http://www.collada.org/2005/11/COLLADASchema\" version=\"1.4.1\">\n"
        " <asset><created>2020-01-01T00:00:00Z</created><modified>2020-01-01T00:00:00Z</modified>"
        "<unit name=\"meter\" meter=\"1\"/><up_axis>Y_UP</up_axis></asset>\n"
        " <library_effects>\n" + effects + " </library_effects>\n"
        " <library_materials>\n" + materials + " </library_materials>\n"
        " <library_geometries>\n" + geometries + " </library_geometries>\n"
        " <library_visual_scenes><visual_scene id=\"Scene\" name=\"Scene\">\n" + nodes +
        " </visual_scene></library_visual_scenes>\n"
        " <scene><instance_visual_scene url=\"#Scene\"/></scene>\n"
        "</COLLADA>\n";
    return writeBytes(path, doc);
}

inline uint32_t crc32Of(const QByteArray& data) {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        ready = true;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (char ch : data) crc = table[(crc ^ uint8_t(ch)) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

inline void putLe(QByteArray& b, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) b.append(char((v >> (8 * i)) & 0xFF));
}

// Minimal ZIP archive with stored (uncompressed) entries. With `align64` the local header of
// every entry gets an extra field so that the entry data starts at a 64-byte boundary (USDZ).
inline QByteArray zipStored(const std::vector<std::pair<QByteArray, QByteArray>>& files,
                            bool align64 = false) {
    QByteArray out, central;
    for (const auto& f : files) {
        const uint32_t offset = uint32_t(out.size());
        const uint32_t crc = crc32Of(f.second);
        int pad = 0;
        if (align64) {
            pad = int((64 - (out.size() + 30 + f.first.size()) % 64) % 64);
            if (pad > 0 && pad < 4) pad += 64;  // an extra field needs a 4-byte header
        }
        putLe(out, 0x04034b50, 4); putLe(out, 20, 2); putLe(out, 0, 2); putLe(out, 0, 2);
        putLe(out, 0, 2); putLe(out, 0x21, 2);  // time 00:00, date 1980-01-01
        putLe(out, crc, 4); putLe(out, uint32_t(f.second.size()), 4);
        putLe(out, uint32_t(f.second.size()), 4); putLe(out, uint32_t(f.first.size()), 2);
        putLe(out, uint32_t(pad), 2);
        out += f.first;
        if (pad > 0) {
            putLe(out, 0x1986, 2); putLe(out, uint32_t(pad - 4), 2);
            out += QByteArray(pad - 4, '\0');
        }
        out += f.second;
        putLe(central, 0x02014b50, 4); putLe(central, 20, 2); putLe(central, 20, 2);
        putLe(central, 0, 2); putLe(central, 0, 2); putLe(central, 0, 2); putLe(central, 0x21, 2);
        putLe(central, crc, 4); putLe(central, uint32_t(f.second.size()), 4);
        putLe(central, uint32_t(f.second.size()), 4); putLe(central, uint32_t(f.first.size()), 2);
        putLe(central, 0, 2); putLe(central, 0, 2); putLe(central, 0, 2); putLe(central, 0, 2);
        putLe(central, 0, 4); putLe(central, offset, 4);
        central += f.first;
    }
    const uint32_t cdOffset = uint32_t(out.size());
    out += central;
    putLe(out, 0x06054b50, 4); putLe(out, 0, 2); putLe(out, 0, 2);
    putLe(out, uint32_t(files.size()), 2); putLe(out, uint32_t(files.size()), 2);
    putLe(out, uint32_t(central.size()), 4); putLe(out, cdOffset, 4); putLe(out, 0, 2);
    return out;
}

// 3MF (Z up): materials-extension <m:colorgroup> colour per box, per-triangle pid with p1, p2
// and p3 all set to the box colour (assimp colours only the first vertex when just p1 is given,
// which shows up as white gradients). Assimp, which F3D uses for 3MF, applies one colour to the
// whole mesh for per-triangle <basematerials>, but reads <m:colorgroup> correctly.
inline bool write3mf(const QString& path) {
    std::vector<P3> verts;
    QByteArray tris;
    QByteArray mats;
    int matIndex = 0;
    for (const ColoredBox& b : coloredBoxes()) {
        std::vector<std::array<int, 3>> t;
        indexedBox(b, false, verts, t);
        char hex[16];
        std::snprintf(hex, sizeof hex, "#%02X%02X%02XFF", b.color.r, b.color.g, b.color.b);
        mats += "   <m:color color=\"" + QByteArray(hex) + "\"/>\n";
        for (const auto& tri : t)
            tris += "    <triangle v1=\"" + QByteArray::number(tri[0]) + "\" v2=\"" +
                    QByteArray::number(tri[1]) + "\" v3=\"" + QByteArray::number(tri[2]) +
                    "\" pid=\"1\" p1=\"" + QByteArray::number(matIndex) + "\" p2=\"" +
                    QByteArray::number(matIndex) + "\" p3=\"" + QByteArray::number(matIndex) + "\"/>\n";
        ++matIndex;
    }
    QByteArray vs;
    for (const P3& p : verts)
        vs += "    <vertex x=\"" + num9(p[0]) + "\" y=\"" + num9(p[1]) + "\" z=\"" + num9(p[2]) + "\"/>\n";
    const QByteArray model =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<model unit=\"millimeter\" xml:lang=\"en-US\" "
        "xmlns=\"http://schemas.microsoft.com/3dmanufacturing/core/2015/02\" "
        "xmlns:m=\"http://schemas.microsoft.com/3dmanufacturing/material/2015/02\">\n"
        " <resources>\n  <m:colorgroup id=\"1\">\n" + mats + "  </m:colorgroup>\n"
        "  <object id=\"2\" type=\"model\">\n   <mesh>\n"
        "   <vertices>\n" + vs + "   </vertices>\n   <triangles>\n" + tris +
        "   </triangles>\n   </mesh>\n  </object>\n </resources>\n"
        " <build>\n  <item objectid=\"2\"/>\n </build>\n</model>\n";
    const QByteArray types =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">\n"
        " <Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>\n"
        " <Default Extension=\"model\" ContentType=\"application/vnd.ms-package.3dmanufacturing-3dmodel+xml\"/>\n"
        "</Types>\n";
    const QByteArray rels =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">\n"
        " <Relationship Target=\"/3D/3dmodel.model\" Id=\"rel0\" "
        "Type=\"http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel\"/>\n"
        "</Relationships>\n";
    return writeBytes(path, zipStored({{"[Content_Types].xml", types},
                                       {"_rels/.rels", rels},
                                       {"3D/3dmodel.model", model}}));
}

// USD ASCII (Y up, metersPerUnit 1): one UsdGeomMesh per box with constant primvars:displayColor.
// Must match usda_text() in tools/make_test_models.py.
inline QByteArray usdaBytes() {
    QByteArray o = "#usda 1.0\n(\n    defaultPrim = \"Root\"\n    metersPerUnit = 1\n"
                   "    upAxis = \"Y\"\n)\n\ndef Xform \"Root\"\n{\n";
    for (const ColoredBox& b : coloredBoxes()) {
        std::vector<P3> verts;
        std::vector<std::array<int, 3>> tris;
        indexedBox(b, true, verts, tris);
        QByteArray pts, idx, counts;
        for (const P3& p : verts)
            pts += QByteArray(pts.isEmpty() ? "" : ", ") + "(" + num9(p[0]) + ", " + num9(p[1]) + ", " +
                   num9(p[2]) + ")";
        for (const auto& t : tris) {
            const QByteArray sep = idx.isEmpty() ? "" : ", ";
            idx += sep + QByteArray::number(t[0]) + ", " + QByteArray::number(t[1]) + ", " +
                   QByteArray::number(t[2]);
            counts += sep + "3";
        }
        o += "    def Mesh \"" + QByteArray(b.name) + "\"\n    {\n"
             "        int[] faceVertexCounts = [" + counts + "]\n"
             "        int[] faceVertexIndices = [" + idx + "]\n"
             "        point3f[] points = [" + pts + "]\n"
             "        uniform token subdivisionScheme = \"none\"\n"
             "        uniform bool doubleSided = true\n"
             "        color3f[] primvars:displayColor = [(" + num9(b.color.r / 255.0) + ", " +
             num9(b.color.g / 255.0) + ", " + num9(b.color.b / 255.0) + ")] (\n"
             "            interpolation = \"constant\"\n        )\n    }\n";
    }
    return o + "}\n";
}

inline bool writeUsda(const QString& path) { return writeBytes(path, usdaBytes()); }

// USDZ: stored ZIP with the .usda as its first, 64-byte aligned entry.
inline bool writeUsdz(const QString& path) {
    return writeBytes(path, zipStored({{"asym_colors.usda", usdaBytes()}}, true));
}

inline bool writeBrokenStl(const QString& path) {
    return writeBytes(path, "solid broken\nfacet normal 0 0 1\n outer loop\n vertex 1 2");
}

// Creates a sub folder with spaces and Cyrillic in its name and returns its absolute path.
inline QString makeDir(const QTemporaryDir& root, const QString& name = QStringLiteral("Тест модели с пробелами")) {
    QDir(root.path()).mkpath(name);
    return QDir(root.path()).absoluteFilePath(name);
}

inline QByteArray readAll(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

inline bool isPngOfSize(const QString& path, int w, int h) {
    QImage img(path);
    return !img.isNull() && img.width() == w && img.height() == h;
}

}  // namespace tmod
