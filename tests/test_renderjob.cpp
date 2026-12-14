#include "RenderJob.h"
#include "testmodels.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace ms;
using Status = ViewResult::Status;

namespace {

QString fakePath() { return QStringLiteral(FAKE_F3D_PATH); }

// One isolated run environment: model in a Cyrillic+space folder, output dir, fake f3d log.
struct Fixture {
    QTemporaryDir tmp;
    QString modelPath;
    QString outDir;
    QString logPath;
    QList<ViewResult> results;
    bool allSaved = false;
    qint64 elapsedMs = 0;

    explicit Fixture(const QString& outName = QStringLiteral("out")) {
        const QString modelDir = tmod::makeDir(tmp);
        modelPath = modelDir + QStringLiteral("/модель с пробелом.stl");
        tmod::writeBinaryStl(modelPath);
        outDir = tmod::makeDir(tmp, outName);
        logPath = tmp.filePath("fake.log");
        tmod::setEnv("FAKE_F3D_LOG", logPath);
    }
    ~Fixture() {
        for (const char* n : {"FAKE_F3D_MODE", "FAKE_F3D_MODE_FRONT", "FAKE_F3D_MODE_SIDE",
                              "FAKE_F3D_MODE_ANGLE", "FAKE_F3D_TOUCH", "FAKE_F3D_LOG"})
            qunsetenv(n);
    }

    RenderRequest request(int timeoutSec = 120) const {
        RenderRequest r;
        r.f3dPath = fakePath();
        r.modelPath = modelPath;
        r.outputDir = outDir;
        r.orientation = {Axis::PosZ, Axis::NegY};
        r.settings.timeoutSec = timeoutSec;
        return r;
    }

    QString target(View v) const { return RenderJob::targetPath(modelPath, outDir, v); }

    QHash<QString, FileStamp> approveExisting() const {
        return RenderJob::stampExisting(RenderJob::existingTargets(modelPath, outDir));
    }

    // Runs a job to completion; false on test-side timeout.
    bool run(const RenderRequest& req, int waitMs = 60000,
             const std::function<void(View)>& hook = {}) {
        RenderJob job(req);
        if (hook) job.setBeforePublishHook(hook);
        QSignalSpy spy(&job, &RenderJob::finished);
        QElapsedTimer t;
        t.start();
        job.start();
        const bool ok = spy.count() > 0 || spy.wait(waitMs);
        elapsedMs = t.elapsed();
        if (!ok) return false;
        results = job.results();
        allSaved = spy.first().first().toBool();
        return true;
    }

    int invocations() const {
        const QByteArray log = tmod::readAll(logPath);
        return log.isEmpty() ? 0 : log.trimmed().split('\n').size();
    }

    QList<QStringList> loggedArgs() const {
        QList<QStringList> out;
        for (const QByteArray& line : tmod::readAll(logPath).trimmed().split('\n'))
            if (!line.isEmpty()) out << QString::fromUtf8(line).split(QChar(0x1F));
        return out;
    }

    bool noLeftovers() const {
        const QDir d(outDir);
        for (const QString& e : d.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot))
            if (e.startsWith(QStringLiteral(".modelshots-"))) return false;
        return true;
    }
};

}  // namespace

