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
