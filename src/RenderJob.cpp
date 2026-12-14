#include "RenderJob.h"

#include "ModelBounds.h"
#include "ModelFormats.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryFile>
#include <QTimeZone>
#include <QUuid>
#include <QtConcurrent/QtConcurrentRun>

#include <cerrno>
#include <cstring>

#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace ms {
namespace {

constexpr qsizetype kMaxCapturedOutput = 64 * 1024;

bool hasBraces(const QString& s) { return s.contains(u'{') || s.contains(u'}'); }

// Renames `from` to `to` and fails if `to` already exists (never replaces, never falls back
// to copy+delete like QFile::rename does).
bool renameNoClobber(const QString& from, const QString& to, QString* error) {
#ifdef Q_OS_WIN
    // MoveFileExW without MOVEFILE_REPLACE_EXISTING is an atomic no-clobber rename.
    if (MoveFileExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(from).utf16()),
                    reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(to).utf16()), 0))
        return true;
    *error = QStringLiteral("код ошибки Windows %1").arg(GetLastError());
    return false;
#else
    // POSIX: hard-link then unlink; link() fails with EEXIST instead of replacing.
    if (::link(QFile::encodeName(from).constData(), QFile::encodeName(to).constData()) == 0) {
        ::unlink(QFile::encodeName(from).constData());
        return true;
    }
    *error = QString::fromLocal8Bit(std::strerror(errno));
    return false;
#endif
}

PublishOutcome failed(const QString& message) {
    return {ViewResult::Status::Failed, message};
}

// Validates the staged PNG and publishes exactly the validated bytes to `target`.
// Runs in a worker thread: it must not touch any RenderJob state.
PublishOutcome publishStaged(const QString& stagedPath, const QString& target, int resolution,
                             bool approved, const FileStamp& approvedStamp, const QString& tailText,
                             const std::function<void()>& beforePublish,
                             const std::function<void()>& beforeCommit,
                             const std::atomic_bool* cancel) {
    const auto cancelled = [cancel]() { return cancel && cancel->load(); };
    const PublishOutcome cancelledOutcome{ViewResult::Status::Skipped,
                                          QStringLiteral("Отменено пользователем.")};
    // Cancelled before anything is written: the target stays untouched.
    if (cancelled()) return cancelledOutcome;
    QFile staged(stagedPath);
    if (!staged.open(QIODevice::ReadOnly))
        return failed(QStringLiteral("F3D завершился без ошибки, но не создал PNG. %1").arg(tailText));
    const QByteArray bytes = staged.readAll();
    staged.close();

    // Validate exactly the bytes that will be written.
    static const QByteArray kPngSignature("\x89PNG\r\n\x1a\n", 8);
    QBuffer buf;
    buf.setData(bytes);
    buf.open(QIODevice::ReadOnly);
    QImageReader reader(&buf, "png");
    const QImage img = reader.read();
    if (!bytes.startsWith(kPngSignature) || img.isNull())
        return failed(QStringLiteral("F3D создал повреждённый PNG (%1).").arg(reader.errorString()));
    if (img.width() != resolution || img.height() != resolution)
        return failed(QStringLiteral("Неверный размер кадра: %1×%2 вместо %3×%3.")
                          .arg(img.width()).arg(img.height()).arg(resolution));

    const QString shownTarget = QDir::toNativeSeparators(target);
    if (beforePublish) beforePublish();  // test-only hook, empty in production

    if (!approved) {
        // No-clobber publication: write a temp file in the target folder, then rename it
        // without replacing. The rename fails if the target exists, so a file that appeared
        // at any moment (even just before this call) is never overwritten.
        QString partName;
        {
            QTemporaryFile part(QDir(QFileInfo(target).absolutePath())
                                    .filePath(QStringLiteral(".modelshots-XXXXXX.part")));
            part.setAutoRemove(false);
            if (!part.open())
                return failed(QStringLiteral("Не удалось записать файл: %1").arg(part.errorString()));
            partName = part.fileName();
            const bool written = part.write(bytes) == bytes.size() && part.flush();
            const QString writeErr = part.errorString();
            part.close();
            if (!written) {
                QFile::remove(partName);
                return failed(QStringLiteral("Ошибка записи: %1").arg(writeErr));
            }
        }  // temp file object destroyed: no handle is left open before the rename
        // Last chance to cancel: after a successful rename the file is published (Saved).
        if (cancelled()) {
            QFile::remove(partName);
            return cancelledOutcome;
        }
        QString renameErr;
        if (renameNoClobber(partName, target, &renameErr))
            return {ViewResult::Status::Saved, shownTarget};
        QFile::remove(partName);
        if (QFileInfo::exists(target))
            return {ViewResult::Status::Conflict,
                    QStringLiteral("Файл появился во время экспорта и не перезаписан: %1").arg(shownTarget)};
        return failed(QStringLiteral("Не удалось сохранить файл: %1 (%2)").arg(shownTarget, renameErr));
    }

    // Approved overwrite: only if the file is still the one the user confirmed.
    // Note: a microsecond window between this check and the ReplaceFile inside
    // QSaveFile::commit() remains; Windows has no atomic compare-and-replace.
    if (!QFileInfo::exists(target) || RenderJob::stampOf(target) != approvedStamp)
        return {ViewResult::Status::Conflict,
                QStringLiteral("Файл изменился после подтверждения и не перезаписан: %1").arg(shownTarget)};

    QSaveFile out(target);
    out.setDirectWriteFallback(false);  // never write into the old file in place
    if (!out.open(QIODevice::WriteOnly))
        return failed(QStringLiteral("Не удалось записать файл: %1").arg(out.errorString()));
    if (out.write(bytes) != bytes.size()) {
        const QString e = out.errorString();
        out.cancelWriting();
        return failed(QStringLiteral("Ошибка записи: %1").arg(e));
    }
    if (beforeCommit) beforeCommit();  // test-only hook, empty in production
    // Re-check right before publishing: the write above may have taken a while.
    if (!QFileInfo::exists(target) || RenderJob::stampOf(target) != approvedStamp) {
        out.cancelWriting();
        return {ViewResult::Status::Conflict,
                QStringLiteral("Файл изменился во время записи и не перезаписан: %1").arg(shownTarget)};
    }
    // Last chance to cancel: after commit() the new file is published (Saved).
    if (cancelled()) {
        out.cancelWriting();
        return cancelledOutcome;
    }
    if (!out.commit())
        return failed(QStringLiteral("Не удалось сохранить файл: %1").arg(out.errorString()));
    return {ViewResult::Status::Saved, shownTarget};
}

}  // namespace

