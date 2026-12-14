#include "AppConfig.h"
#include "MainWindow.h"

#include "Theme.h"

#include <QApplication>
#include <QDir>
#include <QSettings>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("ModelShots"));
    QCoreApplication::setApplicationName(QStringLiteral("Model Shots"));

    ms::applyTheme(app);

    QSettings settings;  // native storage (registry on Windows)
    const ms::RenderSettings rs =
        ms::loadRenderSettings(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("config.ini")));

    ms::MainWindow window(&settings, rs);
    window.show();
    return app.exec();
}
