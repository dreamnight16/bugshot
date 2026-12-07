#include "ui/main_window.h"

#include "core/annotation_renderer.h"
#include "core/commands.h"
#include "core/geometry.h"
#include "infra/session_store.h"
#include "platform/win/screen_capture.h"
#include "platform/win/uia_probe.h"
#include "platform/win/window_capture.h"
#include "ui/canvas_widget.h"
#include "ui/capture_overlay.h"
#include "ui/icons.h"
#include "ui/uia_probe_runner.h"
#include "ui/window_capture_runner.h"

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QCloseEvent>
#include <QCursor>
#include <QDir>
#include <QFileDialog>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QFrame>
#include <QHBoxLayout>
#include <QImage>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QUndoStack>
#include <QVBoxLayout>

#include <algorithm>

namespace bugshot {
namespace {

QLabel *kicker(const QString &text)
{
    auto *label = new QLabel(text);
    label->setObjectName(QStringLiteral("Kicker"));
    return label;
}

QFrame *rule()
{
    auto *line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("background:#2A2438;border:none;"));
    return line;
}

QFont displayFont(qreal pixelSize)
{
    const QStringList families = QFontDatabase::families();
    QFont font;
    if (families.contains(QStringLiteral("Dela Gothic One")))
        font.setFamily(QStringLiteral("Dela Gothic One"));
    else if (families.contains(QStringLiteral("Segoe UI Black")))
        font.setFamily(QStringLiteral("Segoe UI Black"));
    else
        font.setFamily(QStringLiteral("Segoe UI"));
    font.setPixelSize(static_cast<int>(pixelSize));
    font.setBold(true);
    return font;
}

QFont monoFont(qreal pixelSize)
{
    QFont font(QStringLiteral("IBM Plex Mono"));
    font.setStyleHint(QFont::Monospace);
    font.setPixelSize(static_cast<int>(pixelSize));
    return font;
}

int monitorUnderCursor(const platform::DesktopFrame &frame)
{
    const QPoint cursor = QCursor::pos();
    for (int i = 0; i < frame.monitors.size(); ++i) {
        if (frame.monitors.at(i).logical.contains(cursor))
            return i;
    }
    for (int i = 0; i < frame.monitors.size(); ++i) {
        if (frame.monitors.at(i).primary)
            return i;
    }
    return frame.monitors.isEmpty() ? -1 : 0;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , undoStack_(new QUndoStack(this))
{
    setWindowTitle(QStringLiteral("Bugshot"));
    resize(1320, 860);
    setMinimumSize(980, 640);
    buildUi();
    applyStyle();
    connectSignals();
    syncInspector();
}

void MainWindow::buildUi()
{
    auto *central = new QWidget;
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *header = new QFrame;
    header->setObjectName(QStringLiteral("Header"));
    header->setFixedHeight(76);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(24, 0, 24, 0);
    headerLayout->setSpacing(12);

    auto *mark = new QLabel(QStringLiteral("BUGSHOT"));
    mark->setObjectName(QStringLiteral("Wordmark"));
    headerLayout->addWidget(mark);

    auto *tagWrap = new QWidget;
    tagWrap->setObjectName(QStringLiteral("Tag"));
    auto *tagLayout = new QVBoxLayout(tagWrap);
    tagLayout->setContentsMargins(0, 18, 0, 16);
    tagLayout->setSpacing(2);
    auto *tag = new QLabel(QStringLiteral("DESKTOP CAPTURE"));
    tag->setObjectName(QStringLiteral("Kicker"));
    auto *tagSub = new QLabel(QStringLiteral("QT 6 / C++20"));
    tagSub->setObjectName(QStringLiteral("Kicker"));
    tagSub->setStyleSheet(QStringLiteral("color:#4238FF;"));
    tagLayout->addWidget(tag);
    tagLayout->addWidget(tagSub);
    headerLayout->addWidget(tagWrap);
    headerLayout->addStretch(1);

    auto *capture = new QPushButton(QStringLiteral("CAPTURE"));
    capture->setObjectName(QStringLiteral("Accent"));
    capture->setToolTip(QStringLiteral("Capture the display under the cursor"));
    connect(capture, &QPushButton::clicked, this, &MainWindow::captureFullScreen);
    headerLayout->addWidget(capture);

    auto *region = new QPushButton(QStringLiteral("REGION"));
    region->setToolTip(QStringLiteral("Drag a region on any display"));
    connect(region, &QPushButton::clicked, this, &MainWindow::beginRegionCapture);
    headerLayout->addWidget(region);

    windowButton_ = new QPushButton(QStringLiteral("WINDOW"));
    windowButton_->setToolTip(QStringLiteral("Capture a visible top-level window"));
    connect(windowButton_, &QPushButton::clicked, this, &MainWindow::openWindowMenu);
    headerLayout->addWidget(windowButton_);

    uiaButton_ = new QPushButton(QStringLiteral("UIA"));
    uiaButton_->setToolTip(QStringLiteral("Probe the foreground window with UI Automation"));
    connect(uiaButton_, &QPushButton::clicked, this, &MainWindow::probeAutomation);
    headerLayout->addWidget(uiaButton_);

    auto *divider = new QFrame;
    divider->setFrameShape(QFrame::VLine);
    divider->setFixedWidth(1);
    divider->setFixedHeight(28);
    divider->setStyleSheet(QStringLiteral("background:#2A2438;border:none;"));
    headerLayout->addWidget(divider);

    undoButton_ = new QToolButton;
    undoButton_->setIcon(ui::toolIcon(QStringLiteral("undo")));
    undoButton_->setIconSize(QSize(20, 20));
    undoButton_->setFixedSize(34, 34);
    undoButton_->setToolTip(QStringLiteral("Undo (Ctrl+Z)"));
    undoButton_->setEnabled(false);
    connect(undoButton_, &QToolButton::clicked, undoStack_, &QUndoStack::undo);
    headerLayout->addWidget(undoButton_);

    redoButton_ = new QToolButton;
    redoButton_->setIcon(ui::toolIcon(QStringLiteral("redo")));
    redoButton_->setIconSize(QSize(20, 20));
    redoButton_->setFixedSize(34, 34);
    redoButton_->setToolTip(QStringLiteral("Redo (Ctrl+Y)"));
    redoButton_->setEnabled(false);
    connect(redoButton_, &QToolButton::clicked, undoStack_, &QUndoStack::redo);
    headerLayout->addWidget(redoButton_);

    auto *save = new QPushButton(QStringLiteral("SAVE"));
    save->setToolTip(QStringLiteral("Save the editable session"));
    connect(save, &QPushButton::clicked, this, &MainWindow::saveSessionToDisk);
    headerLayout->addWidget(save);

    auto *open = new QPushButton(QStringLiteral("OPEN"));
    open->setToolTip(QStringLiteral("Open the most recent session"));
    connect(open, &QPushButton::clicked, this, &MainWindow::openLatestSession);
    headerLayout->addWidget(open);

    auto *exportButton = new QPushButton(QStringLiteral("EXPORT"));
    exportButton->setToolTip(QStringLiteral("Write PNG, Markdown and JSON"));
    connect(exportButton, &QPushButton::clicked, this, &MainWindow::exportBundle);
    headerLayout->addWidget(exportButton);

    root->addWidget(header);

    auto *body = new QWidget;
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    auto *rail = new QFrame;
    rail->setObjectName(QStringLiteral("Rail"));
    rail->setFixedWidth(78);
    auto *railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(9, 16, 9, 14);
    railLayout->setSpacing(6);

    toolGroup_ = new QButtonGroup(this);
    toolGroup_->setExclusive(true);
    const QStringList toolNames{QStringLiteral("SELECT"), QStringLiteral("ARROW"),
                                QStringLiteral("BOX"), QStringLiteral("INK"),
                                QStringLiteral("PIN"), QStringLiteral("REDACT")};
    const QStringList toolIcons{QStringLiteral("select"), QStringLiteral("arrow"),
                                QStringLiteral("rect"), QStringLiteral("ink"),
                                QStringLiteral("pin"), QStringLiteral("redact")};
    const QStringList toolTips{
        QStringLiteral("Select a mark (V)"), QStringLiteral("Arrow (A)"),
        QStringLiteral("Rectangle (R)"), QStringLiteral("Freehand (F)"),
        QStringLiteral("Numbered pin (P)"), QStringLiteral("Redact an area (X)")};

    for (int i = 0; i < toolNames.size(); ++i) {
        auto *button = new QToolButton;
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setIcon(ui::toolIcon(toolIcons.at(i)));
        button->setIconSize(QSize(22, 22));
        button->setFixedSize(58, 62);
        button->setText(toolNames.at(i));
        button->setToolTip(toolTips.at(i));
        button->setCheckable(true);
        toolGroup_->addButton(button, i);
        toolButtons_.append(button);
        railLayout->addWidget(button, 0, Qt::AlignHCenter);
    }

    railLayout->addSpacing(10);
    railLayout->addWidget(rule());
    railLayout->addStretch(1);
    auto *dndl = new QLabel(QStringLiteral("DNDL\n2.0"));
    dndl->setObjectName(QStringLiteral("Kicker"));
    dndl->setAlignment(Qt::AlignCenter);
    railLayout->addWidget(dndl);

    canvas_ = new CanvasWidget(&document_);
    toolButtons_.at(1)->setChecked(true);
    bodyLayout->addWidget(rail);

    auto *canvasScroll = new QScrollArea;
    canvasScroll->setWidgetResizable(true);
    canvasScroll->setFrameShape(QFrame::NoFrame);
    canvasScroll->setWidget(canvas_);
    canvasScroll->setAlignment(Qt::AlignCenter);
    canvasScroll->setStyleSheet(QStringLiteral("QScrollArea{background:#0C0A17;border:none;}"));
    bodyLayout->addWidget(canvasScroll, 1);

    auto *inspector = new QFrame;
    inspector->setObjectName(QStringLiteral("Inspector"));
    inspector->setFixedWidth(310);
    auto *inspectorLayout = new QVBoxLayout(inspector);
    inspectorLayout->setContentsMargins(22, 24, 22, 20);
    inspectorLayout->setSpacing(10);

    inspectorLayout->addWidget(kicker(QStringLiteral("INSPECTOR")));
    sourceLabel_ = new QLabel(QStringLiteral("No capture"));
    sourceLabel_->setObjectName(QStringLiteral("Source"));
    sourceLabel_->setWordWrap(true);
    inspectorLayout->addWidget(sourceLabel_);

    sizeLabel_ = new QLabel(QStringLiteral("0 x 0 PX"));
    sizeLabel_->setObjectName(QStringLiteral("Mono"));
    inspectorLayout->addWidget(sizeLabel_);

    marksLabel_ = new QLabel(QStringLiteral("0 MARKS"));
    marksLabel_->setObjectName(QStringLiteral("Mono"));
    inspectorLayout->addWidget(marksLabel_);

    inspectorLayout->addSpacing(8);
    inspectorLayout->addWidget(rule());
    inspectorLayout->addSpacing(8);

    inspectorLayout->addWidget(kicker(QStringLiteral("NOTE")));
    noteEdit_ = new QLineEdit;
    noteEdit_->setPlaceholderText(QStringLiteral("Attach a note to the selected mark."));
    noteEdit_->setEnabled(false);
    inspectorLayout->addWidget(noteEdit_);

    selectionLabel_ = new QLabel(QStringLiteral("NO MARK SELECTED"));
    selectionLabel_->setObjectName(QStringLiteral("Kicker"));
    selectionLabel_->setWordWrap(true);
    inspectorLayout->addWidget(selectionLabel_);

    inspectorLayout->addSpacing(12);
    inspectorLayout->addWidget(kicker(QStringLiteral("UI AUTOMATION")));
    uiaLabel_ = new QLabel(QStringLiteral("NOT PROBED"));
    uiaLabel_->setObjectName(QStringLiteral("Kicker"));
    uiaLabel_->setWordWrap(true);
    inspectorLayout->addWidget(uiaLabel_);

    inspectorLayout->addStretch(1);
    inspectorLayout->addWidget(rule());
    inspectorLayout->addSpacing(8);
    inspectorLayout->addWidget(kicker(QStringLiteral("EXPORT")));

    auto *exportBundle = new QPushButton(QStringLiteral("EXPORT BUNDLE"));
    exportBundle->setObjectName(QStringLiteral("Primary"));
    connect(exportBundle, &QPushButton::clicked, this, &MainWindow::exportBundle);
    inspectorLayout->addWidget(exportBundle);

    auto *copy = new QPushButton(QStringLiteral("COPY MARKDOWN"));
    connect(copy, &QPushButton::clicked, this, &MainWindow::copyMarkdown);
    inspectorLayout->addWidget(copy);

    auto *exportHint = new QLabel(QStringLiteral("PNG + MARKDOWN + JSON"));
    exportHint->setObjectName(QStringLiteral("Kicker"));
    inspectorLayout->addWidget(exportHint);

    bodyLayout->addWidget(inspector);
    root->addWidget(body, 1);

    auto *footer = new QFrame;
    footer->setObjectName(QStringLiteral("Footer"));
    footer->setFixedHeight(34);
    auto *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(24, 0, 24, 0);
    statusLabel_ = new QLabel(QStringLiteral("Ready. Capture a display to begin."));
    statusLabel_->setObjectName(QStringLiteral("Mono"));
    footerLayout->addWidget(statusLabel_);
    footerLayout->addStretch(1);
    auto *shortcuts = new QLabel(QStringLiteral("V A R F P X  ·  CTRL+Z  ·  DEL"));
    shortcuts->setObjectName(QStringLiteral("Kicker"));
    footerLayout->addWidget(shortcuts);
    root->addWidget(footer);

    setCentralWidget(central);

    auto *undoAction = new QAction(this);
    undoAction->setShortcut(QKeySequence::Undo);
    addAction(undoAction);
    connect(undoAction, &QAction::triggered, undoStack_, &QUndoStack::undo);

    auto *redoAction = new QAction(this);
    redoAction->setShortcut(QKeySequence::Redo);
    addAction(redoAction);
    connect(redoAction, &QAction::triggered, undoStack_, &QUndoStack::redo);

    deleteAction_ = new QAction(this);
    deleteAction_->setShortcut(QKeySequence::Delete);
    addAction(deleteAction_);
    deleteAction_->setEnabled(false);
    connect(deleteAction_, &QAction::triggered, this, &MainWindow::deleteSelected);

    auto *fullShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+1")), this);
    connect(fullShortcut, &QShortcut::activated, this, &MainWindow::captureFullScreen);
    auto *regionShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+2")), this);
    connect(regionShortcut, &QShortcut::activated, this, &MainWindow::beginRegionCapture);

    resize(1320, 860);
}

void MainWindow::applyStyle()
{
    setStyleSheet(QStringLiteral(R"QSS(
QMainWindow, QWidget { background:#0C0A17; color:#F6EEDB; font-family:"M PLUS Rounded 1c","Segoe UI"; font-size:13px; }
QLabel { background:transparent; }
QFrame#Header { background:#12101C; border-bottom:1px solid #2A2438; }
QWidget#Tag { background:transparent; }
QFrame#Rail { background:#12101C; border-right:1px solid #2A2438; }
QFrame#Inspector { background:#12101C; border-left:1px solid #2A2438; }
QFrame#Footer { background:#12101C; border-top:1px solid #2A2438; }
QLabel#Wordmark { font-family:"Dela Gothic One","Segoe UI Black"; font-size:21px; letter-spacing:1px; color:#F6EEDB; }
QLabel#Kicker { color:#8B8499; font-family:"IBM Plex Mono","Consolas"; font-size:10px; }
QLabel#Source { font-size:17px; font-weight:600; color:#F6EEDB; }
QLabel#Mono { color:#8B8499; font-family:"IBM Plex Mono","Consolas"; font-size:11px; }
QPushButton { border:1px solid #3B3350; background:transparent; color:#F6EEDB; padding:8px 12px; border-radius:4px; font-family:"IBM Plex Mono","Consolas"; font-size:10px; }
QPushButton:hover { border-color:#E4FF4F; color:#E4FF4F; }
QPushButton#Accent { background:#E4FF4F; border-color:#E4FF4F; color:#12101F; font-weight:700; }
QPushButton#Accent:hover { background:#F0FF8A; }
QPushButton#Primary { background:#4238FF; border-color:#6E66FF; color:#F6EEDB; font-weight:700; }
QPushButton#Primary:hover { background:#5A51FF; }
QPushButton:disabled { color:#5A536B; border-color:#2A2438; }
QToolButton { border:1px solid transparent; border-radius:4px; color:#8B8499; padding:3px; font-family:"IBM Plex Mono","Consolas"; font-size:9px; }
QToolButton:hover { color:#F6EEDB; background:#1C1828; }
QToolButton:checked { color:#12101F; background:#E4FF4F; border-color:#E4FF4F; }
QLineEdit { background:#0C0A17; border:1px solid #3B3350; border-radius:4px; padding:8px; color:#F6EEDB; selection-background-color:#4238FF; }
QLineEdit:focus { border-color:#E4FF4F; }
QLineEdit:disabled { color:#5A536B; border-color:#2A2438; }
QMenu { background:#12101C; border:1px solid #3B3350; color:#F6EEDB; padding:4px; }
QMenu::item { padding:7px 24px 7px 12px; }
QMenu::item:selected { background:#E4FF4F; color:#12101F; }
QMenu::item:disabled { color:#5A536B; }
)QSS"));
}

void MainWindow::connectSignals()
{
    connect(&document_, &Document::contentChanged, this, [this] {
        if (canvas_)
            canvas_->update();
        syncInspector();
    });
    connect(&document_, &Document::selectionChanged, this, [this] {
        if (canvas_)
            canvas_->update();
        syncInspector();
    });
    connect(&document_, &Document::imageChanged, this, [this] {
        if (canvas_)
            canvas_->update();
        syncInspector();
    });
    connect(canvas_, &CanvasWidget::annotationRequested, this, &MainWindow::addAnnotation);
    connect(canvas_, &CanvasWidget::deleteRequested, this, [this](int) { deleteSelected(); });
    connect(canvas_, &CanvasWidget::toolChanged, this, [this](CanvasWidget::Tool) {
        syncToolButtons();
    });
    connect(toolGroup_, &QButtonGroup::idClicked, this, [this](int id) {
        selectTool(static_cast<CanvasWidget::Tool>(id));
    });
    connect(undoStack_, &QUndoStack::canUndoChanged, undoButton_, &QWidget::setEnabled);
    connect(undoStack_, &QUndoStack::canRedoChanged, redoButton_, &QWidget::setEnabled);
    connect(noteEdit_, &QLineEdit::editingFinished, this, [this] {
        if (loadingNote_ || document_.selectedIndex() < 0)
            return;
        const int index = document_.selectedIndex();
        if (index >= document_.annotationCount())
            return;
        const QString text = noteEdit_->text();
        if (document_.annotations().at(index).comment == text)
            return;
        undoStack_->push(new SetCommentCommand(&document_, index, text));
        setStatus(QStringLiteral("Note saved with the selected mark."));
    });

#ifdef Q_OS_WIN
    uiaProbe_ = new UiaProbeRunner(this);
    uiaProbe_->setProbe([] { return platform::probeForegroundWindow(); });
    connect(uiaProbe_, &UiaProbeRunner::finished, this, [this](const UiaSnapshot &snapshot) {
        if (closing_)
            return;
        if (uiaButton_)
            uiaButton_->setEnabled(true);
        if (!snapshot.available) {
            setStatus(QStringLiteral("UI Automation failed: %1").arg(snapshot.error));
            return;
        }
        document_.setUiaSnapshot(snapshot);
        setStatus(QStringLiteral("UI Automation: %1 nodes from \"%2\" in %3 ms.")
                      .arg(snapshot.nodeCount())
                      .arg(snapshot.windowTitle)
                      .arg(snapshot.elapsedMs));
    });

    windowCapture_ = new WindowCaptureRunner(this);
    windowCapture_->setCapture([](HWND window) { return platform::captureWindow(window); });
    connect(windowCapture_, &WindowCaptureRunner::finished, this,
            [this](const WindowCaptureOutcome &outcome) {
                if (closing_)
                    return;
                if (windowButton_)
                    windowButton_->setEnabled(true);
                if (!outcome.ok) {
                    setStatus(QStringLiteral("Window capture failed: %1. The current document was kept.")
                                  .arg(outcome.error));
                    return;
                }
                setCapture(outcome.image, outcome.title);
            });
#endif
}

void MainWindow::selectTool(CanvasWidget::Tool tool)
{
    canvas_->setTool(tool);
    syncToolButtons();
}

void MainWindow::syncToolButtons()
{
    const int index = static_cast<int>(canvas_->tool());
    if (index >= 0 && index < toolButtons_.size())
        toolButtons_.at(index)->setChecked(true);
}

void MainWindow::syncInspector()
{
    sourceLabel_->setText(sourceName_.isEmpty() ? QStringLiteral("No capture") : sourceName_);
    if (document_.hasImage()) {
        sizeLabel_->setText(QStringLiteral("%1 x %2 PX")
                                .arg(document_.image().width())
                                .arg(document_.image().height()));
    } else {
        sizeLabel_->setText(QStringLiteral("NO PIXELS"));
    }
    marksLabel_->setText(QStringLiteral("%1 MARK%2")
                             .arg(document_.annotationCount())
                             .arg(document_.annotationCount() == 1 ? QString() : QStringLiteral("S")));

    const Annotation *selected = document_.selectedAnnotation();
    deleteAction_->setEnabled(selected != nullptr);
    loadingNote_ = true;
    if (selected) {
        noteEdit_->setEnabled(true);
        noteEdit_->setText(selected->comment);
        noteEdit_->setCursorPosition(0);
        QString position;
        if (!selected->points.isEmpty()) {
            position = QStringLiteral("%1, %2")
                           .arg(qRound(selected->points.first().x()))
                           .arg(qRound(selected->points.first().y()));
        }
        selectionLabel_->setText(QStringLiteral("%1  /  %2")
                                     .arg(annotationTypeName(selected->type).toUpper(), position));
    } else {
        noteEdit_->setEnabled(false);
        noteEdit_->clear();
        selectionLabel_->setText(QStringLiteral("NO MARK SELECTED"));
    }
    loadingNote_ = false;

    const UiaSnapshot &uia = document_.uiaSnapshot();
    if (uia.available) {
        const QString suffix = uia.truncated ? QStringLiteral(" · TRUNCATED") : QString();
        uiaLabel_->setText(QStringLiteral("%1\n%2 NODES · %3 MS%4")
                               .arg(uia.windowTitle.isEmpty() ? QStringLiteral("(untitled)")
                                                            : uia.windowTitle)
                               .arg(uia.nodeCount())
                               .arg(uia.elapsedMs)
                               .arg(suffix));
    } else {
        uiaLabel_->setText(QStringLiteral("NOT PROBED"));
    }
}

void MainWindow::probeAutomation()
{
#ifdef Q_OS_WIN
    if (closing_ || uiaTimerPending_ || !uiaProbe_ || uiaProbe_->isRunning())
        return;
    uiaTimerPending_ = true;
    uiaButton_->setEnabled(false);
    setStatus(QStringLiteral("UI Automation: focus the target window within 3 seconds."));
    QTimer::singleShot(3000, this, [this] {
        uiaTimerPending_ = false;
        if (closing_)
            return;
        setStatus(QStringLiteral("UI Automation: probing the foreground window."));
        if (!uiaProbe_->start()) {
            uiaButton_->setEnabled(true);
            setStatus(QStringLiteral("UI Automation: a probe is already running."));
        }
    });
#else
    setStatus(QStringLiteral("UI Automation is only implemented on Windows."));
#endif
}

void MainWindow::openWindowMenu()
{
#ifdef Q_OS_WIN
    if (closing_ || !windowCapture_ || windowCapture_->isRunning())
        return;
    const QList<platform::TopLevelWindow> windows = platform::enumerateTopLevelWindows();
    if (windows.isEmpty()) {
        setStatus(QStringLiteral("No capturable top-level windows were found."));
        return;
    }

    QMenu menu(this);
    menu.setMinimumWidth(360);
    for (const platform::TopLevelWindow &window : windows) {
        QString label = window.title;
        label.replace(QLatin1Char('&'), QStringLiteral("&&"));
        if (label.size() > 72)
            label = label.left(69) + QStringLiteral("...");
        QAction *action = menu.addAction(label);
        action->setToolTip(window.title);
        const quintptr handle = reinterpret_cast<quintptr>(window.handle);
        connect(action, &QAction::triggered, this, [this, handle, title = window.title] {
            startWindowCapture(handle, title);
        });
    }
    if (windowButton_)
        menu.exec(windowButton_->mapToGlobal(QPoint(0, windowButton_->height())));
#else
    setStatus(QStringLiteral("Window capture is only implemented on Windows."));
#endif
}

void MainWindow::startWindowCapture(quintptr window, const QString &title)
{
#ifdef Q_OS_WIN
    if (closing_ || !windowCapture_ || windowCapture_->isRunning())
        return;
    if (windowButton_)
        windowButton_->setEnabled(false);
    setStatus(QStringLiteral("Capturing window \"%1\"...").arg(title));
    if (!windowCapture_->start(reinterpret_cast<HWND>(window), title)) {
        if (windowButton_)
            windowButton_->setEnabled(true);
        setStatus(QStringLiteral("Window capture could not start; another capture is running."));
    }
#else
    Q_UNUSED(window)
    Q_UNUSED(title)
    setStatus(QStringLiteral("Window capture is only implemented on Windows."));
#endif
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    closing_ = true;
    uiaTimerPending_ = false;
    if (uiaButton_)
        uiaButton_->setEnabled(false);
    if (windowButton_)
        windowButton_->setEnabled(false);
    QMainWindow::closeEvent(event);
}

void MainWindow::addAnnotation(const Annotation &annotation)
{
    undoStack_->push(new AddAnnotationCommand(&document_, annotation));
    if (document_.annotationCount() > 0)
        document_.setSelectedIndex(document_.annotationCount() - 1);
    canvas_->setFocus(Qt::MouseFocusReason);
    if (annotation.type == AnnotationType::Redaction)
        setStatus(QStringLiteral("Redaction added. It is baked into exported pixels."));
    else
        setStatus(QStringLiteral("Mark added. Add a note in the inspector or keep drawing."));
}

void MainWindow::deleteSelected()
{
    const int index = document_.selectedIndex();
    if (index < 0 || index >= document_.annotationCount())
        return;
    undoStack_->push(new RemoveAnnotationCommand(&document_, index));
    setStatus(QStringLiteral("Mark removed. Ctrl+Z restores it."));
}

void MainWindow::setCapture(const QImage &image, const QString &source)
{
    document_.setImage(image);
    undoStack_->clear();
    sourceName_ = source;
    setStatus(QStringLiteral("Captured %1 x %2 px from %3.")
                  .arg(image.width())
                  .arg(image.height())
                  .arg(source));
    syncInspector();
}

void MainWindow::captureFullScreen()
{
    const platform::DesktopFrame frame = platform::captureDesktop();
    if (!frame.ok()) {
        setStatus(QStringLiteral("Capture failed: %1").arg(frame.error));
        QMessageBox::warning(this, QStringLiteral("Capture failed"), frame.error);
        return;
    }
    const int index = monitorUnderCursor(frame);
    if (index < 0) {
        setStatus(QStringLiteral("No display to capture."));
        return;
    }
    const QImage image = platform::sliceForMonitor(frame, index);
    if (image.isNull()) {
        setStatus(QStringLiteral("The selected display returned an empty image."));
        return;
    }
    setCapture(image, frame.monitors.at(index).name + QStringLiteral(" · full screen"));
}

void MainWindow::beginRegionCapture()
{
    const platform::DesktopFrame frame = platform::captureDesktop();
    if (!frame.ok()) {
        setStatus(QStringLiteral("Capture failed: %1").arg(frame.error));
        QMessageBox::warning(this, QStringLiteral("Capture failed"), frame.error);
        return;
    }
    closeOverlays();

    int created = 0;
    for (int i = 0; i < frame.monitors.size(); ++i) {
        const QImage slice = platform::sliceForMonitor(frame, i);
        if (slice.isNull())
            continue;
        auto *overlay = new CaptureOverlay(slice, frame.monitors.at(i), this);
        connect(overlay, &CaptureOverlay::regionSelected, this, &MainWindow::onRegionSelected);
        connect(overlay, &CaptureOverlay::cancelled, this, [this] {
            closeOverlays();
            setStatus(QStringLiteral("Region capture cancelled."));
        });
        overlays_.append(overlay);
        ++created;
    }

    if (created == 0) {
        setStatus(QStringLiteral("No displays were available for region capture."));
        return;
    }
    setStatus(QStringLiteral("Drag on any display to select a region. Esc cancels."));
}

void MainWindow::closeOverlays()
{
    for (QPointer<CaptureOverlay> &overlay : overlays_) {
        if (overlay) {
            overlay->hide();
            overlay->deleteLater();
        }
    }
    overlays_.clear();
}

void MainWindow::onRegionSelected(const QImage &image, const QRect &physicalRect,
                                  const QString &monitorName)
{
    closeOverlays();
    if (image.isNull())
        return;
    setCapture(image, QStringLiteral("%1 · %2 x %3 at (%4, %5)")
                           .arg(monitorName)
                           .arg(physicalRect.width())
                           .arg(physicalRect.height())
                           .arg(physicalRect.x())
                           .arg(physicalRect.y()));
}

void MainWindow::saveSessionToDisk()
{
    if (!document_.hasImage()) {
        setStatus(QStringLiteral("Capture something before saving a session."));
        return;
    }
    QString directory;
    QString error;
    if (!infra::saveSession(document_, sourceName_, &directory, &error)) {
        setStatus(QStringLiteral("Save failed: %1").arg(error));
        QMessageBox::warning(this, QStringLiteral("Save failed"), error);
        return;
    }
    setStatus(QStringLiteral("Session saved to %1").arg(directory));
}

void MainWindow::openLatestSession()
{
    QString source;
    QString error;
    if (!infra::loadLatest(&document_, &source, &error)) {
        setStatus(QStringLiteral("Open failed: %1").arg(error));
        return;
    }
    undoStack_->clear();
    sourceName_ = source;
    syncInspector();
    setStatus(QStringLiteral("Opened %1 with %2 marks.")
                  .arg(source)
                  .arg(document_.annotationCount()));
}

void MainWindow::exportBundle()
{
    if (!document_.hasImage()) {
        setStatus(QStringLiteral("Capture something before exporting."));
        return;
    }
    const QString start = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const QString directory = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Export capture bundle"), start);
    if (directory.isEmpty())
        return;

    const QDateTime createdAt = document_.createdAt().isValid()
                                  ? document_.createdAt()
                                  : QDateTime::currentDateTime();
    const QString base = QStringLiteral("bugshot-")
                         + createdAt.toString(QStringLiteral("yyyyMMdd-HHmmss"));
    QString error;
    if (!infra::saveBundle(document_, directory, base, sourceName_, &error)) {
        setStatus(QStringLiteral("Export failed: %1").arg(error));
        QMessageBox::warning(this, QStringLiteral("Export failed"), error);
        return;
    }
    setStatus(QStringLiteral("Exported %1.png, .md and .json to %2").arg(base, directory));
}

void MainWindow::copyMarkdown()
{
    if (!document_.hasImage()) {
        setStatus(QStringLiteral("Capture something before copying a report."));
        return;
    }
    const QDateTime createdAt = document_.createdAt().isValid()
                                  ? document_.createdAt()
                                  : QDateTime::currentDateTime();
    const QString markdown =
        infra::documentToMarkdown(document_, sourceName_, createdAt, QString());
    QApplication::clipboard()->setText(markdown);
    setStatus(QStringLiteral("Markdown report copied to the clipboard."));
}

void MainWindow::setStatus(const QString &text)
{
    if (statusLabel_)
        statusLabel_->setText(text);
}

void MainWindow::loadDemoDocument()
{
    QImage image(1280, 800, QImage::Format_RGB32);
    image.fill(QColor(QStringLiteral("#F6EEDB")));
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.fillRect(QRect(0, 0, 1280, 64), QColor(QStringLiteral("#12101F")));
    painter.setFont(displayFont(20));
    painter.setPen(QColor(QStringLiteral("#F6EEDB")));
    painter.drawText(QRectF(28, 16, 200, 34), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("ORBIT"));
    painter.setFont(monoFont(9));
    painter.setPen(QColor(QStringLiteral("#8B8499")));
    painter.drawText(QRectF(118, 22, 280, 22), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("SUPPORT CONSOLE  /  BUILD 41"));
    painter.setPen(QColor(QStringLiteral("#E4FF4F")));
    painter.drawText(QRectF(1010, 22, 240, 22), Qt::AlignRight | Qt::AlignVCenter,
                     QStringLiteral("AGENT  A. CHEN  ·  ONLINE"));

    painter.fillRect(QRect(0, 64, 232, 736), QColor(QStringLiteral("#FFF8E7")));
    painter.setPen(QPen(QColor(QStringLiteral("#D8CCB2")), 1));
    painter.drawLine(232, 64, 232, 800);

    painter.setFont(monoFont(9));
    painter.setPen(QColor(QStringLiteral("#8B8499")));
    painter.drawText(QRectF(24, 94, 180, 20), Qt::AlignLeft, QStringLiteral("WORKSPACE"));
    const QStringList nav{QStringLiteral("Inbox"), QStringLiteral("Issues"),
                          QStringLiteral("Customers"), QStringLiteral("Releases")};
    for (int i = 0; i < nav.size(); ++i) {
        const QRectF row(12, 124 + i * 38, 208, 32);
        if (i == 0)
            painter.fillRect(row, QColor(QStringLiteral("#12101F")));
        painter.setFont(QFont(QStringLiteral("Segoe UI"), 10));
        painter.setPen(i == 0 ? QColor(QStringLiteral("#F6EEDB"))
                              : QColor(QStringLiteral("#4A4358")));
        painter.drawText(row.adjusted(14, 0, -10, 0), Qt::AlignLeft | Qt::AlignVCenter,
                         nav.at(i));
    }

    painter.setFont(displayFont(27));
    painter.setPen(QColor(QStringLiteral("#12101F")));
    painter.drawText(QRectF(280, 102, 580, 40), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("INBOX / ISSUE 204"));
    painter.setFont(monoFont(10));
    painter.setPen(QColor(QStringLiteral("#6E647C")));
    painter.drawText(QRectF(282, 146, 600, 24), Qt::AlignLeft,
                     QStringLiteral("EXPORT FAILED  ·  REPORTED 12 MIN AGO  ·  PRIORITY P1"));

    painter.setPen(QPen(QColor(QStringLiteral("#D8CCB2")), 1));
    painter.drawLine(280, 182, 918, 182);

    const QStringList senders{QStringLiteral("Maya Ikeda"), QStringLiteral("Jon Bell"),
                              QStringLiteral("Rin Sato")};
    const QStringList subjects{QStringLiteral("Export stalls at 125% scaling"),
                               QStringLiteral("CSV contains stale rows"),
                               QStringLiteral("Retry loop on empty selection")};
    const QStringList times{QStringLiteral("09:42"), QStringLiteral("09:18"),
                            QStringLiteral("08:55")};
    const QColor avatarColors[]{QColor(QStringLiteral("#C4B2FF")),
                                QColor(QStringLiteral("#55E3B8")),
                                QColor(QStringLiteral("#FFB7D1"))};
    for (int i = 0; i < 3; ++i) {
        const qreal top = 204 + i * 108;
        if (i == 0)
            painter.fillRect(QRectF(280, top - 10, 638, 96), QColor(QStringLiteral("#FFF8E7")));
        painter.setBrush(avatarColors[i]);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPointF(306, top + 26), 18, 18);
        painter.setBrush(Qt::NoBrush);
        painter.setFont(QFont(QStringLiteral("Segoe UI"), 10, QFont::DemiBold));
        painter.setPen(QColor(QStringLiteral("#12101F")));
        painter.drawText(QRectF(336, top, 300, 22), Qt::AlignLeft | Qt::AlignVCenter,
                         senders.at(i));
        painter.setFont(monoFont(9));
        painter.setPen(QColor(QStringLiteral("#6E647C")));
        painter.drawText(QRectF(820, top, 90, 22), Qt::AlignRight | Qt::AlignVCenter,
                         times.at(i));
        painter.setFont(QFont(QStringLiteral("Segoe UI"), 10, QFont::DemiBold));
        painter.setPen(QColor(QStringLiteral("#2A2438")));
        painter.drawText(QRectF(336, top + 26, 540, 22), Qt::AlignLeft | Qt::AlignVCenter,
                         subjects.at(i));
        painter.setFont(QFont(QStringLiteral("Segoe UI"), 9));
        painter.setPen(QColor(QStringLiteral("#6E647C")));
        const QString snippet = i == 0
                                    ? QStringLiteral("Screenshot attached. The retry button stays disabled.")
                                    : QStringLiteral("Details and reproduction steps are in the thread.");
        painter.drawText(QRectF(336, top + 48, 540, 22), Qt::AlignLeft | Qt::AlignVCenter,
                         snippet);
        painter.setPen(QPen(QColor(QStringLiteral("#E4DAC4")), 1));
        painter.drawLine(280, top + 80, 918, top + 80);
    }

    painter.fillRect(QRect(950, 64, 330, 736), QColor(QStringLiteral("#FFF8E7")));
    painter.setPen(QPen(QColor(QStringLiteral("#D8CCB2")), 1));
    painter.drawLine(950, 64, 950, 800);

    painter.setFont(monoFont(9));
    painter.setPen(QColor(QStringLiteral("#FF5B7C")));
    painter.drawText(QRectF(980, 94, 260, 20), Qt::AlignLeft,
                     QStringLiteral("ACTIVE INCIDENT  /  P1"));
    painter.setFont(displayFont(21));
    painter.setPen(QColor(QStringLiteral("#12101F")));
    painter.drawText(QRectF(980, 122, 260, 62), Qt::TextWordWrap,
                     QStringLiteral("EXPORT FAILS AT 125% SCALE"));
    painter.setFont(QFont(QStringLiteral("Segoe UI"), 9));
    painter.setPen(QColor(QStringLiteral("#4A4358")));
    painter.drawText(QRectF(980, 190, 260, 105), Qt::TextWordWrap,
                     QStringLiteral("The export job returns before the DPI-scaled canvas is "
                                    "committed. Reproduction: 125% scaling, select a region, "
                                    "then retry while the progress bar is active."));
    painter.setFont(monoFont(9));
    painter.setPen(QColor(QStringLiteral("#8B8499")));
    painter.drawText(QRectF(980, 308, 260, 20), Qt::AlignLeft,
                     QStringLiteral("CUSTOMER IMPACT"));
    painter.setPen(QColor(QStringLiteral("#12101F")));
    painter.drawText(QRectF(980, 330, 260, 60), Qt::TextWordWrap,
                     QStringLiteral("3 reports in 24h · Windows 11 · 125% and 150%"));

    painter.fillRect(QRectF(980, 408, 260, 1), QColor(QStringLiteral("#D8CCB2")));
    painter.setFont(monoFont(9));
    painter.setPen(QColor(QStringLiteral("#8B8499")));
    painter.drawText(QRectF(980, 428, 260, 20), Qt::AlignLeft,
                     QStringLiteral("ATTACHMENT"));
    painter.setPen(QPen(QColor(QStringLiteral("#D8CCB2")), 1));
    painter.setBrush(QColor(QStringLiteral("#F6EEDB")));
    painter.drawRect(QRectF(980, 452, 260, 90));
    painter.setFont(monoFont(9));
    painter.setPen(QColor(QStringLiteral("#4A4358")));
    painter.drawText(QRectF(994, 466, 230, 20), Qt::AlignLeft,
                     QStringLiteral("screen-2026-12-06.png"));
    painter.setPen(QColor(QStringLiteral("#8B8499")));
    painter.drawText(QRectF(994, 490, 230, 20), Qt::AlignLeft,
                     QStringLiteral("1280 x 800  ·  248 KB"));

    painter.setBrush(QColor(QStringLiteral("#FF5B7C")));
    painter.setPen(Qt::NoPen);
    painter.drawRect(QRectF(980, 596, 260, 52));
    painter.setFont(monoFont(11));
    painter.setPen(QColor(QStringLiteral("#12101F")));
    painter.drawText(QRectF(980, 596, 260, 52), Qt::AlignCenter,
                     QStringLiteral("RETRY EXPORT"));

    painter.setFont(monoFont(9));
    painter.setPen(QColor(QStringLiteral("#8B8499")));
    painter.drawText(QRectF(980, 678, 260, 20), Qt::AlignLeft,
                     QStringLiteral("SIGNED IN AS"));
    painter.setFont(monoFont(10));
    painter.setPen(QColor(QStringLiteral("#12101F")));
    painter.drawText(QRectF(980, 700, 260, 22), Qt::AlignLeft,
                     QStringLiteral("alex@example.com"));

    painter.fillRect(QRect(0, 778, 1280, 22), QColor(QStringLiteral("#12101F")));
    painter.setFont(monoFont(8));
    painter.setPen(QColor(QStringLiteral("#8B8499")));
    painter.drawText(QRectF(20, 779, 600, 20), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("ORBIT SUPPORT  ·  SESSION 4F2A  ·  UTC+08:00"));

    painter.end();

    document_.setImage(image);
    sourceName_ = QStringLiteral("Demo · Orbit support console");

    Annotation box;
    box.type = AnnotationType::Rectangle;
    box.points = {QPointF(974, 590), QPointF(1246, 654)};
    box.color = QColor(QStringLiteral("#4238FF"));
    box.width = 3.0;
    box.comment = QStringLiteral("Retry stays disabled while the progress bar is active.");
    document_.addAnnotation(box);

    Annotation arrow;
    arrow.type = AnnotationType::Arrow;
    arrow.points = {QPointF(900, 470), QPointF(1040, 606)};
    arrow.color = QColor(QStringLiteral("#4238FF"));
    arrow.width = 3.0;
    arrow.comment = QStringLiteral("Attachment is 1280 x 800; the export reports 1600 x 1000.");
    document_.addAnnotation(arrow);

    Annotation pin;
    pin.type = AnnotationType::Pin;
    pin.points = {QPointF(306, 230)};
    pin.number = 1;
    pin.comment = QStringLiteral("Avatar is clipped at 125% DPI.");
    document_.addAnnotation(pin);

    Annotation pinTwo;
    pinTwo.type = AnnotationType::Pin;
    pinTwo.points = {QPointF(1120, 710)};
    pinTwo.number = 2;
    pinTwo.comment = QStringLiteral("Redacted before sharing.");
    document_.addAnnotation(pinTwo);

    Annotation redaction;
    redaction.type = AnnotationType::Redaction;
    redaction.points = {QPointF(980, 698), QPointF(1190, 724)};
    redaction.color = QColor(Qt::black);
    document_.addAnnotation(redaction);

    undoStack_->clear();
    document_.setSelectedIndex(0);
    syncInspector();
    setStatus(QStringLiteral("Demo capture loaded. Select a mark to edit its note."));
}

} // namespace bugshot
