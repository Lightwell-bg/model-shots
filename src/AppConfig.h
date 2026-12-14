#pragma once

#include "ViewPresets.h"

#include <QString>
#include <QStringList>

namespace ms {

// Loads the [render] section of config.ini. A missing file or key gives the default;
// an invalid value falls back to the default for that key and adds a line to *warnings.
RenderSettings loadRenderSettings(const QString& iniPath, QStringList* warnings = nullptr);

}  // namespace ms
