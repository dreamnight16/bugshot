#pragma once

#include "core/annotation.h"
#include "core/geometry.h"

#include <QPointF>
#include <QWidget>

class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QPainter;
class QResizeEvent;
class QWheelEvent;

namespace bugshot {

class Document;

class CanvasWidget : public QWidget {
    Q_OBJECT

public:
    enum class Tool { Select, Arrow, Rectangle, Freehand, Pin, Redaction };
    Q_ENUM(Tool)

    explicit CanvasWidget(Document *document, QWidget *parent = nullptr);

    Tool tool() const { return tool_; }
    void setTool(Tool tool);

    // View state is confined to the canvas: annotations stay in image pixels and
    // export never sees the current zoom or pan.
    Viewport viewport() const;
    qreal zoomPercent() const;
    bool isFitToWindow() const { return fitMode_; }
    void fitToWindow();
    void setZoomPercent(qreal percent, const QPointF &anchorWidget);
    void zoomIn();
    void zoomOut();
    void setPan(const QPointF &pan);

signals:
    void annotationRequested(const bugshot::Annotation &annotation);
    void deleteRequested(int index);
    void toolChanged(Tool tool);
    void viewChanged(qreal percent, bool fit);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

private:
    QRectF imageTarget() const;
    QPointF toImage(const QPointF &widgetPoint) const;
    qreal fitScale() const;
    qreal currentScale() const;
    void resetView();
    void notifyViewChanged();
    void updateCursor();
    void beginPan(const QPointF &position);
    void endPan();
    QColor colorForCurrentTool() const;
    Annotation buildPreview() const;
    void drawEmptyState(QPainter &painter);
    void drawImage(QPainter &painter);

    Document *document_;
    Tool tool_ = Tool::Arrow;
    bool drawing_ = false;
    bool fitMode_ = true;
    bool spaceHeld_ = false;
    bool panning_ = false;
    qreal manualScale_ = 1.0;
    QPointF pan_;
    QPointF panStart_;
    QPointF startImage_;
    QPointF currentImage_;
    QList<QPointF> freehand_;
};

} // namespace bugshot
