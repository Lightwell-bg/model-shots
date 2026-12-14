#pragma once

// Supported 3D formats, how their materials are rendered, and parsing of the scene bounds
// that `f3d --no-render --verbose=debug` prints for formats the app cannot read itself.

#include "ViewPresets.h"

#include <QString>
#include <QStringList>

namespace ms {

// How the model colours are produced in the render.
enum class MaterialMode {
    NeutralColor,   // file has no colours (STL): one neutral material from the settings
    FileMaterials,  // materials / textures / colours of the file as F3D reads them
    VertexColors    // per-vertex colours (PLY): needs --coloring-mode=direct
};

// Lower-case suffixes without the dot: stl obj ply glb gltf 3mf fbx dae stp step.
QStringList supportedSuffixes();
bool isSupportedModel(const QString& path);
// Filter for QFileDialog, e.g. "3D-модели (*.stl *.obj ...)".
QString modelDialogFilter();

MaterialMode materialModeFor(const QString& path);

// Formats whose bounds the app reads itself (ModelBounds): stl, obj.
bool hasNativeBoundsReader(const QString& path);

// Parses the "Scene bounding box: a <= x <= b, c <= y <= d, e <= z <= f" line of F3D's debug
// output. Accepts negative, decimal and exponent numbers and the ASCII "<=" form.
// Returns false when no such line exists, a number is not finite or a min exceeds its max.
bool parseF3dSceneBounds(const QString& f3dOutput, Bounds* out);

}  // namespace ms
