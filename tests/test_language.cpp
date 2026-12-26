#include "CameraState.h"
#include "HelpDialog.h"
#include "Language.h"
#include "MainWindow.h"
#include "ModelBounds.h"
#include "ModelFormats.h"
#include "RenderJob.h"
#include "Theme.h"
#include "testmodels.h"

#include <QAbstractButton>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTimer>
#include <QXmlStreamReader>
#include <QtTest>

#include <memory>

using namespace ms;

namespace {

// Cyrillic letters left in `text`. Allowed: the two names of the language menu and the label of
// the Russian-only setup wizard, quoted with its translation.
bool hasCyrillic(QString text) {
    text.remove(QStringLiteral("Язык / Language")).remove(QStringLiteral("Русский"));
    text.remove(QStringLiteral("“Восстановить” (Repair)"));
    static const QRegularExpression re(QStringLiteral("\\p{Cyrillic}"));
    return re.match(text).hasMatch();
}

void addText(QStringList& out, const QString& kind, const QObject* o, const QString& text) {
    if (!text.isEmpty()) out << kind + u':' + o->objectName() + u':' + text;
}

// Every user-visible string of the window and its child windows. The log and the status line are
// left out: they report past events.
QStringList visibleTexts(QWidget* root) {
    QStringList out;
    QList<QWidget*> widgets = root->findChildren<QWidget*>();
    widgets.prepend(root);
    for (QWidget* w : widgets) {
        if (w->objectName() == QStringLiteral("statusLabel")) continue;
        addText(out, QStringLiteral("windowTitle"), w, w->windowTitle());
        addText(out, QStringLiteral("tip"), w, w->toolTip());
        if (auto* l = qobject_cast<QLabel*>(w)) addText(out, QStringLiteral("label"), w, l->text());
        if (auto* b = qobject_cast<QAbstractButton*>(w)) addText(out, QStringLiteral("button"), w, b->text());
        if (auto* e = qobject_cast<QLineEdit*>(w)) {
            addText(out, QStringLiteral("edit"), w, e->text());
            addText(out, QStringLiteral("placeholder"), w, e->placeholderText());
        }
        if (auto* c = qobject_cast<QComboBox*>(w))
            for (int i = 0; i < c->count(); ++i) addText(out, QStringLiteral("item"), w, c->itemText(i));
        if (auto* m = qobject_cast<QMenu*>(w)) addText(out, QStringLiteral("menu"), w, m->title());
        if (auto* list = qobject_cast<QListWidget*>(w))
            for (int i = 0; i < list->count(); ++i)
                addText(out, QStringLiteral("toc"), w, list->item(i)->text());
        if (auto* t = qobject_cast<QTextBrowser*>(w)) addText(out, QStringLiteral("page"), w, t->toPlainText());
    }
    for (QAction* a : root->findChildren<QAction*>()) {
        addText(out, QStringLiteral("action"), a, a->text());
        addText(out, QStringLiteral("actionTip"), a, a->toolTip());
    }
    out.sort();
    return out;
}

// Texts that still hold Cyrillic once the paths below `userRoot` are taken out: the temporary
// folder is the user's (a Cyrillic account name), not a text of the program.
QStringList cyrillicTexts(const QStringList& texts, const QString& userRoot) {
    QStringList out;
    for (QString t : texts) {
        t.remove(QDir::toNativeSeparators(userRoot)).remove(QDir::fromNativeSeparators(userRoot));
        if (hasCyrillic(t)) out << t;
    }
    return out;
}

// While it lives, records the next message box and closes it (rejecting). The timer belongs to
// the object, so it cannot fire into a later dialog or a finished test.
class BoxCapture {
public:
    BoxCapture() {
        m_timer.setInterval(20);
        QObject::connect(&m_timer, &QTimer::timeout, &m_timer, [this]() {
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if (!box) return;
            m_timer.stop();
            m_captured = true;
            m_format = box->textFormat();
            m_texts << box->windowTitle() << box->text();
            for (QAbstractButton* b : box->buttons()) m_texts << b->text();
            box->reject();
        });
        m_timer.start();
    }

