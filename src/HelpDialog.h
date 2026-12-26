#pragma once

#include <QDialog>

class QListWidget;
class QTextBrowser;

namespace ms {

// Built-in offline help: a non-modal window with a table of contents and the help page of the
// current interface language (":/help/help_ru.html" or ":/help/help_en.html"). The placeholder
// {{VERSION}} in the page is replaced by the version passed to the constructor. An open window
// follows a language switch.
class HelpDialog : public QDialog {
    Q_OBJECT
public:
    explicit HelpDialog(const QString& version, QWidget* parent = nullptr);

    // Help page as HTML with the version inserted (a short fallback text if the resource is missing).
    static QString helpHtml(const QString& version);

    QTextBrowser* browser() const { return m_browser; }

protected:
    void changeEvent(QEvent* event) override;

private:
    void retranslate();

    QString m_version;
    QListWidget* m_toc = nullptr;
    QTextBrowser* m_browser = nullptr;
};

}  // namespace ms
