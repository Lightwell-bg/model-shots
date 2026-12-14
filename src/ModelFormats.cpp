#include "ModelFormats.h"

#include <QFileInfo>
#include <QRegularExpression>

#include <cmath>

namespace ms {

QStringList supportedSuffixes() {
    return {QStringLiteral("stl"),  QStringLiteral("obj"), QStringLiteral("ply"),
            QStringLiteral("glb"),  QStringLiteral("gltf"), QStringLiteral("3mf"),
            QStringLiteral("fbx"),  QStringLiteral("dae"), QStringLiteral("stp"),
            QStringLiteral("step")};
}

bool isSupportedModel(const QString& path) {
    return supportedSuffixes().contains(QFileInfo(path).suffix().toLower());
}

QString modelDialogFilter() {
    QStringList patterns;
    for (const QString& s : supportedSuffixes()) patterns << QStringLiteral("*.") + s;
    return QStringLiteral("3D-модели (%1)").arg(patterns.join(u' '));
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
