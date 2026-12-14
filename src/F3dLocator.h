#pragma once

#include <QString>

namespace ms {

inline const QString kTestedF3dVersion = QStringLiteral("4.0.1");

// Finds f3d.exe: configured path, appDir/f3d/bin/f3d.exe, appDir/f3d.exe, PATH.
// Returns an empty string when nothing is found.
QString locateF3d(const QString& configuredPath, const QString& appDir);

// Extracts "x.y.z" from the output of `f3d --version`; empty string if not found.
QString parseF3dVersion(const QString& versionOutput);

}  // namespace ms
