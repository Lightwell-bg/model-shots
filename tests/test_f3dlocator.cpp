#include "F3dLocator.h"
#include "testmodels.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

using namespace ms;

class TestF3dLocator : public QObject {
    Q_OBJECT

    static QString fakePath() { return QStringLiteral(FAKE_F3D_PATH); }

    static QString copyFake(const QString& dir) {
        QDir().mkpath(dir);
        const QString dest = QDir(dir).filePath("f3d.exe");
        QFile::remove(dest);
        QFile::copy(fakePath(), dest);
        return dest;
    }

private slots:
    void configuredPathWins() {
        QTemporaryDir tmp;
        const QString app = tmod::makeDir(tmp, "app");
        copyFake(app + "/f3d/bin");
        const QString configured = copyFake(tmod::makeDir(tmp, "Мой f3d"));
        QCOMPARE(locateF3d(configured, app), QDir::cleanPath(configured));
    }

    void configuredButMissingFallsBack() {
        QTemporaryDir tmp;
        const QString app = tmod::makeDir(tmp, "app");
        const QString bundled = copyFake(app + "/f3d/bin");
        QCOMPARE(locateF3d(tmp.filePath("gone/f3d.exe"), app), QDir::cleanPath(bundled));
    }

    void bundledBeatsBeside() {
        QTemporaryDir tmp;
        const QString app = tmod::makeDir(tmp, "app");
        const QString bundled = copyFake(app + "/f3d/bin");
        copyFake(app);
        QCOMPARE(locateF3d({}, app), QDir::cleanPath(bundled));
    }

    void besideAppDir() {
        QTemporaryDir tmp;
        const QString app = tmod::makeDir(tmp, "app");
        const QString beside = copyFake(app);
        QCOMPARE(locateF3d({}, app), QDir::cleanPath(beside));
    }

    void pathLookup() {
        QTemporaryDir tmp;
        const QString app = tmod::makeDir(tmp, "empty app");
        const QString binDir = tmod::makeDir(tmp, "pathdir");
        const QString exe = copyFake(binDir);

        const QByteArray oldPath = qgetenv("PATH");
        qputenv("PATH", QDir::toNativeSeparators(binDir).toLocal8Bit() + ";" + oldPath);
        const QString found = locateF3d({}, app);
        qputenv("PATH", oldPath);

        QVERIFY(!found.isEmpty());
        QCOMPARE(QFileInfo(found).canonicalFilePath().toLower(), QFileInfo(exe).canonicalFilePath().toLower());
    }

    void nothingFound() {
        QTemporaryDir tmp;
        const QString app = tmod::makeDir(tmp, "empty app");
        const QByteArray oldPath = qgetenv("PATH");
        qputenv("PATH", tmp.path().toLocal8Bit());  // a directory without f3d
        const QString found = locateF3d({}, app);
        qputenv("PATH", oldPath);
        QVERIFY(found.isEmpty());
    }

    void parseVersion() {
        QCOMPARE(parseF3dVersion("F3D 4.0.1\n"), QStringLiteral("4.0.1"));
        QCOMPARE(parseF3dVersion("some noise\nF3D   12.3.45 (build x)"), QStringLiteral("12.3.45"));
        QCOMPARE(parseF3dVersion("nothing"), QString());
        QCOMPARE(parseF3dVersion(""), QString());
        QCOMPARE(kTestedF3dVersion, QStringLiteral("4.0.1"));
    }
};

QTEST_GUILESS_MAIN(TestF3dLocator)
#include "test_f3dlocator.moc"
