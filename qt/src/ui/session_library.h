#pragma once

#include "infra/session_store.h"

#include <QWidget>
#include <QVector>

class QLabel;
class QPushButton;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;

namespace bugshot {

// The library is a page inside the main window rather than a dialog so a real
// window grab shows the same surface the user works in.
class SessionLibrary : public QWidget {
    Q_OBJECT

public:
    explicit SessionLibrary(const QString &sessionsRoot, QWidget *parent = nullptr);
    void refresh();
    void focusList();

signals:
    void openRequested(const QString &directory);
    void closeRequested();

private:
    void updateSelection();
    void openSelected();
    void beginDelete();
    void cancelDelete();
    void confirmDelete();
    void showPreview(const infra::SessionEntry &entry);
    void clearDetails(const QString &message);

    QString root_;
    QVector<infra::SessionEntry> entries_;
    int pendingDelete_ = -1;

    QStackedWidget *listStack_ = nullptr;
    QTreeWidget *tree_ = nullptr;
    QLabel *countLabel_ = nullptr;
    QLabel *emptyPath_ = nullptr;
    QLabel *selectedTitle_ = nullptr;
    QLabel *selectedFolder_ = nullptr;
    QLabel *selectedState_ = nullptr;
    QLabel *capturedValue_ = nullptr;
    QLabel *sizeValue_ = nullptr;
    QLabel *marksValue_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *detailError_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QWidget *confirmPanel_ = nullptr;
    QLabel *confirmText_ = nullptr;
    QPushButton *openButton_ = nullptr;
    QPushButton *deleteButton_ = nullptr;
    QPushButton *confirmDeleteButton_ = nullptr;
};

} // namespace bugshot
