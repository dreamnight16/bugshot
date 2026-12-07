#pragma once

#include "core/document.h"
#include "ui/canvas_widget.h"

#include <QDateTime>
#include <QMainWindow>
#include <QPointer>
#include <QVector>

class QAction;
class QButtonGroup;
class QLabel;
class QLineEdit;
class QToolButton;
class QUndoStack;

namespace bugshot {

class CaptureOverlay;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    void loadDemoDocument();

private:
    void buildUi();
    void applyStyle();
    void connectSignals();

    void captureFullScreen();
    void beginRegionCapture();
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

    QString sourceName_ = QStringLiteral("No capture");
    QDateTime capturedAt_;
    bool loadingNote_ = false;
};

} // namespace bugshot
