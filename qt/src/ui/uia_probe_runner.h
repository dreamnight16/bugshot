#pragma once

#include "core/uia_snapshot.h"

#include <QObject>
#include <QPointer>

#include <functional>

class QThread;

namespace bugshot {

// Runs one UI Automation probe on a worker thread and delivers the result on
// the owner's thread. The runner is not parented to the worker: if the owner
// disappears mid-probe, the worker still finishes and tears itself down, and
// the result is discarded with the disconnected delivery. A COM call that
// never returns cannot be killed safely; such a thread may outlive the window.
class UiaProbeRunner : public QObject {
    Q_OBJECT

public:
    using Probe = std::function<UiaSnapshot()>;

    explicit UiaProbeRunner(QObject *parent = nullptr);
    ~UiaProbeRunner() override;

    void setProbe(Probe probe);
    bool isRunning() const;

    // Starts one probe. Returns false while the previous probe thread is still
    // active or when no probe function has been supplied.
    bool start();

signals:
    void started();
    void finished(const UiaSnapshot &snapshot);

private:
    void handleResult(const UiaSnapshot &snapshot);

    Probe probe_;
    QPointer<QThread> thread_;
};

} // namespace bugshot
