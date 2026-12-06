#pragma once

#include "core/annotation.h"

#include <QWidget>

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

signals:
    void annotationRequested(const bugshot::Annotation &annotation);
    void deleteRequested(int index);
    void toolChanged(Tool tool);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QRectF imageTarget() const;
    QPointF toImage(const QPointF &widgetPoint) const;
    QColor colorForCurrentTool() const;
    Annotation buildPreview() const;
    void drawEmptyState(QPainter &painter);
    void drawImage(QPainter &painter);

    Document *document_;
    Tool tool_ = Tool::Arrow;
    bool drawing_ = false;
    QPointF startImage_;
    QPointF currentImage_;
    QList<QPointF> freehand_;
};

} // namespace bugshot
