// Integration test against the real f3d.exe. Skipped unless MODELSHOTS_F3D is set.
// If MODELSHOTS_KEEP_DIR is set, models and rendered PNGs are copied there for measurement.
#include "RenderJob.h"
#include "testmodels.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUuid>
#include <QtTest>

using namespace ms;
using Status = ViewResult::Status;

class TestRealF3d : public QObject {
    Q_OBJECT

    QString m_f3d;
    QString m_keep;
    QStringList m_completed;   // cases kept in this run (written to manifest.json)

    // Case sub folders inside MODELSHOTS_KEEP_DIR; must match tools/run_real_checks.py CASES.
    static constexpr const char* kCases[] = {
        "a_stl_zup", "b_obj_yup", "c_stl_frontX", "d_stl_free", "e_stl_toponly", "f_ply",
        "g_objmtl", "h_gltf", "i_3mf", "j_glb_transformed", "k_dae", "l_usda", "m_usdz"};

    struct Run {
        bool finished = false;
        bool allSaved = false;
        QList<ViewResult> results;
    };

    Run render(const QString& model, const QString& outDir, Orientation o,
               const QHash<QString, FileStamp>& approved = {}) {
        return renderFrame(model, outDir, frameFromOrientation(o),
                           QList<View>(kAllViews.begin(), kAllViews.end()), approved);
    }

    Run renderFrame(const QString& model, const QString& outDir, const Frame& frame,
                    const QList<View>& views, const QHash<QString, FileStamp>& approved = {}) {
        RenderRequest req;
        req.f3dPath = m_f3d;
        req.modelPath = model;
        req.outputDir = outDir;
        req.frame = frame;
        req.views = views;
        req.approvedOverwrite = approved;
        RenderJob job(req);
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        Run r;
        r.finished = spy.count() > 0 || spy.wait(240000);
        if (r.finished) {
            r.results = job.results();
            r.allSaved = spy.first().first().toBool();
        }
        return r;
    }

    void verifyAllSaved(const Run& r) {
        QVERIFY(r.finished);
        QCOMPARE(r.results.size(), 6);
        for (const ViewResult& v : r.results) {
            QVERIFY2(v.status == Status::Saved, qPrintable(viewName(v.view) + ": " + v.message));
            QVERIFY2(tmod::isPngOfSize(v.targetPath, 1080, 1080), qPrintable(v.targetPath));
        }
        QVERIFY(r.allSaved);
    }

    // `extraFiles` (reference geometry for check_renders.py, .mtl, ...) are copied as well.
    void keep(const QString& sub, const QString& modelPath, const QString& outDir,
              const QStringList& extraFiles = {}) {
        if (m_keep.isEmpty()) return;
        const QString dest = QDir(m_keep).filePath(sub);
        QDir().mkpath(dest);
        for (const QString& extra : extraFiles) {
            const QString d = QDir(dest).filePath(QFileInfo(extra).fileName());
            QFile::remove(d);
            QFile::copy(extra, d);
        }
        QFile::remove(QDir(dest).filePath(QFileInfo(modelPath).fileName()));
        QFile::copy(modelPath, QDir(dest).filePath(QFileInfo(modelPath).fileName()));
        for (const QString& t : RenderJob::targetPaths(modelPath, outDir)) {
            const QString d = QDir(dest).filePath(QFileInfo(t).fileName());
            QFile::remove(d);
            QFile::copy(t, d);
        }
        if (!m_completed.contains(sub)) m_completed << sub;
    }

private slots:
    void initTestCase() {
        m_f3d = qEnvironmentVariable("MODELSHOTS_F3D");
        if (m_f3d.isEmpty()) QSKIP("MODELSHOTS_F3D is not set");
        QVERIFY2(QFileInfo(m_f3d).isFile(), qPrintable(m_f3d));
        m_keep = qEnvironmentVariable("MODELSHOTS_KEEP_DIR");
        if (m_keep.isEmpty()) return;
        // Stale results of an earlier run must never be mistaken for this run's: delete exactly
        // the known case sub folders (and the old manifest) and recreate the folders empty.
        QFile::remove(QDir(m_keep).filePath(QStringLiteral("manifest.json")));
        for (const char* c : kCases) {
            const QString dir = QDir(m_keep).filePath(QString::fromLatin1(c));
            if (QFileInfo::exists(dir)) QVERIFY2(QDir(dir).removeRecursively(), qPrintable(dir));
            QVERIFY2(QDir().mkpath(dir), qPrintable(dir));
        }
    }

