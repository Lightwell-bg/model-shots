#include "AppConfig.h"
#include "MainWindow.h"
#include "Theme.h"
#include "testmodels.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

#include <memory>

using namespace ms;

namespace {

struct Harness {
    QTemporaryDir tmp;
    QString modelDir;
    QString outDir;
    QSettings settings;
    MainWindow window;

    QList<QStringList> confirmCalls;
    bool confirmAnswer = true;
    int reports = 0;
    bool lastAllSaved = false;
    QString logPath;   // fake_f3d invocation log (one line per call, args joined by 0x1F)
    QString lastModel; // most recent model created by makeStl()

    ~Harness() {
        for (const char* n : {"FAKE_F3D_LOG", "FAKE_F3D_MODE_SIDE"}) qunsetenv(n);
    }

    Harness()
        : settings(tmp.filePath("settings.ini"), QSettings::IniFormat),
          window(&settings, RenderSettings()) {
        logPath = tmp.filePath("fake.log");
        tmod::setEnv("FAKE_F3D_LOG", logPath);
        modelDir = tmod::makeDir(tmp);
        outDir = tmod::makeDir(tmp, QStringLiteral("Выход кадров"));
        window.setOverwriteConfirmer([this](const QStringList& existing) {
            confirmCalls << existing;
            return confirmAnswer;
        });
        window.setReportPresenter([this](const QList<ViewResult>&, bool allSaved) {
            ++reports;
            lastAllSaved = allSaved;
        });
        window.setF3dPath(QStringLiteral(FAKE_F3D_PATH));
        window.setOutputDir(outDir);
        window.show();
    }

    template <typename T>
    T* child(const char* name) {
        return window.findChild<T*>(QString::fromLatin1(name));
    }

    QString makeStl(const QString& name = QStringLiteral("Модель №1.stl")) {
        const QString p = modelDir + u'/' + name;
        tmod::writeBinaryStl(p);
        lastModel = p;
        return p;
    }

    // Sends DragEnter + Drop with the given URLs; returns whether the drop was accepted.
    bool drop(const QStringList& paths, bool* enterAccepted = nullptr) {
        QMimeData mime;
        QList<QUrl> urls;
        for (const QString& p : paths) urls << QUrl::fromLocalFile(p);
        mime.setUrls(urls);
        QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        enter.ignore();
        QApplication::sendEvent(&window, &enter);
        if (enterAccepted) *enterAccepted = enter.isAccepted();
        QDropEvent dropEvent(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        dropEvent.ignore();
        QApplication::sendEvent(&window, &dropEvent);
        return dropEvent.isAccepted();
    }

    bool clickSaveAndWait(int ms = 60000) {
        QSignalSpy spy(&window, &MainWindow::renderFinished);
        QTest::mouseClick(child<QPushButton>("saveButton"), Qt::LeftButton);
        return spy.wait(ms) && spy.first().first().toBool();
    }

    QStringList targets(const QString& modelPath) const {
        return RenderJob::targetPaths(modelPath, outDir);
    }

    // All argument strings of the render calls recorded by fake_f3d.
    QStringList loggedArgs() const {
        QStringList all;
        QFile f(logPath);
        if (!f.open(QIODevice::ReadOnly)) return all;
        const QString text = QString::fromUtf8(f.readAll());
        for (const QString& line : text.split(u'\n', Qt::SkipEmptyParts))
            all << line.split(QChar(0x1F));
        return all;
    }

    // Starts a new viewer generation and writes a statefile of the most recently created model
    // into its path (the only file applyStatefile accepts); camera position as given, focal
    // point 0, view-up (0,0.1,1). `name` is unused and kept for the call sites.
    QString writeState(const QString& /*name*/, const QString& position) {
        window.beginViewerGeneration();
        const QString p = window.statefilePath();
        const QString json = QStringLiteral(
                                 R"({"camera":{"position":[%1],"focal_point":[0,0,0],"view_up":[0,0.1,1]},)"
                                 R"("files":[%2]})")
                                 .arg(position,
                                      QString::fromUtf8(QJsonDocument(QJsonArray{QDir::fromNativeSeparators(lastModel)})
                                                            .toJson(QJsonDocument::Compact))
                                          .mid(1)
                                          .chopped(1));
        tmod::writeBytes(p, json.toUtf8());
        return p;
    }

    // Overwrites `path` with a statefile of the given camera position and "files" list.
    static void writeStateAt(const QString& path, const QString& position, const QStringList& files) {
        QJsonArray pos;
        for (const QString& c : position.split(u',')) pos.append(c.toDouble());
        QJsonObject cam{{"position", pos},
                        {"focal_point", QJsonArray{0, 0, 0}},
                        {"view_up", QJsonArray{0, 0, 1}}};
        QJsonObject root{{"camera", cam}};
        if (!files.isEmpty()) root.insert("files", QJsonArray::fromStringList(files));
        tmod::writeBytes(path, QJsonDocument(root).toJson(QJsonDocument::Compact));
    }

    QString frameStatus() { return child<QLabel>("frameStatusLabel")->text(); }

    void setChecked(const char* name, bool on) { child<QCheckBox>(name)->setChecked(on); }
};

}  // namespace

class TestMainWindow : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { applyTheme(*qApp); }