QString statusText(ViewResult::Status s) {
    switch (s) {
    case ViewResult::Status::Pending: return QStringLiteral("ожидает");
    case ViewResult::Status::Saved: return QStringLiteral("сохранён");
    case ViewResult::Status::Failed: return QStringLiteral("ошибка");
    case ViewResult::Status::Skipped: return QStringLiteral("не выполнен");
    case ViewResult::Status::Conflict: return QStringLiteral("конфликт имён");
    }
    return {};
}

RenderJob::RenderJob(RenderRequest request, QObject* parent)
    : QObject(parent), m_req(std::move(request)) {
    // Only the selected views, always in kAllViews order.
    for (View v : kAllViews) {
        if (!m_req.views.contains(v)) continue;
        ViewResult r;
        r.view = v;
        r.targetPath = targetPath(m_req.modelPath, m_req.outputDir, v);
        m_results.append(r);
    }
    m_cancelFlag = std::make_shared<std::atomic_bool>(false);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &RenderJob::onTimeout);
}

RenderJob::~RenderJob() {
    m_timer.stop();
    // No worker may outlive the job: the bounds reader stops quickly via the flag, a running
    // publication is allowed to finish so a file operation is never abandoned halfway.
    m_cancelFlag->store(true);
    if (m_boundsWatcher) {
        disconnect(m_boundsWatcher, nullptr, this, nullptr);
        m_boundsWatcher->future().waitForFinished();
    }
    if (m_commitWatcher) {
        disconnect(m_commitWatcher, nullptr, this, nullptr);
        m_commitWatcher->future().waitForFinished();
    }
    if (m_process) {
        disconnect(m_process, nullptr, this, nullptr);
        if (m_process->state() != QProcess::NotRunning) {
            m_process->kill();
            m_process->waitForFinished(3000);
        }
    }
    if (m_probe) {
        disconnect(m_probe, nullptr, this, nullptr);
        if (m_probe->state() != QProcess::NotRunning) {
            m_probe->kill();
            m_probe->waitForFinished(3000);
        }
    }
    // m_staging (QTemporaryDir) removes the staging folder with any partial PNG.
}

