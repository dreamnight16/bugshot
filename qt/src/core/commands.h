#pragma once

#include "core/annotation.h"

#include <QUndoCommand>

namespace bugshot {

class Document;

class AddAnnotationCommand : public QUndoCommand {
public:
    AddAnnotationCommand(Document *document, Annotation annotation, QUndoCommand *parent = nullptr);
    void undo() override;
    void redo() override;

private:
    Document *document_;
    Annotation annotation_;
    int index_ = -1;
};

class RemoveAnnotationCommand : public QUndoCommand {
public:
    RemoveAnnotationCommand(Document *document, int index, QUndoCommand *parent = nullptr);
    void undo() override;
    void redo() override;

private:
    Document *document_;
    int index_;
    Annotation annotation_;
    bool removed_ = false;
};

class SetCommentCommand : public QUndoCommand {
public:
    SetCommentCommand(Document *document, int index, QString comment, QUndoCommand *parent = nullptr);
    void undo() override;
    void redo() override;

private:
    Document *document_;
    int index_;
    QString before_;
    QString after_;
};

} // namespace bugshot
