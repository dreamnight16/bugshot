#include "window_capture.h"

#include <QString>
#include <algorithm>
#include <cstring>
#include <string>

#include <dwmapi.h>

#ifndef DWMWA_CLOAKED
#define DWMWA_CLOAKED 14
#endif

#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 0x00000002
#endif

namespace bugshot::platform {
namespace {

constexpr int kCaptureFlags = PW_RENDERFULLCONTENT;

class WindowDc {
public:
    explicit WindowDc(HWND window)
        : window_(window)
        , dc_(GetWindowDC(window))
    {
    }

    ~WindowDc()
    {
        if (dc_ != nullptr) {
            ReleaseDC(window_, dc_);
        }
    }

    WindowDc(const WindowDc &) = delete;
    WindowDc &operator=(const WindowDc &) = delete;

    HDC get() const { return dc_; }

private:
    HWND window_ = nullptr;
    HDC dc_ = nullptr;
};

class MemoryDc {
public:
    explicit MemoryDc(HDC compatibleWith)
        : dc_(CreateCompatibleDC(compatibleWith))
    {
    }

    ~MemoryDc()
    {
        if (dc_ != nullptr) {
            DeleteDC(dc_);
        }
    }

    MemoryDc(const MemoryDc &) = delete;
    MemoryDc &operator=(const MemoryDc &) = delete;

    HDC get() const { return dc_; }

private:
    HDC dc_ = nullptr;
};

class DibSection {
public:
    DibSection(HDC dc, int width, int height)
        : width_(width)
        , height_(height)
    {
        BITMAPINFO info {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width;
        // A negative height gives a top-down DIB, matching QImage row order.
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        bitmap_ = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits_, nullptr, 0);
    }

    ~DibSection()
    {
        if (bitmap_ != nullptr) {
            DeleteObject(bitmap_);
        }
    }

    DibSection(const DibSection &) = delete;
    DibSection &operator=(const DibSection &) = delete;

    HBITMAP get() const { return bitmap_; }
    void *bits() const { return bits_; }
    int width() const { return width_; }
    int height() const { return height_; }

private:
    HBITMAP bitmap_ = nullptr;
    void *bits_ = nullptr;
    int width_ = 0;
    int height_ = 0;
};

class SelectedObject {
public:
    SelectedObject(HDC dc, HGDIOBJ object)
        : dc_(dc)
        , previous_(SelectObject(dc, object))
    {
    }

    ~SelectedObject()
    {
        if (dc_ != nullptr && previous_ != nullptr && previous_ != HGDI_ERROR) {
            SelectObject(dc_, previous_);
        }
    }

    SelectedObject(const SelectedObject &) = delete;
    SelectedObject &operator=(const SelectedObject &) = delete;

    bool ok() const { return previous_ != nullptr && previous_ != HGDI_ERROR; }

private:
    HDC dc_ = nullptr;
    HGDIOBJ previous_ = nullptr;
};

bool isDesktopOrShellWindow(HWND window)
{
    return window == GetDesktopWindow() || window == GetShellWindow();
}

bool isCloaked(HWND window)
{
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(
               window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked)))
        && cloaked != 0;
}

