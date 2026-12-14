#pragma once

#include "RenderJob.h"
#include "ViewPresets.h"

#include <QMainWindow>
#include <QPointer>

#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QMimeData;
class QPlainTextEdit;
class QProcess;
class QProgressBar;
class QPushButton;
class QSettings;

namespace ms {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    using OverwriteConfirmer = std::function<bool(const QStringList& existing)>;
    using ReportPresenter = std::function<void(const QList<ViewResult>&, bool allSaved)>;

    MainWindow(QSettings* settings, const RenderSettings& rs, QWidget* parent = nullptr);
    ~MainWindow() override;

    // Returns false (and shows a status message) if the file is not a single local STL/OBJ.
    bool loadModel(const QString& path);

    void setF3dPath(const QString& path);
    void setOutputDir(const QString& dir);
    QString modelPath() const { return m_modelPath; }
    QString outputDir() const { return m_outputDir; }
    QString f3dPath() const { return m_f3dPath; }
    bool isRendering() const { return !m_job.isNull(); }

    void setOverwriteConfirmer(OverwriteConfirmer c) { m_confirmer = std::move(c); }
    void setReportPresenter(ReportPresenter p) { m_presenter = std::move(p); }

signals:
    void renderFinished(bool allSaved);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    void buildUi();
    void setStatus(const QString& text);
    void setRunning(bool running);
    void fillFrontCombo(Axis preferred);
    void applyOrientation(const Orientation& o);
    void onUpChanged();
    void onFrontChanged();
    void saveOrientation();
    void chooseModel();
    void chooseF3d();
    void chooseOutputDir();
    void openViewer();
    void startRender();
    void onJobFinished(RenderJob* job, bool allSaved);
    void refreshF3dVersion();
    void showVersion(const QString& text);
    static QString singleModelFromMime(const QMimeData* mime);

    QSettings* m_settings;
    RenderSettings m_rs;
    QString m_modelPath;
    QString m_outputDir;
    QString m_f3dPath;
    Orientation m_orientation;

    QLabel* m_modelLabel = nullptr;
    QPushButton* m_openButton = nullptr;
    QComboBox* m_upCombo = nullptr;
    QComboBox* m_frontCombo = nullptr;
    QPushButton* m_viewButton = nullptr;
    QLineEdit* m_f3dPathEdit = nullptr;
    QPushButton* m_f3dBrowseButton = nullptr;
    QLabel* m_f3dVersionLabel = nullptr;
    QLineEdit* m_outputDirEdit = nullptr;
    QPushButton* m_outputBrowseButton = nullptr;
    QPushButton* m_saveButton = nullptr;
    QPushButton* m_cancelButton = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPlainTextEdit* m_logView = nullptr;

    QPointer<RenderJob> m_job;
    QPointer<QProcess> m_versionProcess;
    OverwriteConfirmer m_confirmer;
    ReportPresenter m_presenter;
};

}  // namespace ms