QString RenderJob::targetPath(const QString& modelPath, const QString& outputDir, View v) {
    const QString base = QFileInfo(modelPath).completeBaseName();
    return QDir(outputDir).absoluteFilePath(base + u'_' + viewName(v) + QStringLiteral(".png"));
}

QStringList RenderJob::targetPaths(const QString& modelPath, const QString& outputDir) {
    return targetPaths(modelPath, outputDir, QList<View>(kAllViews.begin(), kAllViews.end()));
}

QStringList RenderJob::targetPaths(const QString& modelPath, const QString& outputDir,
                                   const QList<View>& views) {
    QStringList out;
    for (View v : views) out << targetPath(modelPath, outputDir, v);
    return out;
}

QStringList RenderJob::existingTargets(const QString& modelPath, const QString& outputDir) {
    return existingTargets(modelPath, outputDir, QList<View>(kAllViews.begin(), kAllViews.end()));
}

QStringList RenderJob::existingTargets(const QString& modelPath, const QString& outputDir,
                                       const QList<View>& views) {
    QStringList out;
    for (const QString& p : targetPaths(modelPath, outputDir, views))
        if (QFileInfo::exists(p)) out << p;
    return out;
}

QString RenderJob::normalizedPath(const QString& path) {
    QString p = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
#ifdef Q_OS_WIN
    p = p.toCaseFolded();
#endif
    return p;
}

FileStamp RenderJob::stampOf(const QString& path) {
    const QFileInfo info(path);  // fresh info object: no cached metadata
    FileStamp s;
    if (!info.exists()) return s;
    s.size = info.size();
    s.lastModified = QDateTime::fromMSecsSinceEpoch(info.lastModified().toMSecsSinceEpoch(), QTimeZone::UTC);
    return s;
}

QHash<QString, FileStamp> RenderJob::stampExisting(const QStringList& paths) {
    QHash<QString, FileStamp> out;
    for (const QString& p : paths)
        if (QFileInfo::exists(p)) out.insert(normalizedPath(p), stampOf(p));
    return out;
}

QString RenderJob::preflight(const RenderRequest& r) {
    if (r.f3dPath.trimmed().isEmpty())
        return QStringLiteral("Не найден f3d.exe. Укажите путь к нему кнопкой «Указать f3d.exe…».");
    if (!QFileInfo(r.f3dPath).isFile())
        return QStringLiteral("Файл F3D не найден: %1").arg(QDir::toNativeSeparators(r.f3dPath));
    const QFileInfo model(r.modelPath);
    if (r.modelPath.isEmpty() || !model.isFile())
        return QStringLiteral("Файл модели не найден: %1").arg(QDir::toNativeSeparators(r.modelPath));
    if (!isSupportedModel(r.modelPath))
        return QStringLiteral("Поддерживаются форматы: STL, OBJ, PLY, GLB, GLTF, 3MF, FBX, DAE, USD/USDZ, STEP.");
    if (r.views.isEmpty())
        return QStringLiteral("Не выбран ни один вид для рендера.");
    for (qsizetype i = 0; i < r.views.size(); ++i)
        for (qsizetype j = i + 1; j < r.views.size(); ++j)
            if (r.views[i] == r.views[j])
                return QStringLiteral("Вид «%1» выбран дважды.").arg(viewTitle(r.views[i]));
    if (!isValidFrame(r.frame))
        return QStringLiteral("Ось «Фронт» должна быть перпендикулярна оси «Верх».");
    const QFileInfo dir(r.outputDir);
    if (r.outputDir.isEmpty() || !dir.isDir())
        return QStringLiteral("Папка для сохранения не найдена: %1")
            .arg(QDir::toNativeSeparators(r.outputDir));
    QTemporaryFile probe(QDir(r.outputDir).filePath(QStringLiteral(".modelshots-probe-XXXXXX")));
    if (!probe.open())
        return QStringLiteral("Нет доступа на запись в папку: %1")
            .arg(QDir::toNativeSeparators(r.outputDir));
    return {};
}

