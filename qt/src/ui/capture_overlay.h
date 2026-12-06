#pragma once

#include "platform/win/screen_capture.h"

#include <QImage>
#include <QRect>
#include <QWidget>

namespace bugshot {

class CaptureOverlay : public QWidget {
    Q_OBJECT

public:
    CaptureOverlay(const QImage &image, const platform::MonitorInfo &monitor,
                   QWidget *parent = nullptr);

signals:
    void regionSelected(const QImage &image, const QRect &physicalRect, const QString &monitorName);
    void cancelled();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void finishSelection();

    QImage image_;
    platform::MonitorInfo monitor_;
    QRectF selection_;
    QPointF dragStart_;
    bool dragging_ = false;
    bool finished_ = false;
};

} // namespace bugshot
