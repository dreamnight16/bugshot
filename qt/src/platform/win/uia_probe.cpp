#include "platform/win/uia_probe.h"

#include <QElapsedTimer>
#include <QString>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <oleauto.h>
#include <UIAutomation.h>
#include <wrl/client.h>

#include <algorithm>
#include <functional>
#include <utility>

namespace bugshot {
namespace {

using Microsoft::WRL::ComPtr;

QString takeBstr(BSTR value) {
    if (value == nullptr) {
        return {};
    }
    const QString text = QString::fromWCharArray(value, SysStringLen(value));
    SysFreeString(value);
    return text;
}

QString controlTypeName(CONTROLTYPEID id) {
    switch (id) {
    case UIA_ButtonControlTypeId: return QStringLiteral("Button");
    case UIA_CalendarControlTypeId: return QStringLiteral("Calendar");
    case UIA_CheckBoxControlTypeId: return QStringLiteral("CheckBox");
    case UIA_ComboBoxControlTypeId: return QStringLiteral("ComboBox");
    case UIA_EditControlTypeId: return QStringLiteral("Edit");
    case UIA_HyperlinkControlTypeId: return QStringLiteral("Hyperlink");
    case UIA_ImageControlTypeId: return QStringLiteral("Image");
    case UIA_ListItemControlTypeId: return QStringLiteral("ListItem");
    case UIA_ListControlTypeId: return QStringLiteral("List");
    case UIA_MenuControlTypeId: return QStringLiteral("Menu");
    case UIA_MenuBarControlTypeId: return QStringLiteral("MenuBar");
    case UIA_MenuItemControlTypeId: return QStringLiteral("MenuItem");
    case UIA_ProgressBarControlTypeId: return QStringLiteral("ProgressBar");
    case UIA_RadioButtonControlTypeId: return QStringLiteral("RadioButton");
    case UIA_ScrollBarControlTypeId: return QStringLiteral("ScrollBar");
    case UIA_SliderControlTypeId: return QStringLiteral("Slider");
    case UIA_SpinnerControlTypeId: return QStringLiteral("Spinner");
    case UIA_StatusBarControlTypeId: return QStringLiteral("StatusBar");
    case UIA_TabControlTypeId: return QStringLiteral("Tab");
    case UIA_TabItemControlTypeId: return QStringLiteral("TabItem");
    case UIA_TextControlTypeId: return QStringLiteral("Text");
    case UIA_ToolBarControlTypeId: return QStringLiteral("ToolBar");
    case UIA_ToolTipControlTypeId: return QStringLiteral("ToolTip");
    case UIA_TreeControlTypeId: return QStringLiteral("Tree");
    case UIA_TreeItemControlTypeId: return QStringLiteral("TreeItem");
    case UIA_CustomControlTypeId: return QStringLiteral("Custom");
    case UIA_GroupControlTypeId: return QStringLiteral("Group");
    case UIA_ThumbControlTypeId: return QStringLiteral("Thumb");
    case UIA_DataGridControlTypeId: return QStringLiteral("DataGrid");
    case UIA_DataItemControlTypeId: return QStringLiteral("DataItem");
    case UIA_DocumentControlTypeId: return QStringLiteral("Document");
    case UIA_SplitButtonControlTypeId: return QStringLiteral("SplitButton");
    case UIA_WindowControlTypeId: return QStringLiteral("Window");
    case UIA_PaneControlTypeId: return QStringLiteral("Pane");
    case UIA_HeaderControlTypeId: return QStringLiteral("Header");
    case UIA_HeaderItemControlTypeId: return QStringLiteral("HeaderItem");
    case UIA_TableControlTypeId: return QStringLiteral("Table");
    case UIA_TitleBarControlTypeId: return QStringLiteral("TitleBar");
    case UIA_SeparatorControlTypeId: return QStringLiteral("Separator");
    default: return QStringLiteral("ControlType %1").arg(id);
    }
}

UiaNode readNode(IUIAutomationElement *element) {
    UiaNode node;
    BSTR text = nullptr;
    if (FAILED(element->get_CurrentName(&text))) {
        node.name.clear();
    } else {
        node.name = takeBstr(text);
    }
    CONTROLTYPEID type = 0;
    if (SUCCEEDED(element->get_CurrentControlType(&type))) {
        node.controlType = controlTypeName(type);
    }
    if (FAILED(element->get_CurrentAutomationId(&text))) {
        node.automationId.clear();
    } else {
        node.automationId = takeBstr(text);
    }
    if (FAILED(element->get_CurrentClassName(&text))) {
        node.className.clear();
    } else {
        node.className = takeBstr(text);
    }
    RECT bounds{};
    if (SUCCEEDED(element->get_CurrentBoundingRectangle(&bounds))) {
        node.bounds = QRect(QPoint(bounds.left, bounds.top),
                            QPoint(bounds.right - 1, bounds.bottom - 1));
    }
    return node;
}

struct ComApartment {
    HRESULT hr = E_FAIL;
    bool uninitialise = false;