void RenderJob::start() {
    if (m_running) return;
    m_running = true;
    m_cancelled = false;
    m_cancelFlag->store(false);
    m_abortRest = false;

    const QString err = preflight(m_req);
    if (!err.isEmpty()) {
        skipRemaining(0, err);
        for (ViewResult& r : m_results) r.status = ViewResult::Status::Failed;
        QMetaObject::invokeMethod(this, &RenderJob::finish, Qt::QueuedConnection);
        return;
    }

    // F3D expands {templates} in --output, so the staging folder must be brace-free.
    // A per-run QTemporaryDir also gives every run its own unique file names.
    const QStringList candidates{QDir::tempPath() + QStringLiteral("/modelshots-XXXXXX"),
                                 m_req.outputDir + QStringLiteral("/.modelshots-XXXXXX")};
    for (const QString& tmpl : candidates) {
        if (hasBraces(tmpl)) continue;
        auto dir = std::make_unique<QTemporaryDir>(tmpl);
        if (dir->isValid() && !hasBraces(dir->path())) {
            m_staging = std::move(dir);
            break;
        }
    }
    if (!m_staging) {
        skipRemaining(0, QStringLiteral("Не удалось создать временную папку для рендера "
                                         "(путь недоступен или содержит фигурные скобки)."));
        for (ViewResult& r : m_results) r.status = ViewResult::Status::Failed;
        QMetaObject::invokeMethod(this, &RenderJob::finish, Qt::QueuedConnection);
        return;
    }

    emit progress(0, int(m_results.size()), QStringLiteral("Чтение модели…"));
    if (m_cancelled) {
        // A progress handler cancelled the job: do not launch the probe or the bounds reader.
        skipRemaining(0, QStringLiteral("Отменено пользователем."));
        QMetaObject::invokeMethod(this, &RenderJob::finish, Qt::QueuedConnection);
        return;
    }
    if (!hasNativeBoundsReader(m_req.modelPath)) {
        startProbe();
        return;
    }
    m_boundsWatcher = new QFutureWatcher<LoadedBounds>(this);
    connect(m_boundsWatcher, &QFutureWatcher<LoadedBounds>::finished, this,
            &RenderJob::onBoundsReady);
    const QString path = m_req.modelPath;
    const std::shared_ptr<std::atomic_bool> flag = m_cancelFlag;
    m_boundsWatcher->setFuture(QtConcurrent::run([path, flag]() {
        LoadedBounds lb;
        lb.ok = readModelBounds(path, &lb.bounds, &lb.error, flag.get());
        return lb;
    }));
}

void RenderJob::cancel() {
    if (!m_running) return;
    m_cancelled = true;
    m_cancelFlag->store(true);
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->kill();  // onProcessFinished continues the flow
    }
    if (m_probe && m_probe->state() != QProcess::NotRunning) {
        m_probe->kill();  // onProbeFinished continues the flow
    }
    // While bounds are being read, onBoundsReady sees m_cancelled.
}

void RenderJob::startProbe() {
    m_output.clear();
    m_timedOut = false;
    m_probe = new QProcess(this);
    m_probe->setProcessChannelMode(QProcess::MergedChannels);
    m_probe->setProgram(m_req.f3dPath);
    m_probe->setArguments({QStringLiteral("--no-config"), QStringLiteral("--no-render"),
                           QStringLiteral("--verbose=debug"),
                           QFileInfo(m_req.modelPath).absoluteFilePath()});
    m_probeLineBuf.clear();
    m_probeBoundsLine.clear();
    connect(m_probe, &QProcess::readyRead, this,
            [this]() { consumeProbeBytes(m_probe->readAll()); });
    connect(m_probe, &QProcess::finished, this, &RenderJob::onProbeFinished);
    connect(m_probe, &QProcess::errorOccurred, this, &RenderJob::onProbeError);
    m_timer.start(std::max(1, m_req.settings.timeoutSec) * 1000);
    m_probe->start();
}

