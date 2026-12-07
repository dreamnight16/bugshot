#pragma once

#include "platform/win/window_capture.h"

#include <QImage>
#include <QMetaType>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>

#include <functional>

class QThread;

namespace bugshot {

struct WindowCaptureOutcome {
    bool ok = false;
    QString error;
    QImage image;
    QRect physicalRect;
    QString title;
};

// Runs one window capture on a worker thread and delivers the result on the
// owner's thread. PrintWindow is synchronous and can block on a window that is
// not pumping messages, so it must never run on the GUI thread. The runner is
// not parented to the worker: if the owner disappears mid-capture, the worker
// still finishes, tears itself down, and the result is discarded.
class WindowCaptureRunner : public QObject {
    Q_OBJECT

public:
    using Capture = std::function<platform::CaptureResult(HWND)>;

    explicit WindowCaptureRunner(QObject *parent = nullptr);
    ~WindowCaptureRunner() override;

    void setCapture(Capture capture);
    bool isRunning() const;

    // Starts one capture. Returns false while the previous capture thread is
    // still active or when no capture function has been supplied.
    bool start(HWND window, const QString &title);

signals:
    void started();
    void finished(const WindowCaptureOutcome &outcome);

private:
    void handleResult(const WindowCaptureOutcome &outcome);

    Capture capture_;
    QPointer<QThread> thread_;
};

} // namespace bugshot

Q_DECLARE_METATYPE(bugshot::WindowCaptureOutcome)
