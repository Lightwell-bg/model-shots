#include "Theme.h"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QString>

namespace ms {

namespace {

const char* kStyleSheet = R"CSS(
QMainWindow, QWidget#central { background: #F4F5F7; }
QWidget#leftInner { background: transparent; }
QScrollArea#leftScroll { background: transparent; border: none; }

QFrame#card {
    background: #FFFFFF;
    border: 1px solid #E2E5EA;
    border-radius: 12px;
}

QLabel#cardTitle { font-size: 12pt; font-weight: 600; color: #101828; }
QLabel#badge {
    background: #2563EB; color: #FFFFFF; border-radius: 11px;
    font-weight: 600; font-size: 9pt;
}
QLabel#modelLabel { font-weight: 600; font-size: 11pt; color: #101828; }
QLabel[muted="true"] { color: #667085; }
QLabel[tone="ok"] { color: #067647; }
QLabel[tone="error"] { color: #B42318; }
QLabel[tone="muted"] { color: #667085; }
QLabel[tone="warn"] { color: #B54708; }

QFrame#dropZone {
    background: #F9FAFB;
    border: 2px dashed #B8C0CC;
    border-radius: 10px;
}
QFrame#dropZone[hover="true"] { border-color: #2563EB; background: #EFF4FF; }

QPushButton {
    background: #FFFFFF; color: #101828;
    border: 1px solid #D0D5DD; border-radius: 8px;
    padding: 7px 14px;
}
QPushButton:hover { background: #F3F4F6; }
QPushButton:pressed { background: #E5E7EB; }
QPushButton:disabled { color: #98A2B3; background: #F9FAFB; border-color: #E4E7EC; }

QPushButton#saveButton {
    background: #2563EB; color: #FFFFFF; border: none; border-radius: 8px;
    min-height: 44px; font-weight: 600; font-size: 11pt;
}
QPushButton#saveButton:hover { background: #1D4ED8; }
QPushButton#saveButton:pressed { background: #1E40AF; }
QPushButton#saveButton:disabled { background: #D0D5DD; color: #FFFFFF; }

QLineEdit, QComboBox {
    background: #FFFFFF; border: 1px solid #D0D5DD; border-radius: 6px;
    padding: 4px 8px; min-height: 22px;
}
QLineEdit:read-only { background: #F9FAFB; color: #344054; }
QComboBox { padding-right: 28px; }
QComboBox:disabled { background: #F2F4F7; color: #98A2B3; }
QComboBox::drop-down {
    subcontrol-origin: padding; subcontrol-position: center right;
    width: 26px; border: none; background: transparent;
    border-top-right-radius: 6px; border-bottom-right-radius: 6px;
}
QComboBox::down-arrow { image: url(:/icons/chevron-down.png); width: 10px; height: 6px; }
QComboBox::down-arrow:disabled { image: none; }
QSplitter#mainSplitter { background: transparent; }
QSplitter#mainSplitter::handle { background: transparent; }
QToolButton#helpBadge {
    background: #E8EFFF; color: #2563EB; border: 1px solid #C7D7FE; border-radius: 9px;
    font-size: 8pt; font-weight: 700; padding: 0px;
}
QToolButton#helpBadge:hover { background: #2563EB; color: #FFFFFF; border-color: #2563EB; }
QToolButton#helpBadge:pressed { background: #1D4ED8; color: #FFFFFF; }
QComboBox QAbstractItemView { background: #FFFFFF; selection-background-color: #DBE7FE; selection-color: #101828; }

QProgressBar {
    background: #E5E7EB; border: none; border-radius: 4px;
    max-height: 8px; min-height: 8px;
}
QProgressBar::chunk { background: #2563EB; border-radius: 4px; }

QLabel[thumb="true"] {
    background: #F9FAFB; border: 1px solid #E2E5EA; border-radius: 10px; color: #B8C0CC;
    font-size: 16pt;
}
QLabel[thumb="true"][state="ok"] { background: #FFFFFF; }
QLabel[thumb="true"][state="error"] { background: #FEF3F2; border-color: #FDA29B; color: #B42318; font-size: 9pt; }

QToolButton#logToggle {
    border: none; background: transparent; color: #2563EB; font-weight: 600; padding: 4px 2px;
}
QPlainTextEdit#logView {
    background: #FFFFFF; border: 1px solid #E2E5EA; border-radius: 8px; font-family: Consolas;
}
QMenuBar { background: #FFFFFF; border-bottom: 1px solid #E2E5EA; padding: 2px 6px; color: #101828; }
QMenuBar::item { background: transparent; padding: 5px 10px; border-radius: 6px; }
QMenuBar::item:selected, QMenuBar::item:pressed { background: #DBE7FE; }
QMenu { background: #FFFFFF; border: 1px solid #E2E5EA; padding: 4px; color: #101828; }
QMenu::item { padding: 6px 28px 6px 22px; border-radius: 6px; background: transparent; }
QMenu::item:selected { background: #DBE7FE; color: #101828; }
QMenu::item:disabled { color: #98A2B3; background: transparent; }
QMenu::separator { height: 1px; background: #E2E5EA; margin: 4px 8px; }
QToolTip {
    background: #FFFFFF; color: #101828; border: 1px solid #B8C0CC;
    padding: 6px 8px; font-size: 10pt;
}
)CSS";

}  // namespace

void applyTheme(QApplication& app) {
    app.setStyle(QStringLiteral("Fusion"));
    app.setFont(QFont(QStringLiteral("Segoe UI"), 10));

    QPalette p = app.palette();
    p.setColor(QPalette::Window, QColor(0xF4, 0xF5, 0xF7));
    p.setColor(QPalette::Base, QColor(0xFF, 0xFF, 0xFF));
    p.setColor(QPalette::Highlight, QColor(0x25, 0x63, 0xEB));
    p.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
    app.setPalette(p);

    app.setStyleSheet(QString::fromUtf8(kStyleSheet));
}

}  // namespace ms
