#pragma once

#include <QDialog>

class QListWidget;
class QTextBrowser;

namespace ms {

// Built-in offline help: a non-modal window with a table of contents and the Russian help page
// from the Qt resource ":/help/help_ru.html". The placeholder {{VERSION}} in the page is replaced
// by the version passed to the constructor.
class HelpDialog : public QDialog {
    Q_OBJECT
public:
    explicit HelpDialog(const QString& version, QWidget* parent = nullptr);

    // Help page as HTML with the version inserted (a short fallback text if the resource is missing).
    static QString helpHtml(const QString& version);

    QTextBrowser* browser() const { return m_browser; }

private:
    QListWidget* m_toc = nullptr;
    QTextBrowser* m_browser = nullptr;
};

}  // namespace ms
