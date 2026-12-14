// Integration test against the real f3d.exe. Skipped unless MODELSHOTS_F3D is set.
// If MODELSHOTS_KEEP_DIR is set, models and rendered PNGs are copied there for measurement.
#include "RenderJob.h"
#include "testmodels.h"

#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace ms;
using Status = ViewResult::Status;

class TestRealF3d : public QObject {
    Q_OBJECT

    QString m_f3d;
    QString m_keep;

    struct Run {
        bool finished = false;
        bool allSaved = false;
        QList<ViewResult> results;
    };

    Run render(const QString& model, const QString& outDir, Orientation o,
               const QHash<QString, FileStamp>& approved = {}) {
        RenderRequest req;
        req.f3dPath = m_f3d;
        req.modelPath = model;
        req.outputDir = outDir;
        req.orientation = o;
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

    void verifyThreeSaved(const Run& r) {
        QVERIFY(r.finished);
        for (const ViewResult& v : r.results) {
            QVERIFY2(v.status == Status::Saved, qPrintable(viewName(v.view) + ": " + v.message));
            QVERIFY2(tmod::isPngOfSize(v.targetPath, 1080, 1080), qPrintable(v.targetPath));
        }
        QVERIFY(r.allSaved);
    }

    void keep(const QString& sub, const QString& modelPath, const QString& outDir) {
        if (m_keep.isEmpty()) return;
        const QString dest = QDir(m_keep).filePath(sub);
        QDir().mkpath(dest);
        QFile::remove(QDir(dest).filePath(QFileInfo(modelPath).fileName()));
        QFile::copy(modelPath, QDir(dest).filePath(QFileInfo(modelPath).fileName()));
        for (const QString& t : RenderJob::targetPaths(modelPath, outDir)) {
            const QString d = QDir(dest).filePath(QFileInfo(t).fileName());
            QFile::remove(d);
            QFile::copy(t, d);
        }
    }

private slots:
    void initTestCase() {
        m_f3d = qEnvironmentVariable("MODELSHOTS_F3D");
        if (m_f3d.isEmpty()) QSKIP("MODELSHOTS_F3D is not set");
        QVERIFY2(QFileInfo(m_f3d).isFile(), qPrintable(m_f3d));
        m_keep = qEnvironmentVariable("MODELSHOTS_KEEP_DIR");
    }

    void stlZUp() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/a_stl_zup");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_zup.stl");
        QVERIFY(tmod::writeBinaryStl(model));

        const Run r = render(model, dir, {Axis::PosZ, Axis::NegY});
        verifyThreeSaved(r);
        keep(QStringLiteral("a_stl_zup"), model, dir);

        // (d) repeated export into the same folder with the existing files approved.
        const QHash<QString, FileStamp> approved =
            RenderJob::stampExisting(RenderJob::existingTargets(model, dir));
        QCOMPARE(approved.size(), 3);
        verifyThreeSaved(render(model, dir, {Axis::PosZ, Axis::NegY}, approved));
    }

    void objYUp() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/b_obj_yup");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_yup.obj");
        QVERIFY(tmod::writeObj(model));

        verifyThreeSaved(render(model, dir, {Axis::PosY, Axis::PosZ}));
        keep(QStringLiteral("b_obj_yup"), model, dir);
    }

    void stlFrontPlusX() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp) + QStringLiteral("/c_stl_frontX");
        QDir().mkpath(dir);
        const QString model = dir + QStringLiteral("/asym_zup.stl");
        QVERIFY(tmod::writeBinaryStl(model));

        verifyThreeSaved(render(model, dir, {Axis::PosZ, Axis::PosX}));
        keep(QStringLiteral("c_stl_frontX"), model, dir);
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
