#pragma once

#include <QPair>
#include <QRect>
#include <QString>
#include <QVector>
#include <QtGui/qwindowdefs.h>
#include <memory>

#include <QtGlobal>

namespace WidgetInspect {

struct AutomationNode {
    QString name;
    QString role;
    QRect bounds;
    bool enabled = false;
    bool offscreen = false;
    QVector<std::shared_ptr<AutomationNode>> children;
};

using AutomationNodePtr = std::shared_ptr<AutomationNode>;

class AutomationProbe {
public:
    AutomationProbe();
    ~AutomationProbe();

    bool captureWindow(WId windowId, AutomationNodePtr& outRoot, int maxDepth = 6);
    QString errorString() const { return m_errorString; }

    static QVector<QPair<QString, WId>> enumerateTopLevelWindows(const QString& titleFilter = QString());

private:
    QString m_errorString;
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace WidgetInspect
