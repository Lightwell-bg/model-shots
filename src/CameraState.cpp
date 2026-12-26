#include "CameraState.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

namespace ms {
namespace {

bool readVec3(const QJsonObject& camera, const QString& key, Vec3* out) {
    const QJsonValue value = camera.value(key);
    if (!value.isArray()) return false;
    const QJsonArray arr = value.toArray();
    if (arr.size() != 3) return false;
    double c[3];
    for (int i = 0; i < 3; ++i) {
        if (!arr[i].isDouble()) return false;
        c[i] = arr[i].toDouble();
        if (!std::isfinite(c[i])) return false;
    }
    *out = Vec3{c[0], c[1], c[2]};
    return true;
}

bool fail(QString* error, LazyText* errorText, const LazyText& message) {
    if (error) *error = message();
    if (errorText) *errorText = message;
    return false;
}

}  // namespace

bool readStatefileCamera(const QString& path, Vec3* position, Vec3* focalPoint, Vec3* viewUp,
                         QString* error, QStringList* files, LazyText* errorText) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(error, errorText, [why = file.errorString()] {
            return QCoreApplication::translate("CameraState", "Файл состояния F3D не читается: %1").arg(why);
        });
    const QByteArray bytes = file.readAll();
    file.close();

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &parseError);
    if (doc.isNull() || !doc.isObject())
        return fail(error, errorText, [why = parseError.errorString()] {
            return QCoreApplication::translate("CameraState",
                                               "Файл состояния F3D не читается: неверный формат (%1).")
                .arg(why);
        });

    const QJsonValue cam = doc.object().value(QStringLiteral("camera"));
    if (!cam.isObject())
        return fail(error, errorText, [] {
            return QCoreApplication::translate("CameraState", "В файле состояния нет камеры");
        });

    const QJsonObject camera = cam.toObject();
    Vec3 p, f, u;
    if (!readVec3(camera, QStringLiteral("position"), &p) ||
        !readVec3(camera, QStringLiteral("focal_point"), &f) ||
        !readVec3(camera, QStringLiteral("view_up"), &u))
        return fail(error, errorText, [] {
            return QCoreApplication::translate("CameraState",
                                               "В файле состояния нет камеры: position, focal_point и "
                                               "view_up должны быть тремя числами.");
        });

    if (position) *position = p;
    if (focalPoint) *focalPoint = f;
    if (viewUp) *viewUp = u;
    if (files) {
        files->clear();
        const QJsonValue fv = doc.object().value(QStringLiteral("files"));
        if (fv.isArray()) {
            const QJsonArray arr = fv.toArray();
            for (const QJsonValue& v : arr)
                if (v.isString()) files->append(v.toString());
        }
    }
    return true;
}

}  // namespace ms
