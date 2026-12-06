#include "platform/win/screen_capture.h"

#include <QGuiApplication>
#include <QScreen>

#include <algorithm>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace bugshot::platform {
namespace {

struct ScreenDc {
    HDC dc = nullptr;
    ~ScreenDc()
    {
        if (dc)
            ReleaseDC(nullptr, dc);
    }
};

struct MemoryDc {
    HDC dc = nullptr;
    ~MemoryDc()
    {
        if (dc)
            DeleteDC(dc);
    }
};

struct BitmapHandle {
    HBITMAP handle = nullptr;
    ~BitmapHandle()
    {
        if (handle)
            DeleteObject(handle);
    }
};

struct SelectedBitmap {
    HDC dc = nullptr;
    HGDIOBJ previous = nullptr;
    ~SelectedBitmap()
    {
        if (dc && previous)
            SelectObject(dc, previous);
    }
};

QScreen *screenForDevice(const QString &device)
{
    for (QScreen *screen : QGuiApplication::screens()) {
        if (screen->name().compare(device, Qt::CaseInsensitive) == 0)
            return screen;
    }
    return nullptr;
}

QScreen *screenForRect(const QRect &physical)
{
    QScreen *best = nullptr;
    qint64 bestArea = 0;
    for (QScreen *screen : QGuiApplication::screens()) {
        const QRect intersection = screen->geometry().intersected(physical);
        const qint64 area = static_cast<qint64>(intersection.width()) * intersection.height();
        if (area > bestArea) {
            bestArea = area;
            best = screen;
        }
    }
    return best;
}

struct MonitorContext {
    QList<MonitorInfo> monitors;
};

BOOL CALLBACK monitorProc(HMONITOR handle, HDC, LPRECT, LPARAM userData)
{
    auto *context = reinterpret_cast<MonitorContext *>(userData);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(handle, &info))
        return TRUE;

    MonitorInfo monitor;
    monitor.name = QString::fromWCharArray(info.szDevice);
    monitor.physical = QRect(info.rcMonitor.left, info.rcMonitor.top,
                             info.rcMonitor.right - info.rcMonitor.left,
                             info.rcMonitor.bottom - info.rcMonitor.top);
    monitor.primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;

    QScreen *screen = screenForDevice(monitor.name);
    if (!screen)
        screen = screenForRect(monitor.physical);
    if (screen) {
        monitor.logical = screen->geometry();
        monitor.dpr = screen->devicePixelRatio();
    } else {
        monitor.logical = monitor.physical;
    }
    context->monitors.append(monitor);
    return TRUE;
}

} // namespace

QList<MonitorInfo> enumerateMonitors()
{
    MonitorContext context;
    EnumDisplayMonitors(nullptr, nullptr, monitorProc, reinterpret_cast<LPARAM>(&context));
    return context.monitors;
}

DesktopFrame captureDesktop()
{
    DesktopFrame frame;
    frame.monitors = enumerateMonitors();

    const int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (width <= 0 || height <= 0) {
        frame.error = QStringLiteral("The virtual desktop has no drawable size.");
        return frame;
    }

    ScreenDc screen;
    screen.dc = GetDC(nullptr);
    if (!screen.dc) {
        frame.error = QStringLiteral("GetDC failed.");
        return frame;
    }

    MemoryDc memory;
    memory.dc = CreateCompatibleDC(screen.dc);
    if (!memory.dc) {
        frame.error = QStringLiteral("CreateCompatibleDC failed.");
        return frame;
    }

    BITMAPINFO bitmapInfo{};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = width;
    bitmapInfo.bmiHeader.biHeight = height;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    void *bits = nullptr;
    BitmapHandle bitmap;
    bitmap.handle = CreateDIBSection(screen.dc, &bitmapInfo, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap.handle || !bits) {
        frame.error = QStringLiteral("CreateDIBSection failed.");
        return frame;
    }

    SelectedBitmap selected;
    selected.dc = memory.dc;
    selected.previous = SelectObject(memory.dc, bitmap.handle);
    if (!selected.previous) {
        frame.error = QStringLiteral("SelectObject failed.");
        return frame;
    }

    if (!BitBlt(memory.dc, 0, 0, width, height, screen.dc, x, y, SRCCOPY | CAPTUREBLT)) {
        frame.error = QStringLiteral("BitBlt failed.");
        return frame;
    }

    QImage image(width, height, QImage::Format_RGB32);
    if (image.isNull()) {
        frame.error = QStringLiteral("Could not allocate the capture image.");
        return frame;
    }

    const auto *source = static_cast<const uchar *>(bits);
    const qsizetype sourceStride = static_cast<qsizetype>(width) * 4;
    for (int row = 0; row < height; ++row) {
        const uchar *sourceRow = source + static_cast<qsizetype>(height - 1 - row) * sourceStride;
        auto *targetRow = reinterpret_cast<QRgb *>(image.scanLine(row));
        for (int column = 0; column < width; ++column) {
            const int offset = column * 4;
            targetRow[column] = qRgb(sourceRow[offset + 2], sourceRow[offset + 1],
                                     sourceRow[offset]);
        }
    }

    frame.image = image;
    frame.physical = QRect(x, y, width, height);
    return frame;
}

QImage sliceForMonitor(const DesktopFrame &frame, int index)
{
    if (!frame.ok() || index < 0 || index >= frame.monitors.size())
        return {};
    const QRect physical = frame.monitors.at(index).physical;
    const QRect local = physical.translated(-frame.physical.topLeft())
                            .intersected(frame.image.rect());
    return frame.image.copy(local);
}

} // namespace bugshot::platform
