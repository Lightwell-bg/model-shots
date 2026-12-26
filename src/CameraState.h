#pragma once

// Reads the camera that the F3D viewer saved with Ctrl+Shift+S (--statefile-filename).

#include "LazyText.h"
#include "ViewPresets.h"

#include <QString>
#include <QStringList>

namespace ms {

// Parses an F3D 4.0.1 statefile:
//   {"camera": {"position":[x,y,z], "focal_point":[x,y,z], "view_up":[x,y,z], ...},
//    "options": {...}, "files": [...]}
// Every array must hold exactly three finite numbers. On failure returns false and fills
// `error` (user-facing, translated) when it is not null; outputs are left untouched.
// `errorText` receives the same error in a form that can be translated again later.
bool readStatefileCamera(const QString& path, Vec3* position, Vec3* focalPoint, Vec3* viewUp,
                         QString* error, QStringList* files = nullptr, LazyText* errorText = nullptr);

}  // namespace ms
