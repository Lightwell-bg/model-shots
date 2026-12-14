#include "ModelBounds.h"
#include "testmodels.h"

#include <QTemporaryDir>
#include <QtTest>

#include <limits>

using namespace ms;

class TestModelBounds : public QObject {
    Q_OBJECT

    static void verifyBounds(const Bounds& b) {
        QCOMPARE(b.min.x, 0.0);
        QCOMPARE(b.min.y, 0.0);
        QCOMPARE(b.min.z, 0.0);
        QCOMPARE(b.max.x, 60.0);
        QCOMPARE(b.max.y, 30.0);
        QCOMPARE(b.max.z, 80.0);
    }

private slots:
    void binaryStl() {
        QTemporaryDir tmp;
        const QString p = tmod::makeDir(tmp) + "/m.stl";
        QVERIFY(tmod::writeBinaryStl(p));
        Bounds b;
        QString err;
        QVERIFY2(readModelBounds(p, &b, &err), qPrintable(err));
        verifyBounds(b);
    }

    void binaryStlStartingWithSolid() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.stl");
        QByteArray bytes = tmod::binaryStlBytes(tmod::modelTriangles());
        bytes.replace(0, 5, "solid");
        QVERIFY(tmod::writeBytes(p, bytes));
        Bounds b;
        QString err;
        QVERIFY2(readModelBounds(p, &b, &err), qPrintable(err));
        verifyBounds(b);
    }

    void asciiStl() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.stl");
        QVERIFY(tmod::writeAsciiStl(p));
        Bounds b;
        QString err;
        QVERIFY2(readModelBounds(p, &b, &err), qPrintable(err));
        verifyBounds(b);
    }

    void objFile() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.OBJ");
        QVERIFY(tmod::writeObj(p));
        Bounds b;
        QString err;
        QVERIFY2(readModelBounds(p, &b, &err), qPrintable(err));
        // Mapped (x, y, z) -> (x, z, -y): x 0..60, y 0..80, z -30..0.
        QCOMPARE(b.min.x, 0.0);
        QCOMPARE(b.max.x, 60.0);
        QCOMPARE(b.min.y, 0.0);
        QCOMPARE(b.max.y, 80.0);
        QCOMPARE(b.min.z, -30.0);
        QCOMPARE(b.max.z, 0.0);
    }

    void objIndentedVertices() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.obj");
        // The indented (space, tab, mixed) vertices define the max bounds.
        QVERIFY(tmod::writeBytes(p,
                                 "v 0 0 0\n"
                                 "  v 10 1 1\n"
                                 "\tv 2 20 2\n"
                                 " \t v 3 3 30\n"));
        Bounds b;
        QString err;
        QVERIFY2(readModelBounds(p, &b, &err), qPrintable(err));
        QCOMPARE(b.max.x, 10.0);
        QCOMPARE(b.max.y, 20.0);
        QCOMPARE(b.max.z, 30.0);
        QCOMPARE(b.min.x, 0.0);
    }

    void objIndentedKeywordsAreNotVertices() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.obj");
        QVERIFY(tmod::writeBytes(p, "v 1 2 3\n  vn 9 9 9\n  vt 8 8 8\n"));
        Bounds b;
        QString err;
        QVERIFY2(readModelBounds(p, &b, &err), qPrintable(err));
        QCOMPARE(b.max.x, 1.0);
    }

    void cancelFlagStopsRead() {
        QTemporaryDir tmp;
        std::atomic_bool cancel(true);
        Bounds b;
        QString err;

        const QString stl = tmp.filePath("m.stl");
        QVERIFY(tmod::writeBinaryStl(stl));
        QVERIFY(!readModelBounds(stl, &b, &err, &cancel));
        QCOMPARE(err, QStringLiteral("Отменено"));

        // A long OBJ is interrupted within the line-check interval.
        QByteArray obj;
        for (int i = 0; i < 20000; ++i) obj += "v 1 2 3\n";
        const QString objPath = tmp.filePath("m.obj");
        QVERIFY(tmod::writeBytes(objPath, obj));
        err.clear();
        QVERIFY(!readModelBounds(objPath, &b, &err, &cancel));
        QCOMPARE(err, QStringLiteral("Отменено"));

        // Not cancelled: the same overload reads normally.
        cancel = false;
        QVERIFY2(readModelBounds(objPath, &b, &err, &cancel), qPrintable(err));
    }

    void truncatedBinary() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.stl");
        QByteArray bytes = tmod::binaryStlBytes(tmod::modelTriangles());
        bytes.chop(30);
        QVERIFY(tmod::writeBytes(p, bytes));
        Bounds b;
        QString err;
        QVERIFY(!readModelBounds(p, &b, &err));
        QCOMPARE(err, QStringLiteral("Файл STL повреждён или обрезан"));
    }

    void brokenAscii() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.stl");
        QVERIFY(tmod::writeBrokenStl(p));
        Bounds b;
        QString err;
        QVERIFY(!readModelBounds(p, &b, &err));
        QCOMPARE(err, QStringLiteral("Файл STL повреждён или обрезан"));
    }

    void emptyFile() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.stl");
        QVERIFY(tmod::writeBytes(p, QByteArray()));
        Bounds b;
        QString err;
        QVERIFY(!readModelBounds(p, &b, &err));
        QVERIFY(!err.isEmpty());
    }

    void objWithoutVertices() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.obj");
        QVERIFY(tmod::writeBytes(p, "# nothing here\nvn 0 0 1\nvt 0 0\n"));
        Bounds b;
        QString err;
        QVERIFY(!readModelBounds(p, &b, &err));
        QCOMPARE(err, QStringLiteral("В файле нет геометрии"));
    }

    void objMalformedVertex() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.obj");
        QVERIFY(tmod::writeBytes(p, "v 1 2\n"));
        Bounds b;
        QString err;
        QVERIFY(!readModelBounds(p, &b, &err));
        QVERIFY(!err.isEmpty());
    }

    void nanCoordinate() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.obj");
        QVERIFY(tmod::writeBytes(p, "v 1 2 3\nv nan 2 3\n"));
        Bounds b;
        QString err;
        QVERIFY(!readModelBounds(p, &b, &err));
        QVERIFY(!err.isEmpty());

        // Binary STL with a NaN float.
        const QString q = tmp.filePath("n.stl");
        auto tris = tmod::modelTriangles();
        tris[0][0][0] = std::numeric_limits<float>::quiet_NaN();
        QVERIFY(tmod::writeBytes(q, tmod::binaryStlBytes(tris)));
        QVERIFY(!readModelBounds(q, &b, &err));
        QVERIFY(!err.isEmpty());
    }

    void wrongExtension() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("m.txt");
        QVERIFY(tmod::writeBytes(p, "v 1 2 3\n"));
        Bounds b;
        QString err;
        QVERIFY(!readModelBounds(p, &b, &err));
        QCOMPARE(err, QStringLiteral("Поддерживаются только STL и OBJ"));
    }

    void missingFile() {
        QTemporaryDir tmp;
        Bounds b;
        QString err;
        QVERIFY(!readModelBounds(tmp.filePath("absent.stl"), &b, &err));
        QVERIFY(err.startsWith(QStringLiteral("Не удалось открыть файл")));
    }

    void cyrillicPath() {
        QTemporaryDir tmp;
        const QString p = tmod::makeDir(tmp) + QStringLiteral("/Модель №1.stl");
        QVERIFY(tmod::writeBinaryStl(p));
        Bounds b;
        QString err;
        QVERIFY2(readModelBounds(p, &b, &err), qPrintable(err));
        verifyBounds(b);
    }
};

QTEST_GUILESS_MAIN(TestModelBounds)
#include "test_modelbounds.moc"
