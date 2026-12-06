#pragma once

#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSizeF>

namespace bugshot {

// The visible image rectangle inside a widget, in widget coordinates.
struct Viewport {
    QRectF imageRect;
    qreal scale = 1.0;

    bool valid() const { return scale > 0.0 && !imageRect.isEmpty(); }
};

QRectF fitRect(const QSizeF &image, const QSizeF &area, qreal margin);
Viewport viewportFor(const QSize &image, const QSize &widget, qreal margin);
QPointF imageToWidget(const QPointF &point, const Viewport &viewport, const QSizeF &imageSize);
QPointF widgetToImage(const QPointF &point, const Viewport &viewport, const QSizeF &imageSize);

// Maps a selection in device-independent overlay coordinates to pixels in a
// captured monitor image. The right and bottom edges are rounded out so a
// one-pixel drag does not lose the pixel under the cursor.
QRect dipRectToPixels(const QRectF &dipRect, const QSizeF &dipSize,
                      const QSize &pixelSize, const QPoint &pixelOrigin = QPoint(0, 0));

} // namespace bugshot
