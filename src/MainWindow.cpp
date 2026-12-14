#include "MainWindow.h"

#include "CameraState.h"
#include "F3dLocator.h"
#include "HelpBadge.h"
#include "HelpDialog.h"
#include "ModelFormats.h"

#include <QAction>
#include <QApplication>
#include <QResizeEvent>
#include <algorithm>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QKeySequence>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSettings>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSplitter>
#include <QSplitterHandle>
#include <QStandardPaths>
#include <QStyle>
#include <QTemporaryDir>
#include <QTime>
#include <QToolButton>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>

namespace ms {
namespace {

bool isModelSuffix(const QString& path) { return isSupportedModel(path); }

QString materialHint(const QString& path) {
    return materialModeFor(path) == MaterialMode::NeutralColor
               ? QStringLiteral("STL без цвета — нейтральный серый")
               : QStringLiteral("Цвета и материалы из файла");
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

QString sizeText(qint64 bytes) {
    if (bytes < 1024) return QStringLiteral("%1 Б").arg(bytes);
    if (bytes < 1024 * 1024) return QStringLiteral("%1 КБ").arg(bytes / 1024.0, 0, 'f', 1);
    return QStringLiteral("%1 МБ").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
}

// Sets a dynamic property and re-evaluates the stylesheet for the widget.
void setProp(QWidget* w, const char* name, const QVariant& value) {
    w->setProperty(name, value);
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}

int viewIndex(View v) {
    for (size_t i = 0; i < kAllViews.size(); ++i)
        if (kAllViews[i] == v) return int(i);
    return 0;
}

// Splitter handle drawn as a thin vertical line that turns into an accent bar on hover/drag.
class LineHandle : public QSplitterHandle {
public:
    explicit LineHandle(QSplitter* parent) : QSplitterHandle(Qt::Horizontal, parent) {}

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        const bool active = m_hover || m_pressed;
        const int w = active ? 3 : 2;
        const QColor c = active ? QColor(0x25, 0x63, 0xEB) : QColor(0xB8, 0xC0, 0xCC);
        p.fillRect(QRect((width() - w) / 2, 6, w, height() - 12), c);
    }
    void enterEvent(QEnterEvent* e) override {
        m_hover = true;
        update();
        QSplitterHandle::enterEvent(e);
    }
    void leaveEvent(QEvent* e) override {
        m_hover = false;
        update();
        QSplitterHandle::leaveEvent(e);
    }
    void mousePressEvent(QMouseEvent* e) override {
        m_pressed = true;
        update();
        QSplitterHandle::mousePressEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        m_pressed = false;
        update();
        QSplitterHandle::mouseReleaseEvent(e);
    }

private:
    bool m_hover = false;
    bool m_pressed = false;
};

class LineSplitter : public QSplitter {
public:
    explicit LineSplitter(QWidget* parent) : QSplitter(Qt::Horizontal, parent) {}

protected:
    QSplitterHandle* createHandle() override { return new LineHandle(this); }
};

// Lays out the six result tiles (square) with their captions below. Tiles are as large as the
// width and the height allow and the 3x2 block is centred, so there are no uneven gaps.
class ThumbGrid : public QWidget {
public:
    explicit ThumbGrid(QWidget* parent) : QWidget(parent) {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    void addTile(QLabel* tile, QLabel* caption) {
        m_tiles << tile;
        m_captions << caption;
    }
    QSize minimumSizeHint() const override {
        return QSize(3 * kMinSide + 2 * kGap, 2 * (kMinSide + captionHeight() + kRowGap) - kRowGap);
    }
    QSize sizeHint() const override {
        return QSize(3 * 180 + 2 * kGap, 2 * (180 + captionHeight() + kRowGap) - kRowGap);
    }

protected:
    void resizeEvent(QResizeEvent* e) override {
        QWidget::resizeEvent(e);
        relayout();
    }

private:
    static constexpr int kGap = 12;
    static constexpr int kRowGap = 10;
    static constexpr int kMinSide = 100;

    int captionHeight() const { return m_captions.isEmpty() ? 18 : m_captions.first()->sizeHint().height(); }

    void relayout() {
        const int capH = captionHeight();
        const int byWidth = (width() - 2 * kGap) / 3;
        const int byHeight = (height() - kRowGap - 2 * capH) / 2;
        const int side = std::max(kMinSide, std::min(byWidth, byHeight));
        const int totalW = 3 * side + 2 * kGap;
        const int x0 = std::max(0, (width() - totalW) / 2);
        for (int i = 0; i < m_tiles.size(); ++i) {
            const int col = i % 3;
            const int row = i / 3;
            const int x = x0 + col * (side + kGap);
            const int y = row * (side + capH + kRowGap);
            m_tiles[i]->setGeometry(x, y, side, side);
            m_captions[i]->setGeometry(x, y + side + 2, side, capH);
        }
    }

    QList<QLabel*> m_tiles;
    QList<QLabel*> m_captions;
};

bool braceFree(const QString& p) { return !p.contains(u'{') && !p.contains(u'}'); }

// Links opened in the default browser by the "Справка" menu and shown in "О программе".
const QString kDeveloperUrl = QStringLiteral("https://centerai.eu");
const QString kGithubUrl = QStringLiteral("https://github.com/Lightwell-bg/model-shots");

constexpr int kSplitterHandleWidth = 8;
constexpr int kLeftMinWidth = 380;
constexpr int kRightMinWidth = 420;
constexpr int kDefaultLeftWidth = 452;

// A radio button / checkbox with a "?" badge on the same row, indented like the other options.
QHBoxLayout* rowWithBadge(QWidget* control, const QString& help, QWidget* parent, int leftIndent = 0) {
    auto* row = new QHBoxLayout;
    row->setContentsMargins(leftIndent, 0, 0, 0);
    row->setSpacing(6);
    row->addWidget(control);
    row->addWidget(new HelpBadge(help, parent));
    row->addStretch(1);
    return row;
}

const QString kNeedFrameText =
    QStringLiteral("Сначала поверните модель в окне F3D и нажмите Ctrl+Shift+S");

}  // namespace

MainWindow::MainWindow(QSettings* settings, const RenderSettings& rs, QWidget* parent)
    : QMainWindow(parent), m_settings(settings), m_rs(rs) {
    setWindowTitle(QStringLiteral("Model Shots"));
    setAcceptDrops(true);
    resize(1100, 760);
    setMinimumSize(980, 700);
    initStateDir();
    buildUi();
    if (m_settings) {
        const QByteArray geometry = m_settings->value(QStringLiteral("ui/geometry")).toByteArray();
        if (!geometry.isEmpty()) restoreGeometry(geometry);
    }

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
    setStatus(QStringLiteral("Откройте модель или перетащите файл 3D-модели в окно."));
}

MainWindow::~MainWindow() {
    if (m_stateDirOwned && !m_stateDirPath.isEmpty()) QDir(m_stateDirPath).removeRecursively();
    if (m_versionProcess) {
        disconnect(m_versionProcess, nullptr, this, nullptr);
        if (m_versionProcess->state() != QProcess::NotRunning) {
            m_versionProcess->kill();
            m_versionProcess->waitForFinished(2000);
        }
    }
}

void MainWindow::initStateDir() {
    // F3D expands {templates} in --statefile-filename, so the folder must be brace-free.
    m_stateTemp = std::make_unique<QTemporaryDir>(QDir(QDir::tempPath()).filePath(QStringLiteral("ModelShots-XXXXXX")));
    if (m_stateTemp->isValid() && braceFree(m_stateTemp->path())) {
        m_stateDirPath = m_stateTemp->path();
    } else {
        m_stateTemp.reset();
        // Unique per app instance so two running copies never share a statefile folder.
        const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
                             QStringLiteral("/state/") +
                             QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (braceFree(base) && QDir().mkpath(base)) {
            m_stateDirPath = base;
            m_stateDirOwned = true;
        }
    }

    m_stateTimer.setSingleShot(true);
    m_stateTimer.setInterval(300);
    connect(&m_stateTimer, &QTimer::timeout, this, [this]() {
        const QString f = statefilePath();
        if (!f.isEmpty() && QFileInfo::exists(f)) applyStatefile(f);
    });
    if (!m_stateDirPath.isEmpty()) {
        m_watcher.addPath(m_stateDirPath);
        connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this]() { onStateFsChange(); });
        connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this]() { onStateFsChange(); });
    }
}

