#include "HelpDialog.h"

#include <QFile>
#include <QHBoxLayout>
#include <QListWidget>
#include <QTextBrowser>

namespace ms {
namespace {

struct TocEntry {
    const char16_t* title;
    const char* anchor;
};

// Titles and anchors of the sections in help_ru.html (<a name="..."> tags).
const TocEntry kToc[] = {
    {u"Быстрый старт", "quick"},
    {u"Ракурс", "angle"},
    {u"Виды", "views"},
    {u"Цвета и форматы", "colors"},
    {u"Сохранение файлов", "saving"},
    {u"Меню и горячие клавиши", "menu"},
    {u"Настройки", "settings"},
    {u"Решение проблем", "trouble"},
    {u"О программе", "about"},
};

}  // namespace

QString HelpDialog::helpHtml(const QString& version) {
    QFile f(QStringLiteral(":/help/help_ru.html"));
    QString html;
    if (f.open(QIODevice::ReadOnly)) html = QString::fromUtf8(f.readAll());
    if (html.isEmpty())
        html = QStringLiteral("<h1>Model Shots</h1><p>Справка недоступна: не найден встроенный файл справки. "
                              "Версия {{VERSION}}. Разработчик: centerAI.eu</p>");
    return html.replace(QStringLiteral("{{VERSION}}"), version.isEmpty() ? QStringLiteral("—") : version);
}

HelpDialog::HelpDialog(const QString& version, QWidget* parent) : QDialog(parent) {
    setObjectName(QStringLiteral("helpDialog"));
    setWindowTitle(QStringLiteral("Справка — Model Shots"));
    setModal(false);
    setAttribute(Qt::WA_DeleteOnClose);
    resize(900, 700);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(12);

    m_toc = new QListWidget(this);
    m_toc->setObjectName(QStringLiteral("helpToc"));
    m_toc->setFixedWidth(210);
    for (const TocEntry& e : kToc) m_toc->addItem(QString::fromUtf16(e.title));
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
    m_browser->setHtml(helpHtml(version));
    layout->addWidget(m_browser, 1);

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

}  // namespace ms
