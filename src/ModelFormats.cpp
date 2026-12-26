#include "ModelFormats.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

#include <cmath>

namespace ms {

QStringList supportedSuffixes() {
    return {QStringLiteral("stl"),  QStringLiteral("obj"), QStringLiteral("ply"),
            QStringLiteral("glb"),  QStringLiteral("gltf"), QStringLiteral("3mf"),
            QStringLiteral("fbx"),  QStringLiteral("dae"), QStringLiteral("stp"),
            QStringLiteral("step"), QStringLiteral("usdz"), QStringLiteral("usd"),
            QStringLiteral("usda"), QStringLiteral("usdc")};
}

bool isSupportedModel(const QString& path) {
    return supportedSuffixes().contains(QFileInfo(path).suffix().toLower());
}

QString modelDialogFilter() {
    QStringList patterns;
    for (const QString& s : supportedSuffixes()) patterns << QStringLiteral("*.") + s;
    return QCoreApplication::translate("ModelFormats", "3D-модели (%1)").arg(patterns.join(u' '));
}

MaterialMode materialModeFor(const QString& path) {
    const QString s = QFileInfo(path).suffix().toLower();
    if (s == QStringLiteral("stl")) return MaterialMode::NeutralColor;
    if (s == QStringLiteral("ply")) return MaterialMode::VertexColors;
    return MaterialMode::FileMaterials;
}

bool hasNativeBoundsReader(const QString& path) {
    const QString s = QFileInfo(path).suffix().toLower();
    return s == QStringLiteral("stl") || s == QStringLiteral("obj");
}

namespace {

constexpr qint64 kObjHeaderBytes = 64 * 1024;  // mtllib is declared at the top of the file
constexpr int kObjHeaderLines = 500;
constexpr qint64 kMtlMaxBytes = 1024 * 1024;       // per MTL file
constexpr qint64 kMtlTotalBytes = 4 * 1024 * 1024;  // across all MTL files
constexpr int kMtlMaxFiles = 16;
constexpr int kMaxMaterials = 10000;

// Text after the keyword, trimmed (file names may contain spaces).
QString restOfLine(const QByteArray& line, int keywordLen) {
    return QString::fromUtf8(line.mid(keywordLen)).trimmed();
}

bool startsWithKeyword(const QByteArray& line, const char* kw, int* len) {
    const int n = int(qstrlen(kw));
    if (line.size() <= n || line.left(n).toLower() != kw) return false;
    const char c = line.at(n);
    if (c != ' ' && c != '\t') return false;
    *len = n;
    return true;
}

}  // namespace

ObjMaterialInfo objMaterialInfo(const QString& objPath) {
    ObjMaterialInfo info;
    QFile obj(objPath);
    if (!obj.open(QIODevice::ReadOnly)) return info;

    // Bounded scan of the header: the OBJ can be tens of MB. The header ends at the first face
    // line; hitting a scan limit before that (or before EOF) means later mtllib lines may be unseen.
    QStringList rawLines;  // rest of each distinct "mtllib" line
    qint64 read = 0;
    int lines = 0;
    bool reachedGeometry = false;
    while (!obj.atEnd()) {
        if (read >= kObjHeaderBytes || lines >= kObjHeaderLines) {
            info.scanIncomplete = true;
            break;
        }
        const QByteArray line = obj.readLine(4096);
        read += line.size();
        ++lines;
        const QByteArray t = line.trimmed();
        int kw = 0;
        if (startsWithKeyword(t, "mtllib", &kw)) {
            const QString rest = restOfLine(t, kw);
            if (!rest.isEmpty() && !rawLines.contains(rest)) rawLines << rest;
        } else if (startsWithKeyword(t, "f", &kw)) {
            reachedGeometry = true;
            break;
        }
    }
    obj.close();
    Q_UNUSED(reachedGeometry);
    if (rawLines.isEmpty()) return info;

    const QDir dir = QFileInfo(objPath).absoluteDir();
    auto exists = [&dir](const QString& n) { return QFileInfo(dir.filePath(n)).isFile(); };

    // "mtllib a.mtl b.mtl": the whole rest of the line is tried as one file name first (names may
    // contain spaces); only if that file does not exist is the line split on whitespace.
    QStringList candidates;
    QSet<QString> seen;
    auto addCandidate = [&](const QString& n) {
        if (seen.contains(n)) return;
        seen.insert(n);
        candidates << n;
    };
    for (const QString& rest : rawLines) {
        if (exists(rest)) {
            addCandidate(rest);
        } else {
            for (const QString& part : rest.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts))
                addCandidate(part);
        }
    }
    if (candidates.size() > kMtlMaxFiles) {
        info.scanIncomplete = true;
        candidates = candidates.mid(0, kMtlMaxFiles);
    }
    info.mtllibs = candidates;

