#pragma once

#include "Language.h"
#include "LazyText.h"
#include "RenderJob.h"
#include "ViewPresets.h"

#include <QFileSystemWatcher>
#include <QMainWindow>
#include <QPixmap>
#include <QPointer>
#include <QTimer>

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class QAction;
class QActionGroup;
class QHBoxLayout;
class QCheckBox;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QMenu;
class QMimeData;
class QPlainTextEdit;
class QProcess;
class QProgressBar;
class QPushButton;
class QRadioButton;
class QSettings;
class QSplitter;
class QTemporaryDir;
class QToolButton;
class QVBoxLayout;

namespace ms {

class HelpBadge;
class HelpDialog;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    using OverwriteConfirmer = std::function<bool(const QStringList& existing)>;
    using ReportPresenter = std::function<void(const QList<ViewResult>&, bool allSaved)>;

    MainWindow(QSettings* settings, const RenderSettings& rs, QWidget* parent = nullptr);
    ~MainWindow() override;

    // Returns false (and shows a status message) if the file is not a single local file of a supported format (STL, OBJ, PLY, GLB, GLTF, 3MF, FBX, DAE, STEP).
    bool loadModel(const QString& path);

    // Reads a camera statefile written by the F3D viewer (Ctrl+Shift+S) and makes it the
    // front view ("preview mode"). Returns false (and shows the error) on failure.
    bool applyStatefile(const QString& path);
    // File the current viewer generation writes to; empty before the first generation, after a
    // model change, or when no brace-free folder could be prepared.
    QString statefilePath() const;
    // Starts a new viewer generation (new statefile name, bound to the current model). The
    // viewer button calls it before launching F3D; older generations are ignored.
    void beginViewerGeneration();

    void setF3dPath(const QString& path);
    void setOutputDir(const QString& dir);
    QString modelPath() const { return m_modelPath; }
    QString outputDir() const { return m_outputDir; }
    QString f3dPath() const { return m_f3dPath; }
    bool isRendering() const { return !m_job.isNull(); }

    void setOverwriteConfirmer(OverwriteConfirmer c) { m_confirmer = std::move(c); }
    void setReportPresenter(ReportPresenter p) { m_presenter = std::move(p); }
    // Asks "reset all settings?"; replaced in tests so that no modal dialog opens.
    using ResetConfirmer = std::function<bool()>;
    void setResetConfirmer(ResetConfirmer c) { m_resetConfirmer = std::move(c); }

    // Recent models (newest first, at most kMaxRecent), read from QSettings "recent/models".
    static constexpr int kMaxRecent = 8;
    QStringList recentModels() const;

    // Text of the "About" dialog (name, version, F3D version, Qt version, licences).
    QString aboutText() const;
    // The same text as rich text with clickable links (used by the "About" dialog).
    QString aboutHtml() const;

signals:
    void renderFinished(bool allSaved);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    struct Thumb {
        QLabel* label = nullptr;
        QPixmap source;   // decoded image (reduced), empty for placeholders
        QString path;     // saved PNG, opened on click
        std::optional<ViewResult> result;  // what the tile shows; empty before a render
    };

    // Language support. `apply` sets translated texts: it runs now and again after every
    // language switch. Texts that depend on the program state are redone in retranslateUi().
    void translated(std::function<void()> apply);
    void retranslateUi();
    void chooseLanguage(Language language);
    void checkCurrentLanguageAction();
    // A "?" badge whose tooltip is the tr() source `help` (marked with QT_TR_NOOP by the caller).
    HelpBadge* makeBadge(const char* help, QWidget* parent);

    void buildUi();
    // `title` and `help` are tr() sources; `help` (rich text) adds a "?" badge next to the title.
    QFrame* makeCard(QWidget* parent, const QString& number, const char* title,
                     QVBoxLayout** body, const char* help = nullptr);
    void saveUiState();
    void setStatus(const QString& text);
    void setRunning(bool running);
    void updateControls();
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
    void showVersion(const LazyText& text);
    void showModelTexts();
    void showSiblingTexts();
    void showViewCount();
    void showLogToggle();

    // Menu bar, recent models, sibling colour-file hint.
    void buildMenus();
    void rebuildRecentMenu();
    void addRecent(const QString& path);
    void openRecent(const QString& path);
    void clearRecent();
    void updateSiblingHint();
    void openOutputFolder();
    void showHelp();
    void resetSettings();
    static QString singleModelFromMime(const QMimeData* mime);

