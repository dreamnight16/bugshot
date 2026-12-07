#include "ui/uia_probe_runner.h"

#include <QThread>
#include <QMetaObject>
#include <QMetaType>

#include <utility>

namespace bugshot {
namespace {

class ProbeWorker : public QObject {
    Q_OBJECT

public:
    explicit ProbeWorker(UiaProbeRunner::Probe probe)
        : probe_(std::move(probe))
    {
    }

public slots:
    void run()
    {
        UiaSnapshot snapshot;
        if (!probe_) {
            snapshot.error = QStringLiteral("No UI Automation probe is configured.");
        } else {
            snapshot = probe_();
        }
        emit result(snapshot);
    }

signals:
    void result(const UiaSnapshot &snapshot);

private:
    UiaProbeRunner::Probe probe_;
};

} // namespace

UiaProbeRunner::UiaProbeRunner(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<UiaSnapshot>("bugshot::UiaSnapshot");
}

UiaProbeRunner::~UiaProbeRunner() = default;

void UiaProbeRunner::setProbe(Probe probe)
{
    probe_ = std::move(probe);
}

bool UiaProbeRunner::isRunning() const
{
    // A probe counts as active as soon as its thread is allocated, not only once
    // QThread::isRunning() flips; otherwise a second start() could race the first.
    return !thread_.isNull();
}

bool UiaProbeRunner::start()
{
    if (isRunning() || !probe_)
        return false;

    auto *thread = new QThread;
    thread->setObjectName(QStringLiteral("uia-probe"));
    auto *worker = new ProbeWorker(probe_);
    worker->moveToThread(thread);

    connect(thread, &QThread::started, worker, &ProbeWorker::run);
    connect(worker, &ProbeWorker::result, this, &UiaProbeRunner::handleResult);
    connect(worker, &ProbeWorker::result, thread, &QThread::quit);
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

void UiaProbeRunner::handleResult(const UiaSnapshot &snapshot)
{
    emit finished(snapshot);
}

} // namespace bugshot

#include "uia_probe_runner.moc"
