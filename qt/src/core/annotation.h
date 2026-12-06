#pragma once

#include <QColor>
#include <QList>
#include <QPointF>
#include <QString>
#include <QUuid>

namespace bugshot {

enum class AnnotationType { Arrow, Rectangle, Freehand, Pin, Redaction };

struct Annotation {
    QUuid id = QUuid::createUuid();
    AnnotationType type = AnnotationType::Arrow;
    QColor color = QColor(QStringLiteral("#4238FF"));
    qreal width = 3.0;
    QList<QPointF> points;
    QString comment;
    int number = 0;
};

QString annotationTypeName(AnnotationType type);
AnnotationType annotationTypeFromName(const QString &name, bool *ok = nullptr);
QColor defaultColorFor(AnnotationType type);

} // namespace bugshot
