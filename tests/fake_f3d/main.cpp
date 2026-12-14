// Fake f3d.exe for tests: mimics the few behaviours Model Shots relies on.
#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QImage>
#include <QStringList>
#include <QThread>

#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
#include <crtdbg.h>
#include <windows.h>
#endif

namespace {

QString argValue(const QStringList& args, const QString& prefix) {
    for (const QString& a : args)
        if (a.startsWith(prefix)) return a.mid(prefix.size());
    return {};
}

QString envOr(const char* name, const QString& fallback = {}) {
    // qEnvironmentVariable is Unicode-aware on Windows (paths may contain Cyrillic).
    const QString v = qEnvironmentVariable(name);
    return v.isEmpty() ? fallback : v;
}

void say(const char* text) {
    std::fputs(text, stdout);
    std::fflush(stdout);
}

}  // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
    // Make std::abort() silent: no crash dialogs in automated runs.
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    QCoreApplication app(argc, argv);
    const QStringList args = QCoreApplication::arguments().mid(1);

    if (args.contains(QStringLiteral("--version"))) {
        say("F3D 4.0.1\n");
        return 0;
    }

    const QString logPath = envOr("FAKE_F3D_LOG");
    if (!logPath.isEmpty()) {
        QFile log(logPath);
        if (log.open(QIODevice::Append)) {
            log.write(args.join(QChar(0x1F)).toUtf8());
            log.write("\n");
        }
    }

    const QString output = argValue(args, QStringLiteral("--output="));
    const QString az = argValue(args, QStringLiteral("--camera-azimuth-angle="));
    QString view = QStringLiteral("FRONT");
    QRgb colour = qRgb(200, 40, 40);
    if (az == QStringLiteral("90")) {
        view = QStringLiteral("SIDE");
        colour = qRgb(40, 200, 40);
    } else if (az == QStringLiteral("45")) {
        view = QStringLiteral("ANGLE");
        colour = qRgb(40, 40, 200);
    }
    QString mode = envOr(("FAKE_F3D_MODE_" + view.toStdString()).c_str());
    if (mode.isEmpty()) mode = envOr("FAKE_F3D_MODE", QStringLiteral("ok"));

    int w = 1080, h = 1080;
    const QStringList res = argValue(args, QStringLiteral("--resolution=")).split(u',');
    if (res.size() == 2) {
        w = res[0].toInt();
        h = res[1].toInt();
    }

    const QString touch = envOr("FAKE_F3D_TOUCH");
    if (!touch.isEmpty() && !QFile::exists(touch)) {
        QFile t(touch);
        if (t.open(QIODevice::WriteOnly)) t.write("intruder");
    }

    if (mode == QStringLiteral("fail")) {
        say("error: boom\n");
        return 3;
    }
    if (mode == QStringLiteral("loadfail")) {
        say("No files loaded, no rendering performed\n");
        return 1;
    }
    if (mode == QStringLiteral("hang")) {
        QThread::sleep(600);
        return 0;
    }
    if (mode == QStringLiteral("nooutput")) return 0;
    if (mode == QStringLiteral("crash")) std::abort();

    if (output.isEmpty()) {
        say("error: no --output\n");
        return 2;
    }
    if (mode == QStringLiteral("badpng")) {
        QFile f(output);
        if (!f.open(QIODevice::WriteOnly)) return 4;
        f.write("this is definitely not a png file");
        return 0;
    }
    if (mode == QStringLiteral("wrongsize")) {
        w = 100;
        h = 100;
    }
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(colour);
    return img.save(output, "PNG") ? 0 : 5;
}
