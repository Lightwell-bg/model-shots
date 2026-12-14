#pragma once

// Application-wide look: Fusion style, light palette, one stylesheet (cards, buttons,
// drop zone, thumbnails). Widgets pick their style via object names and dynamic properties
// ("tone", "muted", "hover", "state", "thumb"), set in MainWindow.

class QApplication;

namespace ms {

void applyTheme(QApplication& app);

}  // namespace ms
