#include "ui/canvas_widget.h"

#include "core/annotation_renderer.h"
#include "core/document.h"
#include "core/geometry.h"
#include "ui/dndl_style.h"

#include <QFocusEvent>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace bugshot {
namespace {

constexpr qreal kMinZoom = 0.10;
constexpr qreal kMaxZoom = 8.0;
constexpr qreal kZoomStep = 1.25;
constexpr qreal kKeepVisible = 96.0;

void drawChip(QPainter &painter, const QRectF &rect, const QString &text, const QColor &textColor)
{
    painter.setPen(QPen(ui::dndl::headerLine(), ui::dndl::px("--dndl-border")));
    painter.setBrush(ui::dndl::headerBg());
    painter.drawRect(rect);
    painter.setFont(ui::dndl::monoFont(ui::dndl::fontSize("--dndl-fs-11", 0)));
    painter.setPen(textColor);
    painter.drawText(rect.adjusted(8, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, text);
}

} // namespace

CanvasWidget::CanvasWidget(Document *document, QWidget *parent)
    : QWidget(parent)
    , document_(document)
{
    setObjectName(QStringLiteral("Canvas"));
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setMinimumSize(480, 320);
    updateCursor();
    connect(document_, &Document::contentChanged, this, qOverload<>(&QWidget::update));
    connect(document_, &Document::selectionChanged, this, qOverload<>(&QWidget::update));
    connect(document_, &Document::imageChanged, this, [this] {
        // A new capture starts fitted; an old pan would otherwise hide most of it.
        resetView();
        update();
    });
}

void CanvasWidget::setTool(Tool tool)
{
    if (tool_ == tool)
        return;
    tool_ = tool;
    drawing_ = false;
    panning_ = false;
    freehand_.clear();
    updateCursor();
    emit toolChanged(tool);
    update();
}

Viewport CanvasWidget::viewport() const
{
    if (!document_->hasImage() || size().isEmpty())
        return {};
    const qreal scale = currentScale();
    if (scale <= 0.0)
        return {};
    const QPointF effectivePan = fitMode_ ? QPointF() : pan_;
    return {imageRectAtScale(QSizeF(document_->image().size()), QSizeF(size()), scale,
                             effectivePan),
            scale};
}

qreal CanvasWidget::zoomPercent() const
{
    return currentScale() * 100.0;
}

qreal CanvasWidget::fitScale() const
{
    if (!document_->hasImage() || size().isEmpty())
        return 0.0;
    // The inset stays on the spacing scale so the fit factor follows the shell
    // geometry: 1440 - rail 200 - inspector 320 - 2 * space-6 24 = 68.125% of 1280.
    const Viewport fitted =
        viewportFor(document_->image().size(), size(), ui::dndl::kSpace6);
    return fitted.valid() ? fitted.scale : 0.0;
}

qreal CanvasWidget::currentScale() const
{
    if (!document_->hasImage() || size().isEmpty())
        return 0.0;
    if (fitMode_)
        return fitScale();
    return std::clamp(manualScale_, kMinZoom, kMaxZoom);
}

void CanvasWidget::fitToWindow()
{
    if (!document_->hasImage())
        return;
    fitMode_ = true;
    manualScale_ = fitScale();
    pan_ = QPointF();
    notifyViewChanged();
    update();
}

void CanvasWidget::setZoomPercent(qreal percent, const QPointF &anchorWidget)
{
    if (!document_->hasImage() || size().isEmpty())
        return;
    const qreal oldScale = currentScale();
    if (oldScale <= 0.0)
        return;

    const qreal nextScale = std::clamp(percent / 100.0, kMinZoom, kMaxZoom);
    const QPointF oldPan = fitMode_ ? QPointF() : pan_;
    const QPointF anchored =
        panForAnchor(QSizeF(document_->image().size()), QSizeF(size()), oldScale, oldPan,
                     nextScale, anchorWidget);
    fitMode_ = false;
    manualScale_ = nextScale;
    pan_ = clampPan(QSizeF(document_->image().size()), QSizeF(size()), nextScale, anchored,
                    kKeepVisible);
    notifyViewChanged();
    update();
}

void CanvasWidget::zoomIn()
{
    if (document_->hasImage())
        setZoomPercent(currentScale() * kZoomStep * 100.0, rect().center());
}

void CanvasWidget::zoomOut()
{
    if (document_->hasImage())
        setZoomPercent(currentScale() / kZoomStep * 100.0, rect().center());
}

void CanvasWidget::setPan(const QPointF &pan)
{
    if (!document_->hasImage() || size().isEmpty())
        return;
    if (fitMode_) {
        manualScale_ = fitScale();
        fitMode_ = false;
    }
    pan_ = clampPan(QSizeF(document_->image().size()), QSizeF(size()), currentScale(), pan,
                    kKeepVisible);
    notifyViewChanged();
    update();
}

void CanvasWidget::resetView()
{
    fitMode_ = true;
    manualScale_ = 1.0;
    pan_ = QPointF();
    drawing_ = false;
    panning_ = false;
    spaceHeld_ = false;
    freehand_.clear();
    notifyViewChanged();
    updateCursor();
}

void CanvasWidget::notifyViewChanged()
{
    emit viewChanged(zoomPercent(), fitMode_);
}

void CanvasWidget::updateCursor()
{
    if (panning_)
        setCursor(Qt::ClosedHandCursor);
    else if (spaceHeld_)
        setCursor(Qt::OpenHandCursor);
    else if (tool_ == Tool::Select)
        setCursor(Qt::ArrowCursor);
    else
        setCursor(Qt::CrossCursor);
}

void CanvasWidget::beginPan(const QPointF &position)
{
    if (!document_->hasImage())
        return;
    if (fitMode_) {
        manualScale_ = fitScale();
        fitMode_ = false;
    }
    panning_ = true;
    panStart_ = position;
    updateCursor();
    notifyViewChanged();
    update();
}

void CanvasWidget::endPan()
{
    if (!panning_)
        return;
    panning_ = false;
    updateCursor();
    update();
}

QRectF CanvasWidget::imageTarget() const
{
    return viewport().imageRect;
}

QPointF CanvasWidget::toImage(const QPointF &widgetPoint) const
{
    const Viewport current = viewport();
    if (!current.valid())
        return {};
    QPointF point = widgetToImage(widgetPoint, current, document_->image().size());
    point.setX(std::clamp(point.x(), 0.0, static_cast<qreal>(document_->image().width())));
    point.setY(std::clamp(point.y(), 0.0, static_cast<qreal>(document_->image().height())));
    return point;
}

QColor CanvasWidget::colorForCurrentTool() const
{
    if (tool_ == Tool::Pin)
        return ui::dndl::danger();
    if (tool_ == Tool::Redaction)
        return QColor(Qt::black);
    return ui::dndl::accent();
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
    const QRectF frame(width() / 2.0 - 240, height() / 2.0 - 140, 480, 280);
    painter.fillRect(frame, ui::dndl::surface());
    painter.fillRect(QRectF(frame.left(), frame.top(), frame.width(), ui::dndl::kBar),
                     ui::dndl::accent());
    painter.setPen(QPen(ui::dndl::lineStrong(), ui::dndl::px("--dndl-border")));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(frame);

    painter.setFont(ui::dndl::displayFont(ui::dndl::fontSize("--dndl-fs-24", 0), true));
    painter.setPen(ui::dndl::ink());
    painter.drawText(QRectF(frame.left() + ui::dndl::kSpace6, frame.top() + ui::dndl::kSpace7,
                            frame.width() - 2 * ui::dndl::kSpace6, 40),
                     Qt::AlignHCenter | Qt::AlignVCenter, QStringLiteral("NO CAPTURE"));

    painter.setFont(ui::dndl::sansFont(ui::dndl::fontSize("--dndl-fs-14", 0)));
    painter.setPen(ui::dndl::ink2());
    painter.drawText(QRectF(frame.left() + ui::dndl::kSpace6, frame.top() + 88,
                            frame.width() - 2 * ui::dndl::kSpace6, 56),
                     Qt::AlignHCenter | Qt::TextWordWrap,
                     QStringLiteral("Use CAPTURE for the active display, or REGION to select an area.\n"
                                    "Marks stay editable until export."));

    painter.setFont(ui::dndl::monoFont(ui::dndl::fontSize("--dndl-fs-12", 0)));
    painter.setPen(ui::dndl::ink3());
    painter.drawText(QRectF(frame.left() + ui::dndl::kSpace6, frame.bottom() - 64,
                            frame.width() - 2 * ui::dndl::kSpace6, 32),
                     Qt::AlignHCenter | Qt::AlignVCenter,
                     QStringLiteral("CTRL+SHIFT+1  DISPLAY   ·   CTRL+SHIFT+2  REGION"));
}

void CanvasWidget::drawImage(QPainter &painter)
{
    const Viewport view = viewport();
    const QRectF target = view.imageRect;
    if (target.isEmpty())
        return;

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

    painter.setPen(QPen(ui::dndl::lineStrong(), ui::dndl::px("--dndl-border")));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(target);

    const QString dimensions = QStringLiteral("%1 × %2")
                                   .arg(document_->image().width())
                                   .arg(document_->image().height());
    // HUD stays at a fixed canvas position: the image can grow past the viewport
    // at 100% and take any chip anchored to its corner off screen. The bottom
    // margin leaves the capture header readable when the view is fitted.
    const qreal hudY = height() - ui::dndl::kSpace4 - ui::dndl::kControlXs;
    drawChip(painter, QRectF(ui::dndl::kSpace4, hudY, 144, ui::dndl::kControlXs), dimensions,
             ui::dndl::headerInk());
    drawChip(painter, QRectF(ui::dndl::kSpace4 + 152, hudY, 132, ui::dndl::kControlXs),
             QStringLiteral("%1%  %2")
                 .arg(qRound(view.scale * 100.0))
                 .arg(fitMode_ ? QStringLiteral("FIT") : QStringLiteral("MANUAL")),
             ui::dndl::headerInk());
}

void CanvasWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), ui::dndl::surfaceSunken());

    painter.setPen(QPen(ui::dndl::line(), ui::dndl::px("--dndl-border")));
    const int step = ui::dndl::kSpace7;
    for (int x = step; x < width(); x += step)
        painter.drawLine(x, 0, x, height());
    for (int y = step; y < height(); y += step)
        painter.drawLine(0, y, width(), y);

    if (!document_->hasImage())
        drawEmptyState(painter);
    else
        drawImage(painter);
}

