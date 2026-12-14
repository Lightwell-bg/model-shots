#include "MainWindow.h"

#include "F3dLocator.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QTime>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

namespace ms {
namespace {

bool isModelSuffix(const QString& path) {
    const QString s = QFileInfo(path).suffix().toLower();
    return s == QStringLiteral("stl") || s == QStringLiteral("obj");
}

QString upLabel(Axis a) {
    if (a == Axis::PosZ) return QStringLiteral("+Z (CAD, Fusion)");
    if (a == Axis::PosY) return QStringLiteral("+Y");
    return axisLabel(a);
}

QString viewLine(const ViewResult& r) {
    const QString name = viewName(r.view);
    if (r.status == ViewResult::Status::Saved)
        return QStringLiteral("✔ %1 — %2").arg(name, r.targetPath.isEmpty() ? r.message
                                                                              : QDir::toNativeSeparators(r.targetPath));
    const QString reason = r.message.isEmpty() ? statusText(r.status) : r.message;
    return QStringLiteral("✘ %1 — %2").arg(name, reason);
}

}  // namespace

MainWindow::MainWindow(QSettings* settings, const RenderSettings& rs, QWidget* parent)
    : QMainWindow(parent), m_settings(settings), m_rs(rs) {
    setWindowTitle(QStringLiteral("Model Shots"));
    setAcceptDrops(true);
    resize(760, 640);
    buildUi();

    m_confirmer = [this](const QStringList& existing) {
        QStringList shown;
        for (const QString& p : existing) shown << QDir::toNativeSeparators(p);
        QMessageBox box(QMessageBox::Question, QStringLiteral("Файлы уже существуют"),
                        QStringLiteral("В папке уже есть файлы:\n\n%1\n\nПерезаписать их?")
                            .arg(shown.join(u'\n')),
                        QMessageBox::NoButton, this);
        QPushButton* yes = box.addButton(QStringLiteral("Перезаписать"), QMessageBox::AcceptRole);
        box.addButton(QStringLiteral("Отмена"), QMessageBox::RejectRole);
        box.exec();
        return box.clickedButton() == yes;
    };
    m_presenter = [this](const QList<ViewResult>& results, bool allSaved) {
        QStringList lines;
        for (const ViewResult& r : results) lines << viewLine(r);
        const QString text = lines.join(u'\n');
        if (allSaved)
            QMessageBox::information(this, QStringLiteral("Готово"), text);
        else
            QMessageBox::warning(this, QStringLiteral("Рендер завершён с ошибками"), text);
    };

    // Restore the last output folder and the f3d location.
    if (m_settings) {
        const QString dir = m_settings->value(QStringLiteral("output/dir")).toString();
        if (!dir.isEmpty() && QFileInfo(dir).isDir()) setOutputDir(dir);
    }
    const QString saved = m_settings ? m_settings->value(QStringLiteral("f3d/path")).toString() : QString();
    setF3dPath(locateF3d(saved, QCoreApplication::applicationDirPath()));
    setRunning(false);
    setStatus(QStringLiteral("Откройте модель или перетащите файл STL/OBJ в окно."));
}

MainWindow::~MainWindow() {
    if (m_versionProcess) {
        disconnect(m_versionProcess, nullptr, this, nullptr);
        if (m_versionProcess->state() != QProcess::NotRunning) {
            m_versionProcess->kill();
            m_versionProcess->waitForFinished(2000);
        }
    }
}

void MainWindow::buildUi() {
    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);

    // Model
    auto* modelBox = new QGroupBox(QStringLiteral("Модель"), central);
    auto* modelLayout = new QVBoxLayout(modelBox);
    auto* modelRow = new QHBoxLayout;
    m_modelLabel = new QLabel(QStringLiteral("Модель не выбрана"), modelBox);
    m_modelLabel->setObjectName(QStringLiteral("modelLabel"));
    m_modelLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_openButton = new QPushButton(QStringLiteral("Открыть модель…"), modelBox);
    m_openButton->setObjectName(QStringLiteral("openButton"));
    modelRow->addWidget(m_modelLabel, 1);
    modelRow->addWidget(m_openButton);
    modelLayout->addLayout(modelRow);

