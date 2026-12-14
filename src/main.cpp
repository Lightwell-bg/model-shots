#include "AppConfig.h"
#include "MainWindow.h"

#include "Theme.h"

#include <QApplication>
#include <QDir>
#include <QIcon>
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
    const ms::RenderSettings rs =
        ms::loadRenderSettings(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("config.ini")));

    ms::MainWindow window(&settings, rs);
    window.show();
    return app.exec();
}
