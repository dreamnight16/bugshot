#include "core/annotation_renderer.h"

#include <QFont>
#include <QFontMetricsF>
#include <QLineF>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <algorithm>

namespace bugshot::render {
namespace {

QPointF mapPoint(const QPointF &point, const QRectF &target, const QSizeF &imageSize)
{
    return target.topLeft()
           + QPointF(point.x() / imageSize.width() * target.width(),
                     point.y() / imageSize.height() * target.height());
}

QRectF boundsFor(const Annotation &annotation, const QRectF &target, const QSizeF &imageSize)
{
    if (annotation.points.isEmpty())
        return {};
    QRectF bounds(mapPoint(annotation.points.first(), target, imageSize), QSizeF(0, 0));
    for (const QPointF &point : annotation.points)
        bounds |= QRectF(mapPoint(point, target, imageSize), QSizeF(0, 0));
    const qreal pad = std::max(6.0, annotation.width * target.width() / imageSize.width() * 2.0);
    if (annotation.type == AnnotationType::Pin)
        bounds.adjust(-18.0, -18.0, 18.0, 18.0);
    return bounds.adjusted(-pad, -pad, pad, pad);
}

void drawArrow(QPainter &painter, const Annotation &annotation, const QRectF &target,
               const QSizeF &imageSize, qreal scale)
{
    if (annotation.points.size() < 2)
        return;
    const QPointF start = mapPoint(annotation.points.first(), target, imageSize);
    const QPointF end = mapPoint(annotation.points.last(), target, imageSize);
    painter.setPen(QPen(annotation.color, std::max(1.0, annotation.width * scale),
                        Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawLine(start, end);

    const qreal angle = std::atan2(end.y() - start.y(), end.x() - start.x());
    const qreal head = std::max(9.0, 14.0 * scale);
    const qreal spread = M_PI / 7.0;
    const QPointF left(end.x() - head * std::cos(angle - spread),
                       end.y() - head * std::sin(angle - spread));
    const QPointF right(end.x() - head * std::cos(angle + spread),
                        end.y() - head * std::sin(angle + spread));
    painter.drawLine(end, left);
    painter.drawLine(end, right);
}

void drawPin(QPainter &painter, const Annotation &annotation, const QRectF &target,
             const QSizeF &imageSize, qreal scale)
{
    if (annotation.points.isEmpty())
        return;
    const QPointF center = mapPoint(annotation.points.first(), target, imageSize);
    const qreal radius = std::max(8.0, 16.0 * scale);
    painter.setPen(QPen(QColor(QStringLiteral("#F6EEDB")), std::max(1.0, 2.0 * scale)));
    painter.setBrush(QColor(QStringLiteral("#FF5B7C")));
    painter.drawEllipse(center, radius, radius);

    QFont font(QStringLiteral("IBM Plex Mono"));
    font.setPixelSize(std::max(9, static_cast<int>(std::round(13.0 * scale))));
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor(QStringLiteral("#12101F")));
    painter.setBrush(Qt::NoBrush);
    const QString label = QString::number(std::max(1, annotation.number));
    painter.drawText(QRectF(center.x() - radius, center.y() - radius, radius * 2.0, radius * 2.0),
                     Qt::AlignCenter, label);
}

} // namespace

void paint(QPainter &painter, const QList<Annotation> &annotations,
           const QRectF &target, const QSizeF &imageSize, int selectedIndex)
{
    if (target.isEmpty() || imageSize.isEmpty())
        return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    const qreal scale = target.width() / imageSize.width();

    for (int i = 0; i < annotations.size(); ++i) {
        const Annotation &annotation = annotations.at(i);
        const QList<QPointF> points = annotation.points;
        if (points.size() < 1)
            continue;

        painter.setBrush(Qt::NoBrush);
        switch (annotation.type) {
        case AnnotationType::Arrow:
            drawArrow(painter, annotation, target, imageSize, scale);
            break;
        case AnnotationType::Rectangle: {
            if (points.size() < 2)
                break;
            const QRectF rect(mapPoint(points.first(), target, imageSize),
                              mapPoint(points.last(), target, imageSize));
            painter.setPen(QPen(annotation.color, std::max(1.0, annotation.width * scale),
                                Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.drawRect(rect.normalized());
            break;
        }
        case AnnotationType::Freehand: {
            if (points.size() < 2)
                break;
            QPainterPath path(mapPoint(points.first(), target, imageSize));
            for (int j = 1; j < points.size(); ++j)
                path.lineTo(mapPoint(points.at(j), target, imageSize));
            painter.setPen(QPen(annotation.color, std::max(1.0, annotation.width * scale),
                                Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.drawPath(path);
            break;
        }
        case AnnotationType::Pin:
            drawPin(painter, annotation, target, imageSize, scale);
            break;
        case AnnotationType::Redaction: {
            if (points.size() < 2)
                break;
            const QRectF rect(mapPoint(points.first(), target, imageSize),
                              mapPoint(points.last(), target, imageSize));
            painter.fillRect(rect.normalized(), QColor(Qt::black));
            break;
        }
        }

        if (i == selectedIndex) {
            QPen outline(QColor(QStringLiteral("#E4FF4F")), std::max(1.0, 1.5 * scale),
                         Qt::DashLine);
            painter.setPen(outline);
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(boundsFor(annotation, target, imageSize));
        }
    }

    painter.restore();
}

} // namespace bugshot::render
