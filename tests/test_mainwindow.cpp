#include "AppConfig.h"
#include "HelpBadge.h"
#include "Language.h"
#include "MainWindow.h"
#include "Theme.h"
#include "testmodels.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDragEnterEvent>
#include <QGuiApplication>
#include <QScopeGuard>
#include <QScreen>
#include <QDropEvent>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QPainter>
#include <QToolButton>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSignalSpy>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QToolTip>
#include <QUrl>
#include <QtTest>

#include <memory>

using namespace ms;

namespace {

// Receives URLs instead of opening a browser (QDesktopServices URL handler).
class UrlSink : public QObject {
    Q_OBJECT
public slots:
    void open(const QUrl& url) { urls << url.toString(); }

public:
    QStringList urls;
};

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
                              Case{"сцена.ply", "+Z", "-Y"}, Case{"сцена.step", "+Z", "-Y"},
                              Case{"сцена.usdz", "+Y", "+Z"}, Case{"сцена.usd", "+Y", "+Z"},
                              Case{"сцена.usda", "+Y", "+Z"}, Case{"сцена.usdc", "+Y", "+Z"}}) {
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

    // USD goes through the F3D probe (no native reader) and renders like any other format.
    void dropUsdaRendersViaProbe() {
        Harness h;
        const QString usda = h.modelDir + QStringLiteral("/кот.usda");
        QVERIFY(tmod::writeUsda(usda));
        QVERIFY(h.drop({usda}));
        QVERIFY(h.clickSaveAndWait());
        QCOMPARE(h.reports, 1);
        QVERIFY(h.lastAllSaved);
        for (const QString& t : h.targets(usda)) QVERIFY2(QFileInfo::exists(t), qPrintable(t));
    }

    void objSingleMaterialShowsHint() {
        Harness h;
        auto* hint = h.child<QLabel>("modelHintLabel");
        QVERIFY(hint);
        QVERIFY(!hint->isVisibleTo(&h.window));

        const QString dir = h.modelDir;
        QVERIFY(tmod::writeBytes(dir + QStringLiteral("/кот.mtl"), "newmtl Steel_-_Satin\nKd 0.6 0.6 0.6\n"));
        const QString obj = dir + QStringLiteral("/кот.obj");
        QVERIFY(tmod::writeBytes(obj, "mtllib кот.mtl\nusemtl Steel_-_Satin\nv 0 0 0\n"));
        QVERIFY(h.drop({obj}));
        QVERIFY(hint->isVisibleTo(&h.window));
        QVERIFY2(hint->text().contains(QStringLiteral("только один материал (Steel_-_Satin) без текстуры")),
                 qPrintable(hint->text()));
        QVERIFY(h.child<QPlainTextEdit>("logView")->toPlainText().contains(
            QStringLiteral("только один материал")));

        // Two materials: no hint. Loading another model clears the old hint.
        QVERIFY(tmod::writeBytes(dir + QStringLiteral("/два.mtl"), "newmtl a\nnewmtl b\n"));
        const QString obj2 = dir + QStringLiteral("/два.obj");
        QVERIFY(tmod::writeBytes(obj2, "mtllib два.mtl\nv 0 0 0\n"));
        QVERIFY(h.drop({obj2}));
        QVERIFY(!hint->isVisibleTo(&h.window));

        QVERIFY(h.drop({obj}));
        QVERIFY(hint->isVisibleTo(&h.window));
        QVERIFY(h.drop({h.makeStl()}));
        QVERIFY(!hint->isVisibleTo(&h.window));
    }

    void objMissingMtlShowsHint() {
        Harness h;
        const QString obj = h.modelDir + QStringLiteral("/без материалов.obj");
        QVERIFY(tmod::writeBytes(obj, "mtllib нет.mtl\nv 0 0 0\n"));
        QVERIFY(h.drop({obj}));
        QCOMPARE(h.child<QLabel>("modelHintLabel")->text(),
                 QStringLiteral("Файл материалов нет.mtl не найден — модель будет серой."));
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

    void siblingButtonLoadsColourFile() {
        Harness h;
        auto* box = h.child<QWidget>("siblingBox");
        auto* button = h.child<QPushButton>("siblingOpenButton");
        QVERIFY(box && button);
        QVERIFY(!button->isVisibleTo(&h.window));

        const QString obj = h.modelDir + QStringLiteral("/AICat.obj");
        QVERIFY(tmod::writeBytes(obj, "v 0 0 0\n"));
        QVERIFY(tmod::writeUsdz(h.modelDir + QStringLiteral("/aicat.usdz")));
        QVERIFY(tmod::writeBytes(h.modelDir + QStringLiteral("/AICat.ply"), "x"));
        QVERIFY(h.drop({obj}));
        QVERIFY(button->isVisibleTo(&h.window));
        QCOMPARE(button->text(), QStringLiteral("Открыть aicat.usdz"));
        QCOMPARE(h.child<QLabel>("siblingLabel")->text(),
                 QStringLiteral("Рядом есть aicat.usdz — в нём могут быть цвета."));

        h.window.beginViewerGeneration();
        QVERIFY(!h.window.statefilePath().isEmpty());
        QTest::mouseClick(button, Qt::LeftButton);
        QCOMPARE(h.child<QLabel>("modelLabel")->text(), QStringLiteral("aicat.usdz"));
        QCOMPARE(QFileInfo(h.window.modelPath()).fileName(), QStringLiteral("aicat.usdz"));
        QVERIFY(h.window.statefilePath().isEmpty());  // viewer generation was reset
        QVERIFY(!button->isVisibleTo(&h.window));
        QVERIFY(h.child<QComboBox>("upCombo")->currentText().startsWith(QStringLiteral("+Y")));
    }

    void siblingHiddenWithoutSiblingOrForNonObj() {
        Harness h;
        auto* button = h.child<QPushButton>("siblingOpenButton");
        const QString obj = h.modelDir + QStringLiteral("/одинокий.obj");
        QVERIFY(tmod::writeBytes(obj, "v 0 0 0\n"));
        QVERIFY(tmod::writeBytes(h.modelDir + QStringLiteral("/другой.usdz"), "x"));
        QVERIFY(h.drop({obj}));
        QVERIFY(!button->isVisibleTo(&h.window));

        // A sibling shows for an OBJ and disappears when another model is loaded.
        QVERIFY(tmod::writeBytes(h.modelDir + QStringLiteral("/одинокий.glb"), "x"));
        QVERIFY(h.drop({obj}));
        QVERIFY(button->isVisibleTo(&h.window));
        QVERIFY(h.drop({h.makeStl()}));
        QVERIFY(!button->isVisibleTo(&h.window));
        // The glb itself (not an OBJ) has no hint either.
        QVERIFY(h.drop({h.modelDir + QStringLiteral("/одинокий.glb")}));
        QVERIFY(!button->isVisibleTo(&h.window));
    }

    void menuBarHasFourMenus() {
        Harness h;
        QMenuBar* bar = h.window.menuBar();
        QStringList titles;
        for (QAction* a : bar->actions()) titles << a->text();
        QCOMPARE(titles, (QStringList{"Файл", "Вид", "Настройки", "Справка"}));
        for (const char* n : {"action_open", "action_save", "action_openDir", "action_chooseDir", "action_quit",
                              "action_view", "action_log", "action_f3d", "action_reset", "action_help",
                              "action_website", "action_github", "action_about", "action_aboutQt"})
            QVERIFY2(h.child<QAction>(n), n);
        QCOMPARE(h.child<QAction>("action_save")->shortcut(), QKeySequence(QStringLiteral("Ctrl+S")));
        QCOMPARE(h.child<QAction>("action_open")->shortcut(), QKeySequence(QStringLiteral("Ctrl+O")));
        QCOMPARE(h.child<QAction>("action_view")->shortcut(), QKeySequence(Qt::Key_F5));
        QCOMPARE(h.child<QAction>("action_help")->shortcut(), QKeySequence(Qt::Key_F1));
    }

    void menuActionsFollowButtons() {
        Harness h;
        auto* save = h.child<QAction>("action_save");
        auto* saveButton = h.child<QPushButton>("saveButton");
        auto* view = h.child<QAction>("action_view");
        auto* viewButton = h.child<QPushButton>("viewButton");
        QCOMPARE(save->isEnabled(), saveButton->isEnabled());
        for (const char* v : {"front", "side", "back", "top", "bottom", "angle"})
            h.setChecked((QByteArray("viewCheck_") + v).constData(), false);
        QVERIFY(!saveButton->isEnabled());
        QCOMPARE(save->isEnabled(), false);
        h.setChecked("viewCheck_front", true);
        QCOMPARE(save->isEnabled(), true);
        QCOMPARE(view->isEnabled(), viewButton->isEnabled());

        // The Save action starts a render exactly like the button.
        QVERIFY(h.drop({h.makeStl()}));
        QSignalSpy spy(&h.window, &MainWindow::renderFinished);
        save->trigger();
        QVERIFY(h.window.isRendering());
        QCOMPARE(save->isEnabled(), saveButton->isEnabled());
        QVERIFY(!save->isEnabled());
        QVERIFY(spy.wait(60000));
        QCOMPARE(save->isEnabled(), saveButton->isEnabled());
        QVERIFY(save->isEnabled());
        QVERIFY(h.child<QAction>("action_openDir")->isEnabled());
    }

    void recentListUpdatesDedupesAndLimits() {
        Harness h;
        QVERIFY(h.window.recentModels().isEmpty());
        QStringList made;
        for (int i = 0; i < 10; ++i) {
            made << h.makeStl(QStringLiteral("м%1.stl").arg(i));
            QVERIFY(h.drop({made.last()}));
        }
        QStringList recent = h.window.recentModels();
        QCOMPARE(recent.size(), MainWindow::kMaxRecent);
        QCOMPARE(QFileInfo(recent.first()).fileName(), QStringLiteral("м9.stl"));
        QCOMPARE(QFileInfo(recent.last()).fileName(), QStringLiteral("м2.stl"));

        // Re-opening an older model moves it to the front without a duplicate.
        QVERIFY(h.drop({made[5]}));
        recent = h.window.recentModels();
        QCOMPARE(recent.size(), MainWindow::kMaxRecent);
        QCOMPARE(QFileInfo(recent.first()).fileName(), QStringLiteral("м5.stl"));
        int count = 0;
        for (const QString& p : recent) count += QFileInfo(p).fileName() == QStringLiteral("м5.stl") ? 1 : 0;
        QCOMPARE(count, 1);

        // The submenu lists the same models and the clear action empties it.
        auto* menu = h.child<QMenu>("menu_recent");
        QVERIFY(menu);
        int items = 0;
        for (QAction* a : menu->actions())
            if (a->objectName().startsWith(QStringLiteral("recentAction_"))) ++items;
        QCOMPARE(items, MainWindow::kMaxRecent);

        QVERIFY(h.child<QAction>("action_clearRecent"));
        h.child<QAction>("action_clearRecent")->trigger();
        QVERIFY(h.window.recentModels().isEmpty());
        QVERIFY(!h.child<QAction>("action_clearRecent")->isEnabled());
    }

    void recentEntryLoadsAndMissingEntryIsDisabled() {
        Harness h;
        const QString a = h.makeStl(QStringLiteral("первая.stl"));
        const QString b = h.makeStl(QStringLiteral("вторая.stl"));
        QVERIFY(h.drop({a}));
        QVERIFY(h.drop({b}));
        QFile::remove(a);
        auto* menu = h.child<QMenu>("menu_recent");
        emit menu->aboutToShow();  // rebuilt when the menu opens
        QAction* first = h.child<QAction>("recentAction_0");
        QAction* second = h.child<QAction>("recentAction_1");
        QVERIFY(first && second);
        QVERIFY(first->isEnabled());
        QVERIFY(!second->isEnabled());  // the deleted file stays visible but cannot be chosen
        QVERIFY(h.drop({h.makeStl(QStringLiteral("третья.stl"))}));
        first = h.child<QAction>("recentAction_1");  // b is now the second entry
        first->trigger();
        QCOMPARE(h.child<QLabel>("modelLabel")->text(), QStringLiteral("вторая.stl"));
    }

    void logActionTogglesLogPanel() {
        Harness h;
        auto* log = h.child<QPlainTextEdit>("logView");
        auto* action = h.child<QAction>("action_log");
        QVERIFY(action->isCheckable());
        QVERIFY(!log->isVisibleTo(&h.window));
        QVERIFY(!action->isChecked());
        action->trigger();
        QVERIFY(log->isVisibleTo(&h.window));
        QVERIFY(h.child<QToolButton>("logToggle")->isChecked());
        // The toggle button keeps the action in sync.
        h.child<QToolButton>("logToggle")->click();
        QVERIFY(!log->isVisibleTo(&h.window));
        QVERIFY(!action->isChecked());
    }

    void aboutTextContainsVersionAndLicences() {
        Harness h;
        QCoreApplication::setApplicationVersion(QStringLiteral("9.8.7"));
        const QString text = h.window.aboutText();
        QVERIFY2(text.contains(QStringLiteral("9.8.7")), qPrintable(text));
        QVERIFY(text.contains(QStringLiteral("Model Shots")));
        QVERIFY(text.contains(QString::fromLatin1(qVersion())));
        QVERIFY(text.contains(QStringLiteral("Qt (LGPLv3)")));
        QVERIFY(text.contains(QStringLiteral("F3D (BSD-3-Clause)")));
        QVERIFY(text.contains(QStringLiteral("centerAI.eu")));
        QVERIFY(text.contains(QStringLiteral("https://centerai.eu")));
        QVERIFY(text.contains(QStringLiteral("https://github.com/Lightwell-bg/model-shots")));
        const QString html = h.window.aboutHtml();
        QVERIFY2(html.contains(QStringLiteral("<a href=\"https://centerai.eu\">")), qPrintable(html));
        QVERIFY(html.contains(QStringLiteral("<a href=\"https://github.com/Lightwell-bg/model-shots\">")));
        QCoreApplication::setApplicationVersion(QString());
    }

    void helpActionOpensSingleNonModalDialog() {
        QCoreApplication::setApplicationVersion(QStringLiteral("9.8.7"));
        Harness h;
        QVERIFY(!h.window.findChild<QDialog*>(QStringLiteral("helpDialog")));
        auto* action = h.child<QAction>("action_help");
        QCOMPARE(action->text(), QStringLiteral("Справка"));
        action->trigger();
        auto* dlg = h.window.findChild<QDialog*>(QStringLiteral("helpDialog"));
        QVERIFY(dlg);
        QVERIFY(dlg->isVisible());
        QVERIFY(!dlg->isModal());
        QCOMPARE(dlg->windowModality(), Qt::NonModal);
        auto* browser = dlg->findChild<QTextBrowser*>(QStringLiteral("helpBrowser"));
        QVERIFY(browser);
        QVERIFY(browser->openExternalLinks());
        const QString text = browser->toPlainText();
        QVERIFY2(text.contains(QStringLiteral("Быстрый старт")), qPrintable(text.left(300)));
        QVERIFY(text.contains(QStringLiteral("9.8.7")));
        QVERIFY(!text.contains(QStringLiteral("{{VERSION}}")));
        QVERIFY(text.contains(QStringLiteral("centerAI.eu")));
        QVERIFY(text.contains(QStringLiteral("Решение проблем")));
        QVERIFY(browser->toHtml().contains(QStringLiteral("https://github.com/Lightwell-bg/model-shots")));

        // The table of contents scrolls the page to the chosen section.
        auto* toc = dlg->findChild<QListWidget*>(QStringLiteral("helpToc"));
        QVERIFY(toc);
        QCOMPARE(toc->count(), 9);
        QCOMPARE(browser->verticalScrollBar()->value(), 0);
        toc->setCurrentRow(7);  // "Решение проблем"
        emit toc->itemClicked(toc->item(7));
        QVERIFY(browser->verticalScrollBar()->value() > 0);

        // The main window stays usable while the help is open (non-modal).
        QVERIFY(h.window.isEnabled());
        QVERIFY(h.drop({h.makeStl()}));

        // A second trigger reuses the same window (raised, not duplicated).
        action->trigger();
        QCOMPARE(h.window.findChildren<QDialog*>(QStringLiteral("helpDialog")).size(), 1);
        QCOMPARE(h.window.findChild<QDialog*>(QStringLiteral("helpDialog")), dlg);

        // After closing, F1 opens a fresh one.
        dlg->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!h.window.findChild<QDialog*>(QStringLiteral("helpDialog")));
        action->trigger();
        QVERIFY(h.window.findChild<QDialog*>(QStringLiteral("helpDialog")));
        QCoreApplication::setApplicationVersion(QString());
    }

    void developerAndGithubLinksOpenUrls() {
        Harness h;
        UrlSink sink;
        QDesktopServices::setUrlHandler(QStringLiteral("https"), &sink, "open");
        auto* website = h.child<QAction>("action_website");
        auto* github = h.child<QAction>("action_github");
        QVERIFY(website);
        QVERIFY(github);
        QVERIFY(website->text().contains(QStringLiteral("centerAI.eu")));
        website->trigger();
        github->trigger();
        QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
        QCOMPARE(sink.urls, (QStringList{QStringLiteral("https://centerai.eu"),
                                         QStringLiteral("https://github.com/Lightwell-bg/model-shots")}));
    }

    void resetSettingsClearsStoredValues() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        QVERIFY(!h.window.recentModels().isEmpty());
        bool asked = false;
        h.window.setResetConfirmer([&]() { asked = true; return false; });
        h.child<QAction>("action_reset")->trigger();
        QVERIFY(asked);
        QVERIFY(!h.window.recentModels().isEmpty());
        QCOMPARE(h.window.outputDir(), h.outDir);

        h.window.setResetConfirmer([]() { return true; });
        h.child<QAction>("action_reset")->trigger();
        QVERIFY(h.window.recentModels().isEmpty());
        QVERIFY(h.window.outputDir().isEmpty());
        QVERIFY(h.child<QLineEdit>("outputDirEdit")->text().isEmpty());
        QVERIFY(!h.settings.contains("output/dir"));
        QVERIFY(!h.settings.contains("recent/models"));
    }

    void resetSettingsClearsViewerGenerationAndCamera() {
        Harness h;
        QVERIFY(h.drop({h.makeStl()}));
        QVERIFY(h.window.applyStatefile(h.writeState("state.json", "10,-100,20")));
        QVERIFY(!h.window.statefilePath().isEmpty());
        QVERIFY(h.child<QLabel>("frameStatusLabel")->text() != QStringLiteral("Ракурс ещё не получен"));

        h.window.setResetConfirmer([]() { return true; });
        h.child<QAction>("action_reset")->trigger();
        QVERIFY(h.window.statefilePath().isEmpty());
        QCOMPARE(h.child<QLabel>("frameStatusLabel")->text(), QStringLiteral("Ракурс ещё не получен"));
        // Menu actions are in their normal (idle) state after the reset.
        QVERIFY(h.child<QAction>("action_reset")->isEnabled());
        QVERIFY(h.child<QAction>("action_open")->isEnabled());
        QVERIFY(h.child<QMenu>("menu_recent")->isEnabled());
        QVERIFY(h.child<QAction>("action_save")->isEnabled());
        QVERIFY(!h.child<QAction>("action_clearRecent")->isEnabled());  // recent list is empty now
    }

    // While a render runs, everything that changes the model or the settings is disabled.
    void modelAndSettingsControlsDisabledWhileRendering() {
        Harness h;
        const QString obj = h.modelDir + QStringLiteral("/кот.obj");
        QVERIFY(tmod::writeObj(obj));
        QVERIFY(tmod::writeBytes(h.modelDir + QStringLiteral("/кот.glb"), "x"));
        QVERIFY(h.drop({obj}));
        auto* sibling = h.child<QPushButton>("siblingOpenButton");
        QVERIFY(sibling->isVisibleTo(&h.window));
        QVERIFY(sibling->isEnabled());
        const QString modelBefore = h.window.modelPath();

        QSignalSpy spy(&h.window, &MainWindow::renderFinished);
        QTest::mouseClick(h.child<QPushButton>("saveButton"), Qt::LeftButton);
        QVERIFY(h.window.isRendering());
        QVERIFY(!sibling->isEnabled());
        QVERIFY(!h.child<QPushButton>("openButton")->isEnabled());
        QVERIFY(!h.child<QAction>("action_open")->isEnabled());
        QVERIFY(!h.child<QMenu>("menu_recent")->isEnabled());
        QVERIFY(!h.child<QAction>("action_reset")->isEnabled());

        // A click on the disabled sibling button does nothing; the reset action does not even ask.
        bool asked = false;
        h.window.setResetConfirmer([&]() { asked = true; return true; });
        QTest::mouseClick(sibling, Qt::LeftButton);
        h.child<QAction>("action_reset")->trigger();
        QVERIFY(!asked);
        QCOMPARE(h.window.modelPath(), modelBefore);
        QVERIFY(h.window.isRendering());

        QVERIFY(spy.wait(60000));
        QVERIFY(sibling->isEnabled());
        QVERIFY(h.child<QAction>("action_reset")->isEnabled());
        QVERIFY(h.child<QMenu>("menu_recent")->isEnabled());
    }

    // Screenshots for the review: MODELSHOTS_UI_SHOTS = folder for ui_menu.png and ui_sibling.png.
    void uiScreenshots() {
        const QString dir = qEnvironmentVariable("MODELSHOTS_UI_SHOTS");
        if (dir.isEmpty()) return;
        Harness h;
        h.window.resize(1100, 760);
        const QString obj = h.modelDir + QStringLiteral("/AICat.obj");
        QVERIFY(tmod::writeBytes(h.modelDir + QStringLiteral("/AICat.mtl"), "newmtl Steel\nKd 0.6 0.6 0.6\n"));
        QVERIFY(tmod::writeBytes(obj, "mtllib AICat.mtl\nv 0 0 0\n"));
        QVERIFY(tmod::writeUsdz(h.modelDir + QStringLiteral("/AICat.usdz")));
        QVERIFY(h.drop({h.makeStl(QStringLiteral("Корпус датчика.stl"))}));
        QVERIFY(h.drop({obj}));
        QTest::qWait(300);
        QVERIFY(h.window.grab().save(dir + QStringLiteral("/ui_sibling.png")));

        // Menu «Файл» opened under its title: composite the popup onto the window image.
        auto* menu = h.child<QMenu>("menu_file");
        QVERIFY(menu);
        QMenuBar* bar = h.window.menuBar();
        const QRect r = bar->actionGeometry(menu->menuAction());
        menu->popup(bar->mapToGlobal(r.bottomLeft()));
        QTest::qWait(300);
        QPixmap shot = h.window.grab();
        const QPixmap popup = menu->grab();
        {
            QPainter p(&shot);
            p.drawPixmap(h.window.mapFromGlobal(menu->pos()), popup);
        }
        menu->hide();
        QVERIFY(shot.save(dir + QStringLiteral("/ui_menu.png")));
    }

    // Documentation screenshots with REAL F3D renders. Run the test exe directly with
    // QT_QPA_PLATFORM=windows (offscreen has no fonts): MODELSHOTS_REAL_SHOTS = output folder,
    // MODELSHOTS_F3D = f3d.exe, MODELSHOTS_SHOT_MODEL = a coloured model (e.g. asym_colors.usdz).
    // Writes main.png and menu.png. MODELSHOTS_SHOT_LANG=en makes the English set.
    void docScreenshots() {
        const QString dir = qEnvironmentVariable("MODELSHOTS_REAL_SHOTS");
        const QString f3d = qEnvironmentVariable("MODELSHOTS_F3D");
        const QString model = qEnvironmentVariable("MODELSHOTS_SHOT_MODEL");
        if (dir.isEmpty() || f3d.isEmpty() || model.isEmpty()) return;
        Language language = Language::Russian;
        parseLanguageCode(qEnvironmentVariable("MODELSHOTS_SHOT_LANG"), &language);
        setLanguage(language);  // before the window is built, as in main()
        const auto restore = qScopeGuard([] { setLanguage(Language::Russian); });
        Harness h;
        h.window.setF3dPath(f3d);
        h.window.resize(1100, 760);
        // Optional MODELSHOTS_SHOT_ROOT: neutral folders (<root>/Models, <root>/Renders) so that
        // no personal temp path appears in the screenshots.
        QString modelDir = h.modelDir;
        const QString root = qEnvironmentVariable("MODELSHOTS_SHOT_ROOT");
        if (!root.isEmpty()) {
            modelDir = root + QStringLiteral("/Models");
            QVERIFY(QDir().mkpath(modelDir));
            QVERIFY(QDir().mkpath(root + QStringLiteral("/Renders")));
            h.window.setOutputDir(root + QStringLiteral("/Renders"));
        }
        const QString copy = modelDir + QStringLiteral("/Sample model.") + QFileInfo(model).suffix();
        QFile::remove(copy);
        QVERIFY(QFile::copy(model, copy));
        QVERIFY(h.drop({copy}));
        QVERIFY(h.clickSaveAndWait(240000));
        h.child<QScrollArea>("leftScroll")->verticalScrollBar()->setValue(0);

        // Layout checks by eye: a narrow window (left scroll bar visible), a wide one, a tooltip.
        h.window.resize(1000, 800);
        QTest::qWait(500);
        QVERIFY(h.window.grab().save(dir + QStringLiteral("/ui_narrow.png")));
        h.window.resize(1700, 950);
        QTest::qWait(500);
        QVERIFY(h.window.grab().save(dir + QStringLiteral("/ui_wide.png")));
        h.window.resize(h.window.minimumSize());
        QTest::qWait(500);
        QVERIFY(h.window.grab().save(dir + QStringLiteral("/ui_min.png")));
        h.window.resize(1100, 760);
        h.window.move(40, 40);
        QTest::qWait(500);
        {
            // The badge next to the title of card 2 (found without relying on the language).
            HelpBadge* badge =
                h.child<QRadioButton>("axisModeRadio")->parentWidget()->findChildren<HelpBadge*>().value(0);
            QVERIFY(badge);
            QEnterEvent enter(QPointF(4, 4), QPointF(4, 4), QPointF(4, 4));
            QApplication::sendEvent(badge, &enter);
            QTest::qWait(400);
            // Grab the window and the tooltip popup separately (never the desktop: other
            // windows may lie on top), as done for the menu below.
            QWidget* tip = nullptr;
            for (QWidget* w : QApplication::topLevelWidgets())
                if (w->isVisible() && QByteArray(w->metaObject()->className()) == "QTipLabel") tip = w;
            QVERIFY(tip);
            QPixmap shot = h.window.grab();
            {
                QPainter p(&shot);
                p.drawPixmap(h.window.mapFromGlobal(tip->pos()), tip->grab());
            }
            QVERIFY(shot.save(dir + QStringLiteral("/ui_tip.png")));
            QEvent leave(QEvent::Leave);
            QApplication::sendEvent(badge, &leave);
            QToolTip::hideText();
        }
        h.window.resize(1100, 760);
        QTest::qWait(500);
        QVERIFY(h.window.grab().save(dir + QStringLiteral("/main.png")));

        // Card "3 Виды" on its own: scroll the left column until it is fully visible, then crop it.
        {
            auto* count = h.child<QLabel>("viewCountLabel");
            QVERIFY(count);
            QWidget* card = count->parentWidget();
            auto* bar = h.child<QScrollArea>("leftScroll")->verticalScrollBar();
            bar->setValue(bar->maximum());
            QTest::qWait(300);
            const QRect area(card->mapTo(&h.window, QPoint(0, 0)), card->size());
            QVERIFY(h.window.grab(area).save(dir + QStringLiteral("/views.png")));
            bar->setValue(0);
        }

        // Optional MODELSHOTS_SHOT_VIEWER_MS: open the real 3D viewer and keep the test alive so
        // that an external script can capture the F3D window by its handle.
        const int viewerMs = qEnvironmentVariableIntValue("MODELSHOTS_SHOT_VIEWER_MS");
        if (viewerMs > 0) {
            h.child<QPushButton>("viewButton")->click();
            QTest::qWait(viewerMs);
        }

        auto* menu = h.child<QMenu>("menu_file");
        QVERIFY(menu);
        QMenuBar* bar = h.window.menuBar();
        const QRect r = bar->actionGeometry(menu->menuAction());
        menu->popup(bar->mapToGlobal(r.bottomLeft()));
        QTest::qWait(300);
        QPixmap shot = h.window.grab();
        const QPixmap popup = menu->grab();
        {
            QPainter p(&shot);
            p.drawPixmap(h.window.mapFromGlobal(menu->pos()), popup);
        }
        menu->hide();
        QVERIFY(shot.save(dir + QStringLiteral("/menu.png")));

        // Menu "Settings" with the language submenu open.
        {
            auto* settingsMenu = h.child<QMenu>("menu_settings");
            auto* languageMenu = h.child<QMenu>("menu_language");
            settingsMenu->popup(bar->mapToGlobal(bar->actionGeometry(settingsMenu->menuAction()).bottomLeft()));
            QTest::qWait(300);
            const QRect item = settingsMenu->actionGeometry(languageMenu->menuAction());
            languageMenu->popup(settingsMenu->mapToGlobal(item.topRight()));
            QTest::qWait(300);
            QPixmap langShot = h.window.grab();
            {
                QPainter p(&langShot);
                p.drawPixmap(h.window.mapFromGlobal(settingsMenu->pos()), settingsMenu->grab());
                p.drawPixmap(h.window.mapFromGlobal(languageMenu->pos()), languageMenu->grab());
            }
            languageMenu->hide();
            settingsMenu->hide();
            QVERIFY(langShot.save(dir + QStringLiteral("/menu_language.png")));
        }

        // Built-in help window.
        h.child<QAction>("action_help")->trigger();
        auto* help = h.window.findChild<QDialog*>(QStringLiteral("helpDialog"));
        QVERIFY(help);
        QTest::qWait(500);
        auto* hb = help->findChild<QTextBrowser*>(QStringLiteral("helpBrowser"));
        QCOMPARE(hb->verticalScrollBar()->value(), 0);  // opens at the top of the page
        QVERIFY(help->grab().save(dir + QStringLiteral("/help.png")));
        // Extra pages (sections 2..8) to check the layout of the tables by eye.
        auto* tocList = help->findChild<QListWidget*>(QStringLiteral("helpToc"));
        for (int row = 1; row < tocList->count(); ++row) {
            tocList->setCurrentRow(row);
            emit tocList->itemClicked(tocList->item(row));
            QTest::qWait(150);
            QVERIFY(help->grab().save(dir + QStringLiteral("/help_%1.png").arg(row)));
        }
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

    void splitterExistsAndRestoresSizes() {
        Harness h;
        auto* sp = h.child<QSplitter>("mainSplitter");
        QVERIFY(sp);
        QCOMPARE(sp->count(), 2);
        QVERIFY(!sp->childrenCollapsible());
        QVERIFY(sp->widget(0)->minimumWidth() >= 380);
        QVERIFY(sp->widget(1)->minimumWidth() >= 420);
        sp->setSizes({560, 500});
        QTest::qWait(50);
        h.window.close();  // the state is written on close
        QVERIFY(h.settings.contains("ui/splitter"));
        QVERIFY(h.settings.contains("ui/geometry"));

        MainWindow second(&h.settings, RenderSettings());
        second.resize(h.window.size());  // the offscreen screen is small: geometry restore may clamp
        second.show();
        QTest::qWait(100);
        auto* sp2 = second.findChild<QSplitter*>(QStringLiteral("mainSplitter"));
        QVERIFY(sp2);
        QVERIFY2(qAbs(sp2->sizes().at(0) - 560) <= 4,
                 qPrintable(QStringLiteral("sizes=%1,%2 splitter=%3 window=%4 first=%5")
                                .arg(sp2->sizes().at(0)).arg(sp2->sizes().at(1)).arg(sp2->width())
                                .arg(second.width()).arg(sp->width())));
    }

    void helpBadgesExistAndShowTooltipImmediately() {
        Harness h;
        const auto badges = h.window.findChildren<HelpBadge*>();
        QVERIFY2(badges.size() >= 10, qPrintable(QString::number(badges.size())));
        for (HelpBadge* b : badges) QVERIFY(!b->toolTip().isEmpty());
        // Hover: the tooltip appears at once (no ~700 ms wait).
        HelpBadge* badge = badges.first();
        QVERIFY(badge->isVisible());
        QToolTip::hideText();
        QEnterEvent enter(QPointF(4, 4), QPointF(4, 4), QPointF(4, 4));
        QApplication::sendEvent(badge, &enter);
        QVERIFY(QToolTip::isVisible());
        QCOMPARE(QToolTip::text(), badge->wrappedTip());
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(badge, &leave);
        QTest::qWait(500);  // Qt hides a tooltip through a 300 ms timer
        QVERIFY(!QToolTip::isVisible());
        // Click shows it as well.
        badge->click();
        QVERIFY(QToolTip::isVisible());
        QToolTip::hideText();
    }

    void thumbPlaceholderDoesNotRepeatCaption() {
        Harness h;
        auto* grid = h.child<QWidget>("thumbGrid");
        QVERIFY(grid);
        for (View v : kAllViews) {
            const QString title = viewTitle(v);
            QCOMPARE(h.child<QLabel>((QByteArray("thumb_") + viewName(v).toLatin1()).constData())->text() == title, false);
            int same = 0;
            for (QLabel* l : grid->findChildren<QLabel*>())
                if (l->text() == title) ++same;
            QCOMPARE(same, 1);  // only the caption below the tile
        }
    }

    void thumbTilesAreSquareAndEvenlySpaced() {
        Harness h;
        h.window.resize(1400, 800);
        QTest::qWait(100);
        QList<QLabel*> tiles;
        for (View v : kAllViews) tiles << h.child<QLabel>((QByteArray("thumb_") + viewName(v).toLatin1()).constData());
        for (QLabel* t : tiles) QCOMPARE(t->width(), t->height());
        QCOMPARE(tiles[1]->x() - tiles[0]->x(), tiles[2]->x() - tiles[1]->x());
        QVERIFY(tiles[0]->width() >= 100);
    }

    void leftColumnNeverUnderScrollbar() {
        for (int width : {1000, 1700}) {
            Harness h;
            QVERIFY(h.drop({h.makeStl()}));
            h.window.resize(width, width == 1000 ? 720 : 900);
            QTest::qWait(150);
            auto* scroll = h.child<QScrollArea>("leftScroll");
            QVERIFY(scroll);
            const bool bar = scroll->verticalScrollBar()->isVisible();
            if (width == 1000) QVERIFY2(bar, "the scroll bar must be visible in the narrow window");
            QWidget* viewport = scroll->viewport();
            QVERIFY(scroll->widget()->width() <= viewport->width());
            QVERIFY(scroll->horizontalScrollBar()->maximum() == 0);
            QList<QWidget*> wide{h.child<QComboBox>("upCombo"), h.child<QComboBox>("frontCombo"),
                                 h.child<QPushButton>("viewButton"), h.child<QFrame>("dropZone")};
            for (QWidget* w : wide) {
                QVERIFY(w);
                const int right = w->mapTo(viewport, QPoint(w->width(), 0)).x();
                QVERIFY2(right <= viewport->width(),
                         qPrintable(w->objectName() + QStringLiteral(" right=%1 viewport=%2 width=%3")
                                        .arg(right).arg(viewport->width()).arg(width)));
            }
        }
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
