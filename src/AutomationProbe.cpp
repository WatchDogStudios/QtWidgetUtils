#include "WidgetInspect/AutomationProbe.h"

#include <QtGlobal>

#ifdef Q_OS_WIN
#    include <UIAutomation.h>
#    include <combaseapi.h>
#    include <windows.h>
#endif

#include <memory>

namespace WidgetInspect {

class AutomationProbe::Impl {
public:
    Impl();
    ~Impl();

    bool captureWindow(WId windowId, AutomationNodePtr& outRoot, int maxDepth, QString& errorString);

private:
#ifdef Q_OS_WIN
    AutomationNodePtr buildTree(IUIAutomationElement* element, int depthRemaining) const;
    QString controlTypeToString(CONTROLTYPEID typeId) const;

    IUIAutomation* m_automation = nullptr;
    bool m_comInitialized = false;
#endif
};

AutomationProbe::AutomationProbe()
    : m_impl(std::make_unique<Impl>())
{
}

AutomationProbe::~AutomationProbe() = default;

bool AutomationProbe::captureWindow(WId windowId, AutomationNodePtr& outRoot, int maxDepth)
{
    m_errorString.clear();
    if (!m_impl) {
        m_errorString = QStringLiteral("Automation backend unavailable");
        return false;
    }
    return m_impl->captureWindow(windowId, outRoot, maxDepth, m_errorString);
}

AutomationProbe::Impl::Impl()
{
#ifdef Q_OS_WIN
    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(init) || init == RPC_E_CHANGED_MODE) {
        m_comInitialized = SUCCEEDED(init);
        if (FAILED(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_automation)))) {
            if (m_comInitialized) {
                CoUninitialize();
                m_comInitialized = false;
            }
            m_automation = nullptr;
        }
    }
#endif
}

AutomationProbe::Impl::~Impl()
{
#ifdef Q_OS_WIN
    if (m_automation) {
        m_automation->Release();
        m_automation = nullptr;
    }
    if (m_comInitialized) {
        CoUninitialize();
        m_comInitialized = false;
    }
#endif
}

bool AutomationProbe::Impl::captureWindow(WId windowId, AutomationNodePtr& outRoot, int maxDepth, QString& errorString)
{
#ifdef Q_OS_WIN
    if (!m_automation) {
        errorString = QStringLiteral("UI Automation subsystem is unavailable");
        return false;
    }

    HWND hwnd = reinterpret_cast<HWND>(windowId);
    IUIAutomationElement* rootElement = nullptr;
    HRESULT hr = m_automation->ElementFromHandle(hwnd, &rootElement);
    if (FAILED(hr) || !rootElement) {
        errorString = QStringLiteral("Unable to bind to target window (hr=0x%1)").arg(QString::number(hr, 16));
        return false;
    }

    AutomationNodePtr rootNode = buildTree(rootElement, maxDepth);
    rootElement->Release();

    if (!rootNode) {
        errorString = QStringLiteral("Failed to read automation tree");
        return false;
    }

    outRoot = std::move(rootNode);
    return true;
#else
    Q_UNUSED(windowId);
    Q_UNUSED(outRoot);
    Q_UNUSED(maxDepth);
    errorString = QStringLiteral("External inspection is only supported on Windows via UI Automation");
    return false;
#endif
}

#ifdef Q_OS_WIN
AutomationNodePtr AutomationProbe::Impl::buildTree(IUIAutomationElement* element, int depthRemaining) const
{
    if (!element || depthRemaining <= 0) {
        return nullptr;
    }

    auto node = std::make_shared<AutomationNode>();

    BSTR nameValue = nullptr;
    if (SUCCEEDED(element->get_CurrentName(&nameValue)) && nameValue) {
        node->name = QString::fromWCharArray(nameValue);
        SysFreeString(nameValue);
    }

    CONTROLTYPEID controlType = 0;
    if (SUCCEEDED(element->get_CurrentControlType(&controlType))) {
        node->role = controlTypeToString(controlType);
    }

    BOOL isEnabled = FALSE;
    if (SUCCEEDED(element->get_CurrentIsEnabled(&isEnabled))) {
        node->enabled = (isEnabled == TRUE);
    }

    BOOL isOffscreen = FALSE;
    if (SUCCEEDED(element->get_CurrentIsOffscreen(&isOffscreen))) {
        node->offscreen = (isOffscreen == TRUE);
    }

    RECT rect { 0, 0, 0, 0 };
    if (SUCCEEDED(element->get_CurrentBoundingRectangle(&rect))) {
        const int width = rect.right - rect.left;
        const int height = rect.bottom - rect.top;
        node->bounds = QRect(rect.left, rect.top, width, height);
    }

    if (depthRemaining <= 1) {
        return node;
    }

    IUIAutomationCondition* trueCondition = nullptr;
    if (FAILED(m_automation->CreateTrueCondition(&trueCondition)) || !trueCondition) {
        return node;
    }

    IUIAutomationElementArray* children = nullptr;
    HRESULT hr = element->FindAll(TreeScope_Children, trueCondition, &children);
    trueCondition->Release();

    if (FAILED(hr) || !children) {
        return node;
    }

    int length = 0;
    children->get_Length(&length);
    for (int i = 0; i < length; ++i) {
        IUIAutomationElement* childElement = nullptr;
        if (SUCCEEDED(children->GetElement(i, &childElement)) && childElement) {
            AutomationNodePtr childNode = buildTree(childElement, depthRemaining - 1);
            childElement->Release();
            if (childNode) {
                node->children.push_back(std::move(childNode));
            }
        }
    }

    children->Release();
    return node;
}

