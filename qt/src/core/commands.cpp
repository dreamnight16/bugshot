#include "core/commands.h"

#include "core/document.h"

#include <utility>

namespace bugshot {

AddAnnotationCommand::AddAnnotationCommand(Document *document, Annotation annotation,
                                           QUndoCommand *parent)
    : QUndoCommand(parent)
    , document_(document)
    , annotation_(std::move(annotation))
{
    setText(QStringLiteral("Add %1").arg(annotationTypeName(annotation_.type)));
}

void AddAnnotationCommand::redo()
{
    index_ = document_->addAnnotation(annotation_);
}

void AddAnnotationCommand::undo()
{
    if (index_ >= 0 && index_ < document_->annotationCount())
        document_->removeAnnotation(index_);
    index_ = -1;
}

RemoveAnnotationCommand::RemoveAnnotationCommand(Document *document, int index,
                                                 QUndoCommand *parent)
    : QUndoCommand(parent)
    , document_(document)
    , index_(index)
{
    if (index_ >= 0 && index_ < document_->annotationCount())
        annotation_ = document_->annotations().at(index_);
    setText(QStringLiteral("Remove %1").arg(annotationTypeName(annotation_.type)));
}

void RemoveAnnotationCommand::redo()
{
    if (!removed_ && index_ >= 0 && index_ < document_->annotationCount()) {
        annotation_ = document_->removeAnnotation(index_);
        removed_ = true;
    }
}

void RemoveAnnotationCommand::undo()
{
    if (removed_) {
        document_->insertAnnotation(index_, annotation_);
        removed_ = false;
    }
}

SetCommentCommand::SetCommentCommand(Document *document, int index, QString comment,
                                     QUndoCommand *parent)
    : QUndoCommand(parent)
    , document_(document)
    , index_(index)
    , after_(std::move(comment))
{
    if (index_ >= 0 && index_ < document_->annotationCount())
        before_ = document_->annotations().at(index_).comment;
    setText(QStringLiteral("Edit note"));
}

void SetCommentCommand::redo()
{
    document_->setComment(index_, after_);
}

void SetCommentCommand::undo()
{
    document_->setComment(index_, before_);
}

} // namespace bugshot