QString MainWindow::statefilePath() const { return m_genFile; }

void MainWindow::endViewerGeneration() {
    m_stateTimer.stop();
    if (!m_genFile.isEmpty()) {
        if (m_watcher.files().contains(m_genFile)) m_watcher.removePath(m_genFile);
        QFile::remove(m_genFile);
    }
    m_genFile.clear();
    m_genModel.clear();
}

void MainWindow::beginViewerGeneration() {
    endViewerGeneration();  // results of older viewers are ignored from now on
    if (m_stateDirPath.isEmpty()) return;
    // A fresh brace-free file name per viewer launch: an old viewer still open keeps writing
    // to its own (now unwatched) file and can never be mistaken for the current one.
    m_genFile = m_stateDirPath + QStringLiteral("/view-state-") +
                QUuid::createUuid().toString(QUuid::WithoutBraces) + QStringLiteral(".json");
    m_genModel = m_modelPath;
}

void MainWindow::onStateFsChange() {
    // Only the current generation's exact file counts. Viewers often replace the file, which
    // drops it from the watcher: add it again.
    if (m_genFile.isEmpty()) return;
    if (!QFileInfo::exists(m_genFile)) return;
    if (!m_watcher.files().contains(m_genFile)) m_watcher.addPath(m_genFile);
    m_stateTimer.start();
}

QFrame* MainWindow::makeCard(QWidget* parent, const QString& number, const QString& title,
                             QVBoxLayout** body, const QString& help) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("card"));
    auto* outer = new QVBoxLayout(card);
    outer->setContentsMargins(16, 14, 16, 16);
    outer->setSpacing(10);

    auto* head = new QHBoxLayout;
    head->setSpacing(8);
    if (!number.isEmpty()) {
        auto* badge = new QLabel(number, card);
        badge->setObjectName(QStringLiteral("badge"));
        badge->setFixedSize(22, 22);
        badge->setAlignment(Qt::AlignCenter);
        head->addWidget(badge);
    }
    auto* t = new QLabel(title, card);
    t->setObjectName(QStringLiteral("cardTitle"));
    head->addWidget(t);
    if (!help.isEmpty()) head->addWidget(new HelpBadge(help, card));
    head->addStretch(1);
    outer->addLayout(head);

    auto* b = new QVBoxLayout;
    b->setSpacing(8);
    outer->addLayout(b, 1);
    *body = b;
    return card;
}