    ComApartment() {
        hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (hr == RPC_E_CHANGED_MODE) {
            // The caller already put this thread in an MTA. UI Automation still
            // works from an MTA; ownership of COM stays with the caller.
            hr = S_OK;
        } else if (SUCCEEDED(hr)) {
            uninitialise = true;
        }
    }

    ~ComApartment() {
        if (uninitialise) {
            CoUninitialize();
        }
    }
};

class Walker {
public:
    Walker(IUIAutomationTreeWalker *walker, int maxDepth, int maxNodes)
        : walker_(walker), maxDepth_(maxDepth), maxNodes_(maxNodes) {}

    void collect(IUIAutomationElement *parent, std::vector<UiaNode> &nodes, int depth) {
        if (depth >= maxDepth_) {
            return;
        }
        ComPtr<IUIAutomationElement> child;
        HRESULT hr = walker_->GetFirstChildElement(parent, child.GetAddressOf());
        while (SUCCEEDED(hr) && child != nullptr) {
            if (count_ >= maxNodes_) {
                truncated_ = true;
                return;
            }
            UiaNode node = readNode(child.Get());
            ++count_;
            collect(child.Get(), node.children, depth + 1);
            nodes.push_back(std::move(node));
            if (count_ >= maxNodes_) {
                truncated_ = true;
                return;
            }
            ComPtr<IUIAutomationElement> next;
            hr = walker_->GetNextSiblingElement(child.Get(), next.GetAddressOf());
            child = std::move(next);
        }
    }

    bool truncated() const { return truncated_; }
    int count() const { return count_; }

private:
    ComPtr<IUIAutomationTreeWalker> walker_;
    int maxDepth_;
    int maxNodes_;
    int count_ = 0;
    bool truncated_ = false;
};

} // namespace

int UiaSnapshot::nodeCount() const {
    int total = 0;
    std::function<void(const std::vector<UiaNode> &)> visit = [&](const std::vector<UiaNode> &nodes) {
        for (const UiaNode &node : nodes) {
            ++total;
            visit(node.children);
        }
    };
    visit(roots);
    return total;
}

namespace platform {

UiaSnapshot probeForegroundWindow(int maxDepth, int maxNodes) {
    UiaSnapshot snapshot;
    QElapsedTimer timer;
    timer.start();
    maxDepth = std::clamp(maxDepth, 1, 8);
    maxNodes = std::clamp(maxNodes, 1, 2000);

    ComApartment com;
    if (FAILED(com.hr)) {
        snapshot.error = QStringLiteral("COM initialisation failed (0x%1)")
                             .arg(static_cast<qulonglong>(com.hr), 0, 16);
        return snapshot;
    }

    ComPtr<IUIAutomation> automation;
    HRESULT hr = CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(automation.GetAddressOf()));
    if (FAILED(hr) || automation == nullptr) {
        snapshot.error = QStringLiteral("UI Automation is unavailable (0x%1)")
                             .arg(static_cast<qulonglong>(hr), 0, 16);
        return snapshot;
    }

    HWND foreground = GetForegroundWindow();
    if (foreground == nullptr) {
        snapshot.error = QStringLiteral("There is no foreground window.");
        return snapshot;
    }

    ComPtr<IUIAutomationElement> root;
    hr = automation->ElementFromHandle(foreground, root.GetAddressOf());
    if (FAILED(hr) || root == nullptr) {
        snapshot.error = QStringLiteral("The foreground window has no automation element (0x%1).")
                             .arg(static_cast<qulonglong>(hr), 0, 16);
        return snapshot;
    }

    BSTR title = nullptr;
    if (SUCCEEDED(root->get_CurrentName(&title))) {
        snapshot.windowTitle = takeBstr(title);
    }
    RECT windowRect{};
    if (SUCCEEDED(root->get_CurrentBoundingRectangle(&windowRect))) {
        snapshot.windowBounds = QRect(QPoint(windowRect.left, windowRect.top),
                                      QPoint(windowRect.right - 1, windowRect.bottom - 1));
    }

    ComPtr<IUIAutomationTreeWalker> walker;
    hr = automation->get_ControlViewWalker(walker.GetAddressOf());
    if (FAILED(hr) || walker == nullptr) {
        snapshot.error = QStringLiteral("The ControlView walker is unavailable (0x%1).")
                             .arg(static_cast<qulonglong>(hr), 0, 16);
        return snapshot;
    }

    Walker collector(walker.Get(), maxDepth, maxNodes);
    collector.collect(root.Get(), snapshot.roots, 0);
    snapshot.available = true;
    snapshot.elapsedMs = timer.elapsed();
    snapshot.truncated = collector.truncated();
    return snapshot;
}

} // namespace platform
} // namespace bugshot
