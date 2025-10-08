#pragma once

#include <QMap>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QWeakPointer>

#include "WidgetInspect/OverlayHighlighter.h"
#include "WidgetInspect/InspectorWindow.h"
#include "WidgetInspect/AutomationProbe.h"

namespace WidgetInspect {

class Inspector : public QObject {
    Q_OBJECT

public:
    explicit Inspector(QObject* parent = nullptr);
    ~Inspector() override;

    void highlightWidget(QWidget* widget);
    void clearHighlight();

    void enableHoverInspection(QWidget* rootWidget, Qt::KeyboardModifier triggerModifier = Qt::ControlModifier);
    void disableHoverInspection(QWidget* rootWidget);

    void showInspectorWindow(QWidget* parent = nullptr);
    void hideInspectorWindow();
    InspectorWindow* inspectorWindow() const { return m_infoWindow; }

    bool inspectExternalWindow(WId windowId);
    QString lastError() const { return m_lastError; }

signals:
    void widgetInspected(const WidgetInfo& info);
    void dynamicWidgetDetected(QWidget* widget);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void attachOverlayTo(QWidget* window);
    void updateOverlayGeometry();
    void handleMouseMove(QWidget* target);
    void installFilterRecursively(QObject* object);
    void removeFilterRecursively(QObject* object);
    InspectorWindow* ensureInfoWindow(QWidget* parent = nullptr);

    Qt::KeyboardModifier m_modifier;
    QPointer<OverlayHighlighter> m_overlay;
    QPointer<QWidget> m_currentWidget;
    QPointer<InspectorWindow> m_infoWindow;
    QSet<QObject*> m_filteredObjects;
    AutomationProbe m_automationProbe;
    QString m_lastError;
};

} // namespace WidgetInspect