void MainWindow::buildUi() {
    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("central"));
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(16, 16, 16, 12);
    root->setSpacing(12);

    m_splitter = new LineSplitter(central);
    m_splitter->setObjectName(QStringLiteral("mainSplitter"));
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setHandleWidth(kSplitterHandleWidth);
    root->addWidget(m_splitter, 1);

    // ---- Left column: four cards in a scroll area ----
    // The scroll bar sits beside the content (the viewport excludes it); every label in the
    // cards wraps, so the content never needs more width than the viewport offers.
    auto* scroll = new QScrollArea(m_splitter);
    scroll->setObjectName(QStringLiteral("leftScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setMinimumWidth(kLeftMinWidth);
    scroll->viewport()->setAutoFillBackground(false);
    auto* inner = new QWidget;
    inner->setObjectName(QStringLiteral("leftInner"));
    inner->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    scroll->setWidget(inner);
    auto* left = new QVBoxLayout(inner);
    left->setContentsMargins(0, 0, 10, 0);  // gap between the cards and the scroll bar
    left->setSpacing(12);

    QVBoxLayout* body = nullptr;

    // 1. Model
    left->addWidget(makeCard(
        inner, QStringLiteral("1"), QStringLiteral("Модель"), &body,
        QStringLiteral("Перетащите файл 3D-модели в окно или нажмите «Открыть модель…». "
                       "Подходят STL, OBJ, PLY, GLB/GLTF, 3MF, FBX, DAE, USD/USDZ и STEP. "
                       "Цвета и материалы берутся из файла; STL без цвета рисуется нейтральным серым.")));
    m_dropZone = new QFrame(inner);
    m_dropZone->setObjectName(QStringLiteral("dropZone"));
    m_dropZone->setMinimumHeight(110);
    auto* zoneLayout = new QVBoxLayout(m_dropZone);
    zoneLayout->setAlignment(Qt::AlignCenter);
    zoneLayout->setSpacing(4);
    auto* zoneText = new QLabel(QStringLiteral("Перетащите 3D-модель сюда (STL, OBJ, PLY, GLB, 3MF, USDZ, STEP…)"), m_dropZone);
    zoneText->setWordWrap(true);
    zoneText->setAlignment(Qt::AlignCenter);
    auto* zoneOr = new QLabel(QStringLiteral("или"), m_dropZone);
    zoneOr->setAlignment(Qt::AlignCenter);
    zoneOr->setProperty("muted", true);
    m_openButton = new QPushButton(QStringLiteral("Открыть модель…"), m_dropZone);
    m_openButton->setObjectName(QStringLiteral("openButton"));
    zoneLayout->addWidget(zoneText);
    zoneLayout->addWidget(zoneOr);
    zoneLayout->addWidget(m_openButton, 0, Qt::AlignHCenter);
    body->addWidget(m_dropZone);
    m_modelLabel = new QLabel(QStringLiteral("Модель не выбрана"), inner);
    m_modelLabel->setObjectName(QStringLiteral("modelLabel"));
    m_modelLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_modelLabel->setWordWrap(true);
    m_modelInfoLabel = new QLabel(inner);
    m_modelInfoLabel->setObjectName(QStringLiteral("modelInfoLabel"));
    m_modelInfoLabel->setProperty("muted", true);
    m_modelInfoLabel->setWordWrap(true);
    m_modelHintLabel = new QLabel(inner);
    m_modelHintLabel->setObjectName(QStringLiteral("modelHintLabel"));
    m_modelHintLabel->setProperty("tone", QStringLiteral("warn"));
    m_modelHintLabel->setWordWrap(true);
    m_modelHintLabel->setVisible(false);
    body->addWidget(m_modelLabel);
    body->addWidget(m_modelInfoLabel);
    body->addWidget(m_modelHintLabel);
    m_siblingBox = new QWidget(inner);
    m_siblingBox->setObjectName(QStringLiteral("siblingBox"));
    auto* siblingLayout = new QVBoxLayout(m_siblingBox);
    siblingLayout->setContentsMargins(0, 0, 0, 0);
    siblingLayout->setSpacing(6);
    m_siblingLabel = new QLabel(m_siblingBox);
    m_siblingLabel->setObjectName(QStringLiteral("siblingLabel"));
    m_siblingLabel->setProperty("tone", QStringLiteral("warn"));
    m_siblingLabel->setWordWrap(true);
    m_siblingButton = new QPushButton(m_siblingBox);
    m_siblingButton->setObjectName(QStringLiteral("siblingOpenButton"));
    auto* siblingRow = new QHBoxLayout;
    siblingRow->setSpacing(6);
    siblingRow->addWidget(m_siblingLabel, 1);
    siblingRow->addWidget(new HelpBadge(
                              QStringLiteral("Файлы OBJ и STL не хранят цвета. Если рядом лежит файл с тем же именем "
                                             "в формате с цветом (USDZ, 3MF, GLB…), программа предлагает открыть его "
                                             "одной кнопкой — на кадрах будут настоящие цвета."),
                              m_siblingBox),
                          0, Qt::AlignTop);
    siblingLayout->addLayout(siblingRow);
    siblingLayout->addWidget(m_siblingButton, 0, Qt::AlignLeft);
    m_siblingBox->setVisible(false);
    body->addWidget(m_siblingBox);

    // 2. Front view
    QFrame* card2 = makeCard(
        inner, QStringLiteral("2"), QStringLiteral("Ракурс"), &body,
        QStringLiteral("Ракурс — это то, какой стороной модель повёрнута к вам на первом кадре («спереди»). "
                       "От него считаются остальные виды: сбоку, сзади, сверху, снизу и под углом. "
                       "Задать его можно двумя способами: по осям или поворотом модели в 3D-просмотре."));
    left->addWidget(card2);
    m_axisRadio = new QRadioButton(QStringLiteral("По осям"), card2);
    m_axisRadio->setObjectName(QStringLiteral("axisModeRadio"));
    m_axisRadio->setChecked(true);
    body->addLayout(rowWithBadge(
        m_axisRadio,
        QStringLiteral("Выберите, какая ось модели смотрит вверх («Верх модели»: +Z для CAD и Fusion, +Y для "
                       "большинства игровых и 3D-моделей) и в какую сторону смотрит перед. Перед всегда "
                       "перпендикулярен верху, поэтому в списке «Фронт смотрит в» нет осей, совпадающих с верхом."),
        card2));
    auto* form = new QFormLayout;
    form->setContentsMargins(24, 0, 0, 0);
    m_upCombo = new QComboBox(card2);
    m_upCombo->setObjectName(QStringLiteral("upCombo"));
    for (Axis a : allowedUps()) m_upCombo->addItem(upLabel(a), int(a));
    m_frontCombo = new QComboBox(card2);
    m_frontCombo->setObjectName(QStringLiteral("frontCombo"));
    form->addRow(QStringLiteral("Верх модели"), m_upCombo);
    form->addRow(QStringLiteral("Фронт смотрит в"), m_frontCombo);
    body->addLayout(form);

    m_previewRadio = new QRadioButton(QStringLiteral("Как в 3D-просмотре"), card2);
    m_previewRadio->setObjectName(QStringLiteral("previewModeRadio"));
    body->addLayout(rowWithBadge(
        m_previewRadio,
        QStringLiteral("Нажмите «Открыть 3D-просмотр» (откроется окно F3D), поверните модель мышью так, как она "
                       "должна выглядеть спереди, и нажмите Ctrl+Shift+S. Ракурс подхватится сам. "
                       "Он относится только к текущей модели: после открытия другой модели ракурс нужно задать заново."),
        card2));
    auto* hint = new QLabel(QStringLiteral("1. Нажмите «Открыть 3D-просмотр» и поверните модель так, как она "
                                           "должна выглядеть спереди.\n2. В окне F3D нажмите Ctrl+Shift+S."),
                            card2);
    hint->setObjectName(QStringLiteral("previewHint"));
    hint->setWordWrap(true);
    hint->setProperty("muted", true);
    hint->setContentsMargins(24, 0, 0, 0);
    body->addWidget(hint);
    m_frameStatusLabel = new QLabel(card2);
    m_frameStatusLabel->setObjectName(QStringLiteral("frameStatusLabel"));
    m_frameStatusLabel->setWordWrap(true);
    m_frameStatusLabel->setContentsMargins(24, 0, 0, 0);
    body->addWidget(m_frameStatusLabel);
    m_snapCheck = new QCheckBox(QStringLiteral("Выровнять по ближайшей оси"), card2);
    m_snapCheck->setObjectName(QStringLiteral("snapCheck"));
    m_snapCheck->setChecked(m_settings ? m_settings->value(QStringLiteral("preview/snap"), true).toBool() : true);
    body->addLayout(rowWithBadge(
        m_snapCheck,
        QStringLiteral("Если включено, повёрнутый вами ракурс «подтягивается» к ближайшей оси модели, "
                       "поэтому кадры получаются ровными. Выключите, чтобы взять ракурс ровно таким, как в окне просмотра."),
        card2, 24));
    m_viewButton = new QPushButton(QStringLiteral("Открыть 3D-просмотр"), card2);
    m_viewButton->setObjectName(QStringLiteral("viewButton"));
    body->addWidget(m_viewButton);
    setFrameStatus(QStringLiteral("Ракурс ещё не получен"), "muted");

    // 3. Views
    QFrame* card3 = makeCard(
        inner, QStringLiteral("3"), QStringLiteral("Виды"), &body,
        QStringLiteral("Можно сохранить до шести видов: спереди, сбоку, сзади, сверху, снизу и под углом. "
                       "Масштаб у всех кадров одинаковый, поэтому модель на них одного размера. "
                       "Вид «Сверху» показывает заднюю сторону модели в верхней части кадра, "
                       "а «Снизу» — переднюю сторону в верхней части кадра."));
    left->addWidget(card3);
    auto* checkGrid = new QGridLayout;
    checkGrid->setHorizontalSpacing(12);
    QStringList storedViews;
    bool haveStored = false;
    if (m_settings) {
        storedViews = m_settings->value(QStringLiteral("views/selected")).toStringList();
        // An explicitly saved empty list means "nothing selected"; a missing key means "all six".
        haveStored = m_settings->contains(QStringLiteral("views/selected"));
    }
    for (size_t i = 0; i < kAllViews.size(); ++i) {
        const View v = kAllViews[i];
        auto* cb = new QCheckBox(viewTitle(v), card3);
        cb->setObjectName(QStringLiteral("viewCheck_") + viewName(v));
        cb->setChecked(!haveStored || storedViews.contains(viewName(v)));
        m_viewChecks[i] = cb;
        checkGrid->addWidget(cb, int(i) / 3, int(i) % 3);
    }
    body->addLayout(checkGrid);
    m_viewCountLabel = new QLabel(card3);
    m_viewCountLabel->setObjectName(QStringLiteral("viewCountLabel"));
    m_viewCountLabel->setProperty("muted", true);
    body->addWidget(m_viewCountLabel);

    left->addStretch(1);

    // ---- Right column: results, then the save card (kept visible without scrolling) ----
    auto* rightPane = new QWidget(m_splitter);
    rightPane->setObjectName(QStringLiteral("rightPane"));
    rightPane->setMinimumWidth(kRightMinWidth);
    auto* right = new QVBoxLayout(rightPane);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(10);
    QFrame* results = makeCard(
        rightPane, QString(), QStringLiteral("Результат"), &body,
        QStringLiteral("Здесь появятся готовые кадры после нажатия «Сохранить рендеры». "
                       "Нажмите на кадр, чтобы открыть PNG-файл в программе просмотра картинок."));
    right->addWidget(results, 1);
    auto* thumbGrid = new ThumbGrid(results);
    thumbGrid->setObjectName(QStringLiteral("thumbGrid"));
    for (size_t i = 0; i < kAllViews.size(); ++i) {
        auto* lab = new QLabel(thumbGrid);
        lab->setObjectName(QStringLiteral("thumb_") + viewName(kAllViews[i]));
        lab->setProperty("thumb", true);
        lab->setAlignment(Qt::AlignCenter);
        lab->setWordWrap(true);
        lab->installEventFilter(this);  // re-scales the picture when the tile is resized
        m_thumbs[i].label = lab;
        auto* cap = new QLabel(viewTitle(kAllViews[i]), thumbGrid);
        cap->setObjectName(QStringLiteral("thumbCaption_") + viewName(kAllViews[i]));
        cap->setAlignment(Qt::AlignCenter);
        cap->setProperty("muted", true);
        thumbGrid->addTile(lab, cap);
    }
    body->addWidget(thumbGrid, 1);

    // 4. Save
    QFrame* card4 = makeCard(
        rightPane, QStringLiteral("4"), QStringLiteral("Сохранение"), &body,
        QStringLiteral("Кадры сохраняются в выбранную папку как «&lt;модель&gt;_&lt;вид&gt;.png», например "
                       "«Корпус_front.png» (вид — front, side, back, top, bottom, angle). "
                       "Если такие файлы уже есть, программа сначала спросит, "
                       "можно ли их перезаписать. Если рендер не удался, старый файл остаётся нетронутым."));
    right->addWidget(card4);
    auto* outRow = new QHBoxLayout;
    m_outputDirEdit = new QLineEdit(card4);
    m_outputDirEdit->setObjectName(QStringLiteral("outputDirEdit"));
    m_outputDirEdit->setReadOnly(true);
    m_outputDirEdit->setPlaceholderText(QStringLiteral("Папка для кадров"));
    m_outputBrowseButton = new QPushButton(QStringLiteral("Выбрать папку…"), card4);
    m_outputBrowseButton->setObjectName(QStringLiteral("outputBrowseButton"));
    outRow->addWidget(m_outputDirEdit, 1);
    outRow->addWidget(m_outputBrowseButton);
    body->addLayout(outRow);
    m_saveButton = new QPushButton(QStringLiteral("Сохранить рендеры"), card4);
    m_saveButton->setObjectName(QStringLiteral("saveButton"));
    body->addWidget(m_saveButton);
    m_progressBar = new QProgressBar(card4);
    m_progressBar->setObjectName(QStringLiteral("progressBar"));
    m_progressBar->setRange(0, int(kAllViews.size()));
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(false);
    body->addWidget(m_progressBar);
    m_statusLabel = new QLabel(card4);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    m_statusLabel->setWordWrap(true);
    body->addWidget(m_statusLabel);
    m_cancelButton = new QPushButton(QStringLiteral("Отменить"), card4);
    m_cancelButton->setObjectName(QStringLiteral("cancelButton"));
    body->addWidget(m_cancelButton);
    m_logToggle = new QToolButton(rightPane);
    m_logToggle->setObjectName(QStringLiteral("logToggle"));
    m_logToggle->setCheckable(true);
    m_logToggle->setText(QStringLiteral("▸ Журнал"));
    m_logToggle->setToolButtonStyle(Qt::ToolButtonTextOnly);
    right->addWidget(m_logToggle, 0, Qt::AlignLeft);
    m_logView = new QPlainTextEdit(rightPane);
    m_logView->setObjectName(QStringLiteral("logView"));
    m_logView->setReadOnly(true);
    m_logView->setMaximumHeight(220);
    m_logView->setVisible(false);
    right->addWidget(m_logView);

    m_splitter->addWidget(scroll);
    m_splitter->addWidget(rightPane);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({kDefaultLeftWidth, 1000});
    // The splitter state (not only the sizes) is kept: it is restored in the constructor.
    connect(m_splitter, &QSplitter::splitterMoved, this, [this]() { saveUiState(); });

    // ---- Footer: F3D ----
    auto* footer = new QHBoxLayout;
    footer->setSpacing(8);
    m_f3dVersionLabel = new QLabel(central);
    m_f3dVersionLabel->setObjectName(QStringLiteral("f3dVersionLabel"));
    m_f3dVersionLabel->setProperty("muted", true);
    m_f3dPathEdit = new QLineEdit(central);
    m_f3dPathEdit->setObjectName(QStringLiteral("f3dPathEdit"));
    m_f3dPathEdit->setReadOnly(true);
    m_f3dBrowseButton = new QPushButton(QStringLiteral("Указать f3d.exe…"), central);
    m_f3dBrowseButton->setObjectName(QStringLiteral("f3dBrowseButton"));
    footer->addWidget(new HelpBadge(
        QStringLiteral("F3D — отдельная бесплатная программа, которая рисует кадры и показывает 3D-просмотр. "
                       "Она уже входит в комплект Model Shots. Если F3D не найден или у вас своя копия, "
                       "нажмите «Указать f3d.exe…» и выберите файл f3d.exe."),
        central));
    footer->addWidget(m_f3dVersionLabel);
    footer->addWidget(m_f3dPathEdit, 1);
    footer->addWidget(m_f3dBrowseButton);
    root->addLayout(footer);

    setCentralWidget(central);
    resetThumbs();

    m_orientation = defaultOrientation(QStringLiteral("stl"));
    applyOrientation(m_orientation);
    onViewSelectionChanged();

    buildMenus();
    updateControls();

    connect(m_siblingButton, &QPushButton::clicked, this, [this]() {
        const QString target = m_siblingPath;  // loadModel() replaces m_siblingPath
        if (!target.isEmpty()) loadModel(target);
    });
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
    connect(m_axisRadio, &QRadioButton::toggled, this, [this]() { updateControls(); });
    connect(m_snapCheck, &QCheckBox::toggled, this, &MainWindow::onSnapToggled);
    for (QCheckBox* cb : m_viewChecks)
        connect(cb, &QCheckBox::toggled, this, &MainWindow::onViewSelectionChanged);
    connect(m_logToggle, &QToolButton::toggled, this, [this](bool on) {
        m_logView->setVisible(on);
        m_logToggle->setText(on ? QStringLiteral("▾ Журнал") : QStringLiteral("▸ Журнал"));
        if (m_actLog) m_actLog->setChecked(on);
    });
    connect(m_actLog, &QAction::toggled, m_logToggle, &QToolButton::setChecked);
}

void MainWindow::buildMenus() {
    QMenuBar* bar = menuBar();
    bar->setObjectName(QStringLiteral("mainMenuBar"));

    auto makeAction = [this](const QString& text, const char* name, const QKeySequence& key = QKeySequence()) {
        auto* a = new QAction(text, this);
        a->setObjectName(QString::fromLatin1(name));
        if (!key.isEmpty()) a->setShortcut(key);
        return a;
    };

    // ---- File ----
    QMenu* file = bar->addMenu(QStringLiteral("Файл"));
    file->setObjectName(QStringLiteral("menu_file"));
    m_actOpen = makeAction(QStringLiteral("Открыть модель…"), "action_open", QKeySequence(QStringLiteral("Ctrl+O")));
    file->addAction(m_actOpen);
    m_recentMenu = file->addMenu(QStringLiteral("Недавние модели"));
    m_recentMenu->setObjectName(QStringLiteral("menu_recent"));
    m_actClearRecent = makeAction(QStringLiteral("Очистить список"), "action_clearRecent");
    file->addSeparator();
    m_actChooseDir = makeAction(QStringLiteral("Выбрать папку для рендеров…"), "action_chooseDir");
    file->addAction(m_actChooseDir);
    m_actSave = makeAction(QStringLiteral("Сохранить рендеры"), "action_save", QKeySequence(QStringLiteral("Ctrl+S")));
    file->addAction(m_actSave);
    m_actOpenDir = makeAction(QStringLiteral("Открыть папку с рендерами"), "action_openDir");
    file->addAction(m_actOpenDir);
    file->addSeparator();
    QAction* quit = makeAction(QStringLiteral("Выход"), "action_quit", QKeySequence(QStringLiteral("Ctrl+Q")));
    file->addAction(quit);

    // ---- View ----
    QMenu* view = bar->addMenu(QStringLiteral("Вид"));
    view->setObjectName(QStringLiteral("menu_view"));
    m_actView = makeAction(QStringLiteral("3D-просмотр"), "action_view", QKeySequence(Qt::Key_F5));
    view->addAction(m_actView);
    m_actLog = makeAction(QStringLiteral("Журнал"), "action_log", QKeySequence(QStringLiteral("Ctrl+L")));
    m_actLog->setCheckable(true);
    view->addAction(m_actLog);

    // ---- Settings ----
    QMenu* settings = bar->addMenu(QStringLiteral("Настройки"));
    settings->setObjectName(QStringLiteral("menu_settings"));
    m_actF3d = makeAction(QStringLiteral("Указать F3D…"), "action_f3d");
    settings->addAction(m_actF3d);
    m_actReset = makeAction(QStringLiteral("Сбросить настройки…"), "action_reset");
    settings->addAction(m_actReset);

    // ---- Help ----
    QMenu* help = bar->addMenu(QStringLiteral("Справка"));
    help->setObjectName(QStringLiteral("menu_help"));
    QAction* quick = makeAction(QStringLiteral("Справка"), "action_help", QKeySequence(Qt::Key_F1));
    help->addAction(quick);
    help->addSeparator();
    QAction* website = makeAction(QStringLiteral("Сайт разработчика (centerAI.eu)"), "action_website");
    help->addAction(website);
    QAction* github = makeAction(QStringLiteral("Проект на GitHub"), "action_github");
    help->addAction(github);
    help->addSeparator();
    QAction* about = makeAction(QStringLiteral("О программе"), "action_about");
    help->addAction(about);
    QAction* aboutQt = makeAction(QStringLiteral("О Qt"), "action_aboutQt");
    help->addAction(aboutQt);

    connect(m_actOpen, &QAction::triggered, this, &MainWindow::chooseModel);
    connect(m_actClearRecent, &QAction::triggered, this, &MainWindow::clearRecent);
    connect(m_actChooseDir, &QAction::triggered, this, &MainWindow::chooseOutputDir);
    connect(m_actSave, &QAction::triggered, this, &MainWindow::startRender);
    connect(m_actOpenDir, &QAction::triggered, this, &MainWindow::openOutputFolder);
    connect(quit, &QAction::triggered, this, &QWidget::close);
    connect(m_actView, &QAction::triggered, this, &MainWindow::openViewer);
    connect(m_actF3d, &QAction::triggered, this, &MainWindow::chooseF3d);
    connect(m_actReset, &QAction::triggered, this, &MainWindow::resetSettings);
    connect(quick, &QAction::triggered, this, &MainWindow::showHelp);
    connect(website, &QAction::triggered, this, []() { QDesktopServices::openUrl(QUrl(kDeveloperUrl)); });
    connect(github, &QAction::triggered, this, []() { QDesktopServices::openUrl(QUrl(kGithubUrl)); });
    connect(about, &QAction::triggered, this, [this]() {
        QMessageBox box(this);
        box.setWindowTitle(QStringLiteral("О программе"));
        box.setTextFormat(Qt::RichText);  // clickable links
        box.setText(aboutHtml());
        box.setIconPixmap(windowIcon().pixmap(64, 64));
        box.exec();
    });
    connect(aboutQt, &QAction::triggered, this, []() { QApplication::aboutQt(); });
    // The output folder may appear or vanish while the app runs.
    connect(file, &QMenu::aboutToShow, this, [this]() {
        m_actOpenDir->setEnabled(!m_outputDir.isEmpty() && QFileInfo(m_outputDir).isDir());
    });
    connect(m_recentMenu, &QMenu::aboutToShow, this, [this]() { rebuildRecentMenu(); });
    rebuildRecentMenu();
}

QStringList MainWindow::recentModels() const {
    return m_settings ? m_settings->value(QStringLiteral("recent/models")).toStringList() : QStringList();
}

void MainWindow::rebuildRecentMenu() {
    m_recentMenu->clear();
    const QStringList list = recentModels();
    int i = 0;
    for (const QString& path : list) {
        QString label = QFileInfo(path).fileName();
        label.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction* a = m_recentMenu->addAction(label);
        a->setObjectName(QStringLiteral("recentAction_%1").arg(i++));
        a->setData(path);
        a->setToolTip(QDir::toNativeSeparators(path));
        a->setEnabled(QFileInfo(path).isFile());  // a model that was moved or deleted stays visible but disabled
        connect(a, &QAction::triggered, this, [this, path]() { openRecent(path); });
    }
    m_recentMenu->addSeparator();
    m_actClearRecent->setEnabled(!list.isEmpty());
    m_recentMenu->addAction(m_actClearRecent);
}

void MainWindow::addRecent(const QString& path) {
    if (!m_settings || path.isEmpty()) return;
    QStringList list = recentModels();
    const QString norm = RenderJob::normalizedPath(path);
    for (int i = list.size() - 1; i >= 0; --i)
        if (RenderJob::normalizedPath(list[i]) == norm) list.removeAt(i);
    list.prepend(path);
    while (list.size() > kMaxRecent) list.removeLast();
    m_settings->setValue(QStringLiteral("recent/models"), list);
    rebuildRecentMenu();
}

void MainWindow::openRecent(const QString& path) {
    if (!QFileInfo(path).isFile()) {
        QStringList list = recentModels();
        list.removeAll(path);
        if (m_settings) m_settings->setValue(QStringLiteral("recent/models"), list);
        rebuildRecentMenu();
        setStatus(QStringLiteral("Файл не найден: %1").arg(QDir::toNativeSeparators(path)));
        return;
    }
    loadModel(path);
}

void MainWindow::clearRecent() {
    if (m_settings) m_settings->remove(QStringLiteral("recent/models"));
    rebuildRecentMenu();
}

void MainWindow::openOutputFolder() {
    if (m_outputDir.isEmpty() || !QFileInfo(m_outputDir).isDir()) {
        setStatus(QStringLiteral("Папка для рендеров не выбрана или не существует."));
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_outputDir));
}

