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

// Builds the image rectangle for an explicit scale and pan. The pan is measured
// from the centred position, in widget coordinates, so fit mode can keep using
// zero pan while manual zoom stores only a translation.
QRectF imageRectAtScale(const QSizeF &image, const QSizeF &widget, qreal scale,
                        const QPointF &pan);
QPointF clampPan(const QSizeF &image, const QSizeF &widget, qreal scale,
                 const QPointF &pan, qreal keepVisible);
QPointF panForAnchor(const QSizeF &image, const QSizeF &widget, qreal oldScale,
                     const QPointF &oldPan, qreal newScale, const QPointF &anchor);

QPointF imageToWidget(const QPointF &point, const Viewport &viewport, const QSizeF &imageSize);
QPointF widgetToImage(const QPointF &point, const Viewport &viewport, const QSizeF &imageSize);

// Maps a selection in device-independent overlay coordinates to pixels in a
// captured monitor image. The right and bottom edges are rounded out so a
// one-pixel drag does not lose the pixel under the cursor.
QRect dipRectToPixels(const QRectF &dipRect, const QSizeF &dipSize,
                      const QSize &pixelSize, const QPoint &pixelOrigin = QPoint(0, 0));

} // namespace bugshot