void RenderJob::consumeProbeBytes(const QByteArray& chunk) {
    // Keep a bounded tail for error messages, whatever else happens.
    m_output += chunk;
    if (m_output.size() > kMaxCapturedOutput) m_output = m_output.right(kMaxCapturedOutput);

    m_probeLineBuf += chunk;
    qsizetype start = 0;
    for (;;) {
        const qsizetype nl = m_probeLineBuf.indexOf('\n', start);
        if (nl < 0) break;
        if (m_probeBoundsLine.isEmpty()) {
            // Decode only whole lines: a UTF-8 sequence is never split across chunks here.
            const QString line = QString::fromUtf8(m_probeLineBuf.mid(start, nl - start));
            if (line.contains(QStringLiteral("Scene bounding box"))) m_probeBoundsLine = line;
        }
        start = nl + 1;
    }
    m_probeLineBuf.remove(0, start);
    // A line without a line break must not grow without limit.
    if (m_probeLineBuf.size() > kMaxCapturedOutput)
        m_probeLineBuf = m_probeLineBuf.right(kMaxCapturedOutput);
}

void RenderJob::flushProbeLine() {
    // The last line of the output may have no trailing line break.
    if (m_probeBoundsLine.isEmpty() && !m_probeLineBuf.isEmpty()) {
        const QString line = QString::fromUtf8(m_probeLineBuf);
        if (line.contains(QStringLiteral("Scene bounding box"))) m_probeBoundsLine = line;
    }
    m_probeLineBuf.clear();
}

void RenderJob::onProbeError(QProcess::ProcessError error) {
    // Only FailedToStart is not followed by finished(); the rest is handled there.
    if (error != QProcess::FailedToStart || !m_probe) return;
    const QString err = m_probe->errorString();
    failAllViews(QStringLiteral("Не удалось запустить f3d.exe: %1").arg(err));
}

void RenderJob::onProbeFinished(int exitCode, QProcess::ExitStatus status) {
    if (!m_probe) return;
    m_timer.stop();
    consumeProbeBytes(m_probe->readAll());
    flushProbeLine();
    if (m_cancelled) {
        cleanupProbe();
        skipRemaining(0, QStringLiteral("Отменено пользователем."));
        finish();
        return;
    }
    if (m_timedOut) {
        failAllViews(QStringLiteral("F3D не ответил за %1 с при чтении модели, процесс остановлен.")
                         .arg(m_req.settings.timeoutSec));
        return;
    }
    if (status == QProcess::CrashExit) {
        failAllViews(QStringLiteral("Модель не читается: F3D аварийно завершился. %1").arg(tailOfOutput()));
        return;
    }
    if (exitCode != 0) {
        failAllViews(QStringLiteral("Модель не читается: %1").arg(tailOfOutput()));
        return;
    }
    LoadedBounds lb;
    lb.ok = parseF3dSceneBounds(m_probeBoundsLine, &lb.bounds);
    if (!lb.ok) {
        failAllViews(QStringLiteral("Модель не читается: не удалось определить размеры. %1")
                         .arg(tailOfOutput()));
        return;
    }
    cleanupProbe();
    continueWithBounds(lb);
}

void RenderJob::failAllViews(const QString& message) {
    cleanupProbe();
    skipRemaining(0, message);
    for (ViewResult& r : m_results) r.status = ViewResult::Status::Failed;
    finish();
}

void RenderJob::cleanupProbe() {
    if (!m_probe) return;
    m_timer.stop();
    disconnect(m_probe, nullptr, this, nullptr);
    if (m_probe->state() != QProcess::NotRunning) {
        m_probe->kill();
        m_probe->waitForFinished(3000);
    }
    m_probe->deleteLater();
    m_probe = nullptr;
}

void RenderJob::onBoundsReady() {
    const LoadedBounds lb = m_boundsWatcher->result();
    continueWithBounds(lb);
}

void RenderJob::continueWithBounds(const LoadedBounds& lb) {
    if (m_cancelled) {
        skipRemaining(0, QStringLiteral("Отменено пользователем."));
        finish();
        return;
    }
    if (!lb.ok) {
        skipRemaining(0, QStringLiteral("Модель не читается: %1").arg(lb.error));
        for (ViewResult& r : m_results) r.status = ViewResult::Status::Failed;
        finish();
        return;
    }
    QList<View> selected;
    for (const ViewResult& r : m_results) selected << r.view;
    m_zoom = sharedZoom(lb.bounds, m_req.frame, selected, m_req.settings.frameFill);
    if (m_zoom <= 0.0) {
        skipRemaining(0, QStringLiteral("Модель имеет нулевой размер."));
        for (ViewResult& r : m_results) r.status = ViewResult::Status::Failed;
        finish();
        return;
    }
    startView(0);
}

