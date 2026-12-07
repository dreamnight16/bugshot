#pragma once

#include <QImage>
#include <QList>
#include <QRect>
#include <QString>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace bugshot::platform {

struct TopLevelWindow {
    HWND handle = nullptr;
    QString title;
    QRect physicalRect;
};

struct CaptureResult {
    bool ok = false;
    QString error;
    QImage image;
    QRect physicalRect;
};

QList<TopLevelWindow> enumerateTopLevelWindows();
CaptureResult captureWindow(HWND window);

} // namespace bugshot::platform