QString windowTitle(HWND window)
{
    const int length = GetWindowTextLengthW(window);
    if (length <= 0) {
        return {};
    }

    std::wstring buffer(static_cast<size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(window, buffer.data(), length + 1);
    if (copied <= 0) {
        return {};
    }
    return QString::fromWCharArray(buffer.data(), copied);
}

bool frameBounds(HWND window, RECT *bounds)
{
    RECT frame {};
    if (SUCCEEDED(DwmGetWindowAttribute(
            window, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof(frame)))
        && frame.right > frame.left && frame.bottom > frame.top) {
        *bounds = frame;
        return true;
    }

    if (GetWindowRect(window, &frame) && frame.right > frame.left
        && frame.bottom > frame.top) {
        *bounds = frame;
        return true;
    }
    return false;
}

BOOL CALLBACK collectWindow(HWND window, LPARAM context)
{
    auto *windows = reinterpret_cast<QList<TopLevelWindow> *>(context);
    if (window == nullptr || isDesktopOrShellWindow(window)
        || !IsWindowVisible(window) || IsIconic(window) || isCloaked(window)) {
        return TRUE;
    }

    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    if ((style & WS_CHILD) != 0) {
        return TRUE;
    }

    const QString title = windowTitle(window);
    if (title.trimmed().isEmpty()) {
        return TRUE;
    }

    RECT frame {};
    if (!frameBounds(window, &frame)) {
        return TRUE;
    }

    const QRect rect(frame.left, frame.top, frame.right - frame.left,
        frame.bottom - frame.top);
    if (rect.isEmpty()) {
        return TRUE;
    }

    windows->append({window, title, rect});
    return TRUE;
}

QRect frameInWindowSpace(HWND window, const RECT &frame,
    const QRect &windowRect)
{
    const QRect physical(frame.left, frame.top, frame.right - frame.left,
        frame.bottom - frame.top);
    if (physical.intersects(windowRect)) {
        return physical;
    }

    // A DPI-unaware process receives virtualized GetWindowRect coordinates,
    // while DWMWA_EXTENDED_FRAME_BOUNDS is reported in physical pixels. Map
    // the DWM rectangle back only when the two coordinate spaces do not
    // overlap; a DPI-aware process keeps the DWM rectangle untouched.
    // The MinGW headers used by this project do not declare GetDpiForWindow.
    using GetDpiForWindowFn = UINT(WINAPI *)(HWND);
    static const GetDpiForWindowFn getDpiForWindow = [] {
        const HMODULE user32 = GetModuleHandleW(L"user32.dll");
        const FARPROC proc = user32 == nullptr
            ? nullptr
            : GetProcAddress(user32, "GetDpiForWindow");
        GetDpiForWindowFn resolved = nullptr;
        static_assert(sizeof(resolved) == sizeof(proc),
            "Windows function pointer size mismatch");
        std::memcpy(&resolved, &proc, sizeof(resolved));
        return resolved;
    }();
    const UINT dpi = getDpiForWindow != nullptr ? getDpiForWindow(window) : 96;
    if (dpi > 96) {
        const double scale = 96.0 / static_cast<double>(dpi);
        const QRect logical(qRound(frame.left * scale),
            qRound(frame.top * scale),
            qRound((frame.right - frame.left) * scale),
            qRound((frame.bottom - frame.top) * scale));
        if (logical.intersects(windowRect)) {
            return logical;
        }
    }

    // GetDpiForWindow reports 96 inside a DPI-unaware process, so the DWM
    // rectangle cannot be converted from the API alone. The ratio between
    // the two rectangles is the virtual-to-physical factor; this fallback
    // is reachable only when the raw rectangles do not overlap.
    const double scaleX
        = static_cast<double>(windowRect.width()) / physical.width();
    const double scaleY
        = static_cast<double>(windowRect.height()) / physical.height();
    const QRect inferred(qRound(frame.left * scaleX),
        qRound(frame.top * scaleY), qRound(physical.width() * scaleX),
        qRound(physical.height() * scaleY));
    if (inferred.intersects(windowRect)) {
        return inferred;
    }
    return physical;
}

QImage imageFromDib(const DibSection &dib)
{
    QImage image(dib.width(), dib.height(), QImage::Format_RGB32);
    if (image.isNull()) {
        return {};
    }

    const auto *bits = static_cast<const uchar *>(dib.bits());
    const int stride = dib.width() * 4;
    for (int y = 0; y < dib.height(); ++y) {
        const uchar *source = bits + y * stride;
        auto *target = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < dib.width(); ++x) {
            target[x] = qRgb(source[x * 4 + 2], source[x * 4 + 1],
                source[x * 4]);
        }
    }
    return image;
}

