#pragma once

#include "core/annotation.h"
#include "core/uia_snapshot.h"

#include <QImage>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QUuid>

namespace bugshot {

class Document : public QObject {
    Q_OBJECT

public:
    explicit Document(QObject *parent = nullptr);

    const QImage &image() const { return image_; }
    bool hasImage() const { return !image_.isNull(); }
    void setImage(const QImage &image);

    const QList<Annotation> &annotations() const { return annotations_; }
    int annotationCount() const { return static_cast<int>(annotations_.size()); }

    int addAnnotation(const Annotation &annotation);
    void insertAnnotation(int index, const Annotation &annotation);
    Annotation removeAnnotation(int index);
    void setComment(int index, const QString &comment);
    void clearAnnotations();

    int selectedIndex() const { return selectedIndex_; }
    void setSelectedIndex(int index);
    const Annotation *selectedAnnotation() const;

    int nextPinNumber() const;
    int annotationAt(const QPointF &imagePoint, qreal tolerance) const;

    // Empty until a UI Automation probe succeeds for the current screenshot.
    const UiaSnapshot &uiaSnapshot() const { return uia_; }
    void setUiaSnapshot(const UiaSnapshot &snapshot);
    void clearUiaSnapshot();

signals:
    void imageChanged();
    void contentChanged();
    void selectionChanged();

private:
    QImage image_;
    QList<Annotation> annotations_;
    UiaSnapshot uia_;
    int selectedIndex_ = -1;
};

} // namespace bugshot
