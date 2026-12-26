#pragma once

// Asynchronous pipeline that renders the selected product views with f3d.exe.
//
// Flow: start() -> read model bounds (STL/OBJ in a worker thread, other formats from the
//   output of an `f3d --no-render --verbose=debug` probe process) -> shared zoom -> for each view:
//   QProcess f3d (no shell, argv list) writes into a brace-free staging dir with a
//   unique per-run file name -> exit code, then (in a worker thread) PNG / size check and
//   publication: a not-approved target is published with a no-clobber rename of a temp file,
//   an approved one is replaced via QSaveFile only if its size+mtime still match the stamp
//   taken at confirmation. A failed or cancelled view never touches an existing target file.

#include "LazyText.h"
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
    QString message;   // user-facing reason or details, in the language of the run
    LazyText messageText;  // the same, translated on demand (may be empty)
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
    Frame frame;
    QList<View> views;   // selected views (non-empty, no duplicates); rendered in kAllViews order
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
    LazyText errorText;
};

// Outcome of validating and publishing one staged PNG (computed in a worker thread).
struct PublishOutcome {
    ViewResult::Status status = ViewResult::Status::Failed;
    LazyText text;
};

class RenderJob : public QObject {
    Q_OBJECT
public:
    explicit RenderJob(RenderRequest request, QObject* parent = nullptr);
    ~RenderJob() override;

    // "<dir>/<model base name>_<view>.png" in kAllViews order (all six views).
    static QStringList targetPaths(const QString& modelPath, const QString& outputDir);
    // Same for the given views only (kept in the order passed).
    static QStringList targetPaths(const QString& modelPath, const QString& outputDir,
                                   const QList<View>& views);
    static QString targetPath(const QString& modelPath, const QString& outputDir, View v);
    // Targets that already exist (used for the overwrite confirmation).
    static QStringList existingTargets(const QString& modelPath, const QString& outputDir);
    static QStringList existingTargets(const QString& modelPath, const QString& outputDir,
                                       const QList<View>& views);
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
    // Test-only: called in the worker thread after an approved overwrite was written to the
    // QSaveFile temp file, right before the final stamp re-check and commit().
    void setBeforeCommitHook(std::function<void(View)> hook) { m_beforeCommitHook = std::move(hook); }

signals:
    // done = finished views (any outcome), total = number of selected views; status = short text.
    void progress(int done, int total, const QString& status);
    void finished(bool allSaved);

private:
    void onBoundsReady();
    void continueWithBounds(const LoadedBounds& lb);
    // Bounds of formats the app cannot read itself: `f3d --no-render --verbose=debug` probe.
    void startProbe();
    void onProbeFinished(int exitCode, QProcess::ExitStatus status);
    void onProbeError(QProcess::ProcessError error);
    void failAllViews(const LazyText& message);
    void cleanupProbe();
    // Incremental probe output handling: lines are split on '\n' in bytes before decoding,
    // the first "Scene bounding box" line is captured, only a bounded tail is kept for errors.
    void consumeProbeBytes(const QByteArray& chunk);
    void flushProbeLine();
    void startView(int index);
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);
    void onProcessError(QProcess::ProcessError error);
    void onTimeout();
    void completeView(ViewResult::Status status, const LazyText& message);
    void commitView();
    void onCommitDone();
    void skipRemaining(int fromIndex, const LazyText& reason);
    void finish();
    void cleanupProcess();
    static LazyText preflightText(const RenderRequest& request);  // empty = OK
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
    std::function<void(View)> m_beforeCommitHook;
    QProcess* m_process = nullptr;
    QProcess* m_probe = nullptr;   // bounds probe (non-native formats), killed on cancel/timeout
    QTimer m_timer;
    QByteArray m_output;           // bounded tail of the process output (error messages only)
    QByteArray m_probeLineBuf;     // incomplete trailing line of the probe output
    QString m_probeBoundsLine;     // first "Scene bounding box" line of the probe output
    double m_zoom = 0.0;
    int m_index = -1;
    bool m_running = false;
    bool m_cancelled = false;
    bool m_timedOut = false;
    bool m_viewClosed = false;
    bool m_abortRest = false;
    LazyText m_abortReason;
};

QString statusText(ViewResult::Status s);

}  // namespace ms
