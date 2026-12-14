#include "HelpBadge.h"

#include <QEvent>
#include <QRegularExpression>
#include <QToolTip>

namespace ms {

HelpBadge::HelpBadge(const QString& helpText, QWidget* parent) : QToolButton(parent) {
    setObjectName(QStringLiteral("helpBadge"));
    setText(QStringLiteral("?"));
    setToolTip(helpText);
    setFixedSize(kDiameter, kDiameter);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);  // a mouse-only hint: keep it out of the Tab order
    setAutoRaise(true);
    connect(this, &QToolButton::clicked, this, [this]() { showTip(); });
}

QString HelpBadge::wrappedTip() const {
    const QString tip = toolTip();
    // A fixed-width table is the only reliable way to wrap a Qt tooltip at a given width.
    // Short texts stay as they are, so a one-liner does not get an empty right margin.
    QString plain = tip;
    plain.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    if (plain.size() < 48) return QStringLiteral("<div>%1</div>").arg(tip);
    return QStringLiteral("<table width=\"%1\"><tr><td>%2</td></tr></table>").arg(kMaxTipWidth - 20).arg(tip);
}

void HelpBadge::showTip() {
    if (toolTip().isEmpty()) return;
    QToolTip::showText(mapToGlobal(QPoint(0, height() + 4)), wrappedTip(), this);
}

bool HelpBadge::event(QEvent* e) {
    switch (e->type()) {
    case QEvent::Enter:
    case QEvent::HoverEnter:
        showTip();
        break;
    case QEvent::ToolTip:
        // Already shown on Enter; the default delayed tooltip would re-show it in another place.
        e->accept();
        return true;
    default:
        break;
    }
    return QToolButton::event(e);
}

void HelpBadge::leaveEvent(QEvent* e) {
    QToolTip::hideText();
    QToolButton::leaveEvent(e);
}

}  // namespace ms
