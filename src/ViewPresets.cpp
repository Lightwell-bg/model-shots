#include "ViewPresets.h"

#include <QFileInfo>

#include <algorithm>
#include <cmath>

namespace ms {
namespace {

constexpr double kPi = 3.14159265358979323846;

Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 mul(Vec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
Vec3 normalized(Vec3 a) {
    const double len = std::sqrt(dot(a, a));
    return len > 0 ? mul(a, 1.0 / len) : a;
}

QString num(double v) {
    // QString::number is locale independent (always '.' as decimal separator).
    if (std::abs(v) < 1e-12) v = 0.0;
    return QString::number(v, 'g', 10);
}

QString vecArg(Vec3 v) { return num(v.x) + ',' + num(v.y) + ',' + num(v.z); }

// Screen basis of the camera for view `v`: right and up, both unit and orthogonal.
void screenBasis(const Orientation& o, View v, Vec3* right, Vec3* up) {
    const Vec3 p = cameraPosition(o, v);
    const Vec3 u = axisVector(o.up);
    const Vec3 upOrtho = normalized(add(u, mul(p, -dot(u, p))));
    *up = upOrtho;
    *right = cross(mul(p, -1.0), upOrtho);
}

}  // namespace

QString viewName(View v) {
    switch (v) {
    case View::Front: return QStringLiteral("front");
    case View::Side: return QStringLiteral("side");
    case View::Angle: return QStringLiteral("angle");
    }
    return {};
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

QList<Axis> allowedUps() { return {Axis::PosZ, Axis::PosY}; }

QList<Axis> allowedFronts(Axis up) {
    if (up == Axis::PosY) return {Axis::PosZ, Axis::NegZ, Axis::PosX, Axis::NegX};
    if (up == Axis::PosZ) return {Axis::NegY, Axis::PosY, Axis::PosX, Axis::NegX};
    return {};
}

bool isValid(const Orientation& o) { return allowedFronts(o.up).contains(o.front); }

Orientation defaultOrientation(const QString& fileSuffix) {
    if (fileSuffix.compare(QStringLiteral("stl"), Qt::CaseInsensitive) == 0)
        return {Axis::PosZ, Axis::NegY};
    return {Axis::PosY, Axis::PosZ};
}

Vec3 rightVector(const Orientation& o) {
    return cross(axisVector(o.up), axisVector(o.front));
}

Vec3 cameraPosition(const Orientation& o, View v) {
    const Vec3 f = axisVector(o.front);
    const Vec3 r = rightVector(o);
    const Vec3 u = axisVector(o.up);
    switch (v) {
    case View::Front: return f;
    case View::Side: return r;
    case View::Angle: {
        const double el = kAngleElevationDeg * kPi / 180.0;
        const Vec3 h = normalized(add(f, r));
        return normalized(add(mul(h, std::cos(el)), mul(u, std::sin(el))));
    }
    }
    return f;
}

double azimuthDeg(View v) {
    switch (v) {
    case View::Front: return 0.0;
    case View::Side: return kSideAzimuthDeg;
    case View::Angle: return kAngleAzimuthDeg;
    }
    return 0.0;
}

double elevationDeg(View v) { return v == View::Angle ? kAngleElevationDeg : 0.0; }

double projectedExtent(const Bounds& b, const Orientation& o, View v) {
    Vec3 right, up;
    screenBasis(o, v, &right, &up);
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

double sharedZoom(const Bounds& b, const Orientation& o, double frameFill) {
    const double eFront = projectedExtent(b, o, View::Front);
    double eMax = 0;
    for (View v : kAllViews) eMax = std::max(eMax, projectedExtent(b, o, v));
    if (eMax <= 0) return 0.0;
    if (eFront <= 1e-12 * eMax) return frameFill;  // degenerate front fit; F3D falls back itself
    return frameFill * eFront / eMax;
}

bool isStl(const QString& modelPath) {
    return QFileInfo(modelPath).suffix().compare(QStringLiteral("stl"), Qt::CaseInsensitive) == 0;
}

namespace {
void appendLook(QStringList& args, const QString& modelPath, const Orientation& o,
                const RenderSettings& s) {
    args << QStringLiteral("--no-config")
         << QStringLiteral("--up=") + axisLabel(o.up)
         << QStringLiteral("--camera-direction=") + vecArg(mul(axisVector(o.front), -1.0))
         << QStringLiteral("--camera-view-up=") + vecArg(axisVector(o.up))
         << QStringLiteral("--background-color=") + s.background
         << QStringLiteral("--anti-aliasing=") + s.antiAliasing;
    if (isStl(modelPath)) {
        args << QStringLiteral("--color=") + s.stlColor
             << QStringLiteral("--metallic=") + num(s.stlMetallic)
             << QStringLiteral("--roughness=") + num(s.stlRoughness);
    }
}
}  // namespace

QStringList buildRenderArgs(const QString& modelPath, const QString& outputPng,
                            const Orientation& o, View v, double zoom,
                            const RenderSettings& s) {
    QStringList args;
    appendLook(args, modelPath, o, s);
    args << QStringLiteral("--verbose=warning")
         << QStringLiteral("--resolution=%1,%1").arg(s.resolution)
         << QStringLiteral("--camera-orthographic")
         << QStringLiteral("--camera-zoom-factor=") + num(zoom);
    if (azimuthDeg(v) != 0.0) args << QStringLiteral("--camera-azimuth-angle=") + num(azimuthDeg(v));
    if (elevationDeg(v) != 0.0)
        args << QStringLiteral("--camera-elevation-angle=") + num(elevationDeg(v));
    // F3D expands {template} variables in --output: callers must pass a brace-free path.
    args << QStringLiteral("--output=") + outputPng
         << QFileInfo(modelPath).absoluteFilePath();
    return args;
}

QStringList buildViewerArgs(const QString& modelPath, const Orientation& o,
                            const RenderSettings& s) {
    QStringList args;
    appendLook(args, modelPath, o, s);
    args << QFileInfo(modelPath).absoluteFilePath();
    return args;
}

}  // namespace ms