QString MainWindow::aboutText() const {
    QString version = QCoreApplication::applicationVersion();
    if (version.isEmpty()) version = QStringLiteral("—");
    QString f3d = m_f3dVersionLabel ? m_f3dVersionLabel->text() : QString();
    if (f3d.isEmpty()) f3d = QStringLiteral("не определена");
    return QStringLiteral("Model Shots\nВерсия: %1\nF3D: %2\nQt: %3\n\nРазработчик: centerAI.eu (%4)\n"
                          "Исходный код и обновления: %5\n\nИспользует Qt (LGPLv3) и F3D (BSD-3-Clause)")
        .arg(version, f3d, QString::fromLatin1(qVersion()), kDeveloperUrl, kGithubUrl);
}

QString MainWindow::aboutHtml() const {
    QString html = aboutText().toHtmlEscaped();
    for (const QString& url : {kDeveloperUrl, kGithubUrl})
        html.replace(url, QStringLiteral("<a href=\"%1\">%1</a>").arg(url));
    html.replace(QStringLiteral("\n"), QStringLiteral("<br>"));
    return html;
}

void MainWindow::showHelp() {
    // Single instance: raise the open window instead of creating another one.
    if (m_helpDialog) {
        m_helpDialog->show();
        m_helpDialog->raise();
        m_helpDialog->activateWindow();
        return;
    }
    m_helpDialog = new HelpDialog(QCoreApplication::applicationVersion(), this);
    m_helpDialog->show();
}

