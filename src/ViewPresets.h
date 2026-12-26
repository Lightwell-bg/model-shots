#pragma once

// Camera presets for the product views and the F3D command lines that render them.
//
// A view rig is described by a Frame: F = unit vector from the model centre towards the
// viewer of the FRONT view, U = unit "up" of the model, F ⟂ U. R = U × F is the model's
// right side as seen by a viewer standing in front of it. A Frame comes either from two
// axes chosen in the UI (Orientation) or from the camera the user left in the F3D viewer
// (frameFromCamera, optionally snapped to the nearest axes).
//
// Every view = the front camera rotated around the focal point:
//   azimuth a about U, then elevation e about (p × U) (positive = camera moves up):
//   front 0/0, side (right) 90/0, back 180/0, top 0/+90, bottom 0/−90, angle 45/+25.
//   So top looks down with the model's back at the top of the image, bottom looks up with
//   the model's front at the top of the image, angle = normalize(H cos25 + U sin25),
//   H = normalize(F + R).
//
// F3D 4.0.1 fits the camera to the projected bounding box of the model (the larger side
// of that projection fills `zoom` of the frame). All views therefore start from the same
// reset (direction −F, view-up U, same zoom) and are rotated with --camera-azimuth-angle /
// --camera-elevation-angle; rotation keeps the orthographic scale. The shared zoom is chosen
// so that the most demanding selected view still fits:
//   zoom = frameFill * E_front / max over selected views E_v.

#include <QList>
#include <QString>
#include <QStringList>

#include <array>

namespace ms {

enum class Axis { PosX, NegX, PosY, NegY, PosZ, NegZ };
enum class View { Front, Side, Back, Top, Bottom, Angle };

inline constexpr std::array<View, 6> kAllViews{View::Front, View::Side,   View::Back,
                                               View::Top,   View::Bottom, View::Angle};
inline constexpr double kAngleElevationDeg = 25.0;
inline constexpr double kAngleAzimuthDeg = 45.0;

struct Vec3 {
    double x = 0, y = 0, z = 0;
};

struct Orientation {
    Axis up = Axis::PosZ;
    Axis front = Axis::NegY;
};

// Orthonormal view rig (see header comment).
struct Frame {
    Vec3 front{0, -1, 0};
    Vec3 up{0, 0, 1};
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

QString viewName(View v);             // file suffix: front, side, back, top, bottom, angle
QString viewTitle(View v);            // translated UI title, e.g. "Спереди" / "Front"
bool parseView(const QString& name, View* out);
QString axisLabel(Axis a);            // "+X", "-Y", ...
bool parseAxis(const QString& label, Axis* out);
Vec3 axisVector(Axis a);
Axis nearestAxis(const Vec3& v);      // axis with the largest |component| (ties: X, Y, Z)

QList<Axis> allowedUps();             // {+Z, +Y}
QList<Axis> allowedFronts(Axis up);   // axes perpendicular to up
bool isValid(const Orientation& o);
Orientation defaultOrientation(const QString& fileSuffix);   // stl 3mf ply stp step -> +Z/-Y, otherwise +Y/+Z

Frame frameFromOrientation(const Orientation& o);
bool isValidFrame(const Frame& f);    // both unit and orthogonal (1e-6)
// Frame from an F3D camera: front = normalize(position − focal), up = view-up made
// orthogonal to it. With snapToAxes, front becomes its nearest axis and up the nearest
// axis perpendicular to that. Returns false for degenerate input.
bool frameFromCamera(const Vec3& position, const Vec3& focalPoint, const Vec3& viewUp,
                     bool snapToAxes, Frame* out);
// True when both vectors of the frame are coordinate axes.
bool isAxisAligned(const Frame& f);
// Short translated description, e.g. "фронт −Y, верх +Z" or "фронт (−0.71, 0.71, 0), верх …".
QString describeFrame(const Frame& f);

Vec3 rightVector(const Frame& f);                         // U x F
Vec3 cameraPosition(const Frame& f, View v);              // unit, centre -> camera
Vec3 screenUp(const Frame& f, View v);                    // unit, image "up" of that view
double azimuthDeg(View v);
double elevationDeg(View v);

// Largest side of the bounding box projected on the image plane of `v`.
double projectedExtent(const Bounds& b, const Frame& f, View v);
// Shared zoom factor for the given views (see header comment). Returns 0 for empty bounds
// or an empty view list.
double sharedZoom(const Bounds& b, const Frame& f, const QList<View>& views, double frameFill);

bool isStl(const QString& modelPath);

// Arguments for one offscreen render (no shell involved; each item is one argv entry).
// `outputPng` must not contain '{' or '}' (F3D expands templates in --output).
QStringList buildRenderArgs(const QString& modelPath, const QString& outputPng,
                            const Frame& f, View v, double zoom, const RenderSettings& s);
// Arguments for the interactive viewer window, starting at the front view of `f`.
// When `statefilePath` is not empty it is passed as --statefile-filename, so Ctrl+Shift+S
// in the viewer writes the current camera there (path must be brace-free).
QStringList buildViewerArgs(const QString& modelPath, const Frame& f, const RenderSettings& s,
                            const QString& statefilePath = QString());

}  // namespace ms