    // Front-view source
    bool previewMode() const;
    bool resolveFrame(Frame* out, QString* error) const;
    bool deriveFrame(const Vec3& pos, const Vec3& focal, const Vec3& up, Frame* out) const;
    void onSnapToggled();
    void setFrameStatus(const LazyText& text, const char* tone);
    void clearPreviewFrame();
    void initStateDir();
    void onStateFsChange();
    void endViewerGeneration();

    // View selection
    QList<View> selectedViews() const;
    void onViewSelectionChanged();

    // Thumbnails
    void resetThumbs();
    void setThumbPlaceholder(int index, const QString& text, const char* state, const QString& tip);
    void showThumbResult(int index, const ViewResult& r);
    void showThumbTexts(int index);
    void refreshThumb(int index);

    QSettings* m_settings;
    RenderSettings m_rs;
    QString m_modelPath;
    QString m_outputDir;
    QString m_f3dPath;
    Orientation m_orientation;
    bool m_busy = false;

    // Preview camera (raw values are kept so that toggling "snap" can re-derive the frame).
    bool m_haveRaw = false;
    Vec3 m_rawPos, m_rawFocal, m_rawUp;
    bool m_havePreview = false;
    Frame m_previewFrame;
    std::unique_ptr<QTemporaryDir> m_stateTemp;
    QString m_stateDirPath;
    bool m_stateDirOwned = false;  // fallback folder (not a QTemporaryDir): removed on exit
    QString m_genFile;             // current viewer generation's statefile
    QString m_genModel;            // model the current viewer was launched for
    QFileSystemWatcher m_watcher;
    QTimer m_stateTimer;

    QSplitter* m_splitter = nullptr;
    bool m_splitterRestored = false;
    QFrame* m_dropZone = nullptr;
    QLabel* m_modelLabel = nullptr;
    QLabel* m_modelInfoLabel = nullptr;
    QLabel* m_modelHintLabel = nullptr;  // amber warning (e.g. single-material OBJ), hidden when empty
    QWidget* m_siblingBox = nullptr;     // "a coloured file lies next to this OBJ" hint + button
    QLabel* m_siblingLabel = nullptr;
    QPushButton* m_siblingButton = nullptr;
    QString m_siblingPath;
    QPushButton* m_openButton = nullptr;
    QRadioButton* m_axisRadio = nullptr;
    QRadioButton* m_previewRadio = nullptr;
    QComboBox* m_upCombo = nullptr;
    QComboBox* m_frontCombo = nullptr;
    QCheckBox* m_snapCheck = nullptr;
    QLabel* m_frameStatusLabel = nullptr;
    QPushButton* m_viewButton = nullptr;
    std::array<QCheckBox*, 6> m_viewChecks{};
    QLabel* m_viewCountLabel = nullptr;
    std::array<Thumb, 6> m_thumbs;
    QLineEdit* m_f3dPathEdit = nullptr;
    QPushButton* m_f3dBrowseButton = nullptr;
    QLabel* m_f3dVersionLabel = nullptr;
    QLineEdit* m_outputDirEdit = nullptr;
    QPushButton* m_outputBrowseButton = nullptr;
    QPushButton* m_saveButton = nullptr;
    QPushButton* m_cancelButton = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QToolButton* m_logToggle = nullptr;
    QPlainTextEdit* m_logView = nullptr;

    // Menu actions (enabled state mirrors the matching buttons, see updateControls()).
    QAction* m_actOpen = nullptr;
    QAction* m_actChooseDir = nullptr;
    QAction* m_actSave = nullptr;
    QAction* m_actOpenDir = nullptr;
    QAction* m_actView = nullptr;
    QAction* m_actLog = nullptr;
    QAction* m_actF3d = nullptr;
    QAction* m_actReset = nullptr;
    QAction* m_actClearRecent = nullptr;
    QMenu* m_recentMenu = nullptr;
    ResetConfirmer m_resetConfirmer;
    QPointer<HelpDialog> m_helpDialog;  // built-in help, at most one window

    // State behind the translated texts.
    std::vector<std::function<void()>> m_retranslators;
    LazyText m_modelInfoText;   // second line under the model name
    LazyText m_modelHintText;   // OBJ material warning
    LazyText m_frameText;       // front-view status line
    LazyText m_versionText;     // F3D version line
    QMenu* m_langMenu = nullptr;
    QActionGroup* m_langGroup = nullptr;

    QPointer<RenderJob> m_job;
    QPointer<QProcess> m_versionProcess;
    OverwriteConfirmer m_confirmer;
    ReportPresenter m_presenter;
};

}  // namespace ms
