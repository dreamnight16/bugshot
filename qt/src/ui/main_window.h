#pragma once

#include "core/document.h"
#include "ui/canvas_widget.h"

#include <QMainWindow>
#include <QPointer>
#include <QVector>

class QAction;
class QButtonGroup;
class QCloseEvent;
class QLabel;
class QLineEdit;
class QMenu;
class QPointF;
class QPushButton;
class QStackedWidget;
class QSystemTrayIcon;
class QToolButton;
class QUndoStack;

namespace bugshot {

class CaptureOverlay;
class SessionLibrary;
class UiaProbeRunner;
class WindowCaptureRunner;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    // trayAvailable is injectable so the close policy can be tested without a real
    // notification area; the default asks the platform.
    static bool systemTrayAvailable();
    explicit MainWindow(QWidget *parent = nullptr, bool trayEnabled = true,
                        bool trayAvailable = systemTrayAvailable());
    void loadDemoDocument();
    void showSessionLibrary();
    void showFromTray();
    // zoomPercent <= 0 fits the image; pan is in widget pixels after zoom.
    void setInitialView(qreal zoomPercent, const QPointF &pan);
    const Document &document() const { return document_; }

signals:
    void quitRequested();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();
    void createTray();
    void updateTrayMenu();
    void toggleWindowFromTray();
    void quitFromTray();
    void applyStyle();
    void applyTheme();
    void refreshThemeButton();
    void refreshIcons();
    void connectSignals();

    void captureFullScreen();
    void beginRegionCapture();
    void openWindowMenu();
    void startWindowCapture(quintptr window, const QString &title);
    void closeOverlays();
    void onRegionSelected(const QImage &image, const QRect &physicalRect,
                          const QString &monitorName);
    void setCapture(const QImage &image, const QString &source);

    void addAnnotation(const Annotation &annotation);
    void deleteSelected();
    void selectTool(CanvasWidget::Tool tool);
    void syncToolButtons();
    void syncInspector();

    void probeAutomation();
    void saveSessionToDisk();
    void openLatestSession();
    void openSessionFromLibrary(const QString &directory);
    void hideSessionLibrary();
    void exportBundle();
    void copyMarkdown();
    void setStatus(const QString &text);

    Document document_;
    QUndoStack *undoStack_ = nullptr;
    CanvasWidget *canvas_ = nullptr;
    QStackedWidget *bodyStack_ = nullptr;
    QWidget *editorPage_ = nullptr;
    SessionLibrary *library_ = nullptr;
    QLabel *shortcutsLabel_ = nullptr;
    QButtonGroup *toolGroup_ = nullptr;
    QVector<QToolButton *> toolButtons_;
    QVector<QPointer<CaptureOverlay>> overlays_;

    QLabel *sourceLabel_ = nullptr;
    QLabel *sizeLabel_ = nullptr;
    QLabel *marksLabel_ = nullptr;
    QLabel *selectionLabel_ = nullptr;
    QLabel *uiaLabel_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QLabel *statusDot_ = nullptr;
    QLabel *zoomLabel_ = nullptr;
    QLineEdit *noteEdit_ = nullptr;
    QPushButton *themeButton_ = nullptr;
    QPushButton *libraryButton_ = nullptr;
    QAction *deleteAction_ = nullptr;
    QToolButton *undoButton_ = nullptr;
    QToolButton *redoButton_ = nullptr;
    QPushButton *uiaButton_ = nullptr;
    UiaProbeRunner *uiaProbe_ = nullptr;
    QPushButton *windowButton_ = nullptr;
    WindowCaptureRunner *windowCapture_ = nullptr;
    QSystemTrayIcon *trayIcon_ = nullptr;
    QMenu *trayMenu_ = nullptr;
    QAction *trayShowHideAction_ = nullptr;
    QAction *trayCaptureAction_ = nullptr;
    QAction *trayRegionAction_ = nullptr;
    QAction *trayQuitAction_ = nullptr;

    QString sourceName_ = QStringLiteral("No capture");
    bool closing_ = false;
    bool quitting_ = false;
    bool uiaTimerPending_ = false;
    bool loadingNote_ = false;
};

} // namespace bugshot
