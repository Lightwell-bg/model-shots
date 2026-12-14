#pragma once

// Asynchronous pipeline that renders the three product views with f3d.exe.
//
// Flow: start() -> read model bounds in a worker thread -> shared zoom -> for each view:
//   QProcess f3d (no shell, argv list) writes into a brace-free staging dir with a
//   unique per-run file name -> exit code, then (in a worker thread) PNG / size check and
//   publication: a not-approved target is published with a no-clobber rename of a temp file,
//   an approved one is replaced via QSaveFile only if its size+mtime still match the stamp
//   taken at confirmation. A failed or cancelled view never touches an existing target file.

#include "ViewPresets.h"

#include <QDateTime>
#include <QFutureWatcher>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTimer>

#include <atomic>
#include <functional>
#include <memory>

namespace ms {

struct ViewResult {
    enum class Status { Pending, Saved, Failed, Skipped, Conflict };
    View view = View::Front;
    Status status = Status::Pending;
    QString targetPath;
    QString message;   // Russian, user-facing reason or details
};

// Identity of a file the user approved for overwriting: size + modification time (UTC, ms).
struct FileStamp {
    qint64 size = -1;
    QDateTime lastModified;
    bool operator==(const FileStamp& o) const {
        return size == o.size && lastModified == o.lastModified;
    }
    bool operator!=(const FileStamp& o) const { return !(*this == o); }
};

struct RenderRequest {
    QString f3dPath;
    QString modelPath;
    QString outputDir;
    Orientation orientation;
    RenderSettings settings;
    // Targets that existed when the user confirmed overwriting, keyed by
    // RenderJob::normalizedPath, with the stamp they had at that moment. A target is only
    // replaced while it still has this stamp; any other existing target is a conflict.
    QHash<QString, FileStamp> approvedOverwrite;
};

struct LoadedBounds {
    bool ok = false;
    Bounds bounds;
    QString error;
};

// Outcome of validating and publishing one staged PNG (computed in a worker thread).
struct PublishOutcome {
    ViewResult::Status status = ViewResult::Status::Failed;
    QString message;
};

class RenderJob : public QObject {
    Q_OBJECT
public:
    explicit RenderJob(RenderRequest request, QObject* parent = nullptr);
    ~RenderJob() override;

    // "<dir>/<model base name>_<view>.png" in the order front, side, angle.
    static QStringList targetPaths(const QString& modelPath, const QString& outputDir);
    static QString targetPath(const QString& modelPath, const QString& outputDir, View v);
    // Targets that already exist (used for the overwrite confirmation).
    static QStringList existingTargets(const QString& modelPath, const QString& outputDir);
    // Absolute, cleaned and (on Windows) case-folded path for set comparisons.
    static QString normalizedPath(const QString& path);
    // Size + mtime of a file (size -1 and null time when it does not exist).
    static FileStamp stampOf(const QString& path);
    // Stamps of the given existing files, keyed by normalizedPath.
    static QHash<QString, FileStamp> stampExisting(const QStringList& paths);
    // Synchronous cheap checks before start(): f3d.exe present, model readable,
    // supported extension, output dir exists and is writable. Empty string = OK.
    static QString preflight(const RenderRequest& request);

    void start();
    void cancel();
    bool isRunning() const { return m_running; }
    const QList<ViewResult>& results() const { return m_results; }
    double zoom() const { return m_zoom; }
    // Test-only: called in the worker thread right before a validated PNG is published.
    void setBeforePublishHook(std::function<void(View)> hook) { m_beforePublishHook = std::move(hook); }

signals:
    // done = finished views (any outcome), total = 3; status = short Russian text.
    void progress(int done, int total, const QString& status);
    void finished(bool allSaved);

private:
    void onBoundsReady();
    void startView(int index);
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);
    void onProcessError(QProcess::ProcessError error);
    void onTimeout();
    void completeView(ViewResult::Status status, const QString& message);
    void commitView();
    void onCommitDone();
    void skipRemaining(int fromIndex, const QString& reason);
    void finish();
    void cleanupProcess();
    QString tailOfOutput() const;
    static bool looksLikeLoadFailure(const QString& output);

    RenderRequest m_req;
    QList<ViewResult> m_results;
    std::unique_ptr<QTemporaryDir> m_staging;
    QString m_stagingFile;
    QFutureWatcher<LoadedBounds>* m_boundsWatcher = nullptr;
    QFutureWatcher<PublishOutcome>* m_commitWatcher = nullptr;
    std::shared_ptr<std::atomic_bool> m_cancelFlag;  // shared with the bounds worker
    std::function<void(View)> m_beforePublishHook;
    QProcess* m_process = nullptr;
    QTimer m_timer;
    QByteArray m_output;
    double m_zoom = 0.0;
    int m_index = -1;
    bool m_running = false;
    bool m_cancelled = false;
    bool m_timedOut = false;
    bool m_viewClosed = false;
    bool m_abortRest = false;
    QString m_abortReason;
};

QString statusText(ViewResult::Status s);

}  // namespace ms
