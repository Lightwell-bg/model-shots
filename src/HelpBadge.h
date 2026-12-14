#pragma once

#include <QToolButton>

namespace ms {

// Small round "?" button. Its tooltip (rich text allowed) is shown IMMEDIATELY on hover and on
// click, wrapped to a readable width, instead of after the default ~700 ms delay.
class HelpBadge : public QToolButton {
    Q_OBJECT
public:
    explicit HelpBadge(const QString& helpText, QWidget* parent = nullptr);

    // Shows the tooltip next to the badge now (same call path as hover and click).
    void showTip();
    // Tooltip HTML as shown on screen (the text wrapped into a fixed-width block).
    QString wrappedTip() const;

    static constexpr int kDiameter = 18;
    static constexpr int kMaxTipWidth = 360;

protected:
    bool event(QEvent* e) override;
    void leaveEvent(QEvent* e) override;
};

}  // namespace ms
