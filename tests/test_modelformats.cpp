#include "ModelFormats.h"
#include "testmodels.h"

#include <QtTest>

#include <cmath>

using namespace ms;

class TestModelFormats : public QObject {
    Q_OBJECT
private slots:
    void suffixList() {
        const QStringList want{"stl", "obj", "ply", "glb", "gltf", "3mf", "fbx", "dae", "stp", "step",
                              "usdz", "usd", "usda", "usdc"};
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
                 QStringLiteral("3D-модели (*.stl *.obj *.ply *.glb *.gltf *.3mf *.fbx *.dae *.stp *.step *.usdz *.usd *.usda *.usdc)"));
    }

    void materialModes() {
        QCOMPARE(materialModeFor(QStringLiteral("a.stl")), MaterialMode::NeutralColor);
        QCOMPARE(materialModeFor(QStringLiteral("a.STL")), MaterialMode::NeutralColor);
        QCOMPARE(materialModeFor(QStringLiteral("a.ply")), MaterialMode::VertexColors);
        for (const char* s : {"obj", "glb", "gltf", "3mf", "fbx", "dae", "stp", "step", "usdz", "usd",
                              "usda", "usdc"})
            QCOMPARE(materialModeFor(QStringLiteral("a.") + QString::fromLatin1(s)),
                     MaterialMode::FileMaterials);
    }

    void nativeBoundsReader() {
        QVERIFY(hasNativeBoundsReader(QStringLiteral("a.stl")));
        QVERIFY(hasNativeBoundsReader(QStringLiteral("a.OBJ")));
        for (const char* s : {"ply", "glb", "gltf", "3mf", "fbx", "dae", "stp", "step", "usdz", "usd",
                              "usda", "usdc"})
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

    // Line printed by F3D 4.0.1 for a real Fusion USDZ (USD plugin).
    void parseBoundsUsdLine() {
        Bounds b;
        QVERIFY(parseF3dSceneBounds(
            QStringLiteral("Scene bounding box: -79.8792 \u2264 x \u2264 73.718, -9.7157 \u2264 y \u2264 112.7, "
                           "-41.6339 \u2264 z \u2264 45.2265"),
            &b));
        QCOMPARE(b.min.x, -79.8792);
        QCOMPARE(b.max.y, 112.7);
        QCOMPARE(b.max.z, 45.2265);
    }

    // ---- objMaterialInfo / objMaterialHint ----

    static QString writeObjFile(const QString& dir, const QString& name, const QByteArray& body) {
        const QString p = dir + u'/' + name;
        QFile f(p);
        if (!f.open(QIODevice::WriteOnly)) return {};
        f.write(body);
        return p;
    }

    void objHintMissingMtl() {
        QTemporaryDir tmp;
        const QString obj = writeObjFile(tmp.path(), "a.obj", "# x\nmtllib gone.mtl\nv 0 0 0\n");
        const ObjMaterialInfo info = objMaterialInfo(obj);
        QCOMPARE(info.mtllibs, QStringList{"gone.mtl"});
        QVERIFY(!info.mtlFound);
        QCOMPARE(objMaterialHint(obj),
                 QStringLiteral("Файл материалов gone.mtl не найден — модель будет серой."));
    }

    void objHintSingleMaterial() {
        QTemporaryDir tmp;
        writeObjFile(tmp.path(), "a.mtl", "newmtl Steel_-_Satin\nKd 0.63 0.63 0.63\n");
        const QString obj = writeObjFile(tmp.path(), "a.obj", "mtllib a.mtl\nusemtl Steel_-_Satin\nv 0 0 0\n");
        const ObjMaterialInfo info = objMaterialInfo(obj);
        QVERIFY(info.mtlFound);
        QCOMPARE(info.materialNames, QStringList{"Steel_-_Satin"});
        QCOMPARE(objMaterialHint(obj),
                 QStringLiteral("В a.mtl найден только один материал (Steel_-_Satin) без текстуры — скорее всего, "
                                "модель будет одноцветной. Для цветной модели экспортируйте USDZ, GLB или 3MF."));
    }

    void objHintNoMaterialsInMtl() {
        QTemporaryDir tmp;
        writeObjFile(tmp.path(), "a.mtl", "# empty\n");
        const QString obj = writeObjFile(tmp.path(), "a.obj", "mtllib a.mtl\nv 0 0 0\n");
        QVERIFY(objMaterialHint(obj).contains(QStringLiteral("нет материалов")));
    }

    void objHintTwoMaterialsNoHint() {
        QTemporaryDir tmp;
        writeObjFile(tmp.path(), "a.mtl", "newmtl red\nKd 1 0 0\nnewmtl blue\nKd 0 0 1\n");
        const QString obj = writeObjFile(tmp.path(), "a.obj", "mtllib a.mtl\nv 0 0 0\n");
        QCOMPARE(objMaterialInfo(obj).materialNames, (QStringList{"red", "blue"}));
        QVERIFY(objMaterialHint(obj).isEmpty());
    }

    void objHintDuplicateNewmtlCountsOnce() {
        QTemporaryDir tmp;
        writeObjFile(tmp.path(), "a.mtl", "newmtl red\nnewmtl red\n");
        const QString obj = writeObjFile(tmp.path(), "a.obj", "mtllib a.mtl\n");
        QVERIFY(objMaterialHint(obj).contains(QStringLiteral("только один материал (red)")));
    }

    // One material that has a texture map is not "single-coloured": no hint.
    void objHintTexturedSingleMaterialNoHint() {
        QTemporaryDir tmp;
        writeObjFile(tmp.path(), "a.mtl", "newmtl skin\nKd 1 1 1\nmap_Kd skin.png\n");
        const QString obj = writeObjFile(tmp.path(), "a.obj", "mtllib a.mtl\nusemtl skin\nv 0 0 0\n");
        const ObjMaterialInfo info = objMaterialInfo(obj);
        QCOMPARE(info.texturedMaterials, QStringList{"skin"});
        QVERIFY(!info.scanIncomplete);
        QVERIFY(objMaterialHint(obj).isEmpty());

        // A map_ line of another material does not excuse an untextured single one.
        writeObjFile(tmp.path(), "b.mtl", "newmtl plain\nKd 1 0 0\n");
        const QString obj2 = writeObjFile(tmp.path(), "b.obj", "mtllib b.mtl\nv 0 0 0\n");
        QVERIFY(!objMaterialHint(obj2).isEmpty());
    }

    // "mtllib a.mtl b.mtl": the whole line is tried first, then each whitespace-separated name.
    void objMtllibMultipleNames() {
        QTemporaryDir tmp;
        writeObjFile(tmp.path(), "a.mtl", "newmtl red\n");
        writeObjFile(tmp.path(), "b.mtl", "newmtl blue\n");
        const QString obj = writeObjFile(tmp.path(), "m.obj", "mtllib a.mtl b.mtl\nv 0 0 0\n");
        const ObjMaterialInfo info = objMaterialInfo(obj);
        QVERIFY(info.mtlFound);
        QCOMPARE(info.mtllibs, (QStringList{"a.mtl", "b.mtl"}));
        QCOMPARE(info.materialNames, (QStringList{"red", "blue"}));
        QVERIFY(objMaterialHint(obj).isEmpty());

        // Only one of the two exists: found, and no "missing" hint.
        const QString obj2 = writeObjFile(tmp.path(), "n.obj", "mtllib a.mtl nope.mtl\nv 0 0 0\n");
        QVERIFY(objMaterialInfo(obj2).mtlFound);
        QVERIFY(!objMaterialHint(obj2).contains(QStringLiteral("не найден")));

        // None exists: the first missing name is reported.
        const QString obj3 = writeObjFile(tmp.path(), "o.obj", "mtllib x.mtl y.mtl\nv 0 0 0\n");
        QVERIFY(!objMaterialInfo(obj3).mtlFound);
        QCOMPARE(objMaterialInfo(obj3).missingName, QStringLiteral("x.mtl"));

        // A file name with a space wins over splitting.
        writeObjFile(tmp.path(), "my mats.mtl", "newmtl one\nnewmtl two\n");
        const QString obj4 = writeObjFile(tmp.path(), "p.obj", "mtllib my mats.mtl\nv 0 0 0\n");
        QCOMPARE(objMaterialInfo(obj4).mtllibs, QStringList{"my mats.mtl"});
        QCOMPARE(objMaterialInfo(obj4).materialNames.size(), 2);
    }

    // Aggregate budgets: too many files, too many bytes or too many materials -> incomplete, no hint.
    void objMtlBudgetsMarkScanIncomplete() {
        QTemporaryDir tmp;
        // 20 mtllib lines (budget 16 files).
        QByteArray body;
        for (int i = 0; i < 20; ++i) {
            const QString n = QStringLiteral("m%1.mtl").arg(i);
            writeObjFile(tmp.path(), n, "newmtl only\n");
            body += "mtllib " + n.toUtf8() + "\n";
        }
        body += "v 0 0 0\n";
        const QString many = writeObjFile(tmp.path(), "many.obj", body);
        const ObjMaterialInfo info = objMaterialInfo(many);
        QVERIFY(info.scanIncomplete);
        QCOMPARE(info.mtllibs.size(), 16);
        QVERIFY(objMaterialHint(many).isEmpty());

        // A 1.5 MB file: the per-file cap is 1 MB, so it is truncated -> incomplete.
        writeObjFile(tmp.path(), "big.mtl", "newmtl one\n" + QByteArray(1536 * 1024, '#'));
        const QString big = writeObjFile(tmp.path(), "big.obj", "mtllib big.mtl\nv 0 0 0\n");
        QVERIFY(objMaterialInfo(big).scanIncomplete);
        QVERIFY(objMaterialHint(big).isEmpty());

        // Total-bytes budget: 5 files of 1 MB (exactly the per-file cap) exceed 4 MB in total.
        QByteArray body2;
        for (int i = 0; i < 5; ++i) {
            const QString n = QStringLiteral("t%1.mtl").arg(i);
            QByteArray data = QByteArray("newmtl t") + QByteArray::number(i) + "\n";
            data += QByteArray(1024 * 1024 - data.size(), '#');
            writeObjFile(tmp.path(), n, data);
            body2 += "mtllib " + n.toUtf8() + "\n";
        }
        const QString total = writeObjFile(tmp.path(), "total.obj", body2 + "v 0 0 0\n");
        QVERIFY(objMaterialInfo(total).scanIncomplete);
        QVERIFY(objMaterialHint(total).isEmpty());

        // 10001 materials in one small file.
        QByteArray mats;
        for (int i = 0; i <= 10000; ++i) mats += "newmtl m" + QByteArray::number(i) + "\n";
        writeObjFile(tmp.path(), "mats.mtl", mats);
        const QString matsObj = writeObjFile(tmp.path(), "mats.obj", "mtllib mats.mtl\nv 0 0 0\n");
        QVERIFY(objMaterialInfo(matsObj).scanIncomplete);
        QVERIFY(objMaterialHint(matsObj).isEmpty());
    }

    void objHintMtllibWithSpacesAndCyrillicPath() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp);  // folder with spaces and Cyrillic
        writeObjFile(dir, "мои материалы.mtl", "newmtl единственный\n");
        const QString obj = writeObjFile(dir, "модель кота.obj", "mtllib мои материалы.mtl\r\nv 0 0 0\r\n");
        const ObjMaterialInfo info = objMaterialInfo(obj);
        QVERIFY(info.mtlFound);
        QCOMPARE(info.mtlName, QStringLiteral("мои материалы.mtl"));
        QCOMPARE(info.materialNames, QStringList{"единственный"});
        QVERIFY(objMaterialHint(obj).contains(QStringLiteral("(единственный)")));
    }

    void objHintNoMtllibNoHint() {
        QTemporaryDir tmp;
        const QString obj = writeObjFile(tmp.path(), "a.obj", "v 0 0 0\nf 1 1 1\n");
        QVERIFY(objMaterialInfo(obj).mtllibs.isEmpty());
        QVERIFY(objMaterialHint(obj).isEmpty());
        QVERIFY(objMaterialHint(tmp.path() + QStringLiteral("/missing.obj")).isEmpty());
    }

    // mtllib far below the bounded header scan is not seen: no (false) hint.
    void objHintMtllibBeyondScanLimitIgnored() {
        QTemporaryDir tmp;
        QByteArray body;
        for (int i = 0; i < 2000; ++i) body += "v 0 0 0\n";
        body += "mtllib late.mtl\n";
        const QString obj = writeObjFile(tmp.path(), "a.obj", body);
        QVERIFY(objMaterialHint(obj).isEmpty());
    }

    void colourSiblingPriorityOrder() {
        QTemporaryDir tmp;
        const QString dir = tmp.path();
        const QString obj = dir + QStringLiteral("/AICat.obj");
        QVERIFY(tmod::writeBytes(obj, "v 0 0 0\n"));
        QVERIFY(colourSiblingFor(obj).isEmpty());
        // Lowest priority first; each newly added file with a higher priority must win.
        for (const char* ext : {"ply", "dae", "fbx", "usdc", "usda", "usd", "gltf", "glb", "3mf", "usdz"}) {
            const QString f = dir + QStringLiteral("/AICat.") + QString::fromLatin1(ext);
            QVERIFY(tmod::writeBytes(f, "x"));
            QCOMPARE(QFileInfo(colourSiblingFor(obj)).fileName(), QFileInfo(f).fileName());
        }
    }

    void colourSiblingCaseInsensitive() {
        QTemporaryDir tmp;
        const QString obj = tmp.path() + QStringLiteral("/AICat.OBJ");
        QVERIFY(tmod::writeBytes(obj, "v 0 0 0\n"));
        QVERIFY(tmod::writeBytes(tmp.path() + QStringLiteral("/aicat.USDZ"), "x"));
        QCOMPARE(QFileInfo(colourSiblingFor(obj)).fileName(), QStringLiteral("aicat.USDZ"));
    }

    void colourSiblingIgnoresOtherNamesAndNonObj() {
        QTemporaryDir tmp;
        const QString dir = tmp.path();
        const QString obj = dir + QStringLiteral("/cat.obj");
        QVERIFY(tmod::writeBytes(obj, "v 0 0 0\n"));
        QVERIFY(tmod::writeBytes(dir + QStringLiteral("/cat2.usdz"), "x"));
        QVERIFY(tmod::writeBytes(dir + QStringLiteral("/other.glb"), "x"));
        QVERIFY(tmod::writeBytes(dir + QStringLiteral("/cat.stl"), "x"));  // not a colour format
        QVERIFY(colourSiblingFor(obj).isEmpty());

        // Only OBJ files get a sibling.
        const QString glb = dir + QStringLiteral("/cat.glb");
        QVERIFY(tmod::writeBytes(glb, "x"));
        QVERIFY(tmod::writeBytes(dir + QStringLiteral("/cat.usdz"), "x"));
        QVERIFY(colourSiblingFor(glb).isEmpty());
        QVERIFY(colourSiblingFor(dir + QStringLiteral("/cat.stl")).isEmpty());
        QVERIFY(colourSiblingFor(QString()).isEmpty());
    }

    void colourSiblingCyrillicFolderWithSpaces() {
        QTemporaryDir tmp;
        const QString dir = tmod::makeDir(tmp);
        const QString obj = dir + QStringLiteral("/Кот Барсик.obj");
        QVERIFY(tmod::writeBytes(obj, "v 0 0 0\n"));
        QVERIFY(tmod::writeBytes(dir + QStringLiteral("/кот барсик.glb"), "x"));
        QCOMPARE(QFileInfo(colourSiblingFor(obj)).fileName(), QStringLiteral("кот барсик.glb"));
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
