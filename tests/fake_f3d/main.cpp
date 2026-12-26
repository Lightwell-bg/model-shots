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

    // Bounds probe (`--no-render --verbose=debug <model>`): FAKE_F3D_PROBE=fail|hang|ok.
    if (args.contains(QStringLiteral("--no-render"))) {
        const QString probe = envOr("FAKE_F3D_PROBE", QStringLiteral("ok"));
        if (probe == QStringLiteral("fail")) {
            say("No files loaded, no rendering performed\n");
            return 1;
        }
        if (probe == QStringLiteral("hang")) {
            QThread::sleep(600);
            return 0;
        }
        if (probe == QStringLiteral("crash")) std::abort();
        if (probe == QStringLiteral("malformed")) {
            say("[debug] loading\nScene bounding box: not numbers here\n");
            return 0;
        }
        // UTF-8 bytes of the real F3D line (U+2264 "less or equal").
        say("[debug] loading\nScene bounding box: 0 \xE2\x89\xA4 x \xE2\x89\xA4 60, "
            "0 \xE2\x89\xA4 y \xE2\x89\xA4 30, 0 \xE2\x89\xA4 z \xE2\x89\xA4 80\n");
        // Optional noise after the bounds line: FAKE_F3D_PROBE_TRAILING=<bytes>, in small chunks.
        const qint64 trailing = envOr("FAKE_F3D_PROBE_TRAILING", QStringLiteral("0")).toLongLong();
        static const char kNoise[] = "[debug] noise noise noise noise noise noise noise noise\n";
        for (qint64 sent = 0; sent < trailing; sent += int(sizeof(kNoise) - 1))
            say(kNoise);
        return 0;
    }

    const QString output = argValue(args, QStringLiteral("--output="));
    const double az = argValue(args, QStringLiteral("--camera-azimuth-angle=")).toDouble();
    const double el = argValue(args, QStringLiteral("--camera-elevation-angle=")).toDouble();
    // View detection from the camera rotation (mirrors ms::azimuthDeg / elevationDeg).
    QString view = QStringLiteral("FRONT");
    QRgb colour = qRgb(200, 40, 40);
    if (el == 90.0) {
        view = QStringLiteral("TOP");
        colour = qRgb(200, 200, 40);
    } else if (el == -90.0) {
        view = QStringLiteral("BOTTOM");
        colour = qRgb(40, 200, 200);
    } else if (az == 45.0 && el == 25.0) {
        view = QStringLiteral("ANGLE");
        colour = qRgb(40, 40, 200);
    } else if (az == 90.0) {
        view = QStringLiteral("SIDE");
        colour = qRgb(40, 200, 40);
    } else if (az == 180.0) {
        view = QStringLiteral("BACK");
        colour = qRgb(200, 40, 200);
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
    // Output that looks like HTML: the program must show it as plain text.
    if (mode == QStringLiteral("markup")) {
        say("error: <b>x</b> & boom\n");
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
