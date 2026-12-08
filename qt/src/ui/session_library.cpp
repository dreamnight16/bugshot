#include "ui/session_library.h"

#include "ui/dndl_style.h"

#include <QDateTime>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

namespace bugshot {

using infra::SessionEntry;
namespace {

QString formatCaptured(const QDateTime &capturedAt)
{
    if (!capturedAt.isValid())
        return QStringLiteral("—");
    return capturedAt.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

QString formatSize(const QSize &size)
{
    if (size.isEmpty())
        return QStringLiteral("—");
    return QStringLiteral("%1 x %2").arg(size.width()).arg(size.height());
}

QLabel *kicker(const QString &text)
{
    auto *label = new QLabel(text);
    label->setObjectName(QStringLiteral("Kicker"));
    return label;
}

QWidget *propertyRow(const QString &name, QLabel *value)
{
    auto *row = new QWidget;
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(ui::dndl::kSpace2);
    layout->addWidget(kicker(name));
    layout->addStretch(1);
    layout->addWidget(value);
    return row;
}

} // namespace

SessionLibrary::SessionLibrary(const QString &sessionsRoot, QWidget *parent)
    : QWidget(parent)
    , root_(sessionsRoot)
{
    setObjectName(QStringLiteral("SessionLibraryPage"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(ui::dndl::kSpace4, ui::dndl::kSpace3,
                               ui::dndl::kSpace4, ui::dndl::kSpace3);
    layout->setSpacing(ui::dndl::kSpace3);

    auto *header = new QHBoxLayout;
    header->setContentsMargins(0, 0, 0, 0);
    header->setSpacing(ui::dndl::kSpace3);
    auto *headerText = new QVBoxLayout;
    headerText->setContentsMargins(0, 0, 0, 0);
    headerText->setSpacing(2);
    headerText->addWidget(kicker(QStringLiteral("SESSION ASSET LIBRARY")));
    auto *title = new QLabel(QStringLiteral("Captured sessions"));
    title->setObjectName(QStringLiteral("LibraryTitle"));
    headerText->addWidget(title);
    auto *rootLabel = new QLabel(root_);
    rootLabel->setObjectName(QStringLiteral("Mono"));
    rootLabel->setWordWrap(true);
    rootLabel->setToolTip(root_);
    headerText->addWidget(rootLabel);
    header->addLayout(headerText, 1);

    auto *headerActions = new QVBoxLayout;
    headerActions->setContentsMargins(0, 0, 0, 0);
    headerActions->setSpacing(ui::dndl::kSpace1);
    countLabel_ = new QLabel(QStringLiteral("0 SESSIONS"));
    countLabel_->setObjectName(QStringLiteral("Kicker"));
    countLabel_->setAlignment(Qt::AlignRight);
    headerActions->addWidget(countLabel_);
    auto *closeButton = new QPushButton(QStringLiteral("BACK TO CANVAS"));
    closeButton->setObjectName(QStringLiteral("Mini"));
    closeButton->setAccessibleName(QStringLiteral("Close the session library"));
    closeButton->setFixedHeight(ui::dndl::kControlSm);
    connect(closeButton, &QPushButton::clicked, this, &SessionLibrary::closeRequested);
    headerActions->addWidget(closeButton);
    header->addLayout(headerActions);
    layout->addLayout(header);

    auto *content = new QHBoxLayout;
    content->setContentsMargins(0, 0, 0, 0);
    content->setSpacing(ui::dndl::kSpace3);

    auto *listPanel = new QFrame;
    listPanel->setObjectName(QStringLiteral("LibraryList"));
    auto *listLayout = new QVBoxLayout(listPanel);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(0);
    listStack_ = new QStackedWidget;
    listStack_->setObjectName(QStringLiteral("LibraryStack"));

    tree_ = new QTreeWidget;
    tree_->setObjectName(QStringLiteral("SessionTree"));
    tree_->setAccessibleName(QStringLiteral("Saved sessions"));
    tree_->setColumnCount(4);
    tree_->setHeaderLabels({QStringLiteral("SESSION"), QStringLiteral("CAPTURED"),
                            QStringLiteral("SIZE"), QStringLiteral("MARKS")});
    tree_->setRootIsDecorated(false);
    tree_->setUniformRowHeights(true);
    tree_->setSelectionMode(QAbstractItemView::SingleSelection);
    tree_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree_->setFocusPolicy(Qt::StrongFocus);
    tree_->setAllColumnsShowFocus(true);
    tree_->header()->setStretchLastSection(false);
    tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    tree_->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tree_->setColumnWidth(3, 64);
    listStack_->addWidget(tree_);

    auto *empty = new QWidget;
    empty->setObjectName(QStringLiteral("LibraryEmpty"));
    auto *emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setContentsMargins(ui::dndl::kSpace4, ui::dndl::kSpace4,
                                    ui::dndl::kSpace4, ui::dndl::kSpace4);
    emptyLayout->setSpacing(ui::dndl::kSpace2);
    emptyLayout->addStretch(1);
    auto *emptyTitle = new QLabel(QStringLiteral("NO SAVED SESSIONS"));
    emptyTitle->setObjectName(QStringLiteral("LibraryEmptyTitle"));
    emptyTitle->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitle);
    auto *emptyBody = new QLabel(
        QStringLiteral("Save a capture from the canvas to fill this library."));
    emptyBody->setObjectName(QStringLiteral("Mono"));
    emptyBody->setAlignment(Qt::AlignCenter);
    emptyBody->setWordWrap(true);
    emptyLayout->addWidget(emptyBody);
    emptyPath_ = new QLabel(root_);
    emptyPath_->setObjectName(QStringLiteral("Kicker"));
    emptyPath_->setAlignment(Qt::AlignCenter);
    emptyPath_->setWordWrap(true);
    emptyLayout->addWidget(emptyPath_);
    emptyLayout->addStretch(2);
    listStack_->addWidget(empty);
    listLayout->addWidget(listStack_);
    content->addWidget(listPanel, 1);

    auto *detail = new QFrame;
    detail->setObjectName(QStringLiteral("LibraryDetail"));
    detail->setFixedWidth(320);
    auto *detailLayout = new QVBoxLayout(detail);
    detailLayout->setContentsMargins(ui::dndl::kSpace3, ui::dndl::kSpace3,
                                     ui::dndl::kSpace3, ui::dndl::kSpace3);
    detailLayout->setSpacing(ui::dndl::kSpace1);
    detailLayout->addWidget(kicker(QStringLiteral("SELECTED")));
    selectedTitle_ = new QLabel(QStringLiteral("NO SESSION SELECTED"));
    selectedTitle_->setObjectName(QStringLiteral("Source"));
    selectedTitle_->setWordWrap(true);
    detailLayout->addWidget(selectedTitle_);
    selectedFolder_ = new QLabel(QStringLiteral("Choose a folder from the list."));
    selectedFolder_->setObjectName(QStringLiteral("Mono"));
    selectedFolder_->setWordWrap(true);
    detailLayout->addWidget(selectedFolder_);
    detailLayout->addSpacing(ui::dndl::kSpace1);

    auto *ruleLine = new QFrame;
    ruleLine->setObjectName(QStringLiteral("Rule"));
    ruleLine->setFrameShape(QFrame::HLine);
    ruleLine->setFixedHeight(1);
    detailLayout->addWidget(ruleLine);

    selectedState_ = new QLabel(QStringLiteral("—"));
    selectedState_->setObjectName(QStringLiteral("Kicker"));
    detailLayout->addWidget(selectedState_);

    capturedValue_ = new QLabel(QStringLiteral("—"));
    capturedValue_->setObjectName(QStringLiteral("Digit"));
    detailLayout->addWidget(propertyRow(QStringLiteral("CAPTURED"), capturedValue_));
    sizeValue_ = new QLabel(QStringLiteral("—"));
    sizeValue_->setObjectName(QStringLiteral("Digit"));
    detailLayout->addWidget(propertyRow(QStringLiteral("SIZE"), sizeValue_));
    marksValue_ = new QLabel(QStringLiteral("—"));
    marksValue_->setObjectName(QStringLiteral("Digit"));
    detailLayout->addWidget(propertyRow(QStringLiteral("MARKS"), marksValue_));

    preview_ = new QLabel(QStringLiteral("NO PREVIEW"));
    preview_->setObjectName(QStringLiteral("Preview"));
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumHeight(150);
    preview_->setWordWrap(true);
    detailLayout->addWidget(preview_);

    detailError_ = new QLabel;
    detailError_->setObjectName(QStringLiteral("DangerText"));
    detailError_->setWordWrap(true);
    detailError_->hide();
    detailLayout->addWidget(detailError_);
    detailLayout->addStretch(1);

    confirmPanel_ = new QFrame;
    confirmPanel_->setObjectName(QStringLiteral("ConfirmPanel"));
    confirmPanel_->hide();
    auto *confirmLayout = new QVBoxLayout(confirmPanel_);
    confirmLayout->setContentsMargins(ui::dndl::kSpace2, ui::dndl::kSpace2,
                                       ui::dndl::kSpace2, ui::dndl::kSpace2);
    confirmLayout->setSpacing(ui::dndl::kSpace2);
    confirmText_ = new QLabel;
    confirmText_->setWordWrap(true);
    confirmLayout->addWidget(confirmText_);
    auto *confirmRow = new QHBoxLayout;
    confirmRow->setContentsMargins(0, 0, 0, 0);
    confirmRow->setSpacing(ui::dndl::kSpace1);
    auto *cancelButton = new QPushButton(QStringLiteral("CANCEL"));
    cancelButton->setObjectName(QStringLiteral("CancelDeleteButton"));
    connect(cancelButton, &QPushButton::clicked, this, &SessionLibrary::cancelDelete);
    confirmRow->addWidget(cancelButton);
    confirmDeleteButton_ = new QPushButton(QStringLiteral("DELETE"));
    confirmDeleteButton_->setObjectName(QStringLiteral("ConfirmDeleteButton"));
    connect(confirmDeleteButton_, &QPushButton::clicked, this, &SessionLibrary::confirmDelete);
    confirmRow->addWidget(confirmDeleteButton_);
    confirmLayout->addLayout(confirmRow);
    detailLayout->addWidget(confirmPanel_);
    content->addWidget(detail);
    layout->addLayout(content, 1);

    // The library page has no window footer of its own; give the status row the
    // same surface as the main window footer so muted text keeps its contrast.
    auto *footerFrame = new QFrame;
    footerFrame->setObjectName(QStringLiteral("Footer"));
    footerFrame->setFixedHeight(ui::dndl::kControlSm);
    auto *footer = new QHBoxLayout(footerFrame);
    footer->setContentsMargins(ui::dndl::kSpace4, 0, ui::dndl::kSpace4, 0);
    footer->setSpacing(ui::dndl::kSpace1);
    statusLabel_ = new QLabel(QStringLiteral("Ready."));
    statusLabel_->setObjectName(QStringLiteral("Mono"));
    footer->addWidget(statusLabel_, 1);
    auto *refreshButton = new QPushButton(QStringLiteral("REFRESH"));
    refreshButton->setObjectName(QStringLiteral("RefreshButton"));
    connect(refreshButton, &QPushButton::clicked, this, [this] {
        refresh();
        statusLabel_->setText(QStringLiteral("Library refreshed."));
    });
    footer->addWidget(refreshButton);
    deleteButton_ = new QPushButton(QStringLiteral("DELETE"));
    deleteButton_->setObjectName(QStringLiteral("Danger"));
    deleteButton_->setEnabled(false);
    connect(deleteButton_, &QPushButton::clicked, this, &SessionLibrary::beginDelete);
    footer->addWidget(deleteButton_);
    openButton_ = new QPushButton(QStringLiteral("OPEN"));
    openButton_->setObjectName(QStringLiteral("Primary"));
    openButton_->setEnabled(false);
    connect(openButton_, &QPushButton::clicked, this, &SessionLibrary::openSelected);
    footer->addWidget(openButton_);
    layout->addWidget(footerFrame);

    connect(tree_, &QTreeWidget::itemSelectionChanged, this, &SessionLibrary::updateSelection);
    connect(tree_, &QTreeWidget::itemActivated, this, &SessionLibrary::openSelected);
    connect(tree_, &QTreeWidget::itemDoubleClicked, this, &SessionLibrary::openSelected);

    auto *deleteShortcut = new QShortcut(QKeySequence::Delete, this);
    deleteShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(deleteShortcut, &QShortcut::activated, this, &SessionLibrary::beginDelete);
    auto *escapeShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escapeShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escapeShortcut, &QShortcut::activated, this, [this] {
        if (confirmPanel_->isVisible())
            cancelDelete();
        else
            emit closeRequested();
    });
    auto *returnShortcut = new QShortcut(QKeySequence(Qt::Key_Return), tree_);
    returnShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(returnShortcut, &QShortcut::activated, this, &SessionLibrary::openSelected);
    auto *enterShortcut = new QShortcut(QKeySequence(Qt::Key_Enter), tree_);
    enterShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(enterShortcut, &QShortcut::activated, this, &SessionLibrary::openSelected);
    refresh();
}

void SessionLibrary::refresh()
{
    const QString previous = tree_->currentItem()
                                 ? entries_.value(tree_->currentItem()->data(0, Qt::UserRole).toInt()).directory
                                 : QString();
    entries_ = infra::listSessions(root_);
    tree_->clear();
    pendingDelete_ = -1;
    confirmPanel_->hide();

    int corruptCount = 0;
    for (int i = 0; i < entries_.size(); ++i) {
        const SessionEntry &entry = entries_.at(i);
        if (entry.corrupt)
            ++corruptCount;
        auto *item = new QTreeWidgetItem(tree_);
        item->setText(0, entry.corrupt ? entry.title + QStringLiteral("  ·  CORRUPT") : entry.title);
        item->setText(1, formatCaptured(entry.capturedAt));
        item->setText(2, formatSize(entry.imageSize));
        item->setText(3, entry.corrupt ? QStringLiteral("—") : QString::number(entry.markCount));
        item->setData(0, Qt::UserRole, i);
        item->setToolTip(0, entry.corrupt ? entry.error : entry.directory);
        item->setToolTip(2, entry.corrupt ? entry.error : entry.imagePath);
        if (entry.corrupt) {
            for (int column = 0; column < 4; ++column)
                item->setForeground(column, ui::dndl::ink3());
        }
    }

    countLabel_->setText(corruptCount > 0
                             ? QStringLiteral("%1 SESSIONS · %2 CORRUPT")
                                   .arg(entries_.size())
                                   .arg(corruptCount)
                             : QStringLiteral("%1 SESSIONS").arg(entries_.size()));

    if (entries_.isEmpty()) {
        listStack_->setCurrentIndex(1);
        clearDetails(QStringLiteral("No saved sessions."));
        statusLabel_->setText(QStringLiteral("No saved sessions in %1.").arg(root_));
        return;
    }

    listStack_->setCurrentIndex(0);
    QTreeWidgetItem *restore = nullptr;
    for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = tree_->topLevelItem(i);
        if (entries_.at(item->data(0, Qt::UserRole).toInt()).directory == previous) {
            restore = item;
            break;
        }
    }
    tree_->setCurrentItem(restore ? restore : tree_->topLevelItem(0));
    updateSelection();
}

void SessionLibrary::focusList()
{
    if (tree_->topLevelItemCount() > 0 && !tree_->currentItem())
        tree_->setCurrentItem(tree_->topLevelItem(0));
    tree_->setFocus(Qt::OtherFocusReason);
}

void SessionLibrary::updateSelection()
{
    if (pendingDelete_ >= 0 && tree_->currentItem()
        && tree_->currentItem()->data(0, Qt::UserRole).toInt() != pendingDelete_) {
        pendingDelete_ = -1;
        confirmPanel_->hide();
    }
    QTreeWidgetItem *item = tree_->currentItem();
    if (!item) {
        clearDetails(QStringLiteral("Choose a folder from the list."));
        return;
    }
    const int index = item->data(0, Qt::UserRole).toInt();
    if (index < 0 || index >= entries_.size()) {
        clearDetails(QStringLiteral("Choose a folder from the list."));
        return;
    }

    const SessionEntry &entry = entries_.at(index);
    selectedTitle_->setText(entry.title);
    selectedFolder_->setText(entry.name);
    selectedState_->setText(entry.corrupt ? QStringLiteral("CORRUPT SESSION") : QStringLiteral("READY"));
    capturedValue_->setText(formatCaptured(entry.capturedAt));
    sizeValue_->setText(formatSize(entry.imageSize));
    marksValue_->setText(entry.corrupt ? QStringLiteral("—") : QString::number(entry.markCount));
    if (entry.corrupt) {
        detailError_->setText(entry.error);
        detailError_->show();
    } else {
        detailError_->hide();
    }
    showPreview(entry);
    openButton_->setEnabled(!entry.corrupt);
    deleteButton_->setEnabled(true);
}

void SessionLibrary::openSelected()
{
    QTreeWidgetItem *item = tree_->currentItem();
    if (!item)
        return;
    const int index = item->data(0, Qt::UserRole).toInt();
    if (index < 0 || index >= entries_.size())
        return;
    const SessionEntry &entry = entries_.at(index);
    if (entry.corrupt) {
        statusLabel_->setText(QStringLiteral("Cannot open a corrupt session: %1").arg(entry.error));
        detailError_->setText(entry.error);
        detailError_->show();
        return;
    }
    emit openRequested(entry.directory);
}

void SessionLibrary::beginDelete()
{
    if (confirmPanel_->isVisible())
        return;
    QTreeWidgetItem *item = tree_->currentItem();
    if (!item)
        return;
    const int index = item->data(0, Qt::UserRole).toInt();
    if (index < 0 || index >= entries_.size())
        return;
    const SessionEntry &entry = entries_.at(index);
    pendingDelete_ = index;
    confirmText_->setText(
        QStringLiteral("Delete \"%1\"?\nThis removes %2 and cannot be undone.")
            .arg(entry.title, entry.name));
    confirmPanel_->show();
    confirmDeleteButton_->setFocus(Qt::OtherFocusReason);
    statusLabel_->setText(QStringLiteral("Confirm the deletion, or cancel."));
}

void SessionLibrary::cancelDelete()
{
    if (pendingDelete_ < 0)
        return;
    pendingDelete_ = -1;
    confirmPanel_->hide();
    statusLabel_->setText(QStringLiteral("Delete cancelled."));
    tree_->setFocus(Qt::OtherFocusReason);
}

void SessionLibrary::confirmDelete()
{
    if (pendingDelete_ < 0 || pendingDelete_ >= entries_.size())
        return;
    const SessionEntry entry = entries_.at(pendingDelete_);
    pendingDelete_ = -1;
    confirmPanel_->hide();
    QString error;
    if (!infra::deleteSession(root_, entry.directory, &error)) {
        statusLabel_->setText(QStringLiteral("Delete failed: %1").arg(error));
        detailError_->setText(error);
        detailError_->show();
        return;
    }
    refresh();
    statusLabel_->setText(QStringLiteral("Removed %1.").arg(entry.title));
}

void SessionLibrary::showPreview(const SessionEntry &entry)
{
    preview_->setText(QString());
    preview_->setPixmap(QPixmap());
    if (entry.corrupt || entry.imagePath.isEmpty()) {
        preview_->setText(QStringLiteral("NO PREVIEW"));
        return;
    }
    QImage image(entry.imagePath);
    if (image.isNull()) {
        preview_->setText(QStringLiteral("NO PREVIEW"));
        return;
    }
    preview_->setPixmap(QPixmap::fromImage(image).scaled(
        QSize(260, 150), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void SessionLibrary::clearDetails(const QString &message)
{
    selectedTitle_->setText(QStringLiteral("NO SESSION SELECTED"));
    selectedFolder_->setText(message);
    selectedState_->setText(QStringLiteral("—"));
    capturedValue_->setText(QStringLiteral("—"));
    sizeValue_->setText(QStringLiteral("—"));
    marksValue_->setText(QStringLiteral("—"));
    detailError_->hide();
    preview_->setText(QStringLiteral("NO PREVIEW"));
    preview_->setPixmap(QPixmap());
    openButton_->setEnabled(false);
    deleteButton_->setEnabled(false);
    pendingDelete_ = -1;
    confirmPanel_->hide();
}

} // namespace bugshot
