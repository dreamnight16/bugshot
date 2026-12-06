#include "ui/capture_overlay.h"

#include "core/geometry.h"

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

QFont overlayFont(int pixelSize, bool bold = false)
{
    QFont font(QStringLiteral("IBM Plex Mono"));
    font.setStyleHint(QFont::Monospace);
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    return font;
}

void drawBadge(QPainter &painter, const QRectF &rect, const QString &text)
{
    painter.setPen(QPen(QColor(QStringLiteral("#3B3350")), 1.0));
    painter.setBrush(QColor(12, 10, 23, 235));
    painter.drawRoundedRect(rect, 3, 3);
    painter.setFont(overlayFont(10));
    painter.setPen(QColor(QStringLiteral("#F6EEDB")));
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
    painter.fillRect(rect(), QColor(12, 10, 23, 168));

    if (!selection_.isEmpty()) {
        const QRectF selection = selection_.normalized().intersected(QRectF(rect()));
        if (!selection.isEmpty()) {
            const QRect pixels = dipRectToPixels(selection, QSizeF(size()), image_.size());
            if (!pixels.isEmpty()) {
                painter.save();
                painter.setClipRect(selection);
                painter.drawImage(selection, image_, pixels);
                painter.restore();

                painter.setPen(QPen(QColor(QStringLiteral("#E4FF4F")), 2.0));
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

                const QString dimensions = QStringLiteral("%1 x %2")
                                               .arg(pixels.width())
                                               .arg(pixels.height());
                const QFontMetricsF metrics(overlayFont(10));
                const QSizeF badgeSize(metrics.horizontalAdvance(dimensions) + 22, 24);
                QPointF badge = selection.bottomRight() + QPointF(0, 8);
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
        const QFontMetricsF metrics(overlayFont(10));
        const QSizeF badgeSize(metrics.horizontalAdvance(message) + 28, 30);
        drawBadge(painter, QRectF((width() - badgeSize.width()) / 2.0, 28, badgeSize.width(),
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