class TestRenderJob : public QObject {
    Q_OBJECT

private slots:
    void okSavesThreeViews() {
        Fixture f;
        QVERIFY(f.run(f.request()));
        QVERIFY(f.allSaved);
        QCOMPARE(f.results.size(), 3);
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Saved);
            QVERIFY2(tmod::isPngOfSize(r.targetPath, 1080, 1080), qPrintable(r.targetPath));
        }
        QVERIFY(f.noLeftovers());

        // The Cyrillic model path reaches f3d as one argument.
        const QString expected = QFileInfo(f.modelPath).absoluteFilePath();
        const auto calls = f.loggedArgs();
        QCOMPARE(calls.size(), 3);
        for (const QStringList& args : calls) {
            QCOMPARE(args.last(), expected);
            QVERIFY(args.contains(QStringLiteral("--resolution=1080,1080")));
        }
    }

    void braceInOutputDir() {
        Fixture f(QStringLiteral("out {model} Папка"));
        QVERIFY(f.run(f.request()));
        QVERIFY(f.allSaved);
        for (View v : kAllViews) {
            QVERIFY2(QFileInfo::exists(f.target(v)), qPrintable(f.target(v)));
            QVERIFY(tmod::isPngOfSize(f.target(v), 1080, 1080));
        }
        for (const QStringList& args : f.loggedArgs())
            for (const QString& a : args)
                if (a.startsWith(QStringLiteral("--output="))) QVERIFY2(!a.contains(u'{'), qPrintable(a));
        QVERIFY(f.noLeftovers());
    }

    void failAllViews() {
        Fixture f;
        qputenv("FAKE_F3D_MODE", "fail");
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("boom")), qPrintable(r.message));
            QVERIFY(!QFileInfo::exists(r.targetPath));
        }
        QCOMPARE(f.invocations(), 3);
        QVERIFY(f.noLeftovers());
    }

    void loadFailureStopsAfterFirstView() {
        Fixture f;
        qputenv("FAKE_F3D_MODE", "loadfail");
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.results[0].status, Status::Failed);
        QCOMPARE(f.results[1].status, Status::Skipped);
        QCOMPARE(f.results[2].status, Status::Skipped);
        QCOMPARE(f.invocations(), 1);
    }

    void hangTimesOut() {
        Fixture f;
        qputenv("FAKE_F3D_MODE", "hang");
        QVERIFY(f.run(f.request(2), 30000));
        QVERIFY2(f.elapsedMs < 15000, qPrintable(QString::number(f.elapsedMs)));
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("не ответил")), qPrintable(r.message));
        }
        QVERIFY(f.noLeftovers());
    }

    void crashFails() {
        Fixture f;
        qputenv("FAKE_F3D_MODE", "crash");
        QVERIFY(f.run(f.request()));
        for (const ViewResult& r : f.results) QCOMPARE(r.status, Status::Failed);
        QVERIFY(f.noLeftovers());
    }

    void badPngFails() {
        Fixture f;
        qputenv("FAKE_F3D_MODE", "badpng");
        QVERIFY(f.run(f.request()));
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("повреждённый PNG")), qPrintable(r.message));
            QVERIFY(!QFileInfo::exists(r.targetPath));
        }
    }

    void wrongSizeFails() {
        Fixture f;
        qputenv("FAKE_F3D_MODE", "wrongsize");
        QVERIFY(f.run(f.request()));
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("Неверный размер")), qPrintable(r.message));
            QVERIFY(!QFileInfo::exists(r.targetPath));
        }
    }

    void noOutputFails() {
        Fixture f;
        qputenv("FAKE_F3D_MODE", "nooutput");
        QVERIFY(f.run(f.request()));
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("не создал PNG")), qPrintable(r.message));
        }
    }

    void partialFailure() {
        Fixture f;
        qputenv("FAKE_F3D_MODE_SIDE", "fail");
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.results[0].status, Status::Saved);
        QCOMPARE(f.results[1].status, Status::Failed);
        QCOMPARE(f.results[2].status, Status::Saved);
        QVERIFY(QFileInfo::exists(f.target(View::Front)));
        QVERIFY(!QFileInfo::exists(f.target(View::Side)));
        QVERIFY(QFileInfo::exists(f.target(View::Angle)));
    }

    void oldPngPreservedOnFailure_data() {
        QTest::addColumn<QByteArray>("mode");
        QTest::addColumn<int>("timeoutSec");
        QTest::newRow("fail") << QByteArray("fail") << 120;
        QTest::newRow("badpng") << QByteArray("badpng") << 120;
        QTest::newRow("hang") << QByteArray("hang") << 2;
        QTest::newRow("wrongsize") << QByteArray("wrongsize") << 120;
    }

    void oldPngPreservedOnFailure() {
        QFETCH(QByteArray, mode);
        QFETCH(int, timeoutSec);
        Fixture f;
        QMap<View, QByteArray> old;
        for (View v : kAllViews) {
            old[v] = "OLD-" + viewName(v).toUtf8();
            QVERIFY(tmod::writeBytes(f.target(v), old[v]));
        }
        RenderRequest req = f.request(timeoutSec);
        req.approvedOverwrite = f.approveExisting();
        QCOMPARE(req.approvedOverwrite.size(), 3);
        qputenv("FAKE_F3D_MODE", mode);
        QVERIFY(f.run(req, 40000));
        QVERIFY(!f.allSaved);
        for (View v : kAllViews) QCOMPARE(tmod::readAll(f.target(v)), old[v]);
        QVERIFY(f.noLeftovers());
    }

    void oldPngReplacedOnSuccess() {
        Fixture f;
        for (View v : kAllViews) QVERIFY(tmod::writeBytes(f.target(v), "OLD"));
        RenderRequest req = f.request();
        req.approvedOverwrite = f.approveExisting();
        QVERIFY(f.run(req));
        QVERIFY(f.allSaved);
        for (View v : kAllViews) QVERIFY(tmod::isPngOfSize(f.target(v), 1080, 1080));
        QVERIFY(f.noLeftovers());
    }

    void existingTargetNotApprovedIsConflict() {
        Fixture f;
        QVERIFY(tmod::writeBytes(f.target(View::Side), "KEEP"));
        QVERIFY(f.run(f.request()));
        QCOMPARE(f.results[0].status, Status::Saved);
        QCOMPARE(f.results[1].status, Status::Conflict);
        QCOMPARE(f.results[2].status, Status::Saved);
        QCOMPARE(tmod::readAll(f.target(View::Side)), QByteArray("KEEP"));
    }

    void raceTargetAppearsDuringRender() {
        Fixture f;
        QVERIFY(!QFileInfo::exists(f.target(View::Angle)));
        tmod::setEnv("FAKE_F3D_TOUCH", f.target(View::Angle));
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.results[0].status, Status::Saved);
        QCOMPARE(f.results[1].status, Status::Saved);
        QCOMPARE(f.results[2].status, Status::Conflict);
        QCOMPARE(tmod::readAll(f.target(View::Angle)), QByteArray("intruder"));
        QVERIFY(f.noLeftovers());
    }

    void notApprovedTargetAppearsBeforePublish() {
        Fixture f;
        const QString angle = f.target(View::Angle);
        QVERIFY(!QFileInfo::exists(angle));
        // The target is created in the worker right before publication (after any check).
        QVERIFY(f.run(f.request(), 60000, [angle](View v) {
            if (v == View::Angle) tmod::writeBytes(angle, "intruder");
        }));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.results[0].status, Status::Saved);
        QCOMPARE(f.results[1].status, Status::Saved);
        QCOMPARE(f.results[2].status, Status::Conflict);
        QVERIFY2(f.results[2].message.contains(QStringLiteral("появился")), qPrintable(f.results[2].message));
        QCOMPARE(tmod::readAll(angle), QByteArray("intruder"));
        QVERIFY(f.noLeftovers());
    }

    void approvedButReplacedIsConflict() {
        Fixture f;
        for (View v : kAllViews) QVERIFY(tmod::writeBytes(f.target(v), "OLD"));
        RenderRequest req = f.request();
        req.approvedOverwrite = f.approveExisting();
        QCOMPARE(req.approvedOverwrite.size(), 3);
        const QString side = f.target(View::Side);
        QVERIFY(f.run(req, 60000, [side](View v) {
            if (v == View::Side) tmod::writeBytes(side, "SOMEONE-ELSE-WROTE-THIS");
        }));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.results[0].status, Status::Saved);
        QCOMPARE(f.results[1].status, Status::Conflict);
        QVERIFY2(f.results[1].message.contains(QStringLiteral("изменился")), qPrintable(f.results[1].message));
        QCOMPARE(f.results[2].status, Status::Saved);
        QCOMPARE(tmod::readAll(side), QByteArray("SOMEONE-ELSE-WROTE-THIS"));
        QVERIFY(f.noLeftovers());
    }

    void approvedButDeletedIsConflict() {
        Fixture f;
        for (View v : kAllViews) QVERIFY(tmod::writeBytes(f.target(v), "OLD"));
        RenderRequest req = f.request();
        req.approvedOverwrite = f.approveExisting();
        const QString front = f.target(View::Front);
        QVERIFY(f.run(req, 60000, [front](View v) {
            if (v == View::Front) QFile::remove(front);
        }));
        QCOMPARE(f.results[0].status, Status::Conflict);
        QVERIFY(!QFileInfo::exists(front));
    }

    void approvedUnchangedIsReplaced() {
        Fixture f;
        for (View v : kAllViews) QVERIFY(tmod::writeBytes(f.target(v), "OLD"));
        RenderRequest req = f.request();
        req.approvedOverwrite = f.approveExisting();
        QVERIFY(f.run(req, 60000, [](View) {}));
        QVERIFY(f.allSaved);
        for (View v : kAllViews) QVERIFY(tmod::isPngOfSize(f.target(v), 1080, 1080));
        QVERIFY(f.noLeftovers());
    }

    void cancelDuringBoundsReading() {
        Fixture f;
        // ~54 MB binary STL: a long bounds read that must stop quickly when cancelled.
        const QByteArray base = tmod::binaryStlBytes(tmod::modelTriangles());
        const QByteArray body = base.mid(84);
        constexpr quint32 kRepeat = 30000;
        const quint32 count = kRepeat * 36u;
        const QString big = f.tmp.filePath("big.stl");
        {
            QFile out(big);
            QVERIFY(out.open(QIODevice::WriteOnly));
            QByteArray head = base.left(84);
            head.replace(80, 4, QByteArray(reinterpret_cast<const char*>(&count), 4));
            out.write(head);
            for (quint32 i = 0; i < kRepeat; ++i) out.write(body);
        }
        RenderRequest req = f.request();
        req.modelPath = big;
        RenderJob job(req);
        QSignalSpy spy(&job, &RenderJob::finished);
        QElapsedTimer t;
        t.start();
        job.start();
        job.cancel();
        QVERIFY(spy.wait(10000));
        QVERIFY2(t.elapsed() < 5000, qPrintable(QString::number(t.elapsed())));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) QCOMPARE(r.status, Status::Skipped);
        QCOMPARE(f.invocations(), 0);
    }

    void missingOutputDir() {
        Fixture f;
        RenderRequest req = f.request();
        req.outputDir = f.tmp.filePath("does not exist");
        QVERIFY(f.run(req));
        QVERIFY(!f.allSaved);
        for (const ViewResult& r : f.results) QCOMPARE(r.status, Status::Failed);
        QVERIFY2(f.results[0].message.contains(QStringLiteral("Папка для сохранения не найдена")),
                 qPrintable(f.results[0].message));
        QCOMPARE(f.invocations(), 0);
    }

    void emptyOrMissingF3dPath() {
        Fixture f;
        RenderRequest req = f.request();
        req.f3dPath.clear();
        QVERIFY(f.run(req));
        for (const ViewResult& r : f.results) QCOMPARE(r.status, Status::Failed);

        req.f3dPath = f.tmp.filePath("no/f3d.exe");
        QVERIFY(f.run(req));
        for (const ViewResult& r : f.results) QCOMPARE(r.status, Status::Failed);
        QCOMPARE(f.invocations(), 0);
    }

    void garbageModelIsRejectedBeforeF3d() {
        Fixture f;
        QVERIFY(tmod::writeBytes(f.modelPath, "this is not a model at all"));
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("Модель не читается")), qPrintable(r.message));
        }
        QCOMPARE(f.invocations(), 0);
        QVERIFY(f.noLeftovers());
    }

    void cancelDuringHang() {
        Fixture f;
        qputenv("FAKE_F3D_MODE", "hang");
        RenderJob job(f.request());
        QSignalSpy spy(&job, &RenderJob::finished);
        QElapsedTimer t;
        t.start();
        job.start();
        // Wait until the fake f3d has actually been launched.
        QTRY_VERIFY_WITH_TIMEOUT(f.invocations() >= 1, 10000);
        job.cancel();
        QVERIFY(spy.wait(10000));
        QVERIFY2(t.elapsed() < 10000, qPrintable(QString::number(t.elapsed())));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) QCOMPARE(r.status, Status::Skipped);
        QCOMPARE(f.invocations(), 1);
        QVERIFY(f.noLeftovers());
    }
};

QTEST_GUILESS_MAIN(TestRenderJob)
#include "test_renderjob.moc"