    void versionLabelShowsFakeVersion() {
        Harness h;
        auto* label = h.child<QLabel>("f3dVersionLabel");
        QVERIFY(label);
        QTRY_COMPARE_WITH_TIMEOUT(label->text(), QStringLiteral("F3D 4.0.1"), 15000);
    }

    void missingF3dShowsHint() {
        Harness h;
        h.window.setF3dPath(QString());
        QCOMPARE(h.child<QLabel>("f3dVersionLabel")->text(),
                 QStringLiteral("F3D не найден — укажите f3d.exe"));
    }

    void dropSingleStlLoadsModel() {
        Harness h;
        QCOMPARE(h.child<QLabel>("modelLabel")->text(), QStringLiteral("Модель не выбрана"));
        const QString model = h.makeStl();
        bool entered = false;
        QVERIFY(h.drop({model}, &entered));
        QVERIFY(entered);
        QCOMPARE(h.child<QLabel>("modelLabel")->text(), QStringLiteral("Модель №1.stl"));
        QCOMPARE(QFileInfo(h.window.modelPath()).absoluteFilePath(), QFileInfo(model).absoluteFilePath());
        QVERIFY(h.child<QComboBox>("upCombo")->currentText().startsWith(QStringLiteral("+Z")));
        QCOMPARE(h.child<QComboBox>("frontCombo")->currentText(), QStringLiteral("-Y"));
    }

    void dropObjUsesYUpDefaults() {
        Harness h;
        const QString obj = h.modelDir + QStringLiteral("/объект.obj");
        QVERIFY(tmod::writeObj(obj));
        QVERIFY(h.drop({obj}));
        QVERIFY(h.child<QComboBox>("upCombo")->currentText().startsWith(QStringLiteral("+Y")));
        QCOMPARE(h.child<QComboBox>("frontCombo")->currentText(), QStringLiteral("+Z"));
    }

    void dropColourFormatsAccepted() {
        Harness h;
        struct Case {
            const char* file;
            const char* up;
            const char* front;
        };
        for (const Case& c : {Case{"сцена.3mf", "+Z", "-Y"}, Case{"сцена.glb", "+Y", "+Z"},
                              Case{"сцена.ply", "+Z", "-Y"}, Case{"сцена.step", "+Z", "-Y"}}) {
            const QString p = h.modelDir + u'/' + QString::fromUtf8(c.file);
            QVERIFY(tmod::writeBytes(p, "x"));
            bool entered = false;
            QVERIFY2(h.drop({p}, &entered), c.file);
            QVERIFY(entered);
            QCOMPARE(h.child<QLabel>("modelLabel")->text(), QString::fromUtf8(c.file));
            QVERIFY(h.child<QComboBox>("upCombo")->currentText().startsWith(QString::fromLatin1(c.up)));
            QCOMPARE(h.child<QComboBox>("frontCombo")->currentText(), QString::fromLatin1(c.front));
        }
    }

