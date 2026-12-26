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

// Lower-case suffixes without the dot: stl obj ply glb gltf 3mf fbx dae stp step usdz usd usda usdc.
QStringList supportedSuffixes();
bool isSupportedModel(const QString& path);
// Filter for QFileDialog, e.g. "3D-модели (*.stl *.obj ...)".
QString modelDialogFilter();

MaterialMode materialModeFor(const QString& path);

// Formats whose bounds the app reads itself (ModelBounds): stl, obj.
bool hasNativeBoundsReader(const QString& path);

// What an OBJ's material library looks like (header scan only, bounded reads).
struct ObjMaterialInfo {
    QStringList mtllibs;        // mtllib names found in the OBJ header (empty: no mtllib line)
    bool mtlFound = false;      // at least one of them exists next to the OBJ
    QString mtlName;            // first mtllib that was found
    QString missingName;        // first mtllib that was not found
    QStringList materialNames;  // distinct newmtl names across the found files
    QStringList texturedMaterials;  // those of them that have a map_* line
    bool scanIncomplete = false;    // a budget (files, bytes, materials) or the OBJ scan limit was hit
};
ObjMaterialInfo objMaterialInfo(const QString& objPath);
// User-facing (translated) warning about a missing / single-material MTL; empty when there is
// nothing to warn about (no mtllib line, or two and more materials).
QString objMaterialHint(const QString& objPath);
// The same from an already scanned library (no file access).
QString objMaterialHint(const ObjMaterialInfo& info);

// For an .obj: a file in the same folder with the same base name (case-insensitive) and a
// format that can carry colours (usdz, 3mf, glb, gltf, usd, usda, usdc, fbx, dae, ply; searched in
// this priority order). Returns its absolute path, or an empty string (no sibling, not an OBJ).
QString colourSiblingFor(const QString& objPath);

// Parses the "Scene bounding box: a <= x <= b, c <= y <= d, e <= z <= f" line of F3D's debug
// output. Accepts negative, decimal and exponent numbers and the ASCII "<=" form.
// Returns false when no such line exists, a number is not finite or a min exceeds its max.
bool parseF3dSceneBounds(const QString& f3dOutput, Bounds* out);

}  // namespace ms