void RenderJob::startView(int index) {
    m_index = index;
    const View v = m_results[index].view;
    m_stagingFile = m_staging->filePath(viewName(v) + u'-' +
                                        QUuid::createUuid().toString(QUuid::WithoutBraces) +
                                        QStringLiteral(".png"));
    m_output.clear();
    m_timedOut = false;
    m_viewClosed = false;

    const int total = int(m_results.size());
    emit progress(index, total,
                  QStringLiteral("Рендер %1 из %2: %3…").arg(index + 1).arg(total).arg(viewTitle(v)));
    if (m_cancelled) {
        // A progress handler cancelled the job: do not launch f3d for this view.
        skipRemaining(index, QStringLiteral("Отменено пользователем."));
        finish();
        return;
    }

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    m_process->setProgram(m_req.f3dPath);
    m_process->setArguments(buildRenderArgs(m_req.modelPath, m_stagingFile, m_req.frame, v,
                                            m_zoom, m_req.settings));
    connect(m_process, &QProcess::readyRead, this, [this]() {
        m_output += m_process->readAll();
        if (m_output.size() > kMaxCapturedOutput) m_output = m_output.right(kMaxCapturedOutput);
    });
    connect(m_process, &QProcess::finished, this, &RenderJob::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred, this, &RenderJob::onProcessError);
    m_timer.start(std::max(1, m_req.settings.timeoutSec) * 1000);
    m_process->start();
}

void RenderJob::onProcessError(QProcess::ProcessError error) {
    // Only FailedToStart is not followed by finished(); the rest is handled there.
    if (error != QProcess::FailedToStart || m_viewClosed) return;
    m_abortRest = true;
    m_abortReason = QStringLiteral("Не запускался: f3d.exe не стартует.");
    completeView(ViewResult::Status::Failed,
                 QStringLiteral("Не удалось запустить f3d.exe: %1").arg(m_process->errorString()));
}

void RenderJob::onTimeout() {
    if (m_probe) {
        m_timedOut = true;
        m_probe->kill();  // onProbeFinished reports the timeout
        return;
    }
    if (!m_process || m_viewClosed) return;
    m_timedOut = true;
    m_process->kill();
}

void RenderJob::onProcessFinished(int exitCode, QProcess::ExitStatus status) {
    if (m_viewClosed) return;
    m_timer.stop();
    m_output += m_process->readAll();

    if (m_cancelled) {
        completeView(ViewResult::Status::Skipped, QStringLiteral("Отменено пользователем."));
    } else if (m_timedOut) {
        completeView(ViewResult::Status::Failed,
                     QStringLiteral("F3D не ответил за %1 с, процесс остановлен.")
                         .arg(m_req.settings.timeoutSec));
    } else if (status == QProcess::CrashExit) {
        completeView(ViewResult::Status::Failed,
                     QStringLiteral("F3D аварийно завершился. %1").arg(tailOfOutput()));
    } else if (exitCode != 0) {
        if (m_index == 0 && looksLikeLoadFailure(QString::fromUtf8(m_output))) {
            m_abortRest = true;
            m_abortReason = QStringLiteral("Не запускался: F3D не смог загрузить модель.");
        }
        completeView(ViewResult::Status::Failed,
                     QStringLiteral("F3D завершился с кодом %1. %2").arg(exitCode).arg(tailOfOutput()));
    } else {
        commitView();
    }
}