    bool captured() const { return m_captured; }
    Qt::TextFormat format() const { return m_format; }
    const QStringList& texts() const { return m_texts; }

private:
    QTimer m_timer;
    bool m_captured = false;
    Qt::TextFormat m_format = Qt::AutoText;
    QStringList m_texts;
};

// Keys (context, source, comment) of the messages in a .ts file; with `finishedOnly` only those
// that have a finished, non-empty translation.
QStringList tsKeys(const QString& path, bool finishedOnly) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QXmlStreamReader xml(&f);
    QString context, source, comment, type, translation;
    QStringList out;
    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::StartElement) {
            if (xml.name() == u"name") {
                context = xml.readElementText();
            } else if (xml.name() == u"message") {
                source.clear();
                comment.clear();
                type.clear();
                translation.clear();
            } else if (xml.name() == u"source") {
                source = xml.readElementText();
            } else if (xml.name() == u"comment") {
                comment = xml.readElementText();
            } else if (xml.name() == u"translation") {
                type = xml.attributes().value(QStringLiteral("type")).toString();
                translation = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
            }
        } else if (token == QXmlStreamReader::EndElement && xml.name() == u"message") {
            if (!finishedOnly || (type.isEmpty() && !translation.isEmpty()))
                out << context + u'|' + source + u'|' + comment;
        }
    }
    return xml.hasError() ? QStringList() : out;
}

QStringList untranslated(const QStringList& sourceKeys, const QString& tsPath) {
    const QStringList finished = tsKeys(tsPath, true);
    QStringList out;
    for (const QString& key : sourceKeys)
        if (!finished.contains(key)) out << key;
    return out;
}

// A window over its own temporary folders; all names below the folder are ASCII.
struct Window {
    QTemporaryDir tmp;
    QString modelDir;
    QString outDir;
    QSettings settings;
    std::unique_ptr<MainWindow> window;

    Window()
        : modelDir(tmod::makeDir(tmp, QStringLiteral("models"))),
          outDir(tmod::makeDir(tmp, QStringLiteral("renders"))),
          settings(tmp.filePath(QStringLiteral("settings.ini")), QSettings::IniFormat) {
        tmod::setEnv("FAKE_F3D_LOG", tmp.filePath(QStringLiteral("fake.log")));
        window = std::make_unique<MainWindow>(&settings, RenderSettings());
        window->setF3dPath(QStringLiteral(FAKE_F3D_PATH));
        window->setOutputDir(outDir);
        window->show();
    }
    ~Window() {
        for (const char* n : {"FAKE_F3D_LOG", "FAKE_F3D_MODE_SIDE"}) qunsetenv(n);
    }

    template <typename T>
    T* child(const char* name) {
        return window->findChild<T*>(QString::fromLatin1(name));
    }

    // An OBJ with a single material (warning) and a coloured sibling (hint and button).
    QString makeObj() {
        tmod::writeBytes(modelDir + QStringLiteral("/cat.mtl"), "newmtl Steel\nKd 0.6 0.6 0.6\n");
        const QString obj = modelDir + QStringLiteral("/cat.obj");
        tmod::writeBytes(obj, "mtllib cat.mtl\nv 0 0 0\nv 60 30 80\n");
        tmod::writeBytes(modelDir + QStringLiteral("/cat.glb"), "x");
        return obj;
    }

    bool drop(const QString& path) {
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(path)});
        QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(window.get(), &enter);
        QDropEvent event(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        event.ignore();
        QApplication::sendEvent(window.get(), &event);
        return event.isAccepted();
    }

    // Applies a viewer camera looking at `model`.
    bool applyCamera(const QString& model) {
        window->beginViewerGeneration();
        const QString path = window->statefilePath();
        const QJsonObject camera{{"position", QJsonArray{10, -100, 20}},
                                 {"focal_point", QJsonArray{0, 0, 0}},
                                 {"view_up", QJsonArray{0, 0, 1}}};
        const QJsonObject root{{"camera", camera},
                               {"files", QJsonArray{QDir::fromNativeSeparators(model)}}};
        tmod::writeBytes(path, QJsonDocument(root).toJson());
        return window->applyStatefile(path);
    }

    bool save() {
        QSignalSpy spy(window.get(), &MainWindow::renderFinished);
        child<QPushButton>("saveButton")->click();
        return spy.wait(60000);
    }

    // Chooses a language in the menu and lets the LanguageChange events arrive.
    void choose(const char* action) {
        child<QAction>(action)->trigger();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LanguageChange);
    }
};