    auto* form = new QFormLayout;
    m_upCombo = new QComboBox(modelBox);
    m_upCombo->setObjectName(QStringLiteral("upCombo"));
    for (Axis a : allowedUps()) m_upCombo->addItem(upLabel(a), int(a));
    m_frontCombo = new QComboBox(modelBox);
    m_frontCombo->setObjectName(QStringLiteral("frontCombo"));
    form->addRow(QStringLiteral("Верх модели"), m_upCombo);
    form->addRow(QStringLiteral("Фронт смотрит в"), m_frontCombo);
    modelLayout->addLayout(form);

    m_viewButton = new QPushButton(QStringLiteral("Открыть 3D-просмотр"), modelBox);
    m_viewButton->setObjectName(QStringLiteral("viewButton"));
    modelLayout->addWidget(m_viewButton);
    root->addWidget(modelBox);

    // F3D
    auto* f3dBox = new QGroupBox(QStringLiteral("F3D"), central);
    auto* f3dLayout = new QVBoxLayout(f3dBox);
    auto* f3dRow = new QHBoxLayout;
    m_f3dPathEdit = new QLineEdit(f3dBox);
    m_f3dPathEdit->setObjectName(QStringLiteral("f3dPathEdit"));
    m_f3dPathEdit->setReadOnly(true);
    m_f3dBrowseButton = new QPushButton(QStringLiteral("Указать f3d.exe…"), f3dBox);
    m_f3dBrowseButton->setObjectName(QStringLiteral("f3dBrowseButton"));
    f3dRow->addWidget(m_f3dPathEdit, 1);
    f3dRow->addWidget(m_f3dBrowseButton);
    f3dLayout->addLayout(f3dRow);
    m_f3dVersionLabel = new QLabel(f3dBox);
    m_f3dVersionLabel->setObjectName(QStringLiteral("f3dVersionLabel"));
    f3dLayout->addWidget(m_f3dVersionLabel);
    root->addWidget(f3dBox);

    // Output
    auto* outBox = new QGroupBox(QStringLiteral("Папка для кадров"), central);
    auto* outRow = new QHBoxLayout(outBox);
    m_outputDirEdit = new QLineEdit(outBox);
    m_outputDirEdit->setObjectName(QStringLiteral("outputDirEdit"));
    m_outputDirEdit->setReadOnly(true);
    m_outputBrowseButton = new QPushButton(QStringLiteral("Выбрать папку…"), outBox);
    m_outputBrowseButton->setObjectName(QStringLiteral("outputBrowseButton"));
    outRow->addWidget(m_outputDirEdit, 1);
    outRow->addWidget(m_outputBrowseButton);
    root->addWidget(outBox);

    // Actions
    auto* actions = new QHBoxLayout;
    m_saveButton = new QPushButton(QStringLiteral("Сохранить рендеры"), central);
    m_saveButton->setObjectName(QStringLiteral("saveButton"));
    m_cancelButton = new QPushButton(QStringLiteral("Отменить"), central);
    m_cancelButton->setObjectName(QStringLiteral("cancelButton"));
    actions->addWidget(m_saveButton, 1);
    actions->addWidget(m_cancelButton);
    root->addLayout(actions);

    m_progressBar = new QProgressBar(central);
    m_progressBar->setObjectName(QStringLiteral("progressBar"));
    m_progressBar->setRange(0, 3);
    m_progressBar->setValue(0);
    root->addWidget(m_progressBar);

    m_statusLabel = new QLabel(central);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    m_statusLabel->setWordWrap(true);
    root->addWidget(m_statusLabel);

    m_logView = new QPlainTextEdit(central);
    m_logView->setObjectName(QStringLiteral("logView"));
    m_logView->setReadOnly(true);
    root->addWidget(m_logView, 1);

