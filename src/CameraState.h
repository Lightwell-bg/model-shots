#pragma once

// Reads the camera that the F3D viewer saved with Ctrl+Shift+S (--statefile-filename).

#include "ViewPresets.h"

#include <QString>
#include <QStringList>

namespace ms {

// Parses an F3D 4.0.1 statefile:
//   {"camera": {"position":[x,y,z], "focal_point":[x,y,z], "view_up":[x,y,z], ...},
//    "options": {...}, "files": [...]}
// Every array must hold exactly three finite numbers. On failure returns false and fills
// `error` (Russian, user-facing) when it is not null; outputs are left untouched.
bool readStatefileCamera(const QString& path, Vec3* position, Vec3* focalPoint, Vec3* viewUp,
                         QString* error, QStringList* files = nullptr);

}  // namespace ms
