#include "AppConfig.h"
#include "MainWindow.h"
#include "testmodels.h"

#include <QComboBox>
#include <QDateTime>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QLabel>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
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

    Harness()
        : settings(tmp.filePath("settings.ini"), QSettings::IniFormat),
          window(&settings, RenderSettings()) {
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
};

}  // namespace

class TestMainWindow : public QObject {
    Q_OBJECT

private slots:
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
        QVERIFY(h.child<QLabel>("statusLabel")->text().contains(QStringLiteral("Перетащите один файл STL или OBJ")));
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

    void saveWritesThreeFiles() {
        Harness h;
        const QString model = h.makeStl();
        QVERIFY(h.drop({model}));
        QVERIFY(h.clickSaveAndWait());
        QCOMPARE(h.reports, 1);
        QVERIFY(h.lastAllSaved);
        QVERIFY(h.confirmCalls.isEmpty());
        for (const QString& t : h.targets(model)) QVERIFY2(tmod::isPngOfSize(t, 1080, 1080), qPrintable(t));
        QCOMPARE(h.child<QProgressBar>("progressBar")->value(), 3);
        QVERIFY(h.child<QPushButton>("saveButton")->isEnabled());
        QVERIFY(!h.child<QPushButton>("cancelButton")->isEnabled());
        QVERIFY(!h.child<QPlainTextEdit>("logView")->toPlainText().isEmpty());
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
        QCOMPARE(h.confirmCalls.first().size(), 3);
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