    void infoLabelHintsMaterials() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        QVERIFY(h.child<QLabel>("modelInfoLabel")->text().contains(
            QStringLiteral("STL без цвета — нейтральный серый")));
        const QString glb = h.modelDir + QStringLiteral("/цвет.glb");
        QVERIFY(tmod::writeBytes(glb, "x"));
        QVERIFY(h.drop({glb}));
        const QString text = h.child<QLabel>("modelInfoLabel")->text();
        QVERIFY2(text.contains(QStringLiteral("Цвета и материалы из файла")), qPrintable(text));
        QVERIFY(!text.contains(QStringLiteral("STL без цвета")));
    }

    void rejectsTwoFilesAndWrongTypes() {
        Harness h;
        const QString good = h.makeStl();
        QVERIFY(h.drop({good}));
        const QString before = h.window.modelPath();

        const QString second = h.makeStl(QStringLiteral("второй.stl"));
        bool entered = true;
        QVERIFY(!h.drop({good, second}, &entered));
        QVERIFY(!entered);
        QCOMPARE(h.window.modelPath(), before);

        const QString txt = h.modelDir + QStringLiteral("/заметка.txt");
        QVERIFY(tmod::writeBytes(txt, "hello"));
        QVERIFY(!h.drop({txt}, &entered));
        QVERIFY(!entered);
        QCOMPARE(h.window.modelPath(), before);
        QCOMPARE(h.child<QLabel>("modelLabel")->text(), QStringLiteral("Модель №1.stl"));
        QVERIFY(h.child<QLabel>("statusLabel")->text().contains(QStringLiteral("Перетащите один файл 3D-модели")));
    }

    void frontComboFollowsUpCombo() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        auto* up = h.child<QComboBox>("upCombo");
        auto* front = h.child<QComboBox>("frontCombo");

        QStringList zUp;
        for (int i = 0; i < front->count(); ++i) zUp << front->itemText(i);
        zUp.sort();
        QCOMPARE(zUp, (QStringList{"+X", "+Y", "-X", "-Y"}));

        up->setCurrentIndex(up->findData(int(Axis::PosY)));
        QStringList yUp;
        for (int i = 0; i < front->count(); ++i) yUp << front->itemText(i);
        yUp.sort();
        QCOMPARE(yUp, (QStringList{"+X", "+Z", "-X", "-Z"}));
    }

    void orientationIsRememberedPerSuffix() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        auto* front = h.child<QComboBox>("frontCombo");
        front->setCurrentIndex(front->findText(QStringLiteral("+X")));
        QCOMPARE(h.settings.value("orientation/stl/front").toString(), QStringLiteral("+X"));

        QVERIFY(h.drop({h.makeStl(QStringLiteral("другая.stl"))}));
        QCOMPARE(h.child<QComboBox>("frontCombo")->currentText(), QStringLiteral("+X"));
    }

    void saveWritesSixFiles() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        QVERIFY(h.clickSaveAndWait());
        QCOMPARE(h.reports, 1);
        QVERIFY(h.lastAllSaved);
        QVERIFY(h.confirmCalls.isEmpty());
        QCOMPARE(h.targets(model).size(), 6);
        for (const QString& t : h.targets(model)) QVERIFY2(tmod::isPngOfSize(t, 1080, 1080), qPrintable(t));
        QCOMPARE(h.child<QProgressBar>("progressBar")->value(), 6);
        QVERIFY(h.child<QPushButton>("saveButton")->isEnabled());
        QVERIFY(!h.child<QPushButton>("cancelButton")->isEnabled());
        QVERIFY(!h.child<QPlainTextEdit>("logView")->toPlainText().isEmpty());
        // Every thumbnail shows its saved image.
        for (const char* v : {"front", "side", "back", "top", "bottom", "angle"}) {
            auto* thumb = h.child<QLabel>((QByteArray("thumb_") + v).constData());
            QVERIFY(thumb);
            QVERIFY2(!thumb->pixmap().isNull(), v);
        }
    }

    void failedViewShowsReasonInThumbnail() {
        Harness h;
        tmod::setEnv("FAKE_F3D_MODE_SIDE", QStringLiteral("fail"));
        QVERIFY(h.drop({h.makeStl()}));
        QVERIFY(!h.clickSaveAndWait());
        QVERIFY(h.child<QLabel>("thumb_side")->text().startsWith(QStringLiteral("✘ ")));
        QVERIFY(h.child<QLabel>("thumb_side")->pixmap().isNull());
        QVERIFY(!h.child<QLabel>("thumb_front")->pixmap().isNull());
    }

    void viewSubsetRendersOnlySelected() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        QCOMPARE(h.child<QLabel>("viewCountLabel")->text(), QStringLiteral("Выбрано 6 из 6"));
        for (const char* v : {"side", "back", "bottom", "angle"})
            h.setChecked((QByteArray("viewCheck_") + v).constData(), false);
        QCOMPARE(h.child<QLabel>("viewCountLabel")->text(), QStringLiteral("Выбрано 2 из 6"));
        QCOMPARE(h.settings.value("views/selected").toStringList(), (QStringList{"front", "top"}));
        QVERIFY(h.clickSaveAndWait());
        int existing = 0;
        for (const QString& t : h.targets(model)) existing += QFileInfo::exists(t) ? 1 : 0;
        QCOMPARE(existing, 2);
        QVERIFY(QFileInfo::exists(RenderJob::targetPath(model, h.outDir, View::Front)));
        QVERIFY(QFileInfo::exists(RenderJob::targetPath(model, h.outDir, View::Top)));

        // The overwrite question covers only the selected views.
        QVERIFY(h.clickSaveAndWait());
        QCOMPARE(h.confirmCalls.size(), 1);
        QCOMPARE(h.confirmCalls.first().size(), 2);
    }

    void noViewSelectedDisablesSave() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        for (const char* v : {"front", "side", "back", "top", "bottom", "angle"})
            h.setChecked((QByteArray("viewCheck_") + v).constData(), false);
        QVERIFY(!h.child<QPushButton>("saveButton")->isEnabled());
        QCOMPARE(h.child<QLabel>("viewCountLabel")->text(), QStringLiteral("Выбрано 0 из 6"));
        h.setChecked("viewCheck_angle", true);
        QVERIFY(h.child<QPushButton>("saveButton")->isEnabled());
    }

    void previewCameraSnapsToAxis() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        QVERIFY(h.child<QCheckBox>("snapCheck")->isChecked());
        QVERIFY(h.child<QRadioButton>("axisModeRadio")->isChecked());
        QVERIFY(h.window.applyStatefile(h.writeState("state.json", "10,-100,20")));
        QVERIFY(h.child<QRadioButton>("previewModeRadio")->isChecked());
        QVERIFY(h.child<QLabel>("frameStatusLabel")->text().contains(QStringLiteral("получен")));
        QVERIFY(!h.child<QComboBox>("upCombo")->isEnabled());

        QVERIFY(h.clickSaveAndWait());
        const QStringList args = h.loggedArgs();
        QVERIFY(args.contains(QStringLiteral("--camera-direction=0,1,0")));
        QVERIFY(args.contains(QStringLiteral("--camera-view-up=0,0,1")));
    }

    void previewCameraWithoutSnapKeepsDirection() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        h.setChecked("snapCheck", false);
        QCOMPARE(h.settings.value("preview/snap").toBool(), false);
        QVERIFY(h.window.applyStatefile(h.writeState("state.json", "10,-100,20")));
        QVERIFY(h.clickSaveAndWait());
        const QStringList args = h.loggedArgs();
        bool nonAxis = false;
        for (const QString& a : args)
            if (a.startsWith(QStringLiteral("--camera-direction=")) &&
                a != QStringLiteral("--camera-direction=0,1,0"))
                nonAxis = true;
        QVERIFY(nonAxis);

        // Toggling snap re-derives the frame from the stored camera.
        h.setChecked("snapCheck", true);
        QVERIFY(h.child<QLabel>("frameStatusLabel")->text().contains(QStringLiteral("получен")));
        QFile::remove(h.logPath);
        QVERIFY(h.clickSaveAndWait());
        QVERIFY(h.loggedArgs().contains(QStringLiteral("--camera-direction=0,1,0")));
    }

    void invalidStatefileShowsError() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        h.window.beginViewerGeneration();
        const QString bad = h.window.statefilePath();
        QVERIFY(tmod::writeBytes(bad, "{not json"));
        QVERIFY(!h.window.applyStatefile(bad));
        QVERIFY(!h.child<QRadioButton>("previewModeRadio")->isChecked());
        QVERIFY(!h.child<QLabel>("frameStatusLabel")->text().isEmpty());
    }

    void statefileWatcherPicksUpViewerSave() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        h.window.beginViewerGeneration();
        const QString target = h.window.statefilePath();
        QVERIFY(!target.isEmpty());
        QVERIFY(!target.contains(u'{') && !target.contains(u'}'));
        Harness::writeStateAt(target, "100,0,0", {QDir::fromNativeSeparators(h.lastModel)});
        QTRY_VERIFY_WITH_TIMEOUT(h.child<QRadioButton>("previewModeRadio")->isChecked(), 5000);
        QVERIFY(h.child<QLabel>("frameStatusLabel")->text().contains(QStringLiteral("получен")));
    }

    void repeatedViewerSavesReplaceFrame() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        h.window.beginViewerGeneration();
        const QString f = h.window.statefilePath();
        const QStringList files{QDir::fromNativeSeparators(model)};

        Harness::writeStateAt(f, "100,0,0", files);  // A: looks along -X
        QTRY_VERIFY_WITH_TIMEOUT(h.child<QRadioButton>("previewModeRadio")->isChecked(), 5000);
        const QString statusA = h.frameStatus();
        QVERIFY(statusA.contains(QStringLiteral("получен")));

        QTest::qWait(50);
        Harness::writeStateAt(f, "0,-100,0", files);  // B: looks along +Y
        QTRY_VERIFY_WITH_TIMEOUT(h.frameStatus() != statusA, 5000);
        QVERIFY(h.frameStatus().contains(QStringLiteral("получен")));

        QVERIFY(h.clickSaveAndWait());
        const QStringList args = h.loggedArgs();
        QVERIFY(args.contains(QStringLiteral("--camera-direction=0,1,0")));
        QVERIFY(!args.contains(QStringLiteral("--camera-direction=-1,0,0")));
    }

    void partialStatefileThenValidWriteIsApplied() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        h.window.beginViewerGeneration();
        const QString f = h.window.statefilePath();

        QVERIFY(tmod::writeBytes(f, "{\"camera\": {\"posit"));
        QTRY_VERIFY_WITH_TIMEOUT(!h.child<QRadioButton>("previewModeRadio")->isChecked() &&
                                     !h.frameStatus().contains(QStringLiteral("ещё не получен")),
                                 5000);
        QVERIFY(!h.frameStatus().contains(QStringLiteral("получен:")));

        QTest::qWait(50);
        Harness::writeStateAt(f, "0,-100,0", {QDir::fromNativeSeparators(model)});
        QTRY_VERIFY_WITH_TIMEOUT(h.child<QRadioButton>("previewModeRadio")->isChecked(), 5000);
        QVERIFY(h.frameStatus().contains(QStringLiteral("Ракурс получен")));
    }

    void obsoleteViewerGenerationIsIgnored() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        const QStringList files{QDir::fromNativeSeparators(model)};
        h.window.beginViewerGeneration();
        const QString gen1 = h.window.statefilePath();
        h.window.beginViewerGeneration();
        const QString gen2 = h.window.statefilePath();
        QVERIFY(!gen1.isEmpty() && !gen2.isEmpty());
        QVERIFY(gen1 != gen2);
        QVERIFY(!gen1.contains(u'{') && !gen1.contains(u'}'));

        // The old viewer is still open and saves into its own file: ignored.
        Harness::writeStateAt(gen1, "100,0,0", files);
        QTest::qWait(1000);
        QVERIFY(!h.child<QRadioButton>("previewModeRadio")->isChecked());
        QVERIFY(h.frameStatus().contains(QStringLiteral("ещё не получен")));

        Harness::writeStateAt(gen2, "100,0,0", files);
        QTRY_VERIFY_WITH_TIMEOUT(h.child<QRadioButton>("previewModeRadio")->isChecked(), 5000);
    }

    void loadingNewModelInvalidatesViewerGeneration() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        h.window.beginViewerGeneration();
        const QString gen = h.window.statefilePath();
        QVERIFY(h.drop({h.makeStl(QStringLiteral("вторая.stl"))}));
        QVERIFY(h.window.statefilePath().isEmpty());
        Harness::writeStateAt(gen, "100,0,0", {QDir::fromNativeSeparators(model)});
        QTest::qWait(1000);
        QVERIFY(!h.child<QRadioButton>("previewModeRadio")->isChecked());
    }

    void statefileOfAnotherModelIsRejected() {
        Harness h;
        const QString model = h.makeStl();
        const QString other = h.makeStl(QStringLiteral("Другая модель.stl"));
        QVERIFY(h.drop({model}));

        h.window.beginViewerGeneration();
        const QString gen = h.window.statefilePath();
        Harness::writeStateAt(gen, "100,0,0", {QDir::fromNativeSeparators(other)});
        QVERIFY(!h.window.applyStatefile(gen));
        QVERIFY(h.frameStatus().contains(QStringLiteral("Ракурс сохранён в окне другой модели — не применён")));
        QVERIFY(!h.child<QRadioButton>("previewModeRadio")->isChecked());

        // The current model (Cyrillic path, forward slashes) is accepted.
        Harness::writeStateAt(gen, "100,0,0", {QDir::fromNativeSeparators(model)});
        QVERIFY(h.window.applyStatefile(gen));
        QVERIFY(h.child<QRadioButton>("previewModeRadio")->isChecked());
    }

    void statefileOfStalePathIsRejected() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        const QStringList files{QDir::fromNativeSeparators(model)};

        // No viewer generation yet: nothing may be applied.
        const QString early = h.tmp.filePath("early.json");
        Harness::writeStateAt(early, "100,0,0", files);
        QVERIFY(!h.window.applyStatefile(early));
        QVERIFY(!h.child<QRadioButton>("previewModeRadio")->isChecked());

        // A file that is not the current generation's statefile is rejected.
        h.window.beginViewerGeneration();
        const QString gen = h.window.statefilePath();
        const QString foreign = h.tmp.filePath("foreign.json");
        Harness::writeStateAt(foreign, "100,0,0", files);
        QVERIFY(!h.window.applyStatefile(foreign));
        QVERIFY(h.frameStatus().contains(QStringLiteral("не применён")));
        QVERIFY(!h.child<QRadioButton>("previewModeRadio")->isChecked());

        // The previous generation's file is stale once a new generation begins.
        h.window.beginViewerGeneration();
        Harness::writeStateAt(gen, "100,0,0", files);
        QVERIFY(!h.window.applyStatefile(gen));
        QVERIFY(!h.child<QRadioButton>("previewModeRadio")->isChecked());
    }

    void statefileWithoutFilesListIsRejected() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        h.window.beginViewerGeneration();
        const QString gen = h.window.statefilePath();
        Harness::writeStateAt(gen, "100,0,0", {});  // no "files" key at all
        QVERIFY(!h.window.applyStatefile(gen));
        QVERIFY(h.frameStatus().contains(QStringLiteral("В файле состояния нет модели — не применён")));
        QVERIFY(!h.child<QRadioButton>("previewModeRadio")->isChecked());

        // An explicit empty list is rejected too.
        QVERIFY(tmod::writeBytes(gen, QByteArray(R"({"camera":{"position":[100,0,0],)"
                                                 R"("focal_point":[0,0,0],"view_up":[0,0,1]},"files":[]})")));
        QVERIFY(!h.window.applyStatefile(gen));
        QVERIFY(h.frameStatus().contains(QStringLiteral("В файле состояния нет модели — не применён")));
    }

    void viewSelectionPersistsIncludingEmpty() {
        Harness h;
        for (const char* v : {"front", "side", "back", "top", "bottom", "angle"})
            h.setChecked((QByteArray("viewCheck_") + v).constData(), false);
        MainWindow second(&h.settings, RenderSettings());
        for (const char* v : {"front", "side", "back", "top", "bottom", "angle"}) {
            auto* cb = second.findChild<QCheckBox*>(QString::fromLatin1(QByteArray("viewCheck_") + v));
            QVERIFY(cb);
            QVERIFY2(!cb->isChecked(), v);
        }
        QVERIFY(!second.findChild<QPushButton*>(QStringLiteral("saveButton"))->isEnabled());
    }

    void overwriteChangedDuringConfirmationIsConflict() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        QVERIFY(h.clickSaveAndWait());
        const QStringList targets = h.targets(model);
        const QString victim = RenderJob::targetPath(model, h.outDir, View::Side);
        const QByteArray mine("changed while the dialog was open");

        QList<ViewResult> results;
        h.window.setReportPresenter([&results](const QList<ViewResult>& r, bool) { results = r; });
        h.window.setOverwriteConfirmer([&](const QStringList& existing) {
            h.confirmCalls << existing;
            tmod::writeBytes(victim, mine);
            return true;
        });
        QSignalSpy spy(&h.window, &MainWindow::renderFinished);
        QTest::mouseClick(h.child<QPushButton>("saveButton"), Qt::LeftButton);
        QVERIFY(spy.wait(60000));
        QVERIFY(!spy.first().first().toBool());
        QCOMPARE(results.size(), 6);
        for (const ViewResult& r : results) {
            if (r.view == View::Side)
                QVERIFY(r.status == ViewResult::Status::Conflict);
            else
                QVERIFY2(r.status == ViewResult::Status::Saved, qPrintable(viewTitle(r.view)));
        }
        QCOMPARE(tmod::readAll(victim), mine);
    }

    void newModelClearsPreviewFrame() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        QVERIFY(h.window.applyStatefile(h.writeState("state.json", "10,-100,20")));
        QVERIFY(h.child<QRadioButton>("previewModeRadio")->isChecked());
        QVERIFY(h.drop({h.makeStl(QStringLiteral("вторая.stl"))}));
        QVERIFY(h.child<QRadioButton>("axisModeRadio")->isChecked());
        QVERIFY(h.child<QLabel>("frameStatusLabel")->text().contains(QStringLiteral("ещё не получен")));
        // Preview mode without a frame refuses to save.
        h.child<QRadioButton>("previewModeRadio")->setChecked(true);
        QTest::mouseClick(h.child<QPushButton>("saveButton"), Qt::LeftButton);
        QVERIFY(!h.window.isRendering());
        QVERIFY(h.child<QLabel>("statusLabel")->text().contains(QStringLiteral("Ctrl+Shift+S")));
        QVERIFY(h.loggedArgs().isEmpty());
    }

    void screenshotHook() {
        const QString out = qEnvironmentVariable("MODELSHOTS_SCREENSHOT");
        if (out.isEmpty()) return;
        Harness h;
        h.window.resize(1100, 760);
        QVERIFY(h.drop({h.makeStl(QStringLiteral("Корпус датчика.stl"))}));
        QVERIFY(h.window.applyStatefile(h.writeState("state.json", "10,-100,20")));
        QVERIFY(h.clickSaveAndWait());
        h.child<QScrollArea>("leftScroll")->verticalScrollBar()->setValue(0);
        QTest::qWait(300);
        QVERIFY(h.window.grab().save(out));
    }

    void overwriteConfirmation() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        QVERIFY(h.clickSaveAndWait());

        const QStringList targets = h.targets(model);
        QList<QByteArray> bytes;
        QList<QDateTime> times;
        for (const QString& t : targets) {
            bytes << tmod::readAll(t);
            times << QFileInfo(t).lastModified();
        }

        // Declined: nothing is rendered, files are untouched.
        h.confirmAnswer = false;
        QSignalSpy spy(&h.window, &MainWindow::renderFinished);
        QTest::mouseClick(h.child<QPushButton>("saveButton"), Qt::LeftButton);
        QCOMPARE(h.confirmCalls.size(), 1);
        QCOMPARE(h.confirmCalls.first().size(), 6);
        QStringList asked;
        for (const QString& p : h.confirmCalls.first()) asked << RenderJob::normalizedPath(p);
        asked.sort();
        QStringList expected;
        for (const QString& p : targets) expected << RenderJob::normalizedPath(p);
        expected.sort();
        QCOMPARE(asked, expected);
        QTest::qWait(500);
        QCOMPARE(spy.count(), 0);
        QVERIFY(!h.window.isRendering());
        QVERIFY(h.child<QLabel>("statusLabel")->text().contains(
            QStringLiteral("Экспорт отменён, существующие файлы не изменены")));
        for (int i = 0; i < targets.size(); ++i) {
            QCOMPARE(tmod::readAll(targets[i]), bytes[i]);
            QCOMPARE(QFileInfo(targets[i]).lastModified(), times[i]);
        }

        // Accepted: re-rendered and written again.
        h.confirmAnswer = true;
        QTest::qWait(1100);  // make a rewrite visible in mtime
        QVERIFY(h.clickSaveAndWait());
        QCOMPARE(h.confirmCalls.size(), 2);
        bool anyNewer = false;
        for (int i = 0; i < targets.size(); ++i) {
            QVERIFY(tmod::isPngOfSize(targets[i], 1080, 1080));
            anyNewer = anyNewer || QFileInfo(targets[i]).lastModified() > times[i];
        }
        QVERIFY(anyNewer);
    }

    void saveWithoutModelShowsStatus() {
        Harness h;
        QTest::mouseClick(h.child<QPushButton>("saveButton"), Qt::LeftButton);
        QVERIFY(!h.window.isRendering());
        QCOMPARE(h.reports, 0);
        QVERIFY(!h.child<QLabel>("statusLabel")->text().isEmpty());
    }

    void settingsPersistPaths() {
        Harness h;
        QCOMPARE(h.settings.value("output/dir").toString(), h.outDir);
        QCOMPARE(QFileInfo(h.settings.value("f3d/path").toString()).fileName(),
                 QFileInfo(QStringLiteral(FAKE_F3D_PATH)).fileName());
    }
};

QTEST_MAIN(TestMainWindow)
#include "test_mainwindow.moc"
