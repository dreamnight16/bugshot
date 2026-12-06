#include "ui/canvas_widget.h"

#include "core/annotation_renderer.h"
#include "core/document.h"
#include "core/geometry.h"

#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace bugshot {
namespace {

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

void drawChip(QPainter &painter, const QRectF &rect, const QString &text, const QColor &textColor,
              const QColor &fill = QColor(18, 16, 28, 230))
{
    painter.setPen(QPen(QColor(QStringLiteral("#2A2438")), 1.0));
    painter.setBrush(fill);
    painter.drawRoundedRect(rect, 3, 3);
    painter.setFont(monoFont(10));
    painter.setPen(textColor);
    painter.drawText(rect.adjusted(8, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, text);
}

} // namespace

CanvasWidget::CanvasWidget(Document *document, QWidget *parent)
    : QWidget(parent)
    , document_(document)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setMinimumSize(480, 320);
    setCursor(Qt::CrossCursor);
    connect(document_, &Document::contentChanged, this, qOverload<>(&QWidget::update));
    connect(document_, &Document::selectionChanged, this, qOverload<>(&QWidget::update));
    connect(document_, &Document::imageChanged, this, qOverload<>(&QWidget::update));
}

void CanvasWidget::setTool(Tool tool)
{
    if (tool_ == tool)
        return;
    tool_ = tool;
    drawing_ = false;
    freehand_.clear();
    setCursor(tool == Tool::Select ? Qt::ArrowCursor : Qt::CrossCursor);
    emit toolChanged(tool);
    update();
}

QRectF CanvasWidget::imageTarget() const
{
    if (!document_->hasImage())
        return {};
    return viewportFor(document_->image().size(), size(), 40.0).imageRect;
}

QPointF CanvasWidget::toImage(const QPointF &widgetPoint) const
{
    const Viewport viewport = viewportFor(document_->image().size(), size(), 40.0);
    QPointF point = widgetToImage(widgetPoint, viewport, document_->image().size());
    point.setX(std::clamp(point.x(), 0.0, static_cast<qreal>(document_->image().width())));
    point.setY(std::clamp(point.y(), 0.0, static_cast<qreal>(document_->image().height())));
    return point;
}

QColor CanvasWidget::colorForCurrentTool() const
{
    if (tool_ == Tool::Pin)
        return QColor(QStringLiteral("#FF5B7C"));
    if (tool_ == Tool::Redaction)
        return QColor(Qt::black);
    return QColor(QStringLiteral("#4238FF"));
}

Annotation CanvasWidget::buildPreview() const
{
    Annotation annotation;
    annotation.type = tool_ == Tool::Rectangle    ? AnnotationType::Rectangle
                      : tool_ == Tool::Freehand   ? AnnotationType::Freehand
                      : tool_ == Tool::Redaction  ? AnnotationType::Redaction
                                                  : AnnotationType::Arrow;
    annotation.color = colorForCurrentTool();
    if (annotation.type == AnnotationType::Freehand)
        annotation.points = freehand_;
    else
        annotation.points = {startImage_, currentImage_};
    return annotation;
}