void RenderJob::commitView() {
    // Validation and publication run in a worker thread so large PNGs / slow disks never
    // block the GUI. A cancel during the commit lets it finish; remaining views are skipped
    // by the continuation in completeView().
    const ViewResult& r = m_results[m_index];
    const QString target = r.targetPath;
    const View view = r.view;
    const QString staged = m_stagingFile;
    const int res = m_req.settings.resolution;
    const QString key = normalizedPath(target);
    const bool approved = m_req.approvedOverwrite.contains(key);
    const FileStamp stamp = m_req.approvedOverwrite.value(key);
    const QString tail = tailOfOutput();
    const std::function<void(View)> hook = m_beforePublishHook;
    const std::function<void(View)> commitHook = m_beforeCommitHook;

    emit progress(m_index, int(m_results.size()), QStringLiteral("Сохранение кадра…"));
    m_commitWatcher = new QFutureWatcher<PublishOutcome>(this);
    connect(m_commitWatcher, &QFutureWatcher<PublishOutcome>::finished, this,
            &RenderJob::onCommitDone);
    const std::shared_ptr<std::atomic_bool> flag = m_cancelFlag;
    m_commitWatcher->setFuture(
        QtConcurrent::run([staged, target, res, approved, stamp, tail, hook, commitHook, view, flag]() {
            return publishStaged(staged, target, res, approved, stamp, tail,
                                 [&hook, view]() { if (hook) hook(view); },
                                 [&commitHook, view]() { if (commitHook) commitHook(view); },
                                 flag.get());
        }));
}

void RenderJob::onCommitDone() {
    QFutureWatcher<PublishOutcome>* w = m_commitWatcher;
    m_commitWatcher = nullptr;
    const PublishOutcome outcome = w->result();
    w->deleteLater();
    completeView(outcome.status, outcome.message);
}

void RenderJob::completeView(ViewResult::Status status, const QString& message) {
    if (m_viewClosed) return;
    m_viewClosed = true;
    m_timer.stop();
    ViewResult& r = m_results[m_index];
    r.status = status;
    r.message = message.trimmed();
    if (!m_stagingFile.isEmpty()) QFile::remove(m_stagingFile);
    cleanupProcess();

    const int next = m_index + 1;
    emit progress(next, int(m_results.size()),
                  QStringLiteral("%1: %2").arg(viewTitle(r.view), statusText(status)));
    // Continue from the event loop so we never start a process inside another's signal.
    QMetaObject::invokeMethod(this, [this, next]() {
        if (m_cancelled) {
            skipRemaining(next, QStringLiteral("Отменено пользователем."));
            finish();
        } else if (m_abortRest) {
            skipRemaining(next, m_abortReason);
            finish();
        } else if (next < m_results.size()) {
            startView(next);
        } else {
            finish();
        }
    }, Qt::QueuedConnection);
}

void RenderJob::skipRemaining(int fromIndex, const QString& reason) {
    for (int i = fromIndex; i < m_results.size(); ++i) {
        if (m_results[i].status == ViewResult::Status::Pending) {
            m_results[i].status = ViewResult::Status::Skipped;
            m_results[i].message = reason;
        }
    }
}

void RenderJob::finish() {
    if (!m_running) return;
    m_running = false;
    m_timer.stop();
    cleanupProcess();
    cleanupProbe();
    m_staging.reset();
    bool all = !m_results.isEmpty();
    for (const ViewResult& r : m_results) all = all && r.status == ViewResult::Status::Saved;
    emit progress(int(m_results.size()), int(m_results.size()),
                  all ? QStringLiteral("Готово: сохранены все кадры.")
                      : QStringLiteral("Завершено с ошибками."));
    emit finished(all);
}

void RenderJob::cleanupProcess() {
    if (!m_process) return;
    disconnect(m_process, nullptr, this, nullptr);
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(3000);
    }
    m_process->deleteLater();
    m_process = nullptr;
}

QString RenderJob::tailOfOutput() const {
    const QStringList lines =
        QString::fromUtf8(m_output).split(QRegularExpression(QStringLiteral("[\r\n]+")),
                                          Qt::SkipEmptyParts);
    QString tail = lines.mid(std::max<qsizetype>(0, lines.size() - 4)).join(u' ');
    if (tail.size() > 600) tail = QStringLiteral("…") + tail.right(600);
    return tail;
}

bool RenderJob::looksLikeLoadFailure(const QString& output) {
    return output.contains(QStringLiteral("could not be loaded"), Qt::CaseInsensitive) ||
           output.contains(QStringLiteral("No files loaded"), Qt::CaseInsensitive) ||
           output.contains(QStringLiteral("does not exist"), Qt::CaseInsensitive);
}

}  // namespace ms
