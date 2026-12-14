#include "RenderJob.h"
#include "testmodels.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QSet>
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
                              "FAKE_F3D_MODE_BACK", "FAKE_F3D_MODE_TOP", "FAKE_F3D_MODE_BOTTOM",
                              "FAKE_F3D_MODE_ANGLE", "FAKE_F3D_TOUCH", "FAKE_F3D_LOG",
                              "FAKE_F3D_PROBE", "FAKE_F3D_PROBE_TRAILING"})
            qunsetenv(n);
    }

    // All six views unless `views` is given.
    RenderRequest request(int timeoutSec = 120, const QList<View>& views = {}) const {
        RenderRequest r;
        r.f3dPath = fakePath();
        r.modelPath = modelPath;
        r.outputDir = outDir;
        r.frame = frameFromOrientation({Axis::PosZ, Axis::NegY});
        r.views = views.isEmpty() ? QList<View>(kAllViews.begin(), kAllViews.end()) : views;
        r.settings.timeoutSec = timeoutSec;
        return r;
    }

    // Result of one view (the results list only holds the selected views).
    const ViewResult& resultOf(View v) const {
        for (const ViewResult& r : results)
            if (r.view == v) return r;
        static const ViewResult none;
        return none;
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
    void okSavesSixViews() {
        Fixture f;
        QVERIFY(f.run(f.request()));
        QVERIFY(f.allSaved);
        QCOMPARE(f.results.size(), 6);
        for (int i = 0; i < 6; ++i) QCOMPARE(f.results[i].view, kAllViews[size_t(i)]);
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Saved);
            QVERIFY2(tmod::isPngOfSize(r.targetPath, 1080, 1080), qPrintable(r.targetPath));
        }
        QVERIFY(f.noLeftovers());

        // The Cyrillic model path reaches f3d as one argument.
        const QString expected = QFileInfo(f.modelPath).absoluteFilePath();
        const auto calls = f.loggedArgs();
        QCOMPARE(calls.size(), 6);
        for (const QStringList& args : calls) {
            QCOMPARE(args.last(), expected);
            QVERIFY(args.contains(QStringLiteral("--resolution=1080,1080")));
        }
        // Distinct fake colour per view proves each view got its own camera arguments.
        QSet<QRgb> colours;
        for (const ViewResult& r : f.results) colours.insert(QImage(r.targetPath).pixel(5, 5));
        QCOMPARE(colours.size(), 6);
    }

    void subsetRendersOnlySelectedViews() {
        Fixture f;
        // Passed in reverse order: results still follow kAllViews order.
        QVERIFY(f.run(f.request(120, {View::Top, View::Front})));
        QVERIFY(f.allSaved);
        QCOMPARE(f.results.size(), 2);
        QCOMPARE(f.results[0].view, View::Front);
        QCOMPARE(f.results[1].view, View::Top);
        QCOMPARE(f.invocations(), 2);
        QVERIFY(QFileInfo::exists(f.target(View::Front)));
        QVERIFY(QFileInfo::exists(f.target(View::Top)));
        for (View v : {View::Side, View::Back, View::Bottom, View::Angle})
            QVERIFY(!QFileInfo::exists(f.target(v)));
        QVERIFY(f.noLeftovers());
    }

    void subsetProgressTotalMatchesSelection() {
        Fixture f;
        RenderJob job(f.request(120, {View::Front, View::Back}));
        QSignalSpy progress(&job, &RenderJob::progress);
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.wait(60000));
        QVERIFY(progress.count() > 0);
        for (const QList<QVariant>& args : progress) QCOMPARE(args[1].toInt(), 2);
        QCOMPARE(progress.last()[0].toInt(), 2);
    }

    void targetPathOverloads() {
        Fixture f;
        QCOMPARE(RenderJob::targetPaths(f.modelPath, f.outDir).size(), 6);
        const QStringList two = RenderJob::targetPaths(f.modelPath, f.outDir, {View::Back, View::Top});
        QCOMPARE(two.size(), 2);
        QCOMPARE(two[0], f.target(View::Back));
        QCOMPARE(two[1], f.target(View::Top));
        QVERIFY(tmod::writeBytes(f.target(View::Top), "x"));
        QVERIFY(tmod::writeBytes(f.target(View::Side), "x"));
        QCOMPARE(RenderJob::existingTargets(f.modelPath, f.outDir).size(), 2);
        QCOMPARE(RenderJob::existingTargets(f.modelPath, f.outDir, {View::Front, View::Top}),
                 QStringList{f.target(View::Top)});
        QVERIFY(RenderJob::existingTargets(f.modelPath, f.outDir, {View::Front}).isEmpty());
    }

    void preflightRejectsBadViewsAndFrame() {
        Fixture f;
        RenderRequest req = f.request();
        QVERIFY(RenderJob::preflight(req).isEmpty());

        req.views.clear();
        QVERIFY2(RenderJob::preflight(req).contains(QStringLiteral("ни один вид")),
                 qPrintable(RenderJob::preflight(req)));
        QVERIFY(f.run(req));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.invocations(), 0);

        req = f.request();
        req.views = {View::Front, View::Side, View::Front};
        QVERIFY2(RenderJob::preflight(req).contains(QStringLiteral("дважды")),
                 qPrintable(RenderJob::preflight(req)));
        QVERIFY(f.run(req));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.invocations(), 0);

        req = f.request();
        req.frame = {{0, 0, 1}, {0, 0, 1}};
        QVERIFY(!RenderJob::preflight(req).isEmpty());
        req.frame = {{0, 0, 2}, {1, 0, 0}};
        QVERIFY(!RenderJob::preflight(req).isEmpty());
        QVERIFY(f.run(req));
        QVERIFY(!f.allSaved);
        for (const ViewResult& r : f.results) QCOMPARE(r.status, Status::Failed);
        QCOMPARE(f.invocations(), 0);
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
        QCOMPARE(f.invocations(), 6);
        QVERIFY(f.noLeftovers());
    }

    void loadFailureStopsAfterFirstView() {
        Fixture f;
        qputenv("FAKE_F3D_MODE", "loadfail");
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.results.size(), 6);
        QCOMPARE(f.results[0].status, Status::Failed);
        for (int i = 1; i < 6; ++i) QCOMPARE(f.results[i].status, Status::Skipped);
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
        for (View v : kAllViews)
            QCOMPARE(f.resultOf(v).status, v == View::Side ? Status::Failed : Status::Saved);
        QVERIFY(QFileInfo::exists(f.target(View::Front)));
        QVERIFY(!QFileInfo::exists(f.target(View::Side)));
        QVERIFY(QFileInfo::exists(f.target(View::Angle)));
    }

    void partialFailureOfBackView() {
        Fixture f;
        qputenv("FAKE_F3D_MODE_BACK", "fail");
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.invocations(), 6);
        for (View v : kAllViews) {
            QCOMPARE(f.resultOf(v).status, v == View::Back ? Status::Failed : Status::Saved);
            QCOMPARE(QFileInfo::exists(f.target(v)), v != View::Back);
        }
        QVERIFY2(f.resultOf(View::Back).message.contains(QStringLiteral("boom")),
                 qPrintable(f.resultOf(View::Back).message));
        QVERIFY(f.noLeftovers());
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
        QCOMPARE(req.approvedOverwrite.size(), 6);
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
        for (View v : kAllViews)
            QCOMPARE(f.resultOf(v).status, v == View::Side ? Status::Conflict : Status::Saved);
        QCOMPARE(tmod::readAll(f.target(View::Side)), QByteArray("KEEP"));
    }

    void raceTargetAppearsDuringRender() {
        Fixture f;
        QVERIFY(!QFileInfo::exists(f.target(View::Angle)));
        tmod::setEnv("FAKE_F3D_TOUCH", f.target(View::Angle));
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        for (View v : kAllViews)
            QCOMPARE(f.resultOf(v).status, v == View::Angle ? Status::Conflict : Status::Saved);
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
        for (View v : kAllViews)
            QCOMPARE(f.resultOf(v).status, v == View::Angle ? Status::Conflict : Status::Saved);
        QVERIFY2(f.resultOf(View::Angle).message.contains(QStringLiteral("появился")),
                 qPrintable(f.resultOf(View::Angle).message));
        QCOMPARE(tmod::readAll(angle), QByteArray("intruder"));
        QVERIFY(f.noLeftovers());
    }

    void approvedButReplacedIsConflict() {
        Fixture f;
        for (View v : kAllViews) QVERIFY(tmod::writeBytes(f.target(v), "OLD"));
        RenderRequest req = f.request();
        req.approvedOverwrite = f.approveExisting();
        QCOMPARE(req.approvedOverwrite.size(), 6);
        const QString side = f.target(View::Side);
        QVERIFY(f.run(req, 60000, [side](View v) {
            if (v == View::Side) tmod::writeBytes(side, "SOMEONE-ELSE-WROTE-THIS");
        }));
        QVERIFY(!f.allSaved);
        for (View v : kAllViews)
            QCOMPARE(f.resultOf(v).status, v == View::Side ? Status::Conflict : Status::Saved);
        QVERIFY2(f.resultOf(View::Side).message.contains(QStringLiteral("изменился")),
                 qPrintable(f.resultOf(View::Side).message));
        QCOMPARE(tmod::readAll(side), QByteArray("SOMEONE-ELSE-WROTE-THIS"));
        QVERIFY(f.noLeftovers());
    }

    void approvedChangedDuringWriteIsConflict() {
        Fixture f;
        for (View v : kAllViews) QVERIFY(tmod::writeBytes(f.target(v), "OLD"));
        RenderRequest req = f.request();
        req.approvedOverwrite = f.approveExisting();
        const QString top = f.target(View::Top);
        // Modified in the worker after the write, before the final re-check.
        RenderJob job(req);
        job.setBeforeCommitHook([top](View v) {
            if (v == View::Top) tmod::writeBytes(top, "CHANGED-DURING-WRITE");
        });
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.count() > 0 || spy.wait(60000));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results())
            QCOMPARE(r.status, r.view == View::Top ? Status::Conflict : Status::Saved);
        for (const ViewResult& r : job.results())
            if (r.view == View::Top)
                QVERIFY2(r.message.contains(QStringLiteral("во время записи")), qPrintable(r.message));
        QCOMPARE(tmod::readAll(top), QByteArray("CHANGED-DURING-WRITE"));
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
        // Binary STL record = 50 bytes; use the real triangle count of the generated model.
        const quint32 count = kRepeat * quint32(body.size() / 50);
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
        bool reading = false;
        connect(&job, &RenderJob::progress, this, [&reading](int, int, const QString& s) {
            if (s.contains(QStringLiteral("Чтение модели"))) reading = true;
        });
        QElapsedTimer t;
        t.start();
        job.start();
        QVERIFY(reading);        // cancel only after reading has begun
        QTest::qWait(50);
        job.cancel();
        QVERIFY(spy.count() > 0 || spy.wait(10000));
        QVERIFY2(t.elapsed() < 5000, qPrintable(QString::number(t.elapsed())));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) {
            QVERIFY(r.status != Status::Saved);
            QCOMPARE(r.status, Status::Skipped);
            QVERIFY2(r.message.contains(QStringLiteral("Отменено")), qPrintable(r.message));
        }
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

    // ---- non-native formats: bounds come from an `f3d --no-render` probe ----

    void probeThenRendersGlb() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.glb"));
        QVERIFY(tmod::writeBytes(f.modelPath, "glb-bytes-are-irrelevant-for-the-fake"));
        QVERIFY(f.run(f.request()));
        QVERIFY(f.allSaved);
        const QList<QStringList> calls = f.loggedArgs();
        QCOMPARE(calls.size(), 7);  // 1 probe + 6 renders
        QVERIFY(calls[0].contains(QStringLiteral("--no-render")));
        QVERIFY(calls[0].contains(QStringLiteral("--verbose=debug")));
        QCOMPARE(calls[0].last(), QFileInfo(f.modelPath).absoluteFilePath());
        for (int i = 1; i < 7; ++i) QVERIFY(!calls[i].contains(QStringLiteral("--no-render")));
        QVERIFY(f.noLeftovers());
    }

    void probeFailureFailsAllViewsWithoutRendering() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.3mf"));
        QVERIFY(tmod::writeBytes(f.modelPath, "garbage"));
        qputenv("FAKE_F3D_PROBE", "fail");
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        QCOMPARE(f.results.size(), 6);
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("Модель не читается")), qPrintable(r.message));
            QVERIFY2(r.message.contains(QStringLiteral("No files loaded")), qPrintable(r.message));
        }
        QCOMPARE(f.invocations(), 1);  // only the probe
        QVERIFY(f.noLeftovers());
    }

    void probeHangTimesOut() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.ply"));
        QVERIFY(tmod::writeBytes(f.modelPath, "ply"));
        qputenv("FAKE_F3D_PROBE", "hang");
        QVERIFY(f.run(f.request(2), 30000));
        QVERIFY2(f.elapsedMs < 15000, qPrintable(QString::number(f.elapsedMs)));
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("не ответил")), qPrintable(r.message));
        }
        QCOMPARE(f.invocations(), 1);
        QVERIFY(f.noLeftovers());
    }

    void cancelDuringProbe() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.gltf"));
        QVERIFY(tmod::writeBytes(f.modelPath, "{}"));
        qputenv("FAKE_F3D_PROBE", "hang");
        RenderJob job(f.request());
        QSignalSpy spy(&job, &RenderJob::finished);
        QElapsedTimer t;
        t.start();
        job.start();
        QTRY_VERIFY_WITH_TIMEOUT(f.invocations() >= 1, 10000);
        job.cancel();
        QVERIFY(spy.wait(10000));
        QVERIFY2(t.elapsed() < 10000, qPrintable(QString::number(t.elapsed())));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) QCOMPARE(r.status, Status::Skipped);
        QCOMPARE(f.invocations(), 1);
        QVERIFY(f.noLeftovers());
    }

    void unsupportedSuffixIsRejected() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("notes.txt"));
        QVERIFY(tmod::writeBytes(f.modelPath, "hello"));
        const QString err = RenderJob::preflight(f.request());
        QVERIFY2(err.contains(QStringLiteral("Поддерживаются форматы")), qPrintable(err));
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

    // ---- cancel during publication (hooks run in the worker thread) ----

    void cancelInBeforePublishHookNewTarget() {
        Fixture f;
        RenderJob job(f.request());
        job.setBeforePublishHook([&job](View v) {
            if (v == View::Front)
                QMetaObject::invokeMethod(&job, [&job]() { job.cancel(); }, Qt::BlockingQueuedConnection);
        });
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.count() > 0 || spy.wait(60000));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) {
            QCOMPARE(r.status, Status::Skipped);
            QVERIFY2(r.message.contains(QStringLiteral("Отменено")), qPrintable(r.message));
        }
        for (View v : kAllViews) QVERIFY(!QFileInfo::exists(f.target(v)));
        QVERIFY(f.noLeftovers());
    }

    void cancelInBeforePublishHookApprovedTarget() {
        Fixture f;
        for (View v : kAllViews) QVERIFY(tmod::writeBytes(f.target(v), "OLD"));
        RenderRequest req = f.request();
        req.approvedOverwrite = f.approveExisting();
        RenderJob job(req);
        job.setBeforePublishHook([&job](View v) {
            if (v == View::Front)
                QMetaObject::invokeMethod(&job, [&job]() { job.cancel(); }, Qt::BlockingQueuedConnection);
        });
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.count() > 0 || spy.wait(60000));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) QCOMPARE(r.status, Status::Skipped);
        for (View v : kAllViews) QCOMPARE(tmod::readAll(f.target(v)), QByteArray("OLD"));
        QVERIFY(f.noLeftovers());
    }

    void cancelInBeforeCommitHookKeepsApprovedTarget() {
        Fixture f;
        for (View v : kAllViews) QVERIFY(tmod::writeBytes(f.target(v), "OLD"));
        RenderRequest req = f.request();
        req.approvedOverwrite = f.approveExisting();
        RenderJob job(req);
        job.setBeforeCommitHook([&job](View v) {
            if (v == View::Front)
                QMetaObject::invokeMethod(&job, [&job]() { job.cancel(); }, Qt::BlockingQueuedConnection);
        });
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.count() > 0 || spy.wait(60000));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) QCOMPARE(r.status, Status::Skipped);
        for (View v : kAllViews) QCOMPARE(tmod::readAll(f.target(v)), QByteArray("OLD"));
        QVERIFY(f.noLeftovers());
    }

    // ---- cancel from a progress callback must not launch another process ----

    void cancelFromFirstProgressNativeModel() {
        Fixture f;
        RenderJob job(f.request());
        connect(&job, &RenderJob::progress, &job, [&job](int, int, const QString&) { job.cancel(); },
                Qt::DirectConnection);
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.count() > 0 || spy.wait(10000));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) QCOMPARE(r.status, Status::Skipped);
        QCOMPARE(f.invocations(), 0);
    }

    void cancelFromRenderProgressDoesNotLaunch() {
        Fixture f;
        RenderJob job(f.request());
        connect(&job, &RenderJob::progress, &job,
                [&job](int, int, const QString& s) {
                    if (s.contains(QStringLiteral("Рендер 1 из"))) job.cancel();
                },
                Qt::DirectConnection);
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.count() > 0 || spy.wait(10000));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) QCOMPARE(r.status, Status::Skipped);
        QCOMPARE(f.invocations(), 0);
        QVERIFY(f.noLeftovers());
    }

    void cancelFromFirstProgressProbePath() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.glb"));
        QVERIFY(tmod::writeBytes(f.modelPath, "glb"));
        RenderJob job(f.request());
        connect(&job, &RenderJob::progress, &job, [&job](int, int, const QString&) { job.cancel(); },
                Qt::DirectConnection);
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.count() > 0 || spy.wait(10000));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) QCOMPARE(r.status, Status::Skipped);
        QCOMPARE(f.invocations(), 0);  // neither the probe nor any render
        QVERIFY(f.noLeftovers());
    }

    void cancelFromRenderProgressAfterProbe() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.glb"));
        QVERIFY(tmod::writeBytes(f.modelPath, "glb"));
        RenderJob job(f.request());
        connect(&job, &RenderJob::progress, &job,
                [&job](int, int, const QString& s) {
                    if (s.contains(QStringLiteral("Рендер 1 из"))) job.cancel();
                },
                Qt::DirectConnection);
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.count() > 0 || spy.wait(20000));
        QVERIFY(!spy.first().first().toBool());
        for (const ViewResult& r : job.results()) QCOMPARE(r.status, Status::Skipped);
        QCOMPARE(f.invocations(), 1);  // only the probe
    }

    // ---- probe output handling ----

    void probeWithLargeTrailingOutputSucceeds() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.glb"));
        QVERIFY(tmod::writeBytes(f.modelPath, "glb"));
        tmod::setEnv("FAKE_F3D_PROBE_TRAILING", QStringLiteral("3000000"));
        QVERIFY(f.run(f.request(), 60000));
        QVERIFY(f.allSaved);
        QCOMPARE(f.invocations(), 7);
        QVERIFY(f.noLeftovers());
    }

    void probeMalformedBoundsFails() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.glb"));
        QVERIFY(tmod::writeBytes(f.modelPath, "glb"));
        tmod::setEnv("FAKE_F3D_PROBE", QStringLiteral("malformed"));
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("Модель не читается")), qPrintable(r.message));
        }
        QCOMPARE(f.invocations(), 1);
    }

    void probeCrashFails() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.glb"));
        QVERIFY(tmod::writeBytes(f.modelPath, "glb"));
        tmod::setEnv("FAKE_F3D_PROBE", QStringLiteral("crash"));
        QVERIFY(f.run(f.request()));
        QVERIFY(!f.allSaved);
        for (const ViewResult& r : f.results) QCOMPARE(r.status, Status::Failed);
        QCOMPARE(f.invocations(), 1);
    }

    void probeFailedToStartFails() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.glb"));
        QVERIFY(tmod::writeBytes(f.modelPath, "glb"));
        // The f3d file passes preflight and disappears right before the probe is launched
        // (the first progress signal is emitted after preflight): QProcess FailedToStart.
        const QString gone = f.tmp.filePath(QStringLiteral("f3d-gone.exe"));
        QVERIFY(tmod::writeBytes(gone, "placeholder"));
        RenderRequest req = f.request();
        req.f3dPath = gone;
        RenderJob job(req);
        connect(&job, &RenderJob::progress, &job, [gone](int, int, const QString&) { QFile::remove(gone); },
                Qt::DirectConnection);
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.count() > 0 || spy.wait(20000));
        f.results = job.results();
        QVERIFY(!spy.first().first().toBool());
        QVERIFY(!QFileInfo::exists(gone));
        for (const ViewResult& r : f.results) {
            QCOMPARE(r.status, Status::Failed);
            QVERIFY2(r.message.contains(QStringLiteral("запустить")), qPrintable(r.message));
        }
        QVERIFY(f.noLeftovers());
    }

    void destroyJobWhileProbingIsFast() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.glb"));
        QVERIFY(tmod::writeBytes(f.modelPath, "glb"));
        tmod::setEnv("FAKE_F3D_PROBE", QStringLiteral("hang"));
        auto job = std::make_unique<RenderJob>(f.request());
        job->start();
        QTRY_VERIFY_WITH_TIMEOUT(f.invocations() >= 1, 10000);
        QElapsedTimer t;
        t.start();
        job.reset();  // destructor kills the probe process
        QVERIFY2(t.elapsed() < 5000, qPrintable(QString::number(t.elapsed())));
    }

    void probeFailureKeepsApprovedPngs() {
        Fixture f;
        f.modelPath = f.tmp.filePath(QStringLiteral("model.glb"));
        QVERIFY(tmod::writeBytes(f.modelPath, "glb"));
        for (View v : kAllViews) QVERIFY(tmod::writeBytes(f.target(v), "OLD-" + viewName(v).toUtf8()));
        RenderRequest req = f.request();
        req.approvedOverwrite = f.approveExisting();
        tmod::setEnv("FAKE_F3D_PROBE", QStringLiteral("fail"));
        QVERIFY(f.run(req));
        QVERIFY(!f.allSaved);
        for (View v : kAllViews)
            QCOMPARE(tmod::readAll(f.target(v)), "OLD-" + viewName(v).toUtf8());
        QVERIFY(f.noLeftovers());
    }
};

QTEST_GUILESS_MAIN(TestRenderJob)
#include "test_renderjob.moc"