void CanvasWidget::mousePressEvent(QMouseEvent *event)
{
    if (!document_->hasImage())
        return;
    setFocus(Qt::MouseFocusReason);

    if (event->button() == Qt::MiddleButton
        || (event->button() == Qt::LeftButton && spaceHeld_)) {
        beginPan(event->position());
        event->accept();
        return;
    }
    if (event->button() != Qt::LeftButton)
        return;

    const QPointF point = toImage(event->position());
    if (tool_ == Tool::Select) {
        const qreal scale = viewport().scale;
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
    if (!document_->hasImage())
        return;
    if (panning_) {
        const QPointF delta = event->position() - panStart_;
        pan_ = clampPan(QSizeF(document_->image().size()), QSizeF(size()), currentScale(),
                        pan_ + delta, kKeepVisible);
        panStart_ = event->position();
        update();
        event->accept();
        return;
    }
    if (!drawing_)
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
    if (panning_ && (event->button() == Qt::MiddleButton || event->button() == Qt::LeftButton)) {
        endPan();
        event->accept();
        return;
    }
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

void CanvasWidget::wheelEvent(QWheelEvent *event)
{
    if (!document_->hasImage() || event->angleDelta().y() == 0) {
        QWidget::wheelEvent(event);
        return;
    }
    const qreal factor = qPow(1.1, event->angleDelta().y() / 120.0);
    setZoomPercent(currentScale() * factor * 100.0, event->position());
    event->accept();
}

void CanvasWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat() && document_->hasImage()) {
        spaceHeld_ = true;
        updateCursor();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape) {
        if (panning_)
            endPan();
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

void CanvasWidget::keyReleaseEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        spaceHeld_ = false;
        if (panning_)
            endPan();
        updateCursor();
        event->accept();
        return;
    }
    QWidget::keyReleaseEvent(event);
}

void CanvasWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (document_->hasImage()) {
        if (!fitMode_)
            pan_ = clampPan(QSizeF(document_->image().size()), QSizeF(size()), currentScale(),
                            pan_, kKeepVisible);
        notifyViewChanged();
    }
    update();
}

void CanvasWidget::focusOutEvent(QFocusEvent *event)
{
    if (panning_)
        endPan();
    spaceHeld_ = false;
    updateCursor();
    QWidget::focusOutEvent(event);
}

} // namespace bugshot