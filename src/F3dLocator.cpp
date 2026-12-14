#include "F3dLocator.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

namespace ms {

QString locateF3d(const QString& configuredPath, const QString& appDir) {
    if (!configuredPath.trimmed().isEmpty() && QFileInfo(configuredPath).isFile())
        return QDir::cleanPath(configuredPath);

    const QDir dir(appDir);
    const QString bundled = dir.filePath(QStringLiteral("f3d/bin/f3d.exe"));
    if (QFileInfo(bundled).isFile()) return QDir::cleanPath(bundled);
    const QString beside = dir.filePath(QStringLiteral("f3d.exe"));
    if (QFileInfo(beside).isFile()) return QDir::cleanPath(beside);

    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("f3d"));
    if (!onPath.isEmpty()) return QDir::cleanPath(onPath);
    return {};
}

QString parseF3dVersion(const QString& versionOutput) {
    static const QRegularExpression re(QStringLiteral("F3D\\s+(\\d+\\.\\d+\\.\\d+)"));
    const QRegularExpressionMatch m = re.match(versionOutput);
    return m.hasMatch() ? m.captured(1) : QString();
}

}  // namespace ms