QString AutomationProbe::Impl::controlTypeToString(CONTROLTYPEID typeId) const
{
    switch (typeId) {
    case UIA_ButtonControlTypeId:
        return QStringLiteral("Button");
    case UIA_CheckBoxControlTypeId:
        return QStringLiteral("CheckBox");
    case UIA_ComboBoxControlTypeId:
        return QStringLiteral("ComboBox");
    case UIA_EditControlTypeId:
        return QStringLiteral("LineEdit");
    case UIA_HyperlinkControlTypeId:
        return QStringLiteral("Link");
    case UIA_ListControlTypeId:
        return QStringLiteral("List");
    case UIA_ListItemControlTypeId:
        return QStringLiteral("ListItem");
    case UIA_MenuControlTypeId:
        return QStringLiteral("Menu");
    case UIA_MenuBarControlTypeId:
        return QStringLiteral("MenuBar");
    case UIA_MenuItemControlTypeId:
        return QStringLiteral("MenuItem");
    case UIA_ProgressBarControlTypeId:
        return QStringLiteral("ProgressBar");
    case UIA_RadioButtonControlTypeId:
        return QStringLiteral("RadioButton");
    case UIA_ScrollBarControlTypeId:
        return QStringLiteral("ScrollBar");
    case UIA_SliderControlTypeId:
        return QStringLiteral("Slider");
    case UIA_SpinnerControlTypeId:
        return QStringLiteral("SpinBox");
    case UIA_TabControlTypeId:
        return QStringLiteral("TabWidget");
    case UIA_TabItemControlTypeId:
        return QStringLiteral("Tab");
    case UIA_TextControlTypeId:
        return QStringLiteral("Text");
    case UIA_ToolBarControlTypeId:
        return QStringLiteral("ToolBar");
    case UIA_ToolTipControlTypeId:
        return QStringLiteral("ToolTip");
    case UIA_TreeControlTypeId:
        return QStringLiteral("TreeView");
    case UIA_TreeItemControlTypeId:
        return QStringLiteral("TreeItem");
    case UIA_WindowControlTypeId:
        return QStringLiteral("Window");
    default:
        break;
    }
    return QStringLiteral("ControlType(%1)").arg(typeId);
}
#endif

QVector<QPair<QString, WId>> AutomationProbe::enumerateTopLevelWindows(const QString& titleFilter)
{
#ifdef Q_OS_WIN
    struct EnumPayload {
        QString filter;
        QVector<QPair<QString, WId>> results;
    } payload{ titleFilter.trimmed(), {} };

    auto enumProc = [](HWND hwnd, LPARAM lParam) -> BOOL {
        auto* data = reinterpret_cast<EnumPayload*>(lParam);
        if (!IsWindowVisible(hwnd)) {
            return TRUE;
        }
        if (GetWindow(hwnd, GW_OWNER)) {
            return TRUE;
        }

    wchar_t title[512] = { 0 };
    const int length = GetWindowTextW(hwnd, title, static_cast<int>(sizeof(title) / sizeof(wchar_t)));
        if (length <= 0) {
            return TRUE;
        }

        QString windowTitle = QString::fromWCharArray(title, length);
        if (!data->filter.isEmpty() && !windowTitle.contains(data->filter, Qt::CaseInsensitive)) {
            return TRUE;
        }

        data->results.append(qMakePair(windowTitle, reinterpret_cast<WId>(hwnd)));
        return TRUE;
    };

    EnumWindows(enumProc, reinterpret_cast<LPARAM>(&payload));
    return payload.results;
#else
    Q_UNUSED(titleFilter);
    return {};
#endif
}

} // namespace WidgetInspect
