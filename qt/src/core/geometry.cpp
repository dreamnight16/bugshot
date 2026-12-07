#include "core/geometry.h"

#include <algorithm>
#include <cmath>

namespace bugshot {

QRectF fitRect(const QSizeF &image, const QSizeF &area, qreal margin)
{
    if (image.isEmpty() || area.isEmpty())
        return {};

    const qreal availableWidth = std::max(1.0, area.width() - margin * 2.0);
    const qreal availableHeight = std::max(1.0, area.height() - margin * 2.0);
    const qreal scale = std::min(availableWidth / image.width(), availableHeight / image.height());
    if (scale <= 0.0)
        return {};

    const QSizeF size(image.width() * scale, image.height() * scale);
    return QRectF(QPointF((area.width() - size.width()) / 2.0,
                          (area.height() - size.height()) / 2.0),
                  size);
}

Viewport viewportFor(const QSize &image, const QSize &widget, qreal margin)
{
    const QRectF rect = fitRect(QSizeF(image), QSizeF(widget), margin);
    if (rect.isEmpty() || image.isEmpty())
        return {};
    return {rect, rect.width() / image.width()};
}

QRectF imageRectAtScale(const QSizeF &image, const QSizeF &widget, qreal scale,
                        const QPointF &pan)
{
    if (image.isEmpty() || scale <= 0.0)
        return {};
    const QSizeF scaled(image.width() * scale, image.height() * scale);
    const QPointF centered((widget.width() - scaled.width()) / 2.0,
                           (widget.height() - scaled.height()) / 2.0);
    return QRectF(centered + pan, scaled);
}

QPointF clampPan(const QSizeF &image, const QSizeF &widget, qreal scale,
                 const QPointF &pan, qreal keepVisible)
{
    if (image.isEmpty() || widget.isEmpty() || scale <= 0.0 || keepVisible <= 0.0)
        return pan;

    const QSizeF scaled(image.width() * scale, image.height() * scale);
    const QPointF centered((widget.width() - scaled.width()) / 2.0,
                           (widget.height() - scaled.height()) / 2.0);
    const qreal keepX = std::min(keepVisible, scaled.width());
    const qreal keepY = std::min(keepVisible, scaled.height());

    // At least keepX/keepY pixels of the image remain inside the widget on each
    // axis, which keeps a panned image recoverable at every zoom level.
    const qreal minX = keepX - centered.x() - scaled.width();
    const qreal maxX = widget.width() - keepX - centered.x();
    const qreal minY = keepY - centered.y() - scaled.height();
    const qreal maxY = widget.height() - keepY - centered.y();
    return QPointF(std::clamp(pan.x(), minX, maxX), std::clamp(pan.y(), minY, maxY));
}

QPointF panForAnchor(const QSizeF &image, const QSizeF &widget, qreal oldScale,
                     const QPointF &oldPan, qreal newScale, const QPointF &anchor)
{
    if (image.isEmpty() || oldScale <= 0.0 || newScale <= 0.0)
        return oldPan;

    const Viewport oldViewport{imageRectAtScale(image, widget, oldScale, oldPan), oldScale};
    if (!oldViewport.valid())
        return oldPan;
    const QPointF imagePoint = widgetToImage(anchor, oldViewport, image);
    const QPointF centred = imageRectAtScale(image, widget, newScale, QPointF()).topLeft();
    const QPointF target = anchor - QPointF(imagePoint.x() * newScale, imagePoint.y() * newScale);
    return target - centred;
}

QPointF imageToWidget(const QPointF &point, const Viewport &viewport, const QSizeF &imageSize)
{
    if (!viewport.valid() || imageSize.isEmpty())
        return {};
    return viewport.imageRect.topLeft()
           + QPointF(point.x() / imageSize.width() * viewport.imageRect.width(),
                     point.y() / imageSize.height() * viewport.imageRect.height());
}

QPointF widgetToImage(const QPointF &point, const Viewport &viewport, const QSizeF &imageSize)
{
    if (!viewport.valid() || imageSize.isEmpty())
        return {};
    return QPointF((point.x() - viewport.imageRect.left()) / viewport.imageRect.width()
                       * imageSize.width(),
                   (point.y() - viewport.imageRect.top()) / viewport.imageRect.height()
                       * imageSize.height());
}

QRect dipRectToPixels(const QRectF &dipRect, const QSizeF &dipSize,
                      const QSize &pixelSize, const QPoint &pixelOrigin)
{
    if (dipSize.isEmpty() || pixelSize.isEmpty())
        return {};

    const QRectF normalized = dipRect.normalized();
    const qreal scaleX = pixelSize.width() / dipSize.width();
    const qreal scaleY = pixelSize.height() / dipSize.height();

    const int left = static_cast<int>(std::floor(normalized.left() * scaleX));
    const int top = static_cast<int>(std::floor(normalized.top() * scaleY));
    const int right = static_cast<int>(std::ceil(normalized.right() * scaleX));
    const int bottom = static_cast<int>(std::ceil(normalized.bottom() * scaleY));

    const QRect clamped(left, top, right - left, bottom - top);
    return clamped.intersected(QRect(QPoint(0, 0), pixelSize)).translated(pixelOrigin);
}

} // namespace bugshot
