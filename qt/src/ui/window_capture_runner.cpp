#include "ui/window_capture_runner.h"

#include <QMetaObject>
#include <QMetaType>
#include <QThread>

#include <utility>

namespace bugshot {
namespace {

class CaptureWorker : public QObject {
    Q_OBJECT

public:
    CaptureWorker(WindowCaptureRunner::Capture capture, HWND window, QString title)
        : capture_(std::move(capture))
        , window_(window)
        , title_(std::move(title))
    {
    }

public slots:
    void run()
    {
        WindowCaptureOutcome outcome;
        outcome.title = title_;
        if (!capture_) {
            outcome.error = QStringLiteral("No window capture is configured.");
            emit result(outcome);
            return;
        }

        const platform::CaptureResult captured = capture_(window_);
        outcome.ok = captured.ok;
        outcome.error = captured.error;
        outcome.image = captured.image;
        outcome.physicalRect = captured.physicalRect;
        if (outcome.ok && outcome.image.isNull()) {
            outcome.ok = false;
            outcome.error = QStringLiteral("Window capture returned an empty image.");
        }
        emit result(outcome);
    }

signals:
    void result(const WindowCaptureOutcome &outcome);

private:
    WindowCaptureRunner::Capture capture_;
    HWND window_ = nullptr;
    QString title_;
};

} // namespace

WindowCaptureRunner::WindowCaptureRunner(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<WindowCaptureOutcome>("bugshot::WindowCaptureOutcome");
}

WindowCaptureRunner::~WindowCaptureRunner() = default;

void WindowCaptureRunner::setCapture(Capture capture)
{
    capture_ = std::move(capture);
}

bool WindowCaptureRunner::isRunning() const
{
    // Allocated counts as active: QThread::isRunning() may still be false right
    // after start(), which would let a second capture race the first.
    return !thread_.isNull();
}

bool WindowCaptureRunner::start(HWND window, const QString &title)
{
    if (isRunning() || !capture_)
        return false;

    auto *thread = new QThread;
    thread->setObjectName(QStringLiteral("window-capture"));
    auto *worker = new CaptureWorker(capture_, window, title);
    worker->moveToThread(thread);

    connect(thread, &QThread::started, worker, &CaptureWorker::run);
    connect(worker, &CaptureWorker::result, this, &WindowCaptureRunner::handleResult);
    connect(worker, &CaptureWorker::result, thread, &QThread::quit);
    connect(thread, &QThread::finished, worker, &QObject::deleteLater);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    connect(thread, &QThread::finished, this, [this, thread] {
        if (thread_ == thread)
            thread_ = nullptr;
    });

    thread_ = thread;
    emit started();
    thread->start();
    return true;
}

void WindowCaptureRunner::handleResult(const WindowCaptureOutcome &outcome)
{
    emit finished(outcome);
}

} // namespace bugshot

#include "window_capture_runner.moc"