void MainWindow::resetSettings() {
    if (m_busy) return;
    const bool confirmed =
        m_resetConfirmer
            ? m_resetConfirmer()
            : QMessageBox::question(this, QStringLiteral("Сбросить настройки"),
                                    QStringLiteral("Сбросить все настройки (папку рендеров, путь к F3D, выбранные "
                                                   "виды, ориентации, список недавних моделей)?"),
                                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
    if (!confirmed) return;

    // A camera taken from a viewer belongs to the old configuration (the snap setting is reset below).
    clearPreviewFrame();
    endViewerGeneration();

    // Bring the widgets back to their defaults first (some of these write to the settings) ...
    m_outputDir.clear();
    m_outputDirEdit->clear();
    m_outputDirEdit->setToolTip(QString());
    for (QCheckBox* cb : m_viewChecks) cb->setChecked(true);
    m_snapCheck->setChecked(true);
    applyOrientation(defaultOrientation(QFileInfo(m_modelPath).suffix().toLower().isEmpty()
                                            ? QStringLiteral("stl")
                                            : QFileInfo(m_modelPath).suffix().toLower()));
    setF3dPath(locateF3d(QString(), QCoreApplication::applicationDirPath()));
    m_splitter->setSizes({kDefaultLeftWidth, 1000});
    // ... then wipe the stored values so that nothing of the old configuration survives.
    if (m_settings) {
        m_settings->clear();
        m_settings->sync();
    }
    rebuildRecentMenu();
    updateControls();
    setStatus(QStringLiteral("Настройки сброшены."));
}

void MainWindow::setStatus(const QString& text) { m_statusLabel->setText(text); }

void MainWindow::setFrameStatus(const QString& text, const char* tone) {
    m_frameStatusLabel->setText(text);
    setProp(m_frameStatusLabel, "tone", QString::fromLatin1(tone));
}

void MainWindow::setRunning(bool running) {
    m_busy = running;
    updateControls();
}

void MainWindow::updateControls() {
    const bool axis = m_axisRadio->isChecked();
    for (QWidget* w : std::initializer_list<QWidget*>{m_openButton, m_axisRadio, m_previewRadio, m_snapCheck,
                                                      m_viewButton, m_f3dBrowseButton, m_outputBrowseButton})
        w->setEnabled(!m_busy);
    for (QCheckBox* cb : m_viewChecks) cb->setEnabled(!m_busy);
    m_siblingButton->setEnabled(!m_busy);  // opening the sibling changes the model like "Open"
    m_upCombo->setEnabled(!m_busy && axis);
    m_frontCombo->setEnabled(!m_busy && axis);
    m_saveButton->setEnabled(!m_busy && !selectedViews().isEmpty());
    m_cancelButton->setEnabled(m_busy);
    m_cancelButton->setVisible(m_busy);

    // Menu actions follow the matching buttons.
    if (m_actOpen) {
        m_actOpen->setEnabled(m_openButton->isEnabled());
        m_actChooseDir->setEnabled(m_outputBrowseButton->isEnabled());
        m_actSave->setEnabled(m_saveButton->isEnabled());
        m_actView->setEnabled(m_viewButton->isEnabled());
        m_actF3d->setEnabled(m_f3dBrowseButton->isEnabled());
        m_actReset->setEnabled(!m_busy);
        m_recentMenu->setEnabled(!m_busy);
        m_actOpenDir->setEnabled(!m_outputDir.isEmpty() && QFileInfo(m_outputDir).isDir());
    }
}

QList<View> MainWindow::selectedViews() const {
    QList<View> out;
    for (size_t i = 0; i < kAllViews.size(); ++i)
        if (m_viewChecks[i] && m_viewChecks[i]->isChecked()) out << kAllViews[i];
    return out;
}

void MainWindow::onViewSelectionChanged() {
    const QList<View> sel = selectedViews();
    m_viewCountLabel->setText(QStringLiteral("Выбрано %1 из %2").arg(sel.size()).arg(kAllViews.size()));
    if (m_settings) {
        QStringList names;
        for (View v : sel) names << viewName(v);
        m_settings->setValue(QStringLiteral("views/selected"), names);
    }
    if (m_saveButton) updateControls();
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

bool MainWindow::previewMode() const { return m_previewRadio->isChecked(); }

bool MainWindow::resolveFrame(Frame* out, QString* error) const {
    if (!previewMode()) {
        *out = frameFromOrientation(m_orientation);
        return true;
    }
    if (m_havePreview) {
        *out = m_previewFrame;
        return true;
    }
    if (error) *error = kNeedFrameText;
    return false;
}

bool MainWindow::deriveFrame(const Vec3& pos, const Vec3& focal, const Vec3& up, Frame* out) const {
    return frameFromCamera(pos, focal, up, m_snapCheck->isChecked(), out);
}

void MainWindow::clearPreviewFrame() {
    m_haveRaw = false;
    m_havePreview = false;
    setFrameStatus(QStringLiteral("Ракурс ещё не получен"), "muted");
}

bool MainWindow::applyStatefile(const QString& path) {
    // Contract: only the current viewer generation's own statefile may be applied.
    if (m_genFile.isEmpty()) {
        setFrameStatus(QStringLiteral("Окно просмотра не открыто — ракурс не применён"), "error");
        return false;
    }
    if (RenderJob::normalizedPath(path) != RenderJob::normalizedPath(m_genFile)) {
        setFrameStatus(QStringLiteral("Ракурс из устаревшего окна просмотра — не применён"), "error");
        return false;
    }
    Vec3 pos, focal, up;
    QString err;
    QStringList files;
    if (!readStatefileCamera(path, &pos, &focal, &up, &err, &files)) {
        setFrameStatus(err.isEmpty() ? QStringLiteral("Не удалось прочитать ракурс из F3D") : err, "error");
        return false;
    }
    if (files.isEmpty()) {
        setFrameStatus(QStringLiteral("В файле состояния нет модели — не применён"), "error");
        return false;
    }
    // The viewer window must show the model that is loaded now.
    bool wrongModel = m_genModel != m_modelPath;
    {
        const QString current = RenderJob::normalizedPath(m_modelPath);
        bool found = false;
        for (const QString& f : files)
            if (RenderJob::normalizedPath(QDir::fromNativeSeparators(f)) == current) found = true;
        if (!found) wrongModel = true;
    }
    if (wrongModel) {
        setFrameStatus(QStringLiteral("Ракурс сохранён в окне другой модели — не применён"), "error");
        return false;
    }
    Frame f;
    if (!deriveFrame(pos, focal, up, &f)) {
        setFrameStatus(QStringLiteral("Не удалось определить ракурс: камера направлена некорректно"), "error");
        return false;
    }
    m_rawPos = pos;
    m_rawFocal = focal;
    m_rawUp = up;
    m_haveRaw = true;
    m_previewFrame = f;
    m_havePreview = true;
    m_previewRadio->setChecked(true);
    setFrameStatus(QStringLiteral("Ракурс получен: ") + describeFrame(f), "ok");
    m_logView->appendPlainText(QStringLiteral("[%1] Ракурс из 3D-просмотра: %2")
                                   .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")),
                                        describeFrame(f)));
    return true;
}

void MainWindow::onSnapToggled() {
    if (m_settings) m_settings->setValue(QStringLiteral("preview/snap"), m_snapCheck->isChecked());
    if (!m_haveRaw) return;
    Frame f;
    if (!deriveFrame(m_rawPos, m_rawFocal, m_rawUp, &f)) {
        m_havePreview = false;
        setFrameStatus(QStringLiteral("Не удалось определить ракурс: камера направлена некорректно"), "error");
        return;
    }
    m_previewFrame = f;
    m_havePreview = true;
    setFrameStatus(QStringLiteral("Ракурс получен: ") + describeFrame(f), "ok");
}

bool MainWindow::loadModel(const QString& path) {
    if (m_job) {
        setStatus(QStringLiteral("Идёт рендер — дождитесь окончания или нажмите «Отменить»."));
        return false;
    }
    const QFileInfo fi(path);
    if (!fi.isFile() || !isModelSuffix(path)) {
        setStatus(QStringLiteral("Перетащите один файл 3D-модели (STL, OBJ, PLY, GLB, 3MF, USDZ, STEP…)"));
        return false;
    }
    m_modelPath = fi.absoluteFilePath();
    m_modelLabel->setText(fi.fileName());
    m_modelLabel->setToolTip(QDir::toNativeSeparators(m_modelPath));
    m_modelInfoLabel->setText(QStringLiteral("%1 · %2 · %3")
                                  .arg(QDir::toNativeSeparators(fi.absolutePath()),
                                       sizeText(fi.size()), materialHint(path)));
    m_modelInfoLabel->setToolTip(QDir::toNativeSeparators(m_modelPath));
    const QString objHint =
        fi.suffix().compare(QStringLiteral("obj"), Qt::CaseInsensitive) == 0 ? objMaterialHint(m_modelPath)
                                                                              : QString();
    m_modelHintLabel->setText(objHint);
    m_modelHintLabel->setVisible(!objHint.isEmpty());
    if (!objHint.isEmpty())
        m_logView->appendPlainText(QStringLiteral("[%1] %2")
                                       .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")), objHint));

    updateSiblingHint();

    // A camera taken from the viewer belongs to the previous model.
    clearPreviewFrame();
    endViewerGeneration();  // statefiles of viewers opened for the old model are ignored
    m_axisRadio->setChecked(true);
    resetThumbs();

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
    addRecent(m_modelPath);
    return true;
}

void MainWindow::updateSiblingHint() {
    m_siblingPath = colourSiblingFor(m_modelPath);
    const bool show = !m_siblingPath.isEmpty();
    if (show) {
        const QString name = QFileInfo(m_siblingPath).fileName();
        m_siblingLabel->setText(QStringLiteral("Рядом есть %1 — в нём могут быть цвета.").arg(name));
        m_siblingButton->setText(QStringLiteral("Открыть %1").arg(name));
        m_siblingButton->setToolTip(QDir::toNativeSeparators(m_siblingPath));
    } else {
        m_siblingLabel->clear();
        m_siblingButton->setText(QString());
        m_siblingButton->setToolTip(QString());
    }
    m_siblingBox->setVisible(show);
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
        setProp(m_dropZone, "hover", true);
    } else {
        event->ignore();
        setStatus(QStringLiteral("Перетащите один файл 3D-модели (STL, OBJ, PLY, GLB, 3MF, USDZ, STEP…)"));
    }
}

void MainWindow::dragLeaveEvent(QDragLeaveEvent* event) {
    setProp(m_dropZone, "hover", false);
    QMainWindow::dragLeaveEvent(event);
}

void MainWindow::dropEvent(QDropEvent* event) {
    setProp(m_dropZone, "hover", false);
    const QString path = singleModelFromMime(event->mimeData());
    if (path.isEmpty()) {
        event->ignore();
        setStatus(QStringLiteral("Перетащите один файл 3D-модели (STL, OBJ, PLY, GLB, 3MF, USDZ, STEP…)"));
        return;
    }
    if (loadModel(path)) event->acceptProposedAction();
    else event->ignore();
}

void MainWindow::chooseModel() {
    const QString start = m_modelPath.isEmpty() ? m_outputDir : QFileInfo(m_modelPath).absolutePath();
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Открыть модель"), start,
                                                      modelDialogFilter());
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
    m_outputDirEdit->setCursorPosition(0);
    m_outputDirEdit->setToolTip(QDir::toNativeSeparators(dir));
    if (m_settings) m_settings->setValue(QStringLiteral("output/dir"), dir);
    if (m_actOpenDir) m_actOpenDir->setEnabled(!dir.isEmpty() && QFileInfo(dir).isDir());
}

