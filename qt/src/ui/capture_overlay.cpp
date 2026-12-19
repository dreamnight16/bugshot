#include "ui/capture_overlay.h"

#include "core/geometry.h"
#include "ui/dndl_style.h"

#include <QFont>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>

#include <algorithm>

namespace bugshot {
namespace {

constexpr int kMinimumSelection = 8;

int captionSize()
{
    return ui::dndl::fontSize("--dndl-fs-11", 0);
}

void drawBadge(QPainter &painter, const QRectF &rect, const QString &text)
{
    painter.setPen(QPen(ui::dndl::headerLine(), ui::dndl::px("--dndl-border")));
    painter.setBrush(ui::dndl::headerBg());
    painter.drawRect(rect);
    painter.setFont(ui::dndl::monoFont(captionSize()));
    painter.setPen(ui::dndl::headerInk());
    painter.drawText(rect.adjusted(9, 0, -9, 0), Qt::AlignCenter, text);
}

} // namespace

CaptureOverlay::CaptureOverlay(const QImage &image, const platform::MonitorInfo &monitor,
                               QWidget *parent)
    : QWidget(parent)
    , image_(image)
    , monitor_(monitor)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_DeleteOnClose);
    setCursor(Qt::CrossCursor);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);

    QRect geometry = monitor_.logical;
    if (geometry.isEmpty())
        geometry = monitor_.physical;
    setGeometry(geometry);
    show();
    raise();
    activateWindow();
    setFocus(Qt::ActiveWindowFocusReason);
}

void CaptureOverlay::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(rect(), image_);
    const QColor overlay = ui::dndl::overlay();
    if (overlay.isValid())
        painter.fillRect(rect(), overlay);

    if (!selection_.isEmpty()) {
        const QRectF selection = selection_.normalized().intersected(QRectF(rect()));
        if (!selection.isEmpty()) {
            const QRect pixels = dipRectToPixels(selection, QSizeF(size()), image_.size());
            if (!pixels.isEmpty()) {
                painter.save();
                painter.setClipRect(selection);
                painter.drawImage(selection, image_, pixels);
                painter.restore();

                painter.setPen(QPen(ui::dndl::focus(), ui::dndl::kFocusRing));
                painter.setBrush(Qt::NoBrush);
                painter.drawRect(selection.adjusted(1, 1, -1, -1));

                const qreal tick = 8.0;
                painter.drawLine(selection.topLeft(), selection.topLeft() + QPointF(tick, 0));
                painter.drawLine(selection.topLeft(), selection.topLeft() + QPointF(0, tick));
                painter.drawLine(selection.topRight(), selection.topRight() + QPointF(-tick, 0));
                painter.drawLine(selection.topRight(), selection.topRight() + QPointF(0, tick));
                painter.drawLine(selection.bottomLeft(), selection.bottomLeft() + QPointF(tick, 0));
                painter.drawLine(selection.bottomLeft(), selection.bottomLeft() + QPointF(0, -tick));
                painter.drawLine(selection.bottomRight(), selection.bottomRight() + QPointF(-tick, 0));
                painter.drawLine(selection.bottomRight(), selection.bottomRight() + QPointF(0, -tick));

                const QString dimensions = QStringLiteral("%1 × %2")
                                               .arg(pixels.width())
                                               .arg(pixels.height());
                const QFontMetricsF metrics(ui::dndl::monoFont(captionSize()));
                const QSizeF badgeSize(metrics.horizontalAdvance(dimensions) + 24,
                                       ui::dndl::kControlXs);
                QPointF badge = selection.bottomRight() + QPointF(0, ui::dndl::kSpace2);
                if (badge.y() + badgeSize.height() > height())
                    badge.setY(selection.top() - badgeSize.height() - 8);
                if (badge.x() + badgeSize.width() > width())
                    badge.setX(selection.right() - badgeSize.width());
                drawBadge(painter, QRectF(badge, badgeSize), dimensions);
            }
        }
    }

    if (!dragging_ && !finished_) {
        const QString message = QStringLiteral("DRAG TO SELECT   ·   ESC CANCEL");
        const QFontMetricsF metrics(ui::dndl::monoFont(captionSize()));
        const QSizeF badgeSize(metrics.horizontalAdvance(message) + 28, ui::dndl::kControlSm);
        drawBadge(painter, QRectF((width() - badgeSize.width()) / 2.0, ui::dndl::kSpace6, badgeSize.width(),
                                  badgeSize.height()),
                  message);
    }
}

void CaptureOverlay::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || finished_)
        return;
    dragStart_ = event->position();
    selection_ = QRectF(dragStart_, QSizeF(0, 0));
    dragging_ = true;
    update();
}

void CaptureOverlay::mouseMoveEvent(QMouseEvent *event)
{
    if (!dragging_)
        return;
    selection_ = QRectF(dragStart_, event->position()).normalized();
    update();
}

void CaptureOverlay::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !dragging_)
        return;
    dragging_ = false;
    selection_ = QRectF(dragStart_, event->position()).normalized().intersected(QRectF(rect()));
    if (selection_.width() < kMinimumSelection || selection_.height() < kMinimumSelection) {
        selection_ = {};
        update();
        return;
    }
    finishSelection();
}

void CaptureOverlay::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if (!finished_) {
            finished_ = true;
            emit cancelled();
        }
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}

void CaptureOverlay::finishSelection()
{
    if (finished_)
        return;
    const QRect pixels = dipRectToPixels(selection_, QSizeF(size()), image_.size());
    if (pixels.isEmpty()) {
        selection_ = {};
        update();
        return;
    }

    finished_ = true;
    const QImage selected = image_.copy(pixels);
    const QRect physical(monitor_.physical.topLeft() + pixels.topLeft(), pixels.size());
    emit regionSelected(selected, physical, monitor_.name);
    close();
}

} // namespace bugshot