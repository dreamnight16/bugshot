#include "core/document.h"

#include <QLineF>

#include <algorithm>
#include <cmath>

namespace bugshot {

namespace {

qreal distanceToSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF ab = b - a;
    const qreal lengthSquared = QPointF::dotProduct(ab, ab);
    if (lengthSquared <= 0.0)
        return QLineF(p, a).length();
    const qreal t = std::clamp(QPointF::dotProduct(p - a, ab) / lengthSquared, 0.0, 1.0);
    return QLineF(p, a + ab * t).length();
}

bool hitAnnotation(const Annotation &annotation, const QPointF &point, qreal tolerance)
{
    switch (annotation.type) {
    case AnnotationType::Pin:
        return !annotation.points.isEmpty()
               && QLineF(point, annotation.points.first()).length() <= 18.0 + tolerance;
    case AnnotationType::Arrow:
        return annotation.points.size() >= 2
               && distanceToSegment(point, annotation.points.first(), annotation.points.last())
                      <= tolerance + annotation.width;
    case AnnotationType::Rectangle:
    case AnnotationType::Redaction: {
        if (annotation.points.size() < 2)
            return false;
        const QRectF rect = QRectF(annotation.points.first(), annotation.points.last()).normalized();
        if (annotation.type == AnnotationType::Redaction)
            return rect.contains(point);
        return rect.adjusted(-tolerance, -tolerance, tolerance, tolerance).contains(point);
    }
    case AnnotationType::Freehand:
        for (int i = 1; i < annotation.points.size(); ++i) {
            if (distanceToSegment(point, annotation.points.at(i - 1), annotation.points.at(i))
                <= tolerance + annotation.width)
                return true;
        }
        return false;
    }
    return false;
}

} // namespace

Document::Document(QObject *parent)
    : QObject(parent)
{
}

void Document::setImage(const QImage &image)
{
    image_ = image;
    createdAt_ = QDateTime::currentDateTime();
    annotations_.clear();
    uia_ = UiaSnapshot{};
    setSelectedIndex(-1);
    emit imageChanged();
    emit contentChanged();
}

void Document::setCreatedAt(const QDateTime &createdAt)
{
    if (createdAt.isValid())
        createdAt_ = createdAt;
}

void Document::setUiaSnapshot(const UiaSnapshot &snapshot)
{
    uia_ = snapshot;
    emit contentChanged();
}

void Document::clearUiaSnapshot()
{
    if (!uia_.available && uia_.roots.empty())
        return;
    uia_ = UiaSnapshot{};
    emit contentChanged();
}

int Document::addAnnotation(const Annotation &annotation)
{
    annotations_.append(annotation);
    emit contentChanged();
    return static_cast<int>(annotations_.size()) - 1;
}

void Document::insertAnnotation(int index, const Annotation &annotation)
{
    index = std::clamp(index, 0, static_cast<int>(annotations_.size()));
    annotations_.insert(index, annotation);
    emit contentChanged();
}

Annotation Document::removeAnnotation(int index)
{
    if (index < 0 || index >= annotations_.size())
        return {};
    const Annotation annotation = annotations_.takeAt(index);
    if (selectedIndex_ == index)
        setSelectedIndex(-1);
    else if (selectedIndex_ > index)
        setSelectedIndex(selectedIndex_ - 1);
    emit contentChanged();
    return annotation;
}

void Document::setComment(int index, const QString &comment)
{
    if (index < 0 || index >= annotations_.size())
        return;
    if (annotations_[index].comment == comment)
        return;
    annotations_[index].comment = comment;
    emit contentChanged();
}

void Document::clearAnnotations()
{
    if (annotations_.isEmpty())
        return;
    annotations_.clear();
    setSelectedIndex(-1);
    emit contentChanged();
}

void Document::setSelectedIndex(int index)
{
    const int normalized = (index >= 0 && index < annotations_.size()) ? index : -1;
    if (selectedIndex_ == normalized)
        return;
    selectedIndex_ = normalized;
    emit selectionChanged();
}

const Annotation *Document::selectedAnnotation() const
{
    if (selectedIndex_ < 0 || selectedIndex_ >= annotations_.size())
        return nullptr;
    return &annotations_.at(selectedIndex_);
}

int Document::nextPinNumber() const
{
    int number = 0;
    for (const Annotation &annotation : annotations_) {
        if (annotation.type == AnnotationType::Pin)
            number = std::max(number, annotation.number);
    }
    return number + 1;
}

int Document::annotationAt(const QPointF &imagePoint, qreal tolerance) const
{
    for (int i = annotations_.size() - 1; i >= 0; --i) {
        if (hitAnnotation(annotations_.at(i), imagePoint, tolerance))
            return i;
    }
    return -1;
}

} // namespace bugshot
