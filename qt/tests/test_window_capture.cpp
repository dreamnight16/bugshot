#include "platform/win/window_capture.h"

#include <QCoreApplication>
#include <QImage>
#include <QString>
#include <QtTest/QtTest>

#include <string>

namespace {

class NativeWindow {
public:
    NativeWindow() = default;
    ~NativeWindow()
    {
        if (handle_ != nullptr) {
            DestroyWindow(handle_);
        }
    }

    NativeWindow(const NativeWindow &) = delete;
    NativeWindow &operator=(const NativeWindow &) = delete;

    bool create(const wchar_t *title, DWORD style, int width, int height,
        bool visible)
    {
        if (!ensureClassRegistered()) {
            return false;
        }
        handle_ = CreateWindowExW(WS_EX_TOOLWINDOW, className().c_str(), title,
            style, 100, 100, width, height, nullptr, nullptr,
            GetModuleHandleW(nullptr), nullptr);
        if (handle_ == nullptr) {
            return false;
        }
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
            std::wstring result = L"BugshotWindowCaptureTest_";
            result += std::to_wstring(GetCurrentProcessId());
            return result;
        }();
        return name;
    }

    static LRESULT CALLBACK windowProc(HWND window, UINT message,
        WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_ERASEBKGND) {
            HDC dc = reinterpret_cast<HDC>(wParam);
            RECT rect {};
            GetClientRect(window, &rect);
            HBRUSH brush = CreateSolidBrush(RGB(32, 96, 128));
            FillRect(dc, &rect, brush);
            DeleteObject(brush);
            return 1;
        }
        if (message == WM_PAINT) {
            PAINTSTRUCT paint {};
            HDC dc = BeginPaint(window, &paint);
            RECT rect {};
            GetClientRect(window, &rect);
            HBRUSH brush = CreateSolidBrush(RGB(32, 96, 128));
            FillRect(dc, &rect, brush);
            DeleteObject(brush);
            EndPaint(window, &paint);
            return 0;
        }
        if (message == WM_PRINTCLIENT) {
            HDC dc = reinterpret_cast<HDC>(wParam);
            RECT rect {};
            GetClientRect(window, &rect);
            HBRUSH brush = CreateSolidBrush(RGB(32, 96, 128));
            FillRect(dc, &rect, brush);
            DeleteObject(brush);
            return 0;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    static bool ensureClassRegistered()
    {
        static const bool registered = []
        {
            WNDCLASSW windowClass {};
            windowClass.lpfnWndProc = &NativeWindow::windowProc;
            windowClass.hInstance = GetModuleHandleW(nullptr);
            windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            windowClass.lpszClassName = className().c_str();
            if (RegisterClassW(&windowClass) != 0) {
                return true;
            }
            return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
        }();
        return registered;
    }

    HWND handle_ = nullptr;
};

QString createError(DWORD error)
{
    return QStringLiteral("CreateWindowExW failed with error %1.").arg(error);
}

} // namespace

class WindowCaptureTests : public QObject {
    Q_OBJECT

private slots:
    void enumeratesOnlyVisibleTitledWindows();
    void capturesTopLevelWindow();
    void rejectsDesktopMinimizedAndInvalidWindows();
};

