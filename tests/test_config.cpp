#include "AppConfig.h"
#include "testmodels.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace ms;

class TestConfig : public QObject {
    Q_OBJECT

    static void verifyDefaults(const RenderSettings& rs) {
        const RenderSettings d;
        QCOMPARE(rs.resolution, d.resolution);
        QCOMPARE(rs.background, d.background);
        QCOMPARE(rs.stlColor, d.stlColor);
        QCOMPARE(rs.stlMetallic, d.stlMetallic);
        QCOMPARE(rs.stlRoughness, d.stlRoughness);
        QCOMPARE(rs.frameFill, d.frameFill);
        QCOMPARE(rs.antiAliasing, d.antiAliasing);
        QCOMPARE(rs.timeoutSec, d.timeoutSec);
    }

    static QString write(const QTemporaryDir& tmp, const QByteArray& body) {
        const QString p = tmp.filePath("config.ini");
        tmod::writeBytes(p, body);
        return p;
    }

private slots:
    void missingFileGivesDefaults() {
        QTemporaryDir tmp;
        verifyDefaults(loadRenderSettings(tmp.filePath("nope.ini")));
    }

    void emptySectionGivesDefaults() {
        QTemporaryDir tmp;
        verifyDefaults(loadRenderSettings(write(tmp, "[render]\n")));
    }

    void readsValues() {
        QTemporaryDir tmp;
        const QString p = write(tmp,
                                "[render]\nresolution=2048\nbackground=#112233\nstl_color=#AABBCC\n"
                                "stl_metallic=0.5\nstl_roughness=0.25\nframe_fill=0.8\n"
                                "anti_aliasing=ssaa\ntimeout_sec=30\n");
        QStringList warnings;
        const RenderSettings rs = loadRenderSettings(p, &warnings);
        QCOMPARE(rs.resolution, 2048);
        QCOMPARE(rs.background, QStringLiteral("#112233"));
        QCOMPARE(rs.stlColor, QStringLiteral("#AABBCC"));
        QCOMPARE(rs.stlMetallic, 0.5);
        QCOMPARE(rs.stlRoughness, 0.25);
        QCOMPARE(rs.frameFill, 0.8);
        QCOMPARE(rs.antiAliasing, QStringLiteral("ssaa"));
        QCOMPARE(rs.timeoutSec, 30);
        QVERIFY(warnings.isEmpty());
    }

    void exampleFileIsValid() {
        QStringList warnings;
        const RenderSettings rs =
            loadRenderSettings(QStringLiteral(MS_CONFIG_EXAMPLE), &warnings);
        verifyDefaults(rs);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }

    void invalidValuesFallBack_data() {
        QTest::addColumn<QByteArray>("line");
        QTest::newRow("resolution low") << QByteArray("resolution=100");
        QTest::newRow("resolution high") << QByteArray("resolution=9000");
        QTest::newRow("resolution text") << QByteArray("resolution=big");
        QTest::newRow("background") << QByteArray("background=notacolor");
        QTest::newRow("stl_color") << QByteArray("stl_color=#12");
        QTest::newRow("metallic high") << QByteArray("stl_metallic=1.5");
        QTest::newRow("metallic negative") << QByteArray("stl_metallic=-0.1");
        QTest::newRow("roughness high") << QByteArray("stl_roughness=2");
        QTest::newRow("frame_fill low") << QByteArray("frame_fill=0.1");
        QTest::newRow("frame_fill high") << QByteArray("frame_fill=0.99");
        QTest::newRow("anti_aliasing") << QByteArray("anti_aliasing=magic");
        QTest::newRow("timeout low") << QByteArray("timeout_sec=1");
        QTest::newRow("timeout high") << QByteArray("timeout_sec=5000");
    }

    void invalidValuesFallBack() {
        QFETCH(QByteArray, line);
        QTemporaryDir tmp;
        QStringList warnings;
        const RenderSettings rs = loadRenderSettings(write(tmp, "[render]\n" + line + "\n"), &warnings);
        verifyDefaults(rs);
        QCOMPARE(warnings.size(), 1);
    }

    void oneInvalidKeyDoesNotAffectOthers() {
        QTemporaryDir tmp;
        const RenderSettings rs =
            loadRenderSettings(write(tmp, "[render]\nresolution=50\ntimeout_sec=45\n"));
        QCOMPARE(rs.resolution, RenderSettings().resolution);
        QCOMPARE(rs.timeoutSec, 45);
    }
};

QTEST_GUILESS_MAIN(TestConfig)
#include "test_config.moc"