void switchTo(Language language) {
    setLanguage(language);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LanguageChange);
}

QByteArray readResource(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QStringList anchors(const QByteArray& html) {
    static const QRegularExpression re(QStringLiteral("<a name=\"([^\"]+)\""));
    QStringList out;
    auto it = re.globalMatch(QString::fromUtf8(html));
    while (it.hasNext()) out << it.next().captured(1);
    return out;
}

QStringList placeholders(const QString& text) {
    static const QRegularExpression re(QStringLiteral("%(\\d|n)"));
    QStringList out;
    auto it = re.globalMatch(text);
    while (it.hasNext()) out << it.next().captured(0);
    out.sort();
    return out;
}

}  // namespace

class TestLanguage : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { applyTheme(*qApp); }
    void cleanup() { switchTo(Language::Russian); }

    void initialLanguageRules() {
        QTemporaryDir tmp;
        const QStringList ru{QStringLiteral("ru-RU")};
        const QStringList en{QStringLiteral("en-US"), QStringLiteral("ru-RU")};
        QCOMPARE(initialLanguage(nullptr, ru), Language::Russian);
        QCOMPARE(initialLanguage(nullptr, en), Language::English);
        QCOMPARE(initialLanguage(nullptr, {}), Language::English);
        QCOMPARE(initialLanguage(nullptr, {QStringLiteral("rue")}), Language::English);

        // New user: the system language decides.
        QSettings fresh(tmp.filePath("fresh.ini"), QSettings::IniFormat);
        QCOMPARE(initialLanguage(&fresh, ru), Language::Russian);
        QCOMPARE(initialLanguage(&fresh, en), Language::English);
        // An unusable saved value is the same as none.
        fresh.setValue("ui/language", "de");
        QCOMPARE(initialLanguage(&fresh, en), Language::English);

        // Existing user of the Russian-only versions.
        QSettings old(tmp.filePath("old.ini"), QSettings::IniFormat);
        old.setValue("output/dir", "C:/x");
        QCOMPARE(initialLanguage(&old, en), Language::Russian);
        old.setValue("ui/language", "xx");
        QCOMPARE(initialLanguage(&old, en), Language::Russian);
        // A saved choice wins over everything.
        old.setValue("ui/language", "en");
        QCOMPARE(initialLanguage(&old, ru), Language::English);
        old.setValue("ui/language", "ru");
        QCOMPARE(initialLanguage(&old, en), Language::Russian);
    }

    void translationFileIsComplete() {
        QFile f(QStringLiteral(MS_TS_FILE));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QXmlStreamReader xml(&f);
        QString source;
        int messages = 0;
        QStringList problems;
        while (!xml.atEnd()) {
            if (xml.readNext() != QXmlStreamReader::StartElement) continue;
            if (xml.name() == u"source") {
                source = xml.readElementText();
            } else if (xml.name() == u"translation") {
                ++messages;
                const QString type = xml.attributes().value(QStringLiteral("type")).toString();
                const QString text = xml.readElementText();
                if (!type.isEmpty() || text.isEmpty()) problems << "unfinished: " + source;
                if (placeholders(source) != placeholders(text)) problems << "placeholders: " + source;
                if (hasCyrillic(text)) problems << "Cyrillic: " + text;
            }
        }
        QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
        QVERIFY(messages > 150);
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(u'\n')));
    }

    // The messages that are really in src/ (extracted by lupdate) against the .ts file.
    void everySourceTextIsTranslated() {
        QTemporaryDir tmp;
        const QDir source(QStringLiteral(MS_SRC_DIR));
        QVERIFY(QDir(tmp.path()).mkpath(QStringLiteral("src")));
        for (const QString& name : source.entryList(QDir::Files))
            QVERIFY(QFile::copy(source.filePath(name), tmp.filePath(QStringLiteral("src/") + name)));

        QProcess lupdate;
        lupdate.setWorkingDirectory(tmp.path());
        lupdate.setProcessChannelMode(QProcess::MergedChannels);
        lupdate.start(QStringLiteral(MS_LUPDATE),
                      {"-extensions", "cpp,h", "-locations", "none", "-source-language", "ru_RU",
                       "-target-language", "en_GB", "src", "-ts", "fresh.ts"});
        QVERIFY(lupdate.waitForFinished(60000));
        QVERIFY2(lupdate.exitStatus() == QProcess::NormalExit && lupdate.exitCode() == 0,
                 lupdate.readAll().constData());
        const QStringList keys = tsKeys(tmp.filePath(QStringLiteral("fresh.ts")), false);
        QVERIFY(keys.size() > 150);
        const QStringList missing = untranslated(keys, QStringLiteral(MS_TS_FILE));
        QVERIFY2(missing.isEmpty(), qPrintable(missing.join(u'\n')));

        // The check itself must notice a removed message and a removed translation.
        const QString ts = QString::fromUtf8(readResource(QStringLiteral(MS_TS_FILE)));
        const QString broken = tmp.filePath(QStringLiteral("broken.ts"));
        for (const char* pattern : {"<message>.*?</message>", "<translation>.*?</translation>"}) {
            const QRegularExpression re(QString::fromLatin1(pattern),
                                        QRegularExpression::DotMatchesEverythingOption);
            const QRegularExpressionMatch match = re.match(ts);
            QVERIFY(match.hasMatch());
            QString copy = ts;
            copy.remove(match.capturedStart(), match.capturedLength());
            QVERIFY(tmod::writeBytes(broken, copy.toUtf8()));
            QCOMPARE(untranslated(keys, broken).size(), 1);
        }
    }

    // A catalog that cannot be loaded changes nothing: language, menu mark, saved choice.
    void damagedCatalogKeepsPreviousLanguage() {
        QTemporaryDir tmp;
        const QString bad = tmp.filePath(QStringLiteral("bad.qm"));
        QVERIFY(tmod::writeBytes(bad, "not a catalog"));
        switchTo(Language::Russian);
        setTranslationPath(Language::English, bad);
        const auto restore = qScopeGuard([] { setTranslationPath(Language::English, QString()); });
        QVERIFY(!setLanguage(Language::English));
        QCOMPARE(currentLanguage(), Language::Russian);
        const QString yes = QCoreApplication::translate("QPlatformTheme", "&Yes");
        QVERIFY2(hasCyrillic(yes), qPrintable(yes));  // the previous translator is still there

        Window w;
        w.choose("action_lang_en");
        QCOMPARE(currentLanguage(), Language::Russian);
        QVERIFY(w.child<QAction>("action_lang_ru")->isChecked());
        QVERIFY(!w.child<QAction>("action_lang_en")->isChecked());
        QVERIFY(!w.settings.contains("ui/language"));
        QCOMPARE(w.child<QPushButton>("saveButton")->text(), QStringLiteral("Сохранить рендеры"));
    }

    // Names taken from the model and F3D output are shown as they are, never as HTML.
    void fileAndMaterialTextIsNeverMarkup() {
        Window w;
        const QString obj = w.modelDir + QStringLiteral("/cat.obj");
        QVERIFY(tmod::writeBytes(w.modelDir + QStringLiteral("/cat.mtl"), "newmtl <b>x</b>\nKd 1 0 0\n"));
        QVERIFY(tmod::writeBytes(obj, "mtllib cat.mtl\nv 0 0 0\nv 60 30 80\n"));
        QVERIFY(w.drop(obj));
        auto* hint = w.child<QLabel>("modelHintLabel");
        QVERIFY2(hint->text().contains(QStringLiteral("(<b>x</b>)")), qPrintable(hint->text()));
        for (const char* name : {"modelLabel", "modelInfoLabel", "modelHintLabel", "siblingLabel",
                                 "frameStatusLabel", "statusLabel", "f3dVersionLabel", "thumb_side"})
            QVERIFY2(w.child<QLabel>(name)->textFormat() == Qt::PlainText, name);

        // A file name written inside the model (Windows allows no "<" in a real file name).
        const QString other = w.modelDir + QStringLiteral("/dog.obj");
        QVERIFY(tmod::writeBytes(other, "mtllib <b>x</b>.mtl\nv 0 0 0\nv 60 30 80\n"));
        QVERIFY(w.drop(other));
        QVERIFY2(hint->text().contains(QStringLiteral("<b>x</b>.mtl")), qPrintable(hint->text()));

        tmod::setEnv("FAKE_F3D_MODE_SIDE", QStringLiteral("markup"));
        {
            BoxCapture result;
            QVERIFY(w.save());
            QVERIFY(result.captured());
            QCOMPARE(result.format(), Qt::PlainText);
            QVERIFY2(result.texts().join(u'\n').contains(QStringLiteral("<b>x</b> & boom")),
                     qPrintable(result.texts().join(u'\n')));
        }
        const QString tip = w.child<QLabel>("thumb_side")->toolTip();
        QVERIFY2(tip.startsWith(QStringLiteral("<qt>")), qPrintable(tip));
        QVERIFY2(tip.contains(QStringLiteral("&lt;b&gt;x&lt;/b&gt; &amp; boom")), qPrintable(tip));
        QVERIFY2(!tip.contains(QStringLiteral("<b>")), qPrintable(tip));
        {
            BoxCapture overwrite;
            w.child<QPushButton>("saveButton")->click();
            QVERIFY(overwrite.captured());
            QCOMPARE(overwrite.format(), Qt::PlainText);
        }
    }

    // "&" in a file name stays visible on the button instead of becoming a mnemonic.
    void ampersandInSiblingName() {
        Window w;
        const QString obj = w.modelDir + QStringLiteral("/R&D.obj");
        QVERIFY(tmod::writeBytes(obj, "v 0 0 0\n"));
        QVERIFY(tmod::writeBytes(w.modelDir + QStringLiteral("/R&D.glb"), "x"));
        QVERIFY(w.drop(obj));
        auto* button = w.child<QPushButton>("siblingOpenButton");
        QCOMPARE(button->text(), QStringLiteral("Открыть R&&D.glb"));
        QVERIFY(button->shortcut().isEmpty());
        QVERIFY2(button->toolTip().contains(QStringLiteral("R&amp;D.glb")), qPrintable(button->toolTip()));
        QCOMPARE(w.child<QLabel>("siblingLabel")->text(),
                 QStringLiteral("Рядом есть R&D.glb — в нём могут быть цвета."));
        button->click();
        QCOMPARE(w.child<QLabel>("modelLabel")->text(), QStringLiteral("R&D.glb"));
    }

    void qtStandardTextsFollowLanguage() {
        const auto yes = [] { return QCoreApplication::translate("QPlatformTheme", "&Yes"); };
        switchTo(Language::Russian);
        QVERIFY2(hasCyrillic(yes()), qPrintable(yes()));
        switchTo(Language::English);
        QCOMPARE(yes(), QStringLiteral("&Yes"));
        QCOMPARE(viewTitle(View::Side), QStringLiteral("Side (right)"));
        setLanguage(Language::English);  // repeated calls are harmless
        QCOMPARE(viewTitle(View::Side), QStringLiteral("Side (right)"));
    }

    void englishHelpMatchesRussian() {
        const QByteArray ru = readResource(QStringLiteral(":/help/help_ru.html"));
        const QByteArray en = readResource(QStringLiteral(":/help/help_en.html"));
        QVERIFY(!ru.isEmpty() && !en.isEmpty());
        QCOMPARE(anchors(en), anchors(ru));
        QCOMPARE(anchors(en).size(), 9);
        QVERIFY(!hasCyrillic(QString::fromUtf8(en)));
        QVERIFY(QString::fromUtf8(ru).contains(QStringLiteral("Язык / Language")));
    }

    // Drop -> save in English: no Russian anywhere on screen, including dialogs and help.
    void englishFlowHasNoRussian() {
        switchTo(Language::English);
        Window w;
        QCOMPARE(w.child<QLabel>("modelLabel")->text(), QStringLiteral("No model selected"));
        const QString obj = w.makeObj();
        QVERIFY(w.drop(obj));
        QCOMPARE(w.child<QLabel>("statusLabel")->text(), QStringLiteral("Model loaded: cat.obj"));
        QVERIFY(w.child<QLabel>("modelInfoLabel")->text().contains(QStringLiteral("KB"))
                || w.child<QLabel>("modelInfoLabel")->text().contains(QStringLiteral(" B ")));
        QVERIFY(w.applyCamera(obj));
        tmod::setEnv("FAKE_F3D_MODE_SIDE", QStringLiteral("fail"));

        QStringList boxes;
        {
            BoxCapture box;  // result dialog with one failed view
            QVERIFY(w.save());
            QVERIFY(box.captured());
            boxes += box.texts();
        }
        QCOMPARE(w.child<QLabel>("statusLabel")->text(),
                 QStringLiteral("Finished with errors — see the log for details."));
        {
            BoxCapture box;  // overwrite question, rejected
            w.child<QPushButton>("saveButton")->click();
            QVERIFY(box.captured());
            boxes += box.texts();
        }
        QCOMPARE(w.child<QLabel>("statusLabel")->text(),
                 QStringLiteral("Export cancelled, the existing files were not changed"));
        {
            BoxCapture box;  // reset question, rejected
            w.child<QAction>("action_reset")->trigger();
            QVERIFY(box.captured());
            boxes += box.texts();
        }
        {
            BoxCapture box;
            w.child<QAction>("action_about")->trigger();
            QVERIFY(box.captured());
            boxes += box.texts();
        }
        QVERIFY(boxes.contains(QStringLiteral("Overwrite")));
        QVERIFY2(boxes.contains(QStringLiteral("Files already exist")), qPrintable(boxes.join(u'|')));

        w.child<QAction>("action_help")->trigger();
        QStringList texts = visibleTexts(w.window.get()) + boxes;
        texts << w.child<QPlainTextEdit>("logView")->toPlainText() << w.child<QLabel>("statusLabel")->text()
              << w.window->aboutText();
        const QStringList left = cyrillicTexts(texts, w.tmp.path());
        QVERIFY2(left.isEmpty(), qPrintable(left.join(u'\n')));
        QVERIFY(w.child<QLabel>("thumb_side")->text().startsWith(QStringLiteral("✘ F3D")));
        for (const char* title : {"File", "View", "Settings", "Help"}) {
            bool found = false;
            for (QAction* a : w.window->menuBar()->actions()) found = found || a->text() == title;
            QVERIFY2(found, title);
        }
    }

    void liveSwitchKeepsStateAndRestoresTexts() {
        Window w;
        const QString obj = w.makeObj();
        QVERIFY(w.drop(obj));
        QVERIFY(w.applyCamera(obj));
        w.child<QCheckBox>("viewCheck_back")->setChecked(false);
        tmod::setEnv("FAKE_F3D_MODE_SIDE", QStringLiteral("fail"));
        w.window->setReportPresenter([](const QList<ViewResult>&, bool) {});
        QVERIFY(w.save());
        w.child<QAction>("action_log")->trigger();
        w.child<QAction>("action_help")->trigger();
        w.window->resize(1150, 780);
        auto* splitter = w.child<QSplitter>("mainSplitter");
        splitter->setSizes({520, 560});
        QTest::qWait(100);
        QTRY_VERIFY(!w.child<QLabel>("f3dVersionLabel")->text().isEmpty());

        const QStringList before = visibleTexts(w.window.get());
        const QList<int> sizes = splitter->sizes();
        const QSize windowSize = w.window->size();
        const QString model = w.window->modelPath();
        const QString log = w.child<QPlainTextEdit>("logView")->toPlainText();
        const QPixmap thumb = w.child<QLabel>("thumb_front")->pixmap();
        QVERIFY(!thumb.isNull());

        const auto checkState = [&]() {
            QCOMPARE(w.window->modelPath(), model);
            QCOMPARE(w.window->outputDir(), w.outDir);
            QCOMPARE(w.window->f3dPath(), QStringLiteral(FAKE_F3D_PATH));
            QVERIFY(w.child<QRadioButton>("previewModeRadio")->isChecked());
            QVERIFY(!w.child<QCheckBox>("viewCheck_back")->isChecked());
            QVERIFY(w.child<QCheckBox>("viewCheck_front")->isChecked());
            QVERIFY(!w.child<QLabel>("thumb_front")->pixmap().isNull());
            QVERIFY(w.child<QPlainTextEdit>("logView")->isVisible());
            QCOMPARE(w.child<QPlainTextEdit>("logView")->toPlainText(), log);
            QCOMPARE(splitter->sizes(), sizes);
            QCOMPARE(w.window->size(), windowSize);
        };

        w.choose("action_lang_en");
        QCOMPARE(currentLanguage(), Language::English);
        QVERIFY(w.child<QAction>("action_lang_en")->isChecked());
        checkState();
        const QStringList english = visibleTexts(w.window.get());
        const QStringList left = cyrillicTexts(english, w.tmp.path());
        QVERIFY2(left.isEmpty(), qPrintable(left.join(u'\n')));
        QCOMPARE(w.child<QLabel>("statusLabel")->text(), QStringLiteral("Interface language changed."));
        QCOMPARE(w.child<QLabel>("viewCountLabel")->text(), QStringLiteral("Selected 5 of 6"));
        QVERIFY(w.child<QLabel>("frameStatusLabel")->text().startsWith(
            QStringLiteral("Front view received: front ")));
        QVERIFY(w.child<QLabel>("modelHintLabel")->text().startsWith(QStringLiteral("cat.mtl has only one")));
        QCOMPARE(w.child<QPushButton>("siblingOpenButton")->text(), QStringLiteral("Open cat.glb"));
        auto* help = w.window->findChild<QDialog*>(QStringLiteral("helpDialog"));
        QCOMPARE(help->windowTitle(), QStringLiteral("Help — Model Shots"));
        QVERIFY(help->findChild<QTextBrowser*>()->toPlainText().contains(QStringLiteral("Quick start")));

        w.choose("action_lang_ru");
        checkState();
        const QStringList after = visibleTexts(w.window.get());
        QCOMPARE(after.size(), before.size());
        for (int i = 0; i < before.size(); ++i) QCOMPARE(after[i], before[i]);
        QCOMPARE(w.child<QLabel>("statusLabel")->text(), QStringLiteral("Язык интерфейса изменён."));
    }

    void statusOfStatefileErrorIsRetranslated() {
        Window w;
        QVERIFY(w.drop(w.makeObj()));
        w.window->beginViewerGeneration();
        const QString path = w.window->statefilePath();
        QVERIFY(tmod::writeBytes(path, "{}"));
        QVERIFY(!w.window->applyStatefile(path));
        QCOMPARE(w.child<QLabel>("frameStatusLabel")->text(), QStringLiteral("В файле состояния нет камеры"));
        w.choose("action_lang_en");
        QCOMPARE(w.child<QLabel>("frameStatusLabel")->text(), QStringLiteral("The state file has no camera"));
        QCOMPARE(w.child<QLabel>("frameStatusLabel")->property("tone").toString(), QStringLiteral("error"));
    }

    void choiceIsSavedRestoredAndKeptByReset() {
        Window w;
        w.choose("action_lang_en");
        QCOMPARE(w.settings.value("ui/language").toString(), QStringLiteral("en"));

        // "Restart": the saved choice is read back and a new window starts in English.
        switchTo(Language::Russian);
        const Language restored = initialLanguage(&w.settings, {QStringLiteral("ru-RU")});
        QCOMPARE(restored, Language::English);
        switchTo(restored);
        MainWindow second(&w.settings, RenderSettings());
        QVERIFY(second.findChild<QAction*>(QStringLiteral("action_lang_en"))->isChecked());
        QCOMPARE(second.findChild<QPushButton*>(QStringLiteral("saveButton"))->text(),
                 QStringLiteral("Save renders"));

        second.setResetConfirmer([]() { return true; });
        second.findChild<QAction*>(QStringLiteral("action_reset"))->trigger();
        QCOMPARE(currentLanguage(), Language::English);
        QCOMPARE(w.settings.value("ui/language").toString(), QStringLiteral("en"));
        QVERIFY(!w.settings.contains("output/dir"));
    }

    void languageMenuIsFixedTextAndDisabledWhileRendering() {
        Window w;
        auto* menu = w.child<QMenu>("menu_language");
        QVERIFY(menu);
        for (const char* action : {"action_lang_en", "action_lang_ru"}) {
            w.choose(action);
            QCOMPARE(menu->title(), QStringLiteral("Язык / Language"));
            QCOMPARE(w.child<QAction>("action_lang_ru")->text(), QStringLiteral("Русский"));
            QCOMPARE(w.child<QAction>("action_lang_en")->text(), QStringLiteral("English"));
        }
        w.window->setReportPresenter([](const QList<ViewResult>&, bool) {});
        QVERIFY(w.drop(w.makeObj()));
        QSignalSpy spy(w.window.get(), &MainWindow::renderFinished);
        w.child<QPushButton>("saveButton")->click();
        QVERIFY(w.window->isRendering());
        QVERIFY(!menu->isEnabled());
        QVERIFY(!w.child<QAction>("action_lang_en")->isEnabled());
        w.child<QAction>("action_lang_en")->trigger();
        QCOMPARE(currentLanguage(), Language::Russian);
        QVERIFY(spy.wait(60000));
        QVERIFY(menu->isEnabled());
        QVERIFY(w.child<QAction>("action_lang_en")->isEnabled());
    }

    void coreErrorsAreEnglishAndRetranslatable() {
        switchTo(Language::English);
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp, QStringLiteral("d"));

        RenderRequest request;
        QCOMPARE(RenderJob::preflight(request),
                 QStringLiteral("f3d.exe was not found. Set its path with the “Locate f3d.exe…” button."));

        Bounds bounds;
        QString error;
        QVERIFY(tmod::writeBytes(dir + "/bad.stl", "abc"));
        QVERIFY(!readModelBounds(dir + "/bad.stl", &bounds, &error));
        QCOMPARE(error, QStringLiteral("The STL file is damaged or truncated"));
        LazyText lazy;
        QVERIFY(!readModelBounds(dir + "/none.stl", &bounds, &error, nullptr, &lazy));
        QVERIFY2(error.startsWith(QStringLiteral("Could not open the file: ")), qPrintable(error));

        Vec3 p, f, u;
        QVERIFY(tmod::writeBytes(dir + "/state.json", "{}"));
        QVERIFY(!readStatefileCamera(dir + "/state.json", &p, &f, &u, &error));
        QCOMPARE(error, QStringLiteral("The state file has no camera"));

        QCOMPARE(modelDialogFilter().left(10), QStringLiteral("3D models "));
        QVERIFY(tmod::writeBytes(dir + "/a.obj", "mtllib gone.mtl\nv 0 0 0\n"));
        QCOMPARE(objMaterialHint(dir + "/a.obj"),
                 QStringLiteral("Material file gone.mtl was not found — the model will be grey."));

        // A finished job: its reasons can be worded again after a language switch.
        request.f3dPath = QStringLiteral(FAKE_F3D_PATH);
        request.modelPath = dir + "/bad.stl";
        request.outputDir = dir;
        request.views = {View::Front};
        RenderJob job(request);
        QSignalSpy spy(&job, &RenderJob::finished);
        job.start();
        QVERIFY(spy.wait(60000));
        const ViewResult result = job.results().first();
        QCOMPARE(result.message,
                 QStringLiteral("Cannot read the model: The STL file is damaged or truncated"));
        switchTo(Language::Russian);
        QCOMPARE(result.messageText(),
                 QStringLiteral("Модель не читается: Файл STL повреждён или обрезан"));
    }
};

QTEST_MAIN(TestLanguage)
#include "test_language.moc"
