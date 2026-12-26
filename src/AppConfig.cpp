#include "AppConfig.h"

#include <QColor>
#include <QCoreApplication>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>

#include <cmath>

namespace ms {
namespace {

bool parseInt(const QVariant& v, int lo, int hi, int* out) {
    bool ok = false;
    const int n = v.toString().trimmed().toInt(&ok);
    if (!ok || n < lo || n > hi) return false;
    *out = n;
    return true;
}

bool parseDouble(const QVariant& v, double lo, double hi, double* out) {
    bool ok = false;
    const double d = v.toString().trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(d) || d < lo || d > hi) return false;
    *out = d;
    return true;
}

bool parseColor(const QVariant& v, QString* out) {
    const QString s = v.toString().trimmed();
    static const QRegularExpression hex(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
    if (!hex.match(s).hasMatch() || !QColor(s).isValid()) return false;
    *out = s;
    return true;
}

}  // namespace

RenderSettings loadRenderSettings(const QString& iniPath, QStringList* warnings) {
    RenderSettings rs;
    if (!QFileInfo::exists(iniPath)) return rs;

    QSettings ini(iniPath, QSettings::IniFormat);
    ini.beginGroup(QStringLiteral("render"));

    auto warn = [&](const QString& key) {
        if (warnings)
            warnings->append(QCoreApplication::translate(
                                 "AppConfig",
                                 "Неверное значение «%1» в config.ini, использовано значение по умолчанию.")
                                 .arg(key));
    };

    auto intKey = [&](const QString& key, int lo, int hi, int* target) {
        if (!ini.contains(key)) return;
        if (!parseInt(ini.value(key), lo, hi, target)) warn(key);
    };
    auto doubleKey = [&](const QString& key, double lo, double hi, double* target) {
        if (!ini.contains(key)) return;
        if (!parseDouble(ini.value(key), lo, hi, target)) warn(key);
    };
    auto colorKey = [&](const QString& key, QString* target) {
        if (!ini.contains(key)) return;
        if (!parseColor(ini.value(key), target)) warn(key);
    };

    intKey(QStringLiteral("resolution"), 256, 4096, &rs.resolution);
    colorKey(QStringLiteral("background"), &rs.background);
    colorKey(QStringLiteral("stl_color"), &rs.stlColor);
    doubleKey(QStringLiteral("stl_metallic"), 0.0, 1.0, &rs.stlMetallic);
    doubleKey(QStringLiteral("stl_roughness"), 0.0, 1.0, &rs.stlRoughness);
    doubleKey(QStringLiteral("frame_fill"), 0.3, 0.98, &rs.frameFill);
    intKey(QStringLiteral("timeout_sec"), 5, 1800, &rs.timeoutSec);

    if (ini.contains(QStringLiteral("anti_aliasing"))) {
        const QString aa = ini.value(QStringLiteral("anti_aliasing")).toString().trimmed().toLower();
        if (aa == QStringLiteral("none") || aa == QStringLiteral("fxaa") ||
            aa == QStringLiteral("ssaa") || aa == QStringLiteral("taa")) {
            rs.antiAliasing = aa;
        } else {
            warn(QStringLiteral("anti_aliasing"));
        }
    }
    return rs;
}

}  // namespace ms