    setCentralWidget(central);

    m_orientation = defaultOrientation(QStringLiteral("stl"));
    applyOrientation(m_orientation);

    connect(m_openButton, &QPushButton::clicked, this, &MainWindow::chooseModel);
    connect(m_f3dBrowseButton, &QPushButton::clicked, this, &MainWindow::chooseF3d);
    connect(m_outputBrowseButton, &QPushButton::clicked, this, &MainWindow::chooseOutputDir);
    connect(m_viewButton, &QPushButton::clicked, this, &MainWindow::openViewer);
    connect(m_saveButton, &QPushButton::clicked, this, &MainWindow::startRender);
    connect(m_cancelButton, &QPushButton::clicked, this, [this]() {
        if (m_job) m_job->cancel();
    });
    connect(m_upCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onUpChanged);
    connect(m_frontCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onFrontChanged);
}

void MainWindow::setStatus(const QString& text) { m_statusLabel->setText(text); }

void MainWindow::setRunning(bool running) {
    for (QWidget* w : std::initializer_list<QWidget*>{m_openButton, m_upCombo, m_frontCombo, m_viewButton,
                                                      m_f3dBrowseButton, m_outputBrowseButton,
                                                      m_saveButton})
        w->setEnabled(!running);
    m_cancelButton->setEnabled(running);
}

void MainWindow::fillFrontCombo(Axis preferred) {
    const QSignalBlocker block(m_frontCombo);
    m_frontCombo->clear();
    int select = 0;
    const QList<Axis> fronts = allowedFronts(m_orientation.up);
    for (int i = 0; i < fronts.size(); ++i) {
        m_frontCombo->addItem(axisLabel(fronts[i]), int(fronts[i]));
        if (fronts[i] == preferred) select = i;
    }
    m_frontCombo->setCurrentIndex(select);
    if (!fronts.isEmpty()) m_orientation.front = fronts[select];
}

void MainWindow::applyOrientation(const Orientation& o) {
    m_orientation = o;
    {
        const QSignalBlocker block(m_upCombo);
        const int idx = m_upCombo->findData(int(o.up));
        if (idx >= 0) m_upCombo->setCurrentIndex(idx);
    }
    fillFrontCombo(o.front);
}

void MainWindow::onUpChanged() {
    m_orientation.up = static_cast<Axis>(m_upCombo->currentData().toInt());
    fillFrontCombo(m_orientation.front);
    saveOrientation();
}

void MainWindow::onFrontChanged() {
    if (m_frontCombo->currentIndex() < 0) return;
    m_orientation.front = static_cast<Axis>(m_frontCombo->currentData().toInt());
    saveOrientation();
}

void MainWindow::saveOrientation() {
    if (!m_settings || m_modelPath.isEmpty()) return;
    const QString suffix = QFileInfo(m_modelPath).suffix().toLower();
    m_settings->setValue(QStringLiteral("orientation/%1/up").arg(suffix), axisLabel(m_orientation.up));
    m_settings->setValue(QStringLiteral("orientation/%1/front").arg(suffix), axisLabel(m_orientation.front));
}

bool MainWindow::loadModel(const QString& path) {
    if (m_job) {
        setStatus(QStringLiteral("Идёт рендер — дождитесь окончания или нажмите «Отменить»."));
        return false;
    }
    const QFileInfo fi(path);
    if (!fi.isFile() || !isModelSuffix(path)) {
        setStatus(QStringLiteral("Перетащите один файл STL или OBJ"));
        return false;
    }
    m_modelPath = fi.absoluteFilePath();
    m_modelLabel->setText(fi.fileName());
    m_modelLabel->setToolTip(QDir::toNativeSeparators(m_modelPath));

    const QString suffix = fi.suffix().toLower();
    Orientation o = defaultOrientation(suffix);
    if (m_settings) {
        Axis up = Axis::PosZ;
        Axis front = Axis::NegY;
        if (parseAxis(m_settings->value(QStringLiteral("orientation/%1/up").arg(suffix)).toString(), &up) &&
            parseAxis(m_settings->value(QStringLiteral("orientation/%1/front").arg(suffix)).toString(), &front)) {
            const Orientation saved{up, front};
            if (isValid(saved)) o = saved;
        }
    }
    applyOrientation(o);
    setStatus(QStringLiteral("Модель загружена: %1").arg(fi.fileName()));
    return true;
}

