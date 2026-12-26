#include "AppConfig.h"
#include "Language.h"
#include "MainWindow.h"

#include "Theme.h"

#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QLocale>
#include <QSettings>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    // Do NOT rename these two: the organization and application names form the QSettings registry
    // path (HKCU\Software\ModelShots\Model Shots). Changing them would lose every user's saved
    // settings. The developer shown to users (centerAI.eu) lives in the About text, the help and
    // the exe version resource instead.
    QCoreApplication::setOrganizationName(QStringLiteral("ModelShots"));
    QCoreApplication::setApplicationName(QStringLiteral("Model Shots"));

#ifdef MODELSHOTS_VERSION
    if (QCoreApplication::applicationVersion().isEmpty())
        QCoreApplication::setApplicationVersion(QStringLiteral(MODELSHOTS_VERSION));
#endif

    app.setWindowIcon(QIcon(QStringLiteral(":/app.png")));
    ms::applyTheme(app);

    QSettings settings;  // native storage (registry on Windows)
    // Saved right away: the window itself writes settings, which on the next start would make a
    // new English user look like a user of the Russian-only versions.
    const ms::Language language = ms::initialLanguage(&settings, QLocale::system().uiLanguages());
    // Only a language that could be loaded is saved; otherwise start in Russian (the source texts)
    // and leave the saved choice alone.
    if (ms::setLanguage(language))
        settings.setValue(QString::fromLatin1(ms::kLanguageKey), ms::languageCode(language));
    else
        ms::setLanguage(ms::Language::Russian);

    const ms::RenderSettings rs =
        ms::loadRenderSettings(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("config.ini")));

    ms::MainWindow window(&settings, rs);
    window.show();
    return app.exec();
}
