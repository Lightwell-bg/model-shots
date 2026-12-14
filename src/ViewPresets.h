#pragma once

// Camera presets for the three product views and the F3D command lines that render them.
//
// Conventions (documented in README):
//   U = model "up" axis (+Y or +Z), F = axis the model front faces (perpendicular to U),
//   R = U x F = the model's right side as seen by a viewer standing in front of it.
//   Camera position directions (unit vector from model centre to camera):
//     front = F, side = R, angle = normalize(H cos25 + U sin25) with H = normalize(F + R).
//
// F3D 4.0.1 fits the camera to the projected bounding box of the model (the larger side
// of that projection fills `zoom` of the frame). To get the same scale in all three views,
// every view starts from the same reset (direction -F, view-up U, same zoom) and is then
// rotated around the focal point with --camera-azimuth-angle / --camera-elevation-angle.
// Rotation keeps the orthographic scale, and the shared zoom is chosen so that the most
// demanding view still fits: zoom = frameFill * E_front / max(E_front, E_side, E_angle).

#include <QList>
#include <QString>
#include <QStringList>

#include <array>

namespace ms {

enum class Axis { PosX, NegX, PosY, NegY, PosZ, NegZ };
enum class View { Front, Side, Angle };

inline constexpr std::array<View, 3> kAllViews{View::Front, View::Side, View::Angle};
inline constexpr double kAngleElevationDeg = 25.0;
inline constexpr double kAngleAzimuthDeg = 45.0;
inline constexpr double kSideAzimuthDeg = 90.0;

struct Vec3 {
    double x = 0, y = 0, z = 0;
};

struct Orientation {
    Axis up = Axis::PosZ;
    Axis front = Axis::NegY;
};

struct Bounds {
    Vec3 min;
    Vec3 max;
};

// Non-critical render constants, loaded from config.ini (see AppConfig).
struct RenderSettings {
    int resolution = 1080;            // square output, pixels
    QString background = "#F2F2F2";   // neutral light grey
    QString stlColor = "#B8BCC2";     // neutral material for STL (no own colours)
    double stlMetallic = 0.0;
    double stlRoughness = 0.6;
    double frameFill = 0.9;           // share of the frame used by the largest view
    QString antiAliasing = "fxaa";
    int timeoutSec = 120;             // per view
};

QString viewName(View v);             // "front", "side", "angle"
QString axisLabel(Axis a);            // "+X", "-Y", ...
bool parseAxis(const QString& label, Axis* out);
Vec3 axisVector(Axis a);

QList<Axis> allowedUps();             // {+Z, +Y}
QList<Axis> allowedFronts(Axis up);   // axes perpendicular to up
bool isValid(const Orientation& o);
Orientation defaultOrientation(const QString& fileSuffix);   // stl -> +Z/-Y, otherwise +Y/+Z

Vec3 rightVector(const Orientation& o);                   // U x F
Vec3 cameraPosition(const Orientation& o, View v);        // unit, centre -> camera
double azimuthDeg(View v);
double elevationDeg(View v);

// Largest side of the bounding box projected on the view plane of `v`.
double projectedExtent(const Bounds& b, const Orientation& o, View v);
// Shared zoom factor for all three views (see header comment). Returns 0 for empty bounds.
double sharedZoom(const Bounds& b, const Orientation& o, double frameFill);

bool isStl(const QString& modelPath);

// Arguments for one offscreen render (no shell involved; each item is one argv entry).
QStringList buildRenderArgs(const QString& modelPath, const QString& outputPng,
                            const Orientation& o, View v, double zoom,
                            const RenderSettings& s);
// Arguments for the interactive viewer window.
QStringList buildViewerArgs(const QString& modelPath, const Orientation& o,
                            const RenderSettings& s);

}  // namespace ms
