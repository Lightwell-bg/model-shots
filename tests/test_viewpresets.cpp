#include "ViewPresets.h"

#include <QFileInfo>
#include <QSet>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

using namespace ms;

namespace {

constexpr double kPi = 3.14159265358979323846;

double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
Vec3 scale(Vec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
Vec3 plus(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 minus(Vec3 a, Vec3 b) { return plus(a, scale(b, -1)); }
double len(Vec3 a) { return std::sqrt(dot(a, a)); }
Vec3 unit(Vec3 a) { return scale(a, 1.0 / len(a)); }
double deg(double rad) { return rad * 180.0 / kPi; }

// Rodrigues rotation of v about unit axis k by angle (radians, right-hand rule).
Vec3 rotate(Vec3 v, Vec3 k, double angle) {
    const double c = std::cos(angle), s = std::sin(angle);
    return plus(plus(scale(v, c), scale(cross(k, v), s)), scale(k, dot(k, v) * (1 - c)));
}

QList<Orientation> allOrientations() {
    QList<Orientation> out;
    for (Axis u : allowedUps())
        for (Axis f : allowedFronts(u)) out.append({u, f});
    return out;
}

QSet<Axis> toSet(const QList<Axis>& l) { return QSet<Axis>(l.begin(), l.end()); }

}  // namespace

class TestViewPresets : public QObject {
    Q_OBJECT
private slots:
    void allowedAxes() {
        QCOMPARE(toSet(allowedFronts(Axis::PosY)),
                 (QSet<Axis>{Axis::PosX, Axis::NegX, Axis::PosZ, Axis::NegZ}));
        QCOMPARE(toSet(allowedFronts(Axis::PosZ)),
                 (QSet<Axis>{Axis::PosX, Axis::NegX, Axis::PosY, Axis::NegY}));
        for (Axis u : allowedUps()) {
            QVERIFY(!allowedFronts(u).contains(u));
        }
        QVERIFY(!allowedFronts(Axis::PosZ).contains(Axis::NegZ));
        QVERIFY(!allowedFronts(Axis::PosY).contains(Axis::NegY));
    }

    void validity() {
        QVERIFY(!isValid({Axis::PosZ, Axis::PosZ}));
        QVERIFY(!isValid({Axis::PosZ, Axis::NegZ}));
        QVERIFY(!isValid({Axis::PosY, Axis::PosY}));
        QVERIFY(!isValid({Axis::PosY, Axis::NegY}));
        QVERIFY(isValid({Axis::PosZ, Axis::NegY}));
        QVERIFY(isValid({Axis::PosY, Axis::PosZ}));
        for (const Orientation& o : allOrientations()) QVERIFY(isValid(o));
    }

    void defaults() {
        QCOMPARE(defaultOrientation("stl").up, Axis::PosZ);
        QCOMPARE(defaultOrientation("STL").front, Axis::NegY);
        QCOMPARE(defaultOrientation("obj").up, Axis::PosY);
        QCOMPARE(defaultOrientation("obj").front, Axis::PosZ);
    }

    void rightVectorIsUCrossF() {
        const Vec3 r = rightVector({Axis::PosZ, Axis::NegY});
        QCOMPARE(r.x, 1.0);
        QCOMPARE(r.y, 0.0);
        QCOMPARE(r.z, 0.0);
        for (const Orientation& o : allOrientations()) {
            const Vec3 expect = cross(axisVector(o.up), axisVector(o.front));
            const Vec3 got = rightVector(o);
            QCOMPARE(got.x, expect.x);
            QCOMPARE(got.y, expect.y);
            QCOMPARE(got.z, expect.z);
        }
    }

    void cameraGeometry() {
        for (const Orientation& o : allOrientations()) {
            const Vec3 u = axisVector(o.up);
            const Vec3 f = axisVector(o.front);
            Vec3 pos[3];
            for (int i = 0; i < 3; ++i) {
                pos[i] = cameraPosition(o, kAllViews[i]);
                QVERIFY(std::abs(len(pos[i]) - 1.0) < 1e-12);
            }
            // Angle view: elevation 25 degrees above the horizon.
            const double elevation = deg(std::asin(dot(pos[2], u)));
            QVERIFY2(std::abs(elevation - 25.0) < 0.01, qPrintable(QString::number(elevation)));
            // Horizontal part of the angle view is 45 degrees away from the front.
            const Vec3 horiz = unit(minus(pos[2], scale(u, dot(pos[2], u))));
            const double az = deg(std::acos(dot(horiz, f)));
            QVERIFY2(std::abs(az - 45.0) < 0.01, qPrintable(QString::number(az)));
            // Front and side are horizontal.
            QVERIFY(std::abs(dot(pos[0], u)) < 1e-12);
            QVERIFY(std::abs(dot(pos[1], u)) < 1e-12);
            // Pairwise different.
            for (int i = 0; i < 3; ++i)
                for (int j = i + 1; j < 3; ++j) QVERIFY(len(minus(pos[i], pos[j])) > 0.1);
        }
    }

    void rodriguesAgreesWithCameraPosition() {
        for (const Orientation& o : allOrientations()) {
            const Vec3 u = axisVector(o.up);
            const Vec3 f = axisVector(o.front);
            for (View v : kAllViews) {
                const Vec3 azimuthed = rotate(f, u, azimuthDeg(v) * kPi / 180.0);
                // Camera right axis = (look direction) x (up) with look direction = -position.
                const Vec3 right = unit(cross(scale(azimuthed, -1), u));
                // A positive (upward) elevation moves the camera toward +U, which is a
                // negative right-hand rotation about the camera right axis.
                const Vec3 result = rotate(azimuthed, right, -elevationDeg(v) * kPi / 180.0);
                const Vec3 expect = cameraPosition(o, v);
                QVERIFY(len(minus(result, expect)) < 1e-9);
                if (v == View::Angle) QVERIFY(dot(result, u) > 0.4);
            }
        }
    }

    void extentsAndZoom() {
        const Bounds b{{0, 0, 0}, {60, 30, 80}};
        const Orientation o{Axis::PosZ, Axis::NegY};
        QVERIFY(std::abs(projectedExtent(b, o, View::Front) - 80.0) < 1e-9);
        QVERIFY(std::abs(projectedExtent(b, o, View::Side) - 80.0) < 1e-9);

        // Independent angle computation: camera on the (+X, -Y) diagonal, elevated 25 deg.
        const double el = 25.0 * kPi / 180.0;
        const Vec3 hDir = unit({1, -1, 0});
        const Vec3 horizPerp = unit({1, 1, 0});
        const Vec3 screenUp = minus(scale({0, 0, 1}, std::cos(el)), scale(hDir, std::sin(el)));
        const Vec3 half{30, 15, 40};
        double maxH = 0, maxV = 0;
        for (int i = 0; i < 8; ++i) {
            const Vec3 c{(i & 1) ? half.x : -half.x, (i & 2) ? half.y : -half.y, (i & 4) ? half.z : -half.z};
            maxH = std::max(maxH, std::abs(dot(c, horizPerp)));
            maxV = std::max(maxV, std::abs(dot(c, screenUp)));
        }
        const double expectedAngle = 2.0 * std::max(maxH, maxV);
        QVERIFY(std::abs(expectedAngle - 99.4) < 0.1);
        QVERIFY(std::abs(projectedExtent(b, o, View::Angle) - expectedAngle) < 1e-9);

        const double zoom = sharedZoom(b, o, 0.9);
        QVERIFY(std::abs(zoom - 0.9 * 80.0 / expectedAngle) < 1e-9);
        QVERIFY(std::abs(zoom - 0.7243) < 1e-3);
        QCOMPARE(sharedZoom({{0, 0, 0}, {0, 0, 0}}, o, 0.9), 0.0);
    }

    void renderArgs() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString model = QDir(tmp.path()).absoluteFilePath(QStringLiteral("Тест модели.stl"));
        const QString out = QDir(tmp.path()).absoluteFilePath(QStringLiteral("out.png"));
        const RenderSettings rs;
        const Orientation o{Axis::PosZ, Axis::NegY};

        const QStringList front = buildRenderArgs(model, out, o, View::Front, 0.7, rs);
        QVERIFY(front.contains("--no-config"));
        QVERIFY(front.contains("--camera-orthographic"));
        QVERIFY(front.contains("--resolution=1080,1080"));
        QVERIFY(front.contains("--camera-direction=0,1,0"));
        QVERIFY(front.contains("--camera-view-up=0,0,1"));
        QVERIFY(front.contains("--up=+Z"));
        QVERIFY(front.contains("--output=" + out));
        QCOMPARE(front.last(), QFileInfo(model).absoluteFilePath());
        QVERIFY(front.last().contains(QStringLiteral("Тест модели")));
        QVERIFY(std::any_of(front.begin(), front.end(), [](const QString& a) { return a.startsWith("--color="); }));
        for (const QString& a : front) QVERIFY(!a.contains(u'"'));

        const auto hasPrefix = [](const QStringList& l, const char* p) {
            return std::any_of(l.begin(), l.end(), [p](const QString& a) { return a.startsWith(p); });
        };
        QVERIFY(!hasPrefix(front, "--camera-azimuth-angle="));
        QVERIFY(!hasPrefix(front, "--camera-elevation-angle="));

        const QStringList side = buildRenderArgs(model, out, o, View::Side, 0.7, rs);
        QVERIFY(side.contains("--camera-azimuth-angle=90"));
        QVERIFY(!hasPrefix(side, "--camera-elevation-angle="));

        const QStringList angle = buildRenderArgs(model, out, o, View::Angle, 0.7, rs);
        QVERIFY(angle.contains("--camera-azimuth-angle=45"));
        QVERIFY(angle.contains("--camera-elevation-angle=25"));

        const QString obj = QDir(tmp.path()).absoluteFilePath(QStringLiteral("модель.obj"));
        const QStringList objArgs = buildRenderArgs(obj, out, {Axis::PosY, Axis::PosZ}, View::Front, 0.7, rs);
        QVERIFY(!hasPrefix(objArgs, "--color="));
        QVERIFY(objArgs.contains("--up=+Y"));
        QCOMPARE(objArgs.last(), QFileInfo(obj).absoluteFilePath());
    }

    void viewerArgs() {
        const QStringList a = buildViewerArgs(QStringLiteral("C:/x y/модель.stl"), {Axis::PosZ, Axis::NegY}, RenderSettings());
        QVERIFY(a.contains("--up=+Z"));
        QVERIFY(!a.contains("--camera-orthographic"));
        QVERIFY(a.last().endsWith(QStringLiteral("модель.stl")));
    }
};

QTEST_GUILESS_MAIN(TestViewPresets)
#include "test_viewpresets.moc"
