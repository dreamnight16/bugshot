#pragma once

#include <QImage>
#include <QList>
#include <QRect>
#include <QString>

namespace bugshot::platform {

struct MonitorInfo {
    QString name;
    QRect physical;
    QRect logical;
    qreal dpr = 1.0;
    bool primary = false;
};

struct DesktopFrame {
    QImage image;
    QRect physical;
    QList<MonitorInfo> monitors;
    QString error;

    bool ok() const { return !image.isNull() && !physical.isEmpty(); }
};

QList<MonitorInfo> enumerateMonitors();
DesktopFrame captureDesktop();
QImage sliceForMonitor(const DesktopFrame &frame, int index);

} // namespace bugshot::platform
