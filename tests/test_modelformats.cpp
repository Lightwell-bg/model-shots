#include "ModelFormats.h"
#include "testmodels.h"

#include <QtTest>

#include <cmath>

using namespace ms;

class TestModelFormats : public QObject {
    Q_OBJECT
private slots:
    void suffixList() {
        const QStringList want{"stl", "obj", "ply", "glb", "gltf", "3mf", "fbx", "dae", "stp", "step"};
        QCOMPARE(supportedSuffixes(), want);
        for (const QString& s : want) {
            QVERIFY(isSupportedModel(QStringLiteral("C:/m/модель.") + s));
            QVERIFY(isSupportedModel(QStringLiteral("C:/m/MODEL.") + s.toUpper()));
        }
        QVERIFY(!isSupportedModel(QStringLiteral("C:/m/notes.txt")));
        QVERIFY(!isSupportedModel(QStringLiteral("C:/m/noext")));
        QVERIFY(!isSupportedModel(QStringLiteral("C:/m/archive.zip")));
    }

    void dialogFilter() {
        QCOMPARE(modelDialogFilter(),
                 QStringLiteral("3D-модели (*.stl *.obj *.ply *.glb *.gltf *.3mf *.fbx *.dae *.stp *.step)"));
    }

    void materialModes() {
        QCOMPARE(materialModeFor(QStringLiteral("a.stl")), MaterialMode::NeutralColor);
        QCOMPARE(materialModeFor(QStringLiteral("a.STL")), MaterialMode::NeutralColor);
        QCOMPARE(materialModeFor(QStringLiteral("a.ply")), MaterialMode::VertexColors);
        for (const char* s : {"obj", "glb", "gltf", "3mf", "fbx", "dae", "stp", "step"})
            QCOMPARE(materialModeFor(QStringLiteral("a.") + QString::fromLatin1(s)),
                     MaterialMode::FileMaterials);
    }

    void nativeBoundsReader() {
        QVERIFY(hasNativeBoundsReader(QStringLiteral("a.stl")));
        QVERIFY(hasNativeBoundsReader(QStringLiteral("a.OBJ")));
        for (const char* s : {"ply", "glb", "gltf", "3mf", "fbx", "dae", "stp", "step"})
            QVERIFY(!hasNativeBoundsReader(QStringLiteral("a.") + QString::fromLatin1(s)));
    }

    void parseBoundsRealLine() {
        Bounds b;
        const QString out = QStringLiteral("[debug] x\nScene bounding box: 0 \u2264 x \u2264 60, "
                                           "0 \u2264 y \u2264 80, -30 \u2264 z \u2264 0\n[debug] y\n");
        QVERIFY(parseF3dSceneBounds(out, &b));
        QCOMPARE(b.min.x, 0.0);
        QCOMPARE(b.max.x, 60.0);
        QCOMPARE(b.min.y, 0.0);
        QCOMPARE(b.max.y, 80.0);
        QCOMPARE(b.min.z, -30.0);
        QCOMPARE(b.max.z, 0.0);
    }

    void parseBoundsNegativeDecimalExponent() {
        Bounds b;
        QVERIFY(parseF3dSceneBounds(
            QStringLiteral("Scene bounding box: -1.5 \u2264 x \u2264 -0.25, 1e-3 \u2264 y \u2264 2.5E+2, "
                           "-1.2e1 \u2264 z \u2264 .5"),
            &b));
        QCOMPARE(b.min.x, -1.5);
        QCOMPARE(b.max.x, -0.25);
        QCOMPARE(b.min.y, 1e-3);
        QCOMPARE(b.max.y, 250.0);
        QCOMPARE(b.min.z, -12.0);
        QCOMPARE(b.max.z, 0.5);
    }

    void parseBoundsAsciiFallback() {
        Bounds b;
        QVERIFY(parseF3dSceneBounds(
            QStringLiteral("Scene bounding box: 0 <= x <= 1, 0 <= y <= 2, 0 <= z <= 3"), &b));
        QCOMPARE(b.max.z, 3.0);
    }

    void parseBoundsRejectsGarbage() {
        Bounds b;
        QVERIFY(!parseF3dSceneBounds(QString(), &b));
        QVERIFY(!parseF3dSceneBounds(QStringLiteral("No files loaded, no rendering performed"), &b));
        QVERIFY(!parseF3dSceneBounds(QStringLiteral("Scene bounding box: abc"), &b));
        // Missing axis.
        QVERIFY(!parseF3dSceneBounds(
            QStringLiteral("Scene bounding box: 0 \u2264 x \u2264 1, 0 \u2264 y \u2264 2"), &b));
        // min > max.
        QVERIFY(!parseF3dSceneBounds(
            QStringLiteral("Scene bounding box: 5 \u2264 x \u2264 1, 0 \u2264 y \u2264 2, 0 \u2264 z \u2264 3"), &b));
        // Non-finite (overflowing exponent) is rejected.
        QVERIFY(!parseF3dSceneBounds(
            QStringLiteral("Scene bounding box: 0 \u2264 x \u2264 1e999, 0 \u2264 y \u2264 2, 0 \u2264 z \u2264 3"), &b));
        QVERIFY(!parseF3dSceneBounds(
            QStringLiteral("Scene bounding box: 0 \u2264 x \u2264 inf, 0 \u2264 y \u2264 2, 0 \u2264 z \u2264 3"), &b));
        QVERIFY(!parseF3dSceneBounds(
            QStringLiteral("Scene bounding box: nan \u2264 x \u2264 1, 0 \u2264 y \u2264 2, 0 \u2264 z \u2264 3"), &b));
    }
};

QTEST_GUILESS_MAIN(TestModelFormats)
#include "test_modelformats.moc"
