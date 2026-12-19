#include "ui/icons.h"

#include "ui/dndl_style.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPolygonF>

#include <cmath>

namespace bugshot::ui {
namespace {

void drawArrowHead(QPainter &painter, const QPointF &tip, const QPointF &from)
{
    const qreal angle = std::atan2(tip.y() - from.y(), tip.x() - from.x());
    const qreal size = 4.5;
    painter.drawLine(tip, tip - QPointF(std::cos(angle - 0.6) * size,
                                        std::sin(angle - 0.6) * size));
    painter.drawLine(tip, tip - QPointF(std::cos(angle + 0.6) * size,
                                        std::sin(angle + 0.6) * size));
}

// Fixed-layer assets/mark.svg: a dark tile, one blue vertical bar, one light
// horizontal bar and an outlined square, drawn on a 32-unit grid with square
// corners. Axis-aligned fills keep it legible from 16 px in the tray upward.
QPixmap applicationPixmap(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.scale(size / 32.0, size / 32.0);

    painter.setPen(Qt::NoPen);
    painter.setBrush(dndl::headerBg());
    painter.drawRect(QRectF(0, 0, 32, 32));

    painter.setBrush(dndl::headerBlue());
    painter.drawRect(QRectF(6, 6, 5, 20));

    painter.setBrush(dndl::headerInk());
    painter.drawRect(QRectF(15, 6, 11, 5));
    painter.drawRect(QRectF(15, 15, 11, 2));
    painter.drawRect(QRectF(15, 24, 11, 2));
    painter.drawRect(QRectF(15, 15, 2, 11));
    painter.drawRect(QRectF(24, 15, 2, 11));

    return pixmap;
}

} // namespace

QIcon toolIcon(const QString &name, const QColor &color)
{
    const QColor stroke = color.isValid() ? color : dndl::ink();
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    pixmap.setDevicePixelRatio(2.0);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.scale(2.0, 2.0);
    // DNDL 4.0 icon grammar: 1.75 px strokes with square caps and miter joins.
    QPen pen(stroke, 1.75, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    if (name == QStringLiteral("select")) {
        QPolygonF cursor;
        cursor << QPointF(5, 3) << QPointF(18, 12) << QPointF(12, 13)
               << QPointF(16, 20) << QPointF(12.5, 21.5) << QPointF(9, 15)
               << QPointF(5, 19);
        painter.drawPolygon(cursor);
    } else if (name == QStringLiteral("arrow")) {
        painter.drawLine(QPointF(5, 19), QPointF(19, 5));
        drawArrowHead(painter, QPointF(19, 5), QPointF(5, 19));
    } else if (name == QStringLiteral("rect")) {
        painter.drawRect(QRectF(5, 6, 14, 12));
    } else if (name == QStringLiteral("ink")) {
        QPainterPath path(QPointF(4, 17));
        path.cubicTo(QPointF(8, 4), QPointF(11, 21), QPointF(14, 11));
        path.cubicTo(QPointF(16, 5), QPointF(18, 7), QPointF(20, 9));
        painter.drawPath(path);
    } else if (name == QStringLiteral("pin")) {
        painter.drawEllipse(QPointF(12, 9), 5, 5);
        painter.drawLine(QPointF(12, 14), QPointF(12, 20));
        painter.drawLine(QPointF(10, 20), QPointF(14, 20));
    } else if (name == QStringLiteral("redact")) {
        painter.fillRect(QRectF(5, 8, 14, 8), stroke);
        // Punch the slash through the fill so it reads on either the rail or a checked tool.
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.setPen(QPen(Qt::black, 1.2));
        painter.drawLine(QPointF(8, 15), QPointF(16, 9));
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    } else if (name == QStringLiteral("capture")) {
        painter.drawLine(QPointF(4, 8), QPointF(4, 4));
        painter.drawLine(QPointF(4, 4), QPointF(8, 4));
        painter.drawLine(QPointF(16, 4), QPointF(20, 4));
        painter.drawLine(QPointF(20, 4), QPointF(20, 8));
        painter.drawLine(QPointF(20, 16), QPointF(20, 20));
        painter.drawLine(QPointF(20, 20), QPointF(16, 20));
        painter.drawLine(QPointF(8, 20), QPointF(4, 20));
        painter.drawLine(QPointF(4, 20), QPointF(4, 16));
        painter.drawRect(QRectF(8, 8, 8, 8));
    } else if (name == QStringLiteral("region")) {
        QPen dashed = pen;
        dashed.setStyle(Qt::DashLine);
        dashed.setDashPattern({2.5, 2.0});
        painter.setPen(dashed);
        painter.drawRect(QRectF(4, 5, 16, 14));
        painter.setPen(pen);
        painter.drawLine(QPointF(12, 2), QPointF(12, 9));
        painter.drawLine(QPointF(12, 15), QPointF(12, 22));
        painter.drawLine(QPointF(2, 12), QPointF(9, 12));
        painter.drawLine(QPointF(15, 12), QPointF(22, 12));
    } else if (name == QStringLiteral("save")) {
        painter.drawRect(QRectF(4, 4, 16, 16));
        painter.drawRect(QRectF(8, 4, 8, 6));
        painter.drawRect(QRectF(7, 13, 10, 7));
    } else if (name == QStringLiteral("open")) {
        QPainterPath folder(QPointF(3, 7));
        folder.lineTo(9, 7);
        folder.lineTo(11, 9);
        folder.lineTo(21, 9);
        folder.lineTo(19, 19);
        folder.lineTo(4, 19);
        folder.closeSubpath();
        painter.drawPath(folder);
    } else if (name == QStringLiteral("export")) {
        painter.drawLine(QPointF(12, 16), QPointF(12, 3));
        drawArrowHead(painter, QPointF(12, 3), QPointF(12, 16));
        painter.drawLine(QPointF(4, 13), QPointF(4, 20));
        painter.drawLine(QPointF(4, 20), QPointF(20, 20));
        painter.drawLine(QPointF(20, 13), QPointF(20, 20));
    } else if (name == QStringLiteral("undo") || name == QStringLiteral("redo")) {
        const bool redo = name == QStringLiteral("redo");
        const qreal sx = redo ? 5.0 : 19.0;
        const qreal ex = redo ? 19.0 : 5.0;
        const qreal c1 = redo ? 5.0 : 19.0;
        const qreal c2 = redo ? 8.0 : 16.0;
        const qreal mid = redo ? 12.0 : 12.0;
        QPainterPath path(QPointF(sx, 19));
        path.lineTo(sx, 12);
        path.cubicTo(QPointF(c1, 8), QPointF(c2, 7), QPointF(mid, 7));
        path.lineTo(ex, 7);
        painter.drawPath(path);
        const qreal tipX = redo ? 15.0 : 9.0;
        painter.drawLine(QPointF(tipX, 3), QPointF(ex, 7));
        painter.drawLine(QPointF(ex, 7), QPointF(tipX, 11));
    } else if (name == QStringLiteral("close")) {
        painter.drawLine(QPointF(5, 5), QPointF(19, 19));
        painter.drawLine(QPointF(19, 5), QPointF(5, 19));
    } else {
        painter.drawEllipse(QPointF(12, 12), 6, 6);
    }

    return QIcon(pixmap);
}

QIcon applicationIcon()
{
    // The mark is drawn from tokens, so the theme switch has to rebuild it; a
    // single static icon would keep the paper colours in the terminal theme.
    static QIcon paperIcon;
    static QIcon terminalIcon;
    QIcon &icon = dndl::isDark() ? terminalIcon : paperIcon;
    if (icon.isNull()) {
        for (const int size : {16, 24, 32, 48, 64, 128, 256})
            icon.addPixmap(applicationPixmap(size));
    }
    return icon;
}

} // namespace bugshot::ui
