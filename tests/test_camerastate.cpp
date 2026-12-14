#include "CameraState.h"
#include "testmodels.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

using namespace ms;

namespace {

// Writes `json` into a file (Cyrillic folder + name) and returns its path.
QString writeState(QTemporaryDir& tmp, const QByteArray& json,
                   const QString& name = QStringLiteral("состояние камеры.json")) {
    const QString dir = tmod::makeDir(tmp, QStringLiteral("папка"));
    const QString path = dir + u'/' + name;
    // A failed write shows up as a read failure in the assertions of the calling test.
    tmod::writeBytes(path, json);
    return path;
}

}  // namespace

class TestCameraState : public QObject {
    Q_OBJECT
private slots:
    void parsesRealFormat() {
        QTemporaryDir tmp;
        const QString path = writeState(
            tmp,
            R"({"camera":{"position":[164.46,-119.46,107.23],"focal_point":[30.0,15.0,40.0],)"
            R"("view_up":[-0.2357,0.2357,0.9428],"view_angle":32.4},)"
            R"("options":{"scene.up_direction":"+Z"},"files":["x.stl"]})");
        Vec3 p, f, u;
        QString err;
        QVERIFY2(readStatefileCamera(path, &p, &f, &u, &err), qPrintable(err));
        QVERIFY(err.isEmpty());
        QCOMPARE(p.x, 164.46);
        QCOMPARE(p.y, -119.46);
        QCOMPARE(p.z, 107.23);
        QCOMPARE(f.x, 30.0);
        QCOMPARE(f.y, 15.0);
        QCOMPARE(f.z, 40.0);
        QCOMPARE(u.x, -0.2357);
        QCOMPARE(u.y, 0.2357);
        QCOMPARE(u.z, 0.9428);
    }

    void returnsFilesList() {
        QTemporaryDir tmp;
        const QString path = writeState(
            tmp, R"({"camera":{"position":[1,0,0],"focal_point":[0,0,0],"view_up":[0,0,1]},)"
                 R"("files":["D:/dir/model.stl","b.obj"]})");
        Vec3 p, f, u;
        QString err;
        QStringList files{QStringLiteral("stale")};
        QVERIFY2(readStatefileCamera(path, &p, &f, &u, &err, &files), qPrintable(err));
        QCOMPARE(files, (QStringList{QStringLiteral("D:/dir/model.stl"), QStringLiteral("b.obj")}));
    }

    void missingCamera() {
        QTemporaryDir tmp;
        const QString path = writeState(tmp, R"({"options":{},"files":[]})");
        Vec3 p{1, 2, 3}, f, u;
        QString err;
        QVERIFY(!readStatefileCamera(path, &p, &f, &u, &err));
        QVERIFY2(err.contains(QStringLiteral("В файле состояния нет камеры")), qPrintable(err));
        QCOMPARE(p.x, 1.0);  // outputs untouched on failure
    }

    void arrayOfTwo() {
        QTemporaryDir tmp;
        const QString path = writeState(
            tmp, R"({"camera":{"position":[1,2],"focal_point":[0,0,0],"view_up":[0,0,1]}})");
        Vec3 p, f, u;
        QString err;
        QVERIFY(!readStatefileCamera(path, &p, &f, &u, &err));
        QVERIFY2(err.contains(QStringLiteral("нет камеры")), qPrintable(err));
    }

    void arrayOfFour() {
        QTemporaryDir tmp;
        const QString path = writeState(
            tmp, R"({"camera":{"position":[1,2,3,4],"focal_point":[0,0,0],"view_up":[0,0,1]}})");
        Vec3 p, f, u;
        QString err;
        QVERIFY(!readStatefileCamera(path, &p, &f, &u, &err));
        QVERIFY(!err.isEmpty());
    }

    void missingOneKey() {
        QTemporaryDir tmp;
        const QString path =
            writeState(tmp, R"({"camera":{"position":[1,2,3],"focal_point":[0,0,0]}})");
        Vec3 p, f, u;
        QString err;
        QVERIFY(!readStatefileCamera(path, &p, &f, &u, &err));
        QVERIFY(!err.isEmpty());
    }

    void stringValue() {
        QTemporaryDir tmp;
        const QString path = writeState(
            tmp,
            R"({"camera":{"position":[1,"2",3],"focal_point":[0,0,0],"view_up":[0,0,1]}})");
        Vec3 p, f, u;
        QString err;
        QVERIFY(!readStatefileCamera(path, &p, &f, &u, &err));
        QVERIFY(!err.isEmpty());

        const QString path2 = writeState(
            tmp, R"({"camera":{"position":"1,2,3","focal_point":[0,0,0],"view_up":[0,0,1]}})",
            QStringLiteral("второй.json"));
        QVERIFY(!readStatefileCamera(path2, &p, &f, &u, &err));
    }

    void invalidJson() {
        QTemporaryDir tmp;
        const QString path = writeState(tmp, "{ this is not json");
        Vec3 p, f, u;
        QString err;
        QVERIFY(!readStatefileCamera(path, &p, &f, &u, &err));
        QVERIFY2(err.contains(QStringLiteral("Файл состояния F3D не читается")), qPrintable(err));

        const QString arr = writeState(tmp, "[1,2,3]", QStringLiteral("массив.json"));
        QVERIFY(!readStatefileCamera(arr, &p, &f, &u, &err));
        QVERIFY(err.contains(QStringLiteral("не читается")));
    }

    void missingFile() {
        QTemporaryDir tmp;
        Vec3 p, f, u;
        QString err;
        QVERIFY(!readStatefileCamera(tmp.filePath(QStringLiteral("нет такого.json")), &p, &f, &u, &err));
        QVERIFY2(err.contains(QStringLiteral("Файл состояния F3D не читается")), qPrintable(err));
    }

    void cyrillicPathAndNullErrorPointer() {
        QTemporaryDir tmp;
        const QString path = writeState(
            tmp, R"({"camera":{"position":[0,-10,0],"focal_point":[0,0,0],"view_up":[0,0,1]}})",
            QStringLiteral("камера №1.json"));
        Vec3 p, f, u;
        QVERIFY(readStatefileCamera(path, &p, &f, &u, nullptr));
        QCOMPARE(p.y, -10.0);
        QCOMPARE(u.z, 1.0);
        QVERIFY(!readStatefileCamera(tmp.filePath(QStringLiteral("x.json")), &p, &f, &u, nullptr));
    }
};

QTEST_GUILESS_MAIN(TestCameraState)
#include "test_camerastate.moc"