bool isBlankSurface(const QImage &image)
{
    if (image.isNull() || image.width() <= 0 || image.height() <= 0) {
        return false;
    }
    const QRgb first
        = reinterpret_cast<const QRgb *>(image.constScanLine(0))[0]
        & 0x00ffffffU;
    for (int y = 0; y < image.height(); ++y) {
        const auto *row
            = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if ((row[x] & 0x00ffffffU) != first) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

QList<TopLevelWindow> enumerateTopLevelWindows()
{
    QList<TopLevelWindow> windows;
    EnumWindows(collectWindow, reinterpret_cast<LPARAM>(&windows));
    return windows;
}

CaptureResult captureWindow(HWND window)
{
    CaptureResult result;

    if (window == nullptr || !IsWindow(window)) {
        result.error = QStringLiteral("The window handle is not valid.");
        return result;
    }
    if (isDesktopOrShellWindow(window)) {
        result.error = QStringLiteral(
            "Refusing to capture the desktop or shell window.");
        return result;
    }
    if (GetAncestor(window, GA_ROOT) != window) {
        result.error = QStringLiteral(
            "Only top-level windows can be captured.");
        return result;
    }
    if (!IsWindowVisible(window)) {
        result.error = QStringLiteral("The window is not visible.");
        return result;
    }
    if (IsIconic(window)) {
        result.error = QStringLiteral("The window is minimized.");
        return result;
    }
    if (isCloaked(window)) {
        result.error = QStringLiteral("The window is cloaked.");
        return result;
    }

    RECT frame {};
    if (!frameBounds(window, &frame)) {
        result.error = QStringLiteral(
            "The window has a zero-area frame or no readable bounds.");
        return result;
    }

    RECT windowRect {};
    if (!GetWindowRect(window, &windowRect)) {
        result.error = QStringLiteral("Could not read the window rectangle.");
        return result;
    }

    const int surfaceWidth = windowRect.right - windowRect.left;
    const int surfaceHeight = windowRect.bottom - windowRect.top;
    if (surfaceWidth <= 0 || surfaceHeight <= 0) {
        result.error = QStringLiteral("The window has a zero-area frame.");
        return result;
    }

    const QRect windowFrame(windowRect.left, windowRect.top, surfaceWidth,
        surfaceHeight);
    const QRect physicalFrame = frameInWindowSpace(window, frame, windowFrame);
    if (physicalFrame.isEmpty()) {
        result.error = QStringLiteral("The window has a zero-area frame.");
        return result;
    }

    WindowDc windowDc(window);
    if (windowDc.get() == nullptr) {
        result.error = QStringLiteral(
            "Could not acquire the window device context.");
        return result;
    }

    MemoryDc memoryDc(windowDc.get());
    if (memoryDc.get() == nullptr) {
        result.error = QStringLiteral(
            "Could not create a compatible device context.");
        return result;
    }

    DibSection dib(memoryDc.get(), surfaceWidth, surfaceHeight);
    if (dib.get() == nullptr || dib.bits() == nullptr) {
        result.error = QStringLiteral("Could not create the capture bitmap.");
        return result;
    }

    SelectedObject selected(memoryDc.get(), dib.get());
    if (!selected.ok()) {
        result.error = QStringLiteral("Could not select the capture bitmap.");
        return result;
    }

    QImage image;
    if (PrintWindow(window, memoryDc.get(), kCaptureFlags) != FALSE) {
        image = imageFromDib(dib);
    }

    // PW_RENDERFULLCONTENT asks DWM for a composed surface. A window that has
    // not been composed yet (or is not DWM-composited) yields a valid but
    // uniform bitmap; retry through the window's own WM_PRINT path before
    // falling back to a screen read. A genuinely uniform window takes the
    // same retry; the final image still has to be non-blank or the BitBlt
    // below is attempted.
    if (image.isNull() || isBlankSurface(image)) {
        if (PrintWindow(window, memoryDc.get(), 0) != FALSE) {
            const QImage printed = imageFromDib(dib);
            if (!printed.isNull()) {
                image = printed;
            }
        }
    }

    if ((image.isNull() || isBlankSurface(image))
        && BitBlt(memoryDc.get(), 0, 0, surfaceWidth, surfaceHeight,
               windowDc.get(), 0, 0, SRCCOPY | CAPTUREBLT)
            != FALSE) {
        const QImage bitblt = imageFromDib(dib);
        if (!bitblt.isNull()) {
            image = bitblt;
        }
    }

    if (image.isNull()) {
        result.error = QStringLiteral(
            "PrintWindow and the window DC BitBlt both failed.");
        return result;
    }

    QRect captureRect = physicalFrame;
    captureRect.translate(-windowRect.left, -windowRect.top);
    captureRect = captureRect.intersected(
        QRect(0, 0, surfaceWidth, surfaceHeight));
    if (captureRect.isEmpty()) {
        result.error = QStringLiteral(
            "The frame bounds do not intersect the window bitmap.");
        return result;
    }

    if (captureRect != QRect(0, 0, surfaceWidth, surfaceHeight)) {
        image = image.copy(captureRect);
        if (image.isNull()) {
            result.error = QStringLiteral("Could not crop the captured image.");
            return result;
        }
    }

    result.image = image;
    result.physicalRect = QRect(windowRect.left + captureRect.left(),
        windowRect.top + captureRect.top(), captureRect.width(),
        captureRect.height());
    result.ok = true;
    return result;
}

} // namespace bugshot::platform
