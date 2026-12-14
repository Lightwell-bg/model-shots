#pragma once

// Test model helpers. Geometry matches tools/make_test_models.py:
// Z-up boxes base (0,0,0)-(60,30,10), pole (56,0,0)-(60,4,80), tower (0,15,0)-(20,30,30).
// The OBJ variant maps (x, y, z) -> (x, z, -y).

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QString>
#include <QTemporaryDir>

#include <stdlib.h>

#include <array>
#include <cstdint>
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

// All 36 triangles of the three boxes, Z-up.
inline std::vector<Tri> modelTriangles(bool yUp = false) {
    std::vector<Tri> all;
    for (const auto& t : boxTriangles({0, 0, 0}, {60, 30, 10})) all.push_back(t);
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
