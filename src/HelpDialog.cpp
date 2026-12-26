#include "HelpDialog.h"

#include "Language.h"

#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QHBoxLayout>
#include <QListWidget>
#include <QScrollBar>
#include <QTextBrowser>

namespace ms {
namespace {

struct TocEntry {
    const char* title;
    const char* anchor;
};

// Titles and anchors of the sections in the help pages (<a name="..."> tags).
const TocEntry kToc[] = {
    {QT_TRANSLATE_NOOP("HelpDialog", "Быстрый старт"), "quick"},
    {QT_TRANSLATE_NOOP("HelpDialog", "Ракурс"), "angle"},
    {QT_TRANSLATE_NOOP("HelpDialog", "Виды"), "views"},
    {QT_TRANSLATE_NOOP("HelpDialog", "Цвета и форматы"), "colors"},
    {QT_TRANSLATE_NOOP("HelpDialog", "Сохранение файлов"), "saving"},
    {QT_TRANSLATE_NOOP("HelpDialog", "Меню и горячие клавиши"), "menu"},
    {QT_TRANSLATE_NOOP("HelpDialog", "Настройки"), "settings"},
    {QT_TRANSLATE_NOOP("HelpDialog", "Решение проблем"), "trouble"},
    {QT_TRANSLATE_NOOP("HelpDialog", "О программе"), "about"},
};

}  // namespace

QString HelpDialog::helpHtml(const QString& version) {
    QFile f(currentLanguage() == Language::English ? QStringLiteral(":/help/help_en.html")
                                                   : QStringLiteral(":/help/help_ru.html"));
    QString html;
    if (f.open(QIODevice::ReadOnly)) html = QString::fromUtf8(f.readAll());
    if (html.isEmpty())
        html = QCoreApplication::translate(
            "HelpDialog", "<h1>Model Shots</h1><p>Справка недоступна: не найден встроенный файл справки. "
                          "Версия {{VERSION}}. Разработчик: centerAI.eu</p>");
    return html.replace(QStringLiteral("{{VERSION}}"), version.isEmpty() ? QStringLiteral("—") : version);
}

HelpDialog::HelpDialog(const QString& version, QWidget* parent) : QDialog(parent), m_version(version) {
    setObjectName(QStringLiteral("helpDialog"));
    setModal(false);
    setAttribute(Qt::WA_DeleteOnClose);
    resize(900, 700);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(12);

    m_toc = new QListWidget(this);
    m_toc->setObjectName(QStringLiteral("helpToc"));
    m_toc->setFixedWidth(210);
    for (const TocEntry& e : kToc) {
        Q_UNUSED(e);
        m_toc->addItem(QString());  // titles are set in retranslate()
    }
    // The frame and item look match the app's light cards.
    m_toc->setStyleSheet(QStringLiteral(
        "QListWidget { background: #FFFFFF; border: 1px solid #E2E5EA; border-radius: 8px; padding: 4px; "
        "outline: none; }"
        "QListWidget::item { padding: 8px 10px; border-radius: 6px; color: #101828; }"
        "QListWidget::item:selected { background: #DBE7FE; color: #101828; }"
        "QListWidget::item:hover { background: #EFF4FF; }"));
    layout->addWidget(m_toc);

    m_browser = new QTextBrowser(this);
    m_browser->setObjectName(QStringLiteral("helpBrowser"));
    m_browser->setOpenExternalLinks(true);  // http(s) links open in the default browser
    m_browser->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);  // text and tables wrap to the width
    m_browser->setStyleSheet(QStringLiteral(
        "QTextBrowser { background: #FFFFFF; border: 1px solid #E2E5EA; border-radius: 8px; padding: 6px; }"));
    layout->addWidget(m_browser, 1);
    retranslate();

    // Click or Enter/Space on a section scrolls the page. (currentRowChanged is not used: the list
    // selects row 0 by itself when it gets focus, which would scroll the page away from the top.)
    auto goTo = [this](QListWidgetItem*) {
        const int row = m_toc->currentRow();
        if (row >= 0 && row < int(sizeof(kToc) / sizeof(kToc[0])))
            m_browser->scrollToAnchor(QString::fromLatin1(kToc[row].anchor));
    };
    connect(m_toc, &QListWidget::itemClicked, this, goTo);
    connect(m_toc, &QListWidget::itemActivated, this, goTo);
}

void HelpDialog::retranslate() {
    setWindowTitle(QCoreApplication::translate("HelpDialog", "Справка — Model Shots"));
    for (int i = 0; i < m_toc->count(); ++i)
        m_toc->item(i)->setText(QCoreApplication::translate("HelpDialog", kToc[i].title));
    // Keep the reading position: the two pages have the same sections in the same order.
    QScrollBar* bar = m_browser->verticalScrollBar();
    const double position = bar->maximum() > 0 ? double(bar->value()) / bar->maximum() : 0.0;
    m_browser->setHtml(helpHtml(m_version));
    if (position > 0.0) bar->setValue(qRound(position * bar->maximum()));
}

void HelpDialog::changeEvent(QEvent* event) {
    QDialog::changeEvent(event);
    if (event->type() == QEvent::LanguageChange && m_browser) retranslate();
}

}  // namespace ms