void MainWindow::setF3dPath(const QString& path) {
    m_f3dPath = path;
    m_f3dPathEdit->setText(QDir::toNativeSeparators(path));
    m_f3dPathEdit->setCursorPosition(0);
    m_f3dPathEdit->setToolTip(QDir::toNativeSeparators(path));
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
    // The viewer starts at the current front (axes or the previous preview camera).
    Frame frame;
    if (!resolveFrame(&frame, nullptr)) frame = frameFromOrientation(m_orientation);
    beginViewerGeneration();  // new file name: a stale file can't be mistaken for a new camera
    const QString sf = statefilePath();
    if (!QProcess::startDetached(m_f3dPath, buildViewerArgs(m_modelPath, frame, m_rs, sf))) {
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
    const QList<View> views = selectedViews();
    if (views.isEmpty()) {
        setStatus(QStringLiteral("Выберите хотя бы один вид."));
        return;
    }
    Frame frame;
    QString frameError;
    if (!resolveFrame(&frame, &frameError)) {
        setStatus(frameError);
        return;
    }

    const QStringList existing = RenderJob::existingTargets(m_modelPath, m_outputDir, views);
    // Stamp BEFORE asking: what the user approves is exactly what was on disk at this moment.
    const QHash<QString, FileStamp> approvedStamps = RenderJob::stampExisting(existing);
    if (!existing.isEmpty() && !(m_confirmer && m_confirmer(existing))) {
        setStatus(QStringLiteral("Экспорт отменён, существующие файлы не изменены"));
        return;
    }

    RenderRequest req;
    req.f3dPath = m_f3dPath;
    req.modelPath = m_modelPath;
    req.outputDir = m_outputDir;
    req.frame = frame;
    req.views = views;
    req.settings = m_rs;
    // A file changed after the stamp (even during the confirmation dialog) becomes a conflict.
    req.approvedOverwrite = approvedStamps;

    auto* job = new RenderJob(req, this);
    m_job = job;
    connect(job, &RenderJob::progress, this, [this](int done, int total, const QString& status) {
        m_progressBar->setMaximum(total);
        m_progressBar->setValue(done);
        setStatus(status);
    });
    connect(job, &RenderJob::finished, this, [this, job](bool allSaved) { onJobFinished(job, allSaved); });

    m_progressBar->setValue(0);
    resetThumbs();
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
    for (const ViewResult& r : results) {
        m_logView->appendPlainText(QStringLiteral("  ") + viewLine(r));
        showThumbResult(viewIndex(r.view), r);
    }
    setStatus(allSaved ? QStringLiteral("Готово: сохранены все кадры.")
                       : QStringLiteral("Завершено с ошибками — подробности в журнале."));

    if (m_presenter) m_presenter(results, allSaved);
    emit renderFinished(allSaved);
    job->deleteLater();
}

void MainWindow::setThumbPlaceholder(int index, const QString& text, const char* state, const QString& tip) {
    Thumb& t = m_thumbs[size_t(index)];
    t.source = QPixmap();
    t.path.clear();
    t.label->clear();
    t.label->setText(text);
    t.label->setToolTip(tip);
    t.label->setCursor(Qt::ArrowCursor);
    setProp(t.label, "state", QString::fromLatin1(state));
}

void MainWindow::resetThumbs() {
    for (size_t i = 0; i < kAllViews.size(); ++i)
        // The caption below the tile already names the view: the empty tile shows only a dash.
        setThumbPlaceholder(int(i), QStringLiteral("—"), "empty", QString());
}

void MainWindow::showThumbResult(int index, const ViewResult& r) {
    Thumb& t = m_thumbs[size_t(index)];
    const QString title = viewTitle(r.view);
    if (r.status == ViewResult::Status::Saved) {
        const QPixmap img(r.targetPath);
        if (!img.isNull()) {
            t.source = img.scaled(360, 360, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            t.path = r.targetPath;
            t.label->setText(QString());
            t.label->setToolTip(title + QStringLiteral("\n") + QDir::toNativeSeparators(r.targetPath));
            t.label->setCursor(Qt::PointingHandCursor);
            setProp(t.label, "state", QStringLiteral("ok"));
            refreshThumb(index);
            return;
        }
    }
    QString reason = r.message.isEmpty() ? statusText(r.status) : r.message;
    if (r.status == ViewResult::Status::Saved) reason = QStringLiteral("не удалось показать файл");
    QString shortReason = reason.simplified();
    if (shortReason.size() > 70) shortReason = shortReason.left(69) + QStringLiteral("…");
    setThumbPlaceholder(index, QStringLiteral("✘ ") + shortReason, "error", title + QStringLiteral(": ") + reason);
}

void MainWindow::refreshThumb(int index) {
    Thumb& t = m_thumbs[size_t(index)];
    if (t.source.isNull()) return;
    const QSize target = t.label->size() - QSize(4, 4);
    if (target.width() < 8 || target.height() < 8) return;
    t.label->setPixmap(t.source.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    for (int i = 0; i < int(m_thumbs.size()); ++i) refreshThumb(i);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::Resize) {
        for (int i = 0; i < int(m_thumbs.size()); ++i)
            if (watched == m_thumbs[size_t(i)].label) refreshThumb(i);
    } else if (event->type() == QEvent::MouseButtonRelease) {
        for (const Thumb& t : m_thumbs) {
            if (watched == t.label && !t.path.isEmpty()) {
                QDesktopServices::openUrl(QUrl::fromLocalFile(t.path));
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::showEvent(QShowEvent* event) {
    QMainWindow::showEvent(event);
    // The splitter state is applied once the window has its real size: restoring earlier would
    // scale the saved column widths to the not yet laid out splitter.
    if (m_splitterRestored) return;
    m_splitterRestored = true;
    if (!m_settings) return;
    const QByteArray state = m_settings->value(QStringLiteral("ui/splitter")).toByteArray();
    if (state.isEmpty()) return;
    QTimer::singleShot(0, this, [this, state]() { m_splitter->restoreState(state); });
}

void MainWindow::saveUiState() {
    if (!m_settings) return;
    m_settings->setValue(QStringLiteral("ui/splitter"), m_splitter->saveState());
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (m_settings) {
        m_settings->setValue(QStringLiteral("ui/geometry"), saveGeometry());
        saveUiState();
    }
    if (m_job) m_job->cancel();
    event->accept();
}

}  // namespace ms
