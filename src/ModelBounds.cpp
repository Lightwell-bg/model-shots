#include "ModelBounds.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace ms {
namespace {

struct Accumulator {
    bool any = false;
    Bounds b;

    // Returns false for non-finite coordinates.
    bool add(double x, double y, double z) {
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
        if (!any) {
            b.min = b.max = {x, y, z};
            any = true;
            return true;
        }
        b.min = {std::min(b.min.x, x), std::min(b.min.y, y), std::min(b.min.z, z)};
        b.max = {std::max(b.max.x, x), std::max(b.max.y, y), std::max(b.max.z, z)};
        return true;
    }
};

const QString kStlBroken = QStringLiteral("Файл STL повреждён или обрезан");
const QString kObjBroken = QStringLiteral("Файл OBJ повреждён: неверная строка вершины");
const QString kNonFinite = QStringLiteral("В файле есть недопустимые координаты (NaN или бесконечность)");
const QString kNoGeometry = QStringLiteral("В файле нет геометрии");

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// Splits a line into whitespace-separated tokens.
QList<QByteArray> tokens(const QByteArray& line) {
    QList<QByteArray> out;
    qsizetype i = 0;
    const qsizetype n = line.size();
    while (i < n) {
        while (i < n && isSpace(line[i])) ++i;
        qsizetype j = i;
        while (j < n && !isSpace(line[j])) ++j;
        if (j > i) out.append(line.mid(i, j - i));
        i = j;
    }
    return out;
}

bool parseThree(const QList<QByteArray>& t, qsizetype first, double* v) {
    if (t.size() < first + 3) return false;
    for (int k = 0; k < 3; ++k) {
        bool ok = false;
        v[k] = t[first + k].toDouble(&ok);  // locale independent
        if (!ok) return false;
    }
    return true;
}

bool isBinaryStl(QFile& f) {
    const qint64 size = f.size();
    if (size < 84) return false;
    f.seek(80);
    const QByteArray raw = f.read(4);
    if (raw.size() != 4) return false;
    const auto* p = reinterpret_cast<const unsigned char*>(raw.constData());
    const quint64 count = quint64(p[0]) | (quint64(p[1]) << 8) | (quint64(p[2]) << 16) |
                          (quint64(p[3]) << 24);
    return quint64(84) + 50 * count == quint64(size);
}

constexpr int kLinesPerCancelCheck = 4096;
const QString kCancelled = QStringLiteral("Отменено");

bool isCancelled(const std::atomic_bool* cancel) {
    return cancel && cancel->load(std::memory_order_relaxed);
}

bool readBinaryStl(QFile& f, Accumulator* acc, QString* error, const std::atomic_bool* cancel) {
    f.seek(84);
    constexpr qsizetype kTri = 50;
    constexpr qsizetype kChunk = kTri * 1024;  // ~50 KB, below the 64 KB cancel-check bound
    while (!f.atEnd()) {
        if (isCancelled(cancel)) {
            *error = kCancelled;
            return false;
        }
        const QByteArray buf = f.read(kChunk);
        if (buf.isEmpty() || buf.size() % kTri != 0) {
            *error = kStlBroken;
            return false;
        }
        for (qsizetype off = 0; off < buf.size(); off += kTri) {
            for (int v = 0; v < 3; ++v) {
                float c[3];
                // Layout: normal(12) + 3 vertices(12 each) + attribute(2); little-endian floats.
                std::memcpy(c, buf.constData() + off + 12 + v * 12, sizeof(c));
                if (!acc->add(c[0], c[1], c[2])) {
                    *error = kNonFinite;
                    return false;
                }
            }
        }
    }
    return true;
}

bool readAsciiStl(QFile& f, Accumulator* acc, QString* error, const std::atomic_bool* cancel) {
    f.seek(0);
    int lineNo = 0;
    while (!f.atEnd()) {
        if (++lineNo % kLinesPerCancelCheck == 0 && isCancelled(cancel)) {
            *error = kCancelled;
            return false;
        }
        const QByteArray line = f.readLine();
        const QList<QByteArray> t = tokens(line);
        if (t.isEmpty() || t[0].compare("vertex", Qt::CaseInsensitive) != 0) continue;
        double v[3];
        if (!parseThree(t, 1, v)) {
            *error = kStlBroken;
            return false;
        }
        if (!acc->add(v[0], v[1], v[2])) {
            *error = kNonFinite;
            return false;
        }
    }
    return true;
}

bool readObj(QFile& f, Accumulator* acc, QString* error, const std::atomic_bool* cancel) {
    int lineNo = 0;
    while (!f.atEnd()) {
        if (++lineNo % kLinesPerCancelCheck == 0 && isCancelled(cancel)) {
            *error = kCancelled;
            return false;
        }
        const QByteArray line = f.readLine();
        // Leading spaces/tabs are allowed before the record keyword.
        qsizetype s = 0;
        while (s < line.size() && (line[s] == ' ' || line[s] == '\t')) ++s;
        if (line.size() - s < 2 || line[s] != 'v' || (line[s + 1] != ' ' && line[s + 1] != '\t'))
            continue;
        const QList<QByteArray> t = tokens(line.mid(s));
        double v[3];
        if (!parseThree(t, 1, v)) {
            *error = kObjBroken;
            return false;
        }
        if (!acc->add(v[0], v[1], v[2])) {
            *error = kNonFinite;
            return false;
        }
    }
    return true;
}

}  // namespace

bool readModelBounds(const QString& path, Bounds* out, QString* error) {
    return readModelBounds(path, out, error, nullptr);
}

bool readModelBounds(const QString& path, Bounds* out, QString* error,
                     const std::atomic_bool* cancel) {
    QString dummy;
    if (!error) error = &dummy;

    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix != QStringLiteral("stl") && suffix != QStringLiteral("obj")) {
        *error = QStringLiteral("Поддерживаются только STL и OBJ");
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("Не удалось открыть файл: %1").arg(f.errorString());
        return false;
    }

    Accumulator acc;
    bool ok = false;
    if (suffix == QStringLiteral("obj")) {
        ok = readObj(f, &acc, error, cancel);
    } else if (isBinaryStl(f)) {
        ok = readBinaryStl(f, &acc, error, cancel);
    } else {
        f.seek(0);
        const QByteArray head = f.read(512).trimmed();
        if (head.startsWith("solid")) {
            ok = readAsciiStl(f, &acc, error, cancel);
        } else {
            *error = kStlBroken;
        }
    }
    if (!ok) return false;
    if (!acc.any) {
        *error = kNoGeometry;
        return false;
    }
    if (out) *out = acc.b;
    return true;
}

}  // namespace ms