void WindowCaptureTests::enumeratesOnlyVisibleTitledWindows()
{
    NativeWindow visible;
    QVERIFY2(visible.create(L"Bugshot capture test visible",
                 WS_OVERLAPPEDWINDOW, 320, 200, true),
        qPrintable(createError(GetLastError())));

    NativeWindow hidden;
    QVERIFY2(hidden.create(L"Bugshot capture test hidden", WS_POPUP, 160,
                 120, false),
        qPrintable(createError(GetLastError())));

    NativeWindow untitled;
    QVERIFY2(untitled.create(L"", WS_POPUP, 160, 120, true),
        qPrintable(createError(GetLastError())));

    QCoreApplication::processEvents();

    const QList<bugshot::platform::TopLevelWindow> windows
        = bugshot::platform::enumerateTopLevelWindows();
    bool foundVisible = false;
    bool foundHidden = false;
    bool foundUntitled = false;
    for (const auto &window : windows) {
        if (window.handle == visible.handle()) {
            foundVisible = true;
        }
        if (window.handle == hidden.handle()) {
            foundHidden = true;
        }
        if (window.handle == untitled.handle()) {
            foundUntitled = true;
        }

        QVERIFY2(!window.title.trimmed().isEmpty(),
            "Enumerated window has an empty title.");
        QVERIFY2(window.physicalRect.width() > 0
                && window.physicalRect.height() > 0,
            "Enumerated window has an empty physical rectangle.");
    }

    QVERIFY2(foundVisible, "The visible titled window was not enumerated.");
    QVERIFY2(!foundHidden, "The hidden window was enumerated.");
    QVERIFY2(!foundUntitled, "The untitled window was enumerated.");
}

void WindowCaptureTests::capturesTopLevelWindow()
{
    NativeWindow window;
    QVERIFY2(window.create(L"Bugshot capture test window", WS_POPUP, 320,
                 200, true),
        qPrintable(createError(GetLastError())));
    QCoreApplication::processEvents();

    const bugshot::platform::CaptureResult result
        = bugshot::platform::captureWindow(window.handle());
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY(!result.image.isNull());
    QCOMPARE(result.image.format(), QImage::Format_RGB32);
    QCOMPARE(result.image.size(), result.physicalRect.size());
    QVERIFY(result.physicalRect.width() > 0);
    QVERIFY(result.physicalRect.height() > 0);

    // The test window fills its client area with RGB(32, 96, 128); the
    // captured centre must contain that paint, not an empty bitmap.
    const QRgb centre = result.image.pixel(result.image.width() / 2,
        result.image.height() / 2);
    QCOMPARE(qRed(centre), 32);
    QCOMPARE(qGreen(centre), 96);
    QCOMPARE(qBlue(centre), 128);
}

void WindowCaptureTests::rejectsDesktopMinimizedAndInvalidWindows()
{
    const bugshot::platform::CaptureResult desktop
        = bugshot::platform::captureWindow(GetDesktopWindow());
    QVERIFY(!desktop.ok);
    QVERIFY2(desktop.error.contains(QStringLiteral("desktop"),
                 Qt::CaseInsensitive),
        qPrintable(desktop.error));

    const bugshot::platform::CaptureResult invalid
        = bugshot::platform::captureWindow(nullptr);
    QVERIFY(!invalid.ok);

    NativeWindow minimized;
    QVERIFY2(minimized.create(L"Bugshot capture test minimized",
                 WS_OVERLAPPEDWINDOW, 320, 200, true),
        qPrintable(createError(GetLastError())));
    ShowWindow(minimized.handle(), SW_MINIMIZE);
    QCoreApplication::processEvents();
    QVERIFY2(IsIconic(minimized.handle()),
        "The test window did not enter the minimized state.");

    const bugshot::platform::CaptureResult minimizedResult
        = bugshot::platform::captureWindow(minimized.handle());
    QVERIFY(!minimizedResult.ok);
    QVERIFY2(minimizedResult.error.contains(QStringLiteral("minimized"),
                 Qt::CaseInsensitive),
        qPrintable(minimizedResult.error));

    NativeWindow zeroArea;
    QVERIFY2(zeroArea.create(L"Bugshot capture test zero area", WS_POPUP,
                 1, 1, true),
        qPrintable(createError(GetLastError())));
    SetWindowPos(zeroArea.handle(), nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    QCoreApplication::processEvents();
    const bugshot::platform::CaptureResult zeroResult
        = bugshot::platform::captureWindow(zeroArea.handle());
    QVERIFY(!zeroResult.ok);
    QVERIFY2(zeroResult.error.contains(QStringLiteral("zero-area"),
                 Qt::CaseInsensitive),
        qPrintable(zeroResult.error));
}

int runWindowCaptureTests(int argc, char **argv)
{
    WindowCaptureTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "test_window_capture.moc"