void CanvasWidget::drawEmptyState(QPainter &painter)
{
    const QRectF frame(width() / 2.0 - 240, height() / 2.0 - 150, 480, 300);
    painter.setPen(QPen(QColor(QStringLiteral("#2A2438")), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(frame);

    const QColor acid(QStringLiteral("#E4FF4F"));
    painter.setPen(QPen(acid, 2.0));
    const qreal tick = 18.0;
    painter.drawLine(frame.topLeft(), frame.topLeft() + QPointF(tick, 0));
    painter.drawLine(frame.topLeft(), frame.topLeft() + QPointF(0, tick));
    painter.drawLine(frame.topRight(), frame.topRight() + QPointF(-tick, 0));
    painter.drawLine(frame.topRight(), frame.topRight() + QPointF(0, tick));
    painter.drawLine(frame.bottomLeft(), frame.bottomLeft() + QPointF(tick, 0));
    painter.drawLine(frame.bottomLeft(), frame.bottomLeft() + QPointF(0, -tick));
    painter.drawLine(frame.bottomRight(), frame.bottomRight() + QPointF(-tick, 0));
    painter.drawLine(frame.bottomRight(), frame.bottomRight() + QPointF(0, -tick));

    painter.setPen(QPen(QColor(QStringLiteral("#3B3350")), 1.0));
    painter.drawLine(QPointF(width() / 2.0 - 20, height() / 2.0 - 56),
                     QPointF(width() / 2.0 + 20, height() / 2.0 - 56));
    painter.drawLine(QPointF(width() / 2.0, height() / 2.0 - 76),
                     QPointF(width() / 2.0, height() / 2.0 - 36));

    painter.setFont(displayFont(30));
    painter.setPen(QColor(QStringLiteral("#F6EEDB")));
    painter.drawText(QRectF(frame.left(), height() / 2.0 - 20, frame.width(), 44),
                     Qt::AlignHCenter | Qt::AlignVCenter, QStringLiteral("NO CAPTURE YET"));

    painter.setFont(QFont(QStringLiteral("Segoe UI"), 11));
    painter.setPen(QColor(QStringLiteral("#8B8499")));
    painter.drawText(QRectF(frame.left() + 40, height() / 2.0 + 30, frame.width() - 80, 48),
                     Qt::AlignHCenter | Qt::TextWordWrap,
                     QStringLiteral("Freeze a display with CAPTURE, or drag a region with REGION. "
                                    "Marks stay editable until you export."));

    drawChip(painter, QRectF(frame.center().x() - 88, frame.bottom() - 44, 176, 26),
             QStringLiteral("CTRL+SHIFT+1  /  2"), QColor(QStringLiteral("#E4FF4F")));
}

void CanvasWidget::drawImage(QPainter &painter)
{
    const Viewport viewport = viewportFor(document_->image().size(), size(), 40.0);
    const QRectF target = viewport.imageRect;
    if (target.isEmpty())
        return;

    const QRectF shadow = target.translated(7, 7);
    painter.fillRect(shadow, QColor(0, 0, 0, 90));
    painter.drawImage(target, document_->image());

    painter.save();
    painter.setClipRect(target);
    render::paint(painter, document_->annotations(), target, document_->image().size(),
                  document_->selectedIndex());
    if (drawing_) {
        QList<Annotation> preview{buildPreview()};
        render::paint(painter, preview, target, document_->image().size());
    }
    painter.restore();

    painter.setPen(QPen(QColor(QStringLiteral("#3B3350")), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(target);

    const QString dimensions = QStringLiteral("%1 x %2")
                                   .arg(document_->image().width())
                                   .arg(document_->image().height());
    drawChip(painter, QRectF(target.left(), target.top() - 28, 150, 22), dimensions,
             QColor(QStringLiteral("#F6EEDB")));
    drawChip(painter, QRectF(target.left() + 158, target.top() - 28, 92, 22),
             QStringLiteral("%1% PX").arg(qRound(viewport.scale * 100.0)),
             QColor(QStringLiteral("#8B8499")));
}

void CanvasWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(QStringLiteral("#0C0A17")));

    painter.setPen(QPen(QColor(255, 255, 255, 9), 1.0));
    for (int x = 24; x < width(); x += 32) {
        for (int y = 24; y < height(); y += 32)
            painter.drawPoint(x, y);
    }

    if (!document_->hasImage())
        drawEmptyState(painter);
    else
        drawImage(painter);
}

void CanvasWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !document_->hasImage())
        return;
    setFocus(Qt::MouseFocusReason);

    const QPointF point = toImage(event->position());
    if (tool_ == Tool::Select) {
        const qreal scale = viewportFor(document_->image().size(), size(), 40.0).scale;
        const qreal tolerance = scale > 0.0 ? 10.0 / scale : 10.0;
        document_->setSelectedIndex(document_->annotationAt(point, tolerance));
        return;
    }

    if (!imageTarget().contains(event->position()))
        return;

    startImage_ = point;
    currentImage_ = point;
    freehand_.clear();
    drawing_ = true;

    if (tool_ == Tool::Pin) {
        Annotation annotation;
        annotation.type = AnnotationType::Pin;
        annotation.color = colorForCurrentTool();
        annotation.points = {point};
        annotation.number = document_->nextPinNumber();
        drawing_ = false;
        emit annotationRequested(annotation);
        return;
    }

    if (tool_ == Tool::Freehand)
        freehand_.append(point);
    update();
}

void CanvasWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!drawing_ || !document_->hasImage())
        return;
    currentImage_ = toImage(event->position());
    if (tool_ == Tool::Freehand) {
        const QPointF last = freehand_.isEmpty() ? currentImage_ : freehand_.last();
        if (QLineF(last, currentImage_).length() >= 1.5)
            freehand_.append(currentImage_);
    }
    update();
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !drawing_)
        return;
    drawing_ = false;
    currentImage_ = toImage(event->position());

    const qreal distance = QLineF(startImage_, currentImage_).length();
    if (tool_ == Tool::Freehand) {
        if (freehand_.size() >= 2)
            emit annotationRequested(buildPreview());
    } else if (distance >= 3.0) {
        emit annotationRequested(buildPreview());
    }

    freehand_.clear();
    update();
}

void CanvasWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        drawing_ = false;
        freehand_.clear();
        document_->setSelectedIndex(-1);
        update();
        return;
    }
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        if (document_->selectedIndex() >= 0)
            emit deleteRequested(document_->selectedIndex());
        return;
    }
    if (event->modifiers() == Qt::NoModifier) {
        switch (event->key()) {
        case Qt::Key_V:
            setTool(Tool::Select);
            return;
        case Qt::Key_A:
            setTool(Tool::Arrow);
            return;
        case Qt::Key_R:
            setTool(Tool::Rectangle);
            return;
        case Qt::Key_F:
            setTool(Tool::Freehand);
            return;
        case Qt::Key_P:
            setTool(Tool::Pin);
            return;
        case Qt::Key_X:
            setTool(Tool::Redaction);
            return;
        default:
            break;
        }
    }
    QWidget::keyPressEvent(event);
}

} // namespace bugshot
