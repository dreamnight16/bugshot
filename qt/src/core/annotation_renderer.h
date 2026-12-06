#pragma once

#include "core/annotation.h"

#include <QList>
#include <QRectF>
#include <QSizeF>

class QPainter;

namespace bugshot::render {

// Draws annotations stored in image pixel coordinates into target, which may be
// a scaled preview or the full-size export image.
void paint(QPainter &painter, const QList<Annotation> &annotations,
           const QRectF &target, const QSizeF &imageSize, int selectedIndex = -1);

} // namespace bugshot::render
