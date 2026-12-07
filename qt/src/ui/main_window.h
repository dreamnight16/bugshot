#pragma once

#include "core/document.h"
#include "ui/canvas_widget.h"

#include <QMainWindow>
#include <QPointer>
#include <QVector>

class QAction;
class QButtonGroup;
class QCloseEvent;
class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;
class QUndoStack;

namespace bugshot {

class CaptureOverlay;
class UiaProbeRunner;
class WindowCaptureRunner;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    void loadDemoDocument();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();
    void applyStyle();
    void connectSignals();

    void captureFullScreen();
    void beginRegionCapture();
    void openWindowMenu();
    void startWindowCapture(quintptr window, const QString &title);
    void closeOverlays();
    void onRegionSelected(const QImage &image, const QRect &physicalRect,
                          const QString &monitorName);
    void setCapture(const QImage &image, const QString &source);

    void addAnnotation(const Annotation &annotation);
    void deleteSelected();
    void selectTool(CanvasWidget::Tool tool);
    void syncToolButtons();
    void syncInspector();

    void probeAutomation();
    void saveSessionToDisk();
    void openLatestSession();
    void exportBundle();
    void copyMarkdown();
    void setStatus(const QString &text);

    Document document_;
    QUndoStack *undoStack_ = nullptr;
    CanvasWidget *canvas_ = nullptr;
    QButtonGroup *toolGroup_ = nullptr;
    QVector<QToolButton *> toolButtons_;
    QVector<QPointer<CaptureOverlay>> overlays_;

    QLabel *sourceLabel_ = nullptr;
    QLabel *sizeLabel_ = nullptr;
    QLabel *marksLabel_ = nullptr;
    QLabel *selectionLabel_ = nullptr;
    QLabel *uiaLabel_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QLineEdit *noteEdit_ = nullptr;
    QAction *deleteAction_ = nullptr;
    QToolButton *undoButton_ = nullptr;
    QToolButton *redoButton_ = nullptr;
    QPushButton *uiaButton_ = nullptr;
    UiaProbeRunner *uiaProbe_ = nullptr;
    QPushButton *windowButton_ = nullptr;
    WindowCaptureRunner *windowCapture_ = nullptr;

    QString sourceName_ = QStringLiteral("No capture");
    bool closing_ = false;
    bool uiaTimerPending_ = false;
    bool loadingNote_ = false;
};

} // namespace bugshot
