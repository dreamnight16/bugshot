#include "core/annotation.h"

namespace bugshot {

QString annotationTypeName(AnnotationType type)
{
    switch (type) {
    case AnnotationType::Arrow:
        return QStringLiteral("arrow");
    case AnnotationType::Rectangle:
        return QStringLiteral("rectangle");
    case AnnotationType::Freehand:
        return QStringLiteral("freehand");
    case AnnotationType::Pin:
        return QStringLiteral("pin");
    case AnnotationType::Redaction:
        return QStringLiteral("redaction");
    }
    return QStringLiteral("unknown");
}

AnnotationType annotationTypeFromName(const QString &name, bool *ok)
{
    if (ok)
        *ok = true;
    if (name == QStringLiteral("arrow"))
        return AnnotationType::Arrow;
    if (name == QStringLiteral("rectangle"))
        return AnnotationType::Rectangle;
    if (name == QStringLiteral("freehand"))
        return AnnotationType::Freehand;
    if (name == QStringLiteral("pin"))
        return AnnotationType::Pin;
    if (name == QStringLiteral("redaction"))
        return AnnotationType::Redaction;
    if (ok)
        *ok = false;
    return AnnotationType::Arrow;
}

QColor defaultColorFor(AnnotationType type)
{
    if (type == AnnotationType::Redaction)
        return QColor(Qt::black);
    return QColor(QStringLiteral("#4238FF"));
}

} // namespace bugshot
