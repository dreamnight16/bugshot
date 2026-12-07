#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <QString>

#include <string>

namespace bugshot::test {

inline QString lastError()
{
    return QStringLiteral("CreateWindowExW failed with error %1.").arg(GetLastError());
}

// A native test window whose client area is a solid colour, so capture tests
// can check pixels rather than only image dimensions. Visibility is chosen at
// creation.
class NativeWindow {
public:
    NativeWindow() = default;
    ~NativeWindow()
    {
        if (handle_ != nullptr)
            DestroyWindow(handle_);
    }

    NativeWindow(const NativeWindow &) = delete;
    NativeWindow &operator=(const NativeWindow &) = delete;

    bool create(const wchar_t *title, DWORD style, int width, int height, bool visible)
    {
        if (!ensureClassRegistered())
            return false;
        handle_ = CreateWindowExW(WS_EX_TOOLWINDOW, className().c_str(), title, style, 100,
                                  100, width, height, nullptr, nullptr,
                                  GetModuleHandleW(nullptr), nullptr);
        if (handle_ == nullptr)
            return false;
        if (visible) {
            ShowWindow(handle_, SW_SHOWNA);
            UpdateWindow(handle_);
        }
        return true;
    }

    HWND handle() const { return handle_; }

private:
    static const std::wstring &className()
    {
        static const std::wstring name = []
        {
            std::wstring result = L"BugshotNativeTestWindow_";
            result += std::to_wstring(GetCurrentProcessId());
            return result;
        }();
        return name;
    }

    static void fillClient(HWND window, HDC dc)
    {
        RECT rect{};
        GetClientRect(window, &rect);
        HBRUSH brush = CreateSolidBrush(RGB(32, 96, 128));
        FillRect(dc, &rect, brush);
        DeleteObject(brush);
    }

    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam,
                                       LPARAM lParam)
    {
        if (message == WM_ERASEBKGND) {
            fillClient(window, reinterpret_cast<HDC>(wParam));
            return 1;
        }
        if (message == WM_PAINT) {
            PAINTSTRUCT paint{};
            HDC dc = BeginPaint(window, &paint);
            fillClient(window, dc);
            EndPaint(window, &paint);
            return 0;
        }
        if (message == WM_PRINTCLIENT) {
            fillClient(window, reinterpret_cast<HDC>(wParam));
            return 0;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    static bool ensureClassRegistered()
    {
        static const bool registered = []
        {
            WNDCLASSW windowClass{};
            windowClass.lpfnWndProc = &NativeWindow::windowProc;
            windowClass.hInstance = GetModuleHandleW(nullptr);
            windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            windowClass.lpszClassName = className().c_str();
            if (RegisterClassW(&windowClass) != 0)
                return true;
            return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
        }();
        return registered;
    }

    HWND handle_ = nullptr;
};

} // namespace bugshot::test