QString MainWindow::singleModelFromMime(const QMimeData* mime) {
    if (!mime || !mime->hasUrls()) return {};
    const QList<QUrl> urls = mime->urls();
    if (urls.size() != 1 || !urls.first().isLocalFile()) return {};
    const QString path = urls.first().toLocalFile();
    if (!isModelSuffix(path) || !QFileInfo(path).isFile()) return {};
    return path;
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (!singleModelFromMime(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
    } else {
        event->ignore();
        setStatus(QStringLiteral("Перетащите один файл STL или OBJ"));
    }
}

void MainWindow::dropEvent(QDropEvent* event) {
    const QString path = singleModelFromMime(event->mimeData());
    if (path.isEmpty()) {
        event->ignore();
        setStatus(QStringLiteral("Перетащите один файл STL или OBJ"));
        return;
    }
    if (loadModel(path)) event->acceptProposedAction();
    else event->ignore();
}

void MainWindow::chooseModel() {
    const QString start = m_modelPath.isEmpty() ? m_outputDir : QFileInfo(m_modelPath).absolutePath();
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Открыть модель"), start,
                                                      QStringLiteral("3D-модели (*.stl *.obj)"));
    if (!path.isEmpty()) loadModel(path);
}

void MainWindow::chooseF3d() {
    const QString start = m_f3dPath.isEmpty() ? QString() : QFileInfo(m_f3dPath).absolutePath();
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Указать f3d.exe"), start,
                                                      QStringLiteral("f3d.exe (f3d.exe);;Все файлы (*)"));
    if (!path.isEmpty()) setF3dPath(path);
}

void MainWindow::chooseOutputDir() {
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Папка для кадров"), m_outputDir);
    if (!dir.isEmpty()) setOutputDir(dir);
}

void MainWindow::setOutputDir(const QString& dir) {
    m_outputDir = dir;
    m_outputDirEdit->setText(QDir::toNativeSeparators(dir));
    if (m_settings) m_settings->setValue(QStringLiteral("output/dir"), dir);
}

void MainWindow::setF3dPath(const QString& path) {
    m_f3dPath = path;
    m_f3dPathEdit->setText(QDir::toNativeSeparators(path));
    if (m_settings && !path.isEmpty()) m_settings->setValue(QStringLiteral("f3d/path"), path);
    refreshF3dVersion();
}

void MainWindow::showVersion(const QString& text) { m_f3dVersionLabel->setText(text); }

void MainWindow::refreshF3dVersion() {
    if (m_versionProcess) {
        disconnect(m_versionProcess, nullptr, this, nullptr);
        if (m_versionProcess->state() != QProcess::NotRunning) m_versionProcess->kill();
        m_versionProcess->deleteLater();
        m_versionProcess.clear();
    }
    if (m_f3dPath.isEmpty() || !QFileInfo(m_f3dPath).isFile()) {
        showVersion(QStringLiteral("F3D не найден — укажите f3d.exe"));
        return;
    }
    showVersion(QStringLiteral("Проверка версии F3D…"));

    auto* p = new QProcess(this);
    m_versionProcess = p;
    p->setProcessChannelMode(QProcess::MergedChannels);
    auto* timer = new QTimer(p);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, p, [p]() { p->kill(); });
    connect(p, &QProcess::finished, this, [this, p](int, QProcess::ExitStatus) {
        if (m_versionProcess != p) return;
        const QString version = parseF3dVersion(QString::fromUtf8(p->readAll()));
        if (version.isEmpty()) {
            showVersion(QStringLiteral("Не удалось определить версию F3D"));
        } else {
            QString text = QStringLiteral("F3D %1").arg(version);
            if (version != kTestedF3dVersion)
                text += QStringLiteral(" (проверено на %1)").arg(kTestedF3dVersion);
            showVersion(text);
        }
        m_versionProcess.clear();
        p->deleteLater();
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart || m_versionProcess != p) return;
        showVersion(QStringLiteral("Не удалось запустить f3d.exe"));
        m_versionProcess.clear();
        p->deleteLater();
    });
    timer->start(10000);
    p->start(m_f3dPath, {QStringLiteral("--version")});
}