    // Manifest of this run: id + the cases whose renders were kept (tools/run_real_checks.py
    // fails when a case is missing from it).
    void cleanupTestCase() {
        if (m_keep.isEmpty() || m_f3d.isEmpty()) return;
        QJsonArray cases;
        for (const QString& c : m_completed) cases.append(c);
        const QJsonObject root{{"run_id", QUuid::createUuid().toString(QUuid::WithoutBraces)},
                               {"cases", cases}};
        QVERIFY(tmod::writeBytes(QDir(m_keep).filePath(QStringLiteral("manifest.json")),
                                 QJsonDocument(root).toJson(QJsonDocument::Indented)));
    }

    void stlZUp() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/a_stl_zup");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_zup.stl");
        QVERIFY(tmod::writeBinaryStl(model));

        const Run r = render(model, dir, {Axis::PosZ, Axis::NegY});
        verifyAllSaved(r);
        keep(QStringLiteral("a_stl_zup"), model, dir);

        // (d) repeated export into the same folder with the existing files approved.
        const QHash<QString, FileStamp> approved =
            RenderJob::stampExisting(RenderJob::existingTargets(model, dir));
        QCOMPARE(approved.size(), 6);
        verifyAllSaved(render(model, dir, {Axis::PosZ, Axis::NegY}, approved));
    }

    void objYUp() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/b_obj_yup");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_yup.obj");
        QVERIFY(tmod::writeObj(model));

        verifyAllSaved(render(model, dir, {Axis::PosY, Axis::PosZ}));
        keep(QStringLiteral("b_obj_yup"), model, dir);
    }

    void stlFrontPlusX() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/c_stl_frontX");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_zup.stl");
        QVERIFY(tmod::writeBinaryStl(model));

        verifyAllSaved(render(model, dir, {Axis::PosZ, Axis::PosX}));
        keep(QStringLiteral("c_stl_frontX"), model, dir);
    }

    // Unsnapped preview camera: a free (non-axis) front direction, all six views.
    void stlUnsnappedPreviewFrame() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/d_stl_free");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_zup.stl");
        QVERIFY(tmod::writeBinaryStl(model));

        Frame frame;
        QVERIFY(frameFromCamera({100, -100, 50}, {0, 0, 0}, {0, 0, 1}, false, &frame));
        const Run r = renderFrame(model, dir, frame, QList<View>(kAllViews.begin(), kAllViews.end()));
        verifyAllSaved(r);
        keep(QStringLiteral("d_stl_free"), model, dir);
    }

    // Only the top view selected: zoom is shared over the selected set (a single view).
    void stlTopOnly() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/e_stl_toponly");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_zup.stl");
        QVERIFY(tmod::writeBinaryStl(model));

        const Run r = renderFrame(model, dir, frameFromOrientation({Axis::PosZ, Axis::NegY}), {View::Top});
        QVERIFY(r.finished);
        QCOMPARE(r.results.size(), 1);
        QVERIFY2(r.results[0].status == Status::Saved, qPrintable(r.results[0].message));
        QVERIFY(tmod::isPngOfSize(r.results[0].targetPath, 1080, 1080));
        keep(QStringLiteral("e_stl_toponly"), model, dir);
    }

    // ---- coloured formats: the model's own colours must be rendered (see tools/check_colors.py) ----

    // f: PLY with per-vertex colours (needs --coloring-mode=direct), Z up, front -Y.
    void plyVertexColors() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/f_ply");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_colors.ply");
        const QString ref = dir + QStringLiteral("/asym_zup.stl");  // same geometry for check_renders
        QVERIFY(tmod::writePly(model));
        QVERIFY(tmod::writeBinaryStl(ref));
        verifyAllSaved(render(model, dir, {Axis::PosZ, Axis::NegY}));
        keep(QStringLiteral("f_ply"), model, dir, {ref});
    }

    // g: OBJ with a .mtl next to it, Y up, front +Z.
    void objWithMtl() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/g_objmtl");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_colors.obj");
        QVERIFY(tmod::writeObjWithMtl(model));
        verifyAllSaved(render(model, dir, {Axis::PosY, Axis::PosZ}));
        keep(QStringLiteral("g_objmtl"), model, dir, {dir + QStringLiteral("/asym_colors.mtl")});
    }

    // h: single-file glTF, Y up, front +Z.
    void gltfMaterials() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/h_gltf");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_colors.gltf");
        const QString ref = dir + QStringLiteral("/asym_yup.obj");
        QVERIFY(tmod::writeGltf(model));
        QVERIFY(tmod::writeObj(ref));
        verifyAllSaved(render(model, dir, {Axis::PosY, Axis::PosZ}));
        keep(QStringLiteral("h_gltf"), model, dir, {ref});
    }

    // i: 3MF with basematerials, Z up, front -Y.
    void threeMfMaterials() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/i_3mf");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_colors.3mf");
        const QString ref = dir + QStringLiteral("/asym_zup.stl");
        QVERIFY(tmod::write3mf(model));
        QVERIFY(tmod::writeBinaryStl(ref));
        verifyAllSaved(render(model, dir, {Axis::PosZ, Axis::NegY}));
        keep(QStringLiteral("i_3mf"), model, dir, {ref});
    }

    // j: binary glTF whose root node has translation (100,0,0) and uniform scale 2, Y up,
    // front +Z. The reference OBJ holds the transformed coordinates, so the geometry check
    // proves the probe bounds and the render both include the node transform.
    void glbWithNodeTransform() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/j_glb_transformed");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_colors.glb");
        const QString ref = dir + QStringLiteral("/asym_glb_transformed.obj");
        QVERIFY(tmod::writeGlb(model, true));
        QVERIFY(tmod::writeObjGlbTransformed(ref));
        verifyAllSaved(render(model, dir, {Axis::PosY, Axis::PosZ}));
        keep(QStringLiteral("j_glb_transformed"), model, dir, {ref});
    }

    // k: COLLADA with a lambert colour per geometry, Y up, front +Z.
    void daeMaterials() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/k_dae");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_colors.dae");
        const QString ref = dir + QStringLiteral("/asym_yup.obj");
        QVERIFY(tmod::writeDae(model));
        QVERIFY(tmod::writeObj(ref));
        verifyAllSaved(render(model, dir, {Axis::PosY, Axis::PosZ}));
        keep(QStringLiteral("k_dae"), model, dir, {ref});
    }

    // l: USD ASCII, one Mesh per box with constant primvars:displayColor, Y up, front +Z.
    void usdaDisplayColors() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/l_usda");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_colors.usda");
        const QString ref = dir + QStringLiteral("/asym_yup.obj");
        QVERIFY(tmod::writeUsda(model));
        QVERIFY(tmod::writeObj(ref));
        verifyAllSaved(render(model, dir, {Axis::PosY, Axis::PosZ}));
        keep(QStringLiteral("l_usda"), model, dir, {ref});
    }

    // m: the same model packed as USDZ (stored ZIP, 64-byte aligned first entry).
    void usdzDisplayColors() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/m_usdz");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_colors.usdz");
        const QString ref = dir + QStringLiteral("/asym_yup.obj");
        QVERIFY(tmod::writeUsdz(model));
        QVERIFY(tmod::writeObj(ref));
        verifyAllSaved(render(model, dir, {Axis::PosY, Axis::PosZ}));
        keep(QStringLiteral("m_usdz"), model, dir, {ref});
    }

    // Opt-in manual check of a real model: MODELSHOTS_USER_MODEL=<file> MODELSHOTS_USER_OUT=<dir>
    // renders front + angle with the default orientation of the format into <dir>.
    void userModelFrontAndAngle() {
        const QString model = qEnvironmentVariable("MODELSHOTS_USER_MODEL");
        const QString out = qEnvironmentVariable("MODELSHOTS_USER_OUT");
        if (model.isEmpty() || out.isEmpty()) QSKIP("MODELSHOTS_USER_MODEL / MODELSHOTS_USER_OUT not set");
        QVERIFY(QDir().mkpath(out));
        const Run r = renderFrame(model, out,
                                  frameFromOrientation(defaultOrientation(QFileInfo(model).suffix())),
                                  {View::Front, View::Angle});
        QVERIFY(r.finished);
        for (const ViewResult& v : r.results)
            QVERIFY2(v.status == Status::Saved, qPrintable(viewName(v.view) + ": " + v.message));
    }

    void brokenStlFails() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp);
        const QString model = dir + QStringLiteral("/broken.stl");
        QVERIFY(tmod::writeBrokenStl(model));
        const Run r = render(model, dir, {Axis::PosZ, Axis::NegY});
        QVERIFY(r.finished);
        QVERIFY(!r.allSaved);
        for (const ViewResult& v : r.results) QCOMPARE(v.status, Status::Failed);
    }
};

// Custom main: without MODELSHOTS_F3D exit with 77 so ctest reports the test as skipped
// (SKIP_RETURN_CODE) instead of silently passing.
int main(int argc, char** argv) {
    if (qEnvironmentVariableIsEmpty("MODELSHOTS_F3D")) {
        fputs("SKIP: MODELSHOTS_F3D is not set\n", stderr);
        return 77;
    }
    QCoreApplication app(argc, argv);
    TestRealF3d test;
    return QTest::qExec(&test, argc, argv);
}
#include "test_real_f3d.moc"
