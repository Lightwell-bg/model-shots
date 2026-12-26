#include "ViewPresets.h"

#include "ModelFormats.h"

#include <QCoreApplication>
#include <QFileInfo>

#include <algorithm>
#include <cmath>

namespace ms {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kEps = 1e-6;

Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 mul(Vec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double length(Vec3 a) { return std::sqrt(dot(a, a)); }
Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
Vec3 normalized(Vec3 a) {
    const double len = length(a);
    return len > 0 ? mul(a, 1.0 / len) : a;
}
// Rodrigues rotation of v about the unit axis k by `deg` degrees.
Vec3 rotate(Vec3 v, Vec3 k, double deg) {
    const double t = deg * kPi / 180.0;
    const double c = std::cos(t), s = std::sin(t);
    return add(add(mul(v, c), mul(cross(k, v), s)), mul(k, dot(k, v) * (1.0 - c)));
}

QString num(double v) {
    // QString::number is locale independent (always '.' as decimal separator).
    if (std::abs(v) < 1e-12) v = 0.0;
    return QString::number(v, 'g', 10);
}

QString vecArg(Vec3 v) { return num(v.x) + ',' + num(v.y) + ',' + num(v.z); }

// Camera position and image-up of view `v` (see header for the rotation convention).
void viewBasis(const Frame& f, View v, Vec3* position, Vec3* up) {
    const Vec3 u = f.up;
    Vec3 p = rotate(f.front, u, azimuthDeg(v));
    Vec3 upv = u;
    const double el = elevationDeg(v);
    if (el != 0.0) {
        const Vec3 k = normalized(cross(p, u));  // k × p = U, so +el moves the camera up
        upv = rotate(u, k, el);
        p = rotate(p, k, el);
    }
    *position = normalized(p);
    *up = normalized(upv);
}

}  // namespace

QString viewName(View v) {
    switch (v) {
    case View::Front: return QStringLiteral("front");
    case View::Side: return QStringLiteral("side");
    case View::Back: return QStringLiteral("back");
    case View::Top: return QStringLiteral("top");
    case View::Bottom: return QStringLiteral("bottom");
    case View::Angle: return QStringLiteral("angle");
    }
    return {};
}

QString viewTitle(View v) {
    switch (v) {
    case View::Front: return QCoreApplication::translate("ViewPresets", "Спереди");
    case View::Side: return QCoreApplication::translate("ViewPresets", "Сбоку (справа)");
    case View::Back: return QCoreApplication::translate("ViewPresets", "Сзади");
    case View::Top: return QCoreApplication::translate("ViewPresets", "Сверху");
    case View::Bottom: return QCoreApplication::translate("ViewPresets", "Снизу");
    case View::Angle: return QCoreApplication::translate("ViewPresets", "Под углом ¾");
    }
    return {};
}

bool parseView(const QString& name, View* out) {
    for (View v : kAllViews) {
        if (viewName(v).compare(name.trimmed(), Qt::CaseInsensitive) == 0) {
            if (out) *out = v;
            return true;
        }
    }
    return false;
}

QString axisLabel(Axis a) {
    switch (a) {
    case Axis::PosX: return QStringLiteral("+X");
    case Axis::NegX: return QStringLiteral("-X");
    case Axis::PosY: return QStringLiteral("+Y");
    case Axis::NegY: return QStringLiteral("-Y");
    case Axis::PosZ: return QStringLiteral("+Z");
    case Axis::NegZ: return QStringLiteral("-Z");
    }
    return {};
}

bool parseAxis(const QString& label, Axis* out) {
    static const Axis all[] = {Axis::PosX, Axis::NegX, Axis::PosY,
                               Axis::NegY, Axis::PosZ, Axis::NegZ};
    for (Axis a : all) {
        if (axisLabel(a).compare(label.trimmed(), Qt::CaseInsensitive) == 0) {
            if (out) *out = a;
            return true;
        }
    }
    return false;
}

Vec3 axisVector(Axis a) {
    switch (a) {
    case Axis::PosX: return {1, 0, 0};
    case Axis::NegX: return {-1, 0, 0};
    case Axis::PosY: return {0, 1, 0};
    case Axis::NegY: return {0, -1, 0};
    case Axis::PosZ: return {0, 0, 1};
    case Axis::NegZ: return {0, 0, -1};
    }
    return {};
}

Axis nearestAxis(const Vec3& v) {
    const double ax = std::abs(v.x), ay = std::abs(v.y), az = std::abs(v.z);
    if (ax >= ay && ax >= az) return v.x >= 0 ? Axis::PosX : Axis::NegX;
    if (ay >= az) return v.y >= 0 ? Axis::PosY : Axis::NegY;
    return v.z >= 0 ? Axis::PosZ : Axis::NegZ;
}

QList<Axis> allowedUps() { return {Axis::PosZ, Axis::PosY}; }

QList<Axis> allowedFronts(Axis up) {
    if (up == Axis::PosY) return {Axis::PosZ, Axis::NegZ, Axis::PosX, Axis::NegX};
    if (up == Axis::PosZ) return {Axis::NegY, Axis::PosY, Axis::PosX, Axis::NegX};
    return {};
}

bool isValid(const Orientation& o) { return allowedFronts(o.up).contains(o.front); }

Orientation defaultOrientation(const QString& fileSuffix) {
    // Z-up formats (CAD / printing): front -Y. Y-up formats (glTF, FBX by spec; OBJ, DAE by
    // convention; USD/USDZ default to Y-up): front +Z.
    static const QStringList zUp{QStringLiteral("stl"), QStringLiteral("3mf"), QStringLiteral("ply"),
                                 QStringLiteral("stp"), QStringLiteral("step")};
    if (zUp.contains(fileSuffix.toLower())) return {Axis::PosZ, Axis::NegY};
    return {Axis::PosY, Axis::PosZ};
}

Frame frameFromOrientation(const Orientation& o) {
    return {axisVector(o.front), axisVector(o.up)};
}

bool isValidFrame(const Frame& f) {
    return std::abs(length(f.front) - 1.0) < kEps && std::abs(length(f.up) - 1.0) < kEps &&
           std::abs(dot(f.front, f.up)) < kEps;
}

bool frameFromCamera(const Vec3& position, const Vec3& focalPoint, const Vec3& viewUp,
                     bool snapToAxes, Frame* out) {
    const Vec3 dir = add(position, mul(focalPoint, -1.0));
    if (!std::isfinite(length(dir)) || length(dir) < 1e-12) return false;
    const Vec3 front = normalized(dir);
    const Vec3 upRaw = add(viewUp, mul(front, -dot(viewUp, front)));
    if (!std::isfinite(length(upRaw)) || length(upRaw) < 1e-9) return false;
    Frame f{front, normalized(upRaw)};
    if (snapToAxes) {
        const Axis fa = nearestAxis(f.front);
        const Vec3 fv = axisVector(fa);
        // Remove the front component so the up axis is chosen among the perpendicular ones.
        const Vec3 upPerp = add(f.up, mul(fv, -dot(f.up, fv)));
        if (length(upPerp) < 1e-9) return false;
        f = {fv, axisVector(nearestAxis(upPerp))};
    }
    if (!isValidFrame(f)) return false;
    if (out) *out = f;
    return true;
}

bool isAxisAligned(const Frame& f) {
    auto aligned = [](Vec3 v) {
        const Vec3 a = axisVector(nearestAxis(v));
        return std::abs(dot(a, v) - 1.0) < kEps;
    };
    return aligned(f.front) && aligned(f.up);
}

QString describeFrame(const Frame& f) {
    auto text = [](Vec3 v) {
        const Axis a = nearestAxis(v);
        if (std::abs(dot(axisVector(a), v) - 1.0) < kEps) return axisLabel(a);
        return QStringLiteral("(%1, %2, %3)")
            .arg(v.x, 0, 'f', 2).arg(v.y, 0, 'f', 2).arg(v.z, 0, 'f', 2);
    };
    return QCoreApplication::translate("ViewPresets", "фронт %1, верх %2").arg(text(f.front), text(f.up));
}

Vec3 rightVector(const Frame& f) { return cross(f.up, f.front); }

Vec3 cameraPosition(const Frame& f, View v) {
    Vec3 p, u;
    viewBasis(f, v, &p, &u);
    return p;
}

Vec3 screenUp(const Frame& f, View v) {
    Vec3 p, u;
    viewBasis(f, v, &p, &u);
    return u;
}

double azimuthDeg(View v) {
    switch (v) {
    case View::Side: return 90.0;
    case View::Back: return 180.0;
    case View::Angle: return kAngleAzimuthDeg;
    default: return 0.0;
    }
}

double elevationDeg(View v) {
    switch (v) {
    case View::Top: return 90.0;
    case View::Bottom: return -90.0;
    case View::Angle: return kAngleElevationDeg;
    default: return 0.0;
    }
}

double projectedExtent(const Bounds& b, const Frame& f, View v) {
    Vec3 p, up;
    viewBasis(f, v, &p, &up);
    const Vec3 right = cross(mul(p, -1.0), up);
    // Corners relative to the box centre (F3D's focal point), so extents are symmetric.
    const Vec3 half = mul(add(b.max, mul(b.min, -1.0)), 0.5);
    double maxX = 0, maxY = 0;
    for (int i = 0; i < 8; ++i) {
        const Vec3 corner{(i & 1) ? half.x : -half.x, (i & 2) ? half.y : -half.y,
                          (i & 4) ? half.z : -half.z};
        maxX = std::max(maxX, std::abs(dot(corner, right)));
        maxY = std::max(maxY, std::abs(dot(corner, up)));
    }
    return 2.0 * std::max(maxX, maxY);
}

double sharedZoom(const Bounds& b, const Frame& f, const QList<View>& views, double frameFill) {
    if (views.isEmpty()) return 0.0;
    const double eFront = projectedExtent(b, f, View::Front);
    double eMax = 0;
    for (View v : views) eMax = std::max(eMax, projectedExtent(b, f, v));
    if (eMax <= 0) return 0.0;
    if (eFront <= 1e-12 * eMax) return frameFill;  // degenerate front fit; F3D falls back itself
    return frameFill * eFront / eMax;
}

bool isStl(const QString& modelPath) {
    return QFileInfo(modelPath).suffix().compare(QStringLiteral("stl"), Qt::CaseInsensitive) == 0;
}

namespace {
void appendLook(QStringList& args, const QString& modelPath, const Frame& f,
                const RenderSettings& s) {
    args << QStringLiteral("--no-config")
         << QStringLiteral("--up=") + axisLabel(nearestAxis(f.up))
         << QStringLiteral("--camera-direction=") + vecArg(mul(f.front, -1.0))
         << QStringLiteral("--camera-view-up=") + vecArg(f.up)
         << QStringLiteral("--background-color=") + s.background
         << QStringLiteral("--anti-aliasing=") + s.antiAliasing;
    switch (materialModeFor(modelPath)) {
    case MaterialMode::NeutralColor:
        args << QStringLiteral("--color=") + s.stlColor
             << QStringLiteral("--metallic=") + num(s.stlMetallic)
             << QStringLiteral("--roughness=") + num(s.stlRoughness);
        break;
    case MaterialMode::VertexColors:
        args << QStringLiteral("--coloring-mode=direct");
        break;
    case MaterialMode::FileMaterials:
        break;  // F3D uses the materials of the file
    }
}
}  // namespace

QStringList buildRenderArgs(const QString& modelPath, const QString& outputPng, const Frame& f,
                            View v, double zoom, const RenderSettings& s) {
    QStringList args;
    appendLook(args, modelPath, f, s);
    args << QStringLiteral("--verbose=warning")
         << QStringLiteral("--resolution=%1,%1").arg(s.resolution)
         << QStringLiteral("--camera-orthographic")
         << QStringLiteral("--camera-zoom-factor=") + num(zoom);
    if (azimuthDeg(v) != 0.0) args << QStringLiteral("--camera-azimuth-angle=") + num(azimuthDeg(v));
    if (elevationDeg(v) != 0.0)
        args << QStringLiteral("--camera-elevation-angle=") + num(elevationDeg(v));
    args << QStringLiteral("--output=") + outputPng << QFileInfo(modelPath).absoluteFilePath();
    return args;
}

QStringList buildViewerArgs(const QString& modelPath, const Frame& f, const RenderSettings& s,
                            const QString& statefilePath) {
    QStringList args;
    appendLook(args, modelPath, f, s);
    if (!statefilePath.isEmpty()) args << QStringLiteral("--statefile-filename=") + statefilePath;
    args << QFileInfo(modelPath).absoluteFilePath();
    return args;
}

}  // namespace ms