void MainWindow::openViewer() {
    if (m_modelPath.isEmpty()) {
        setStatus(QStringLiteral("Сначала откройте модель."));
        return;
    }
    if (m_f3dPath.isEmpty() || !QFileInfo(m_f3dPath).isFile()) {
        setStatus(QStringLiteral("Не найден f3d.exe — укажите его кнопкой «Указать f3d.exe…»."));
        return;
    }
    if (!QProcess::startDetached(m_f3dPath, buildViewerArgs(m_modelPath, m_orientation, m_rs))) {
        QMessageBox::warning(this, QStringLiteral("Ошибка"),
                             QStringLiteral("Не удалось запустить F3D: %1")
                                 .arg(QDir::toNativeSeparators(m_f3dPath)));
    }
}

void MainWindow::startRender() {
    if (m_job) return;
    if (m_modelPath.isEmpty()) {
        setStatus(QStringLiteral("Сначала откройте модель."));
        return;
    }
    if (m_outputDir.isEmpty()) {
        setStatus(QStringLiteral("Выберите папку для сохранения кадров."));
        return;
    }
    if (m_f3dPath.isEmpty()) {
        setStatus(QStringLiteral("Не найден f3d.exe — укажите его кнопкой «Указать f3d.exe…»."));
        return;
    }

    const QStringList existing = RenderJob::existingTargets(m_modelPath, m_outputDir);
    if (!existing.isEmpty() && !(m_confirmer && m_confirmer(existing))) {
        setStatus(QStringLiteral("Экспорт отменён, существующие файлы не изменены"));
        return;
    }

    RenderRequest req;
    req.f3dPath = m_f3dPath;
    req.modelPath = m_modelPath;
    req.outputDir = m_outputDir;
    req.orientation = m_orientation;
    req.settings = m_rs;
    // Stamp the files the user just confirmed; a changed file is later treated as a conflict.
    req.approvedOverwrite = RenderJob::stampExisting(existing);

    auto* job = new RenderJob(req, this);
    m_job = job;
    connect(job, &RenderJob::progress, this, [this](int done, int total, const QString& status) {
        m_progressBar->setMaximum(total);
        m_progressBar->setValue(done);
        setStatus(status);
    });
    connect(job, &RenderJob::finished, this, [this, job](bool allSaved) { onJobFinished(job, allSaved); });

    m_progressBar->setValue(0);
    setRunning(true);
    job->start();
}

void MainWindow::onJobFinished(RenderJob* job, bool allSaved) {
    const QList<ViewResult> results = job->results();
    m_job.clear();
    setRunning(false);

    m_logView->appendPlainText(QStringLiteral("[%1] %2 → %3")
                                   .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")),
                                        QFileInfo(m_modelPath).fileName(),
                                        QDir::toNativeSeparators(m_outputDir)));
    for (const ViewResult& r : results) m_logView->appendPlainText(QStringLiteral("  ") + viewLine(r));
    setStatus(allSaved ? QStringLiteral("Готово: сохранены все три кадра.")
                       : QStringLiteral("Завершено с ошибками — подробности в журнале."));

    if (m_presenter) m_presenter(results, allSaved);
    emit renderFinished(allSaved);
    job->deleteLater();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (m_job) m_job->cancel();
    event->accept();
}

}  // namespace ms
