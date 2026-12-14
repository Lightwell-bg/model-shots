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

bool near(Vec3 a, Vec3 b, double eps = 1e-9) { return len(minus(a, b)) < eps; }

QString str(Vec3 v) { return QStringLiteral("(%1, %2, %3)").arg(v.x).arg(v.y).arg(v.z); }

QList<Orientation> allOrientations() {
    QList<Orientation> out;
    for (Axis u : allowedUps())
        for (Axis f : allowedFronts(u)) out.append({u, f});
    return out;
}

QSet<Axis> toSet(const QList<Axis>& l) { return QSet<Axis>(l.begin(), l.end()); }

QList<View> allViewsList() { return QList<View>(kAllViews.begin(), kAllViews.end()); }

bool hasPrefix(const QStringList& l, const char* p) {
    return std::any_of(l.begin(), l.end(), [p](const QString& a) { return a.startsWith(p); });
}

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

    void parseViewNames() {
        for (View v : kAllViews) {
            View out = View::Front;
            QVERIFY(parseView(viewName(v), &out));
            QCOMPARE(out, v);
        }
        View out = View::Angle;
        QVERIFY(parseView(QStringLiteral(" TOP "), &out));
        QCOMPARE(out, View::Top);
        QVERIFY(!parseView(QStringLiteral("left"), &out));
        QVERIFY(!parseView(QString(), &out));
        QCOMPARE(out, View::Top);  // untouched on failure
        QCOMPARE(kAllViews.size(), size_t(6));
    }

    void frameFromOrientationIsValid() {
        for (const Orientation& o : allOrientations()) {
            const Frame f = frameFromOrientation(o);
            QVERIFY(isValidFrame(f));
            QVERIFY(isAxisAligned(f));
            QVERIFY(near(f.front, axisVector(o.front), 1e-12));
            QVERIFY(near(f.up, axisVector(o.up), 1e-12));
        }
        QVERIFY(!isValidFrame({{0, 0, 1}, {0, 0, 1}}));
        QVERIFY(!isValidFrame({{0, 0, 2}, {1, 0, 0}}));
    }

    void rightVectorIsUCrossF() {
        const Vec3 r = rightVector(frameFromOrientation({Axis::PosZ, Axis::NegY}));
        QCOMPARE(r.x, 1.0);
        QCOMPARE(r.y, 0.0);
        QCOMPARE(r.z, 0.0);
        for (const Orientation& o : allOrientations()) {
            const Vec3 expect = cross(axisVector(o.up), axisVector(o.front));
            const Vec3 got = rightVector(frameFromOrientation(o));
            QVERIFY(near(got, expect, 1e-12));
        }
    }

    void cameraGeometry() {
        const double c25 = std::cos(25.0 * kPi / 180.0), s25 = std::sin(25.0 * kPi / 180.0);
        for (const Orientation& o : allOrientations()) {
            const Frame fr = frameFromOrientation(o);
            const Vec3 F = fr.front, U = fr.up, R = cross(U, F);
            const Vec3 H = unit(plus(F, R));

            const QHash<View, Vec3> expectPos{
                {View::Front, F},
                {View::Side, R},
                {View::Back, scale(F, -1)},
                {View::Top, U},
                {View::Bottom, scale(U, -1)},
                {View::Angle, unit(plus(scale(H, c25), scale(U, s25)))}};
            const QHash<View, Vec3> expectUp{
                {View::Front, U},
                {View::Side, U},
                {View::Back, U},
                {View::Top, scale(F, -1)},
                {View::Bottom, F},
                {View::Angle, unit(minus(scale(U, c25), scale(H, s25)))}};

            QList<Vec3> positions;
            for (View v : kAllViews) {
                const QString tag = QStringLiteral("%1 up=%2 front=%3")
                                        .arg(viewName(v), axisLabel(o.up), axisLabel(o.front));
                const Vec3 pos = cameraPosition(fr, v);
                const Vec3 up = screenUp(fr, v);
                QVERIFY2(std::abs(len(pos) - 1.0) < 1e-12, qPrintable(tag));
                QVERIFY2(std::abs(len(up) - 1.0) < 1e-12, qPrintable(tag));
                QVERIFY2(std::abs(dot(pos, up)) < 1e-9, qPrintable(tag));
                QVERIFY2(near(pos, expectPos.value(v)),
                         qPrintable(tag + " pos " + str(pos) + " vs " + str(expectPos.value(v))));
                QVERIFY2(near(up, expectUp.value(v)),
                         qPrintable(tag + " up " + str(up) + " vs " + str(expectUp.value(v))));
                positions << pos;
            }
            for (int i = 0; i < positions.size(); ++i)
                for (int j = i + 1; j < positions.size(); ++j)
                    QVERIFY(len(minus(positions[i], positions[j])) > 0.1);
        }
    }

    void frameFromCameraNotSnapped() {
        Frame f;
        QVERIFY(frameFromCamera({10, -100, 20}, {0, 0, 0}, {0, 0.1, 1}, false, &f));
        QVERIFY(near(f.front, unit({10, -100, 20})));
        QVERIFY(std::abs(len(f.up) - 1.0) < 1e-9);
        QVERIFY(std::abs(dot(f.front, f.up)) < 1e-9);
        QVERIFY(isValidFrame(f));
        QVERIFY(!isAxisAligned(f));
        QVERIFY(f.up.z > 0.9);
    }

    void frameFromCameraSnapped() {
        Frame f;
        QVERIFY(frameFromCamera({10, -100, 20}, {0, 0, 0}, {0, 0.1, 1}, true, &f));
        QVERIFY(near(f.front, {0, -1, 0}));
        QVERIFY(near(f.up, {0, 0, 1}));
        QVERIFY(isAxisAligned(f));

        // Tilted view-up with an axis-aligned front: up is still the nearest perpendicular axis.
        Frame g;
        QVERIFY(frameFromCamera({0, -50, 0}, {0, 0, 0}, {0.3, 0, 1}, true, &g));
        QVERIFY(near(g.front, {0, -1, 0}));
        QVERIFY(near(g.up, {0, 0, 1}));
    }

    void frameFromCameraDegenerate() {
        Frame f{{1, 0, 0}, {0, 1, 0}};
        QVERIFY(!frameFromCamera({1, 2, 3}, {1, 2, 3}, {0, 0, 1}, false, &f));
        QVERIFY(!frameFromCamera({0, -10, 0}, {0, 0, 0}, {0, -1, 0}, false, &f));
        QVERIFY(!frameFromCamera({0, -10, 0}, {0, 0, 0}, {0, -1, 0}, true, &f));
        QVERIFY(!frameFromCamera({0, -10, 0}, {0, 0, 0}, {0, 0, 0}, false, &f));
        QVERIFY(near(f.front, {1, 0, 0}, 1e-12));  // untouched on failure
    }

    void axisHelpers() {
        QCOMPARE(nearestAxis({0.1, -0.9, 0.2}), Axis::NegY);
        QCOMPARE(nearestAxis({0, 0, 3}), Axis::PosZ);
        QVERIFY(isAxisAligned({{0, -1, 0}, {0, 0, 1}}));
        QVERIFY(!isAxisAligned({unit({1, -1, 0}), {0, 0, 1}}));
        QCOMPARE(describeFrame({{0, -1, 0}, {0, 0, 1}}), QStringLiteral("фронт -Y, верх +Z"));
        QCOMPARE(describeFrame({{1, 0, 0}, {0, 1, 0}}), QStringLiteral("фронт +X, верх +Y"));
        const QString tilted = describeFrame({unit({1, -1, 0}), {0, 0, 1}});
        QVERIFY2(tilted.contains(QStringLiteral("0.71")), qPrintable(tilted));
        QVERIFY2(tilted.endsWith(QStringLiteral("верх +Z")), qPrintable(tilted));
    }

    void extentsAndZoom() {
        const Bounds b{{0, 0, 0}, {60, 30, 80}};
        const Frame f = frameFromOrientation({Axis::PosZ, Axis::NegY});
        QVERIFY(std::abs(projectedExtent(b, f, View::Front) - 80.0) < 1e-9);
        QVERIFY(std::abs(projectedExtent(b, f, View::Side) - 80.0) < 1e-9);
        QVERIFY(std::abs(projectedExtent(b, f, View::Back) - 80.0) < 1e-9);
        QVERIFY(std::abs(projectedExtent(b, f, View::Top) - 60.0) < 1e-9);
        QVERIFY(std::abs(projectedExtent(b, f, View::Bottom) - 60.0) < 1e-9);

        // Independent angle computation: camera on the (+X, -Y) diagonal, elevated 25 deg.
        const double el = 25.0 * kPi / 180.0;
        const Vec3 hDir = unit({1, -1, 0});
        const Vec3 horizPerp = unit({1, 1, 0});
        const Vec3 upDir = minus(scale({0, 0, 1}, std::cos(el)), scale(hDir, std::sin(el)));
        const Vec3 half{30, 15, 40};
        double maxH = 0, maxV = 0;
        for (int i = 0; i < 8; ++i) {
            const Vec3 c{(i & 1) ? half.x : -half.x, (i & 2) ? half.y : -half.y,
                         (i & 4) ? half.z : -half.z};
            maxH = std::max(maxH, std::abs(dot(c, horizPerp)));
            maxV = std::max(maxV, std::abs(dot(c, upDir)));
        }
        const double expectedAngle = 2.0 * std::max(maxH, maxV);
        QVERIFY(std::abs(expectedAngle - 99.4) < 0.1);
        QVERIFY(std::abs(projectedExtent(b, f, View::Angle) - expectedAngle) < 1e-9);

        // All six views: top/bottom (60) are smaller than the angle view, so the zoom is the
        // same as for front/side/angle.
        const double zoom = sharedZoom(b, f, allViewsList(), 0.9);
        QVERIFY(std::abs(zoom - 0.9 * 80.0 / expectedAngle) < 1e-9);
        QVERIFY(std::abs(zoom - 0.7243) < 1e-3);
        const double zoom3 = sharedZoom(b, f, {View::Front, View::Side, View::Angle}, 0.9);
        QVERIFY(std::abs(zoom - zoom3) < 1e-12);

        // Without the angle view the front (80) is the largest: zoom = frameFill.
        QVERIFY(std::abs(sharedZoom(b, f, {View::Front, View::Top}, 0.9) - 0.9) < 1e-9);

        QCOMPARE(sharedZoom({{0, 0, 0}, {0, 0, 0}}, f, allViewsList(), 0.9), 0.0);
        QCOMPARE(sharedZoom(b, f, {}, 0.9), 0.0);
    }

    void renderArgs() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString model = QDir(tmp.path()).absoluteFilePath(QStringLiteral("Тест модели.stl"));
        const QString out = QDir(tmp.path()).absoluteFilePath(QStringLiteral("out.png"));
        const RenderSettings rs;
        const Frame f = frameFromOrientation({Axis::PosZ, Axis::NegY});

        const QStringList front = buildRenderArgs(model, out, f, View::Front, 0.7, rs);
        QVERIFY(front.contains("--no-config"));
        QVERIFY(front.contains("--camera-orthographic"));
        QVERIFY(front.contains("--resolution=1080,1080"));
        QVERIFY(front.contains("--camera-direction=0,1,0"));
        QVERIFY(front.contains("--camera-view-up=0,0,1"));
        QVERIFY(front.contains("--up=+Z"));
        QVERIFY(front.contains("--output=" + out));
        QCOMPARE(front.last(), QFileInfo(model).absoluteFilePath());
        QVERIFY(front.last().contains(QStringLiteral("Тест модели")));
        QVERIFY(hasPrefix(front, "--color="));
        for (const QString& a : front) QVERIFY(!a.contains(u'"'));
        QVERIFY(!hasPrefix(front, "--camera-azimuth-angle="));
        QVERIFY(!hasPrefix(front, "--camera-elevation-angle="));

        const QStringList side = buildRenderArgs(model, out, f, View::Side, 0.7, rs);
        QVERIFY(side.contains("--camera-azimuth-angle=90"));
        QVERIFY(!hasPrefix(side, "--camera-elevation-angle="));

        const QStringList back = buildRenderArgs(model, out, f, View::Back, 0.7, rs);
        QVERIFY(back.contains("--camera-azimuth-angle=180"));
        QVERIFY(!hasPrefix(back, "--camera-elevation-angle="));

        const QStringList top = buildRenderArgs(model, out, f, View::Top, 0.7, rs);
        QVERIFY(top.contains("--camera-elevation-angle=90"));
        QVERIFY(!hasPrefix(top, "--camera-azimuth-angle="));

        const QStringList bottom = buildRenderArgs(model, out, f, View::Bottom, 0.7, rs);
        QVERIFY(bottom.contains("--camera-elevation-angle=-90"));
        QVERIFY(!hasPrefix(bottom, "--camera-azimuth-angle="));

        const QStringList angle = buildRenderArgs(model, out, f, View::Angle, 0.7, rs);
        QVERIFY(angle.contains("--camera-azimuth-angle=45"));
        QVERIFY(angle.contains("--camera-elevation-angle=25"));

        const QString obj = QDir(tmp.path()).absoluteFilePath(QStringLiteral("модель.obj"));
        const QStringList objArgs = buildRenderArgs(
            obj, out, frameFromOrientation({Axis::PosY, Axis::PosZ}), View::Front, 0.7, rs);
        QVERIFY(!hasPrefix(objArgs, "--color="));
        QVERIFY(objArgs.contains("--up=+Y"));
        QCOMPARE(objArgs.last(), QFileInfo(obj).absoluteFilePath());
    }

    void renderArgsPerMaterialMode() {
        const RenderSettings rs;
        const Frame f = frameFromOrientation({Axis::PosZ, Axis::NegY});
        const QString out = QStringLiteral("C:/tmp/out.png");

        const QStringList ply = buildRenderArgs(QStringLiteral("C:/m/a.ply"), out, f, View::Front, 0.7, rs);
        QVERIFY(ply.contains("--coloring-mode=direct"));
        QVERIFY(!hasPrefix(ply, "--color="));
        QVERIFY(!hasPrefix(ply, "--metallic="));
        QVERIFY(!hasPrefix(ply, "--roughness="));

        for (const char* name : {"a.glb", "a.gltf", "a.3mf", "a.fbx", "a.dae", "a.step", "a.stp", "a.obj"}) {
            const QStringList a = buildRenderArgs(QStringLiteral("C:/m/") + QString::fromLatin1(name), out,
                                                  f, View::Front, 0.7, rs);
            QVERIFY2(!hasPrefix(a, "--color="), name);
            QVERIFY2(!hasPrefix(a, "--metallic="), name);
            QVERIFY2(!hasPrefix(a, "--roughness="), name);
            QVERIFY2(!hasPrefix(a, "--coloring-mode="), name);
        }

        const QStringList stl = buildRenderArgs(QStringLiteral("C:/m/a.STL"), out, f, View::Front, 0.7, rs);
        QVERIFY(hasPrefix(stl, "--color="));
        QVERIFY(hasPrefix(stl, "--metallic="));
        QVERIFY(hasPrefix(stl, "--roughness="));
        QVERIFY(!hasPrefix(stl, "--coloring-mode="));

        // The interactive viewer uses the same look.
        QVERIFY(buildViewerArgs(QStringLiteral("C:/m/a.ply"), f, rs).contains("--coloring-mode=direct"));
    }

    void defaultOrientationPerSuffix() {
        for (const char* s : {"stl", "STL", "3mf", "ply", "stp", "step", "STEP"}) {
            QCOMPARE(defaultOrientation(QString::fromLatin1(s)).up, Axis::PosZ);
            QCOMPARE(defaultOrientation(QString::fromLatin1(s)).front, Axis::NegY);
        }
        for (const char* s : {"obj", "glb", "gltf", "fbx", "dae", "GLB"}) {
            QCOMPARE(defaultOrientation(QString::fromLatin1(s)).up, Axis::PosY);
            QCOMPARE(defaultOrientation(QString::fromLatin1(s)).front, Axis::PosZ);
        }
    }

    void viewerArgs() {
        const Frame f = frameFromOrientation({Axis::PosZ, Axis::NegY});
        const QStringList a = buildViewerArgs(QStringLiteral("C:/x y/модель.stl"), f, RenderSettings());
        QVERIFY(a.contains("--up=+Z"));
        QVERIFY(!a.contains("--camera-orthographic"));
        QVERIFY(!hasPrefix(a, "--statefile-filename="));
        QVERIFY(a.last().endsWith(QStringLiteral("модель.stl")));

        const QString state = QStringLiteral("C:/tmp/состояние.json");
        const QStringList b =
            buildViewerArgs(QStringLiteral("C:/x y/модель.stl"), f, RenderSettings(), state);
        QVERIFY(b.contains("--statefile-filename=" + state));
        QVERIFY(b.last().endsWith(QStringLiteral("модель.stl")));
    }
};

QTEST_GUILESS_MAIN(TestViewPresets)
#include "test_viewpresets.moc"