    qint64 budget = kMtlTotalBytes;
    QSet<QString> materialSet;
    QSet<QString> texturedSet;
    for (const QString& name : info.mtllibs) {
        const QFileInfo fi(dir.filePath(name));
        QFile mtl(fi.absoluteFilePath());
        if (!fi.isFile() || !mtl.open(QIODevice::ReadOnly)) {
            if (info.missingName.isEmpty()) info.missingName = name;
            continue;
        }
        info.mtlFound = true;
        if (info.mtlName.isEmpty()) info.mtlName = name;
        if (budget <= 0) {
            info.scanIncomplete = true;
            continue;
        }
        const qint64 want = qMin(kMtlMaxBytes, budget);
        const QByteArray data = mtl.read(want);
        budget -= data.size();
        if (!mtl.atEnd()) info.scanIncomplete = true;
        QString current;
        for (const QByteArray& raw : data.split('\n')) {
            const QByteArray line = raw.trimmed();
            int len = 0;
            if (startsWithKeyword(line, "newmtl", &len)) {
                current = restOfLine(line, len);
                if (current.isEmpty()) continue;
                if (!materialSet.contains(current)) {
                    if (materialSet.size() >= kMaxMaterials) {
                        info.scanIncomplete = true;
                        break;
                    }
                    materialSet.insert(current);
                    info.materialNames << current;
                }
            } else if (!current.isEmpty() && line.size() > 4 && line.left(4).toLower() == "map_") {
                texturedSet.insert(current);
            }
        }
    }
    for (const QString& m : info.materialNames)
        if (texturedSet.contains(m)) info.texturedMaterials << m;
    return info;
}

QString objMaterialHint(const QString& objPath) { return objMaterialHint(objMaterialInfo(objPath)); }

QString objMaterialHint(const ObjMaterialInfo& info) {
    if (info.mtllibs.isEmpty()) return {};
    // A budget or scan limit was hit: the picture is incomplete, so no definitive warning.
    if (info.scanIncomplete) return {};
    if (!info.mtlFound)
        return QCoreApplication::translate("ModelFormats",
                                           "Файл материалов %1 не найден — модель будет серой.")
            .arg(info.missingName);
    if (info.materialNames.size() >= 2) return {};
    const QString advice = QCoreApplication::translate("ModelFormats",
                                                       "Для цветной модели экспортируйте USDZ, GLB или 3MF.");
    if (info.materialNames.isEmpty())
        return QCoreApplication::translate("ModelFormats",
                                           "В %1 нет материалов — модель будет одноцветной. %2")
            .arg(info.mtlName, advice);
    if (!info.texturedMaterials.isEmpty()) return {};  // one material, but with a texture map
    return QCoreApplication::translate("ModelFormats",
                                       "В %1 найден только один материал (%2) без текстуры — скорее всего, "
                                       "модель будет одноцветной. %3")
        .arg(info.mtlName, info.materialNames.first(), advice);
}

QString colourSiblingFor(const QString& objPath) {
    const QFileInfo obj(objPath);
    if (obj.suffix().compare(QStringLiteral("obj"), Qt::CaseInsensitive) != 0) return {};
    static const QStringList priority{QStringLiteral("usdz"), QStringLiteral("3mf"),  QStringLiteral("glb"),
                                      QStringLiteral("gltf"), QStringLiteral("usd"),  QStringLiteral("usda"),
                                      QStringLiteral("usdc"), QStringLiteral("fbx"),  QStringLiteral("dae"),
                                      QStringLiteral("ply")};
    const QString base = obj.completeBaseName();
    const QFileInfoList entries = obj.absoluteDir().entryInfoList(QDir::Files);
    for (const QString& suffix : priority) {
        for (const QFileInfo& e : entries) {
            if (e.completeBaseName().compare(base, Qt::CaseInsensitive) == 0 &&
                e.suffix().compare(suffix, Qt::CaseInsensitive) == 0)
                return e.absoluteFilePath();
        }
    }
    return {};
}

bool parseF3dSceneBounds(const QString& f3dOutput, Bounds* out) {
    static const QString num = QStringLiteral("([-+]?(?:\\d+\\.?\\d*|\\.\\d+)(?:[eE][-+]?\\d+)?)");
    static const QString le = QStringLiteral("(?:\\x{2264}|<=)");
    static const QString axis = QStringLiteral("\\s*") + num + QStringLiteral("\\s*") + le +
                                QStringLiteral("\\s*%1\\s*") + le + QStringLiteral("\\s*") + num;
    static const QRegularExpression re(
        QStringLiteral("Scene bounding box:\\s*") + axis.arg(QStringLiteral("x")) +
        QStringLiteral("\\s*,") + axis.arg(QStringLiteral("y")) + QStringLiteral("\\s*,") +
        axis.arg(QStringLiteral("z")));

    const QRegularExpressionMatch m = re.match(f3dOutput);
    if (!m.hasMatch()) return false;
    double v[6];
    for (int i = 0; i < 6; ++i) {
        bool ok = false;
        v[i] = m.captured(i + 1).toDouble(&ok);
        if (!ok || !std::isfinite(v[i])) return false;
    }
    if (v[0] > v[1] || v[2] > v[3] || v[4] > v[5]) return false;
    if (out) {
        out->min = {v[0], v[2], v[4]};
        out->max = {v[1], v[3], v[5]};
    }
    return true;
}

}  // namespace ms
