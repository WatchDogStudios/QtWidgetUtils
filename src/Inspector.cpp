// Copyright (c) 2025-present Mikael K. Aboagye. All Rights Reserved. Licensed under the MIT license.
#include "WidgetInspect/Inspector.h"

#include "WidgetInspect/WidgetInfoModel.h"
#include "WidgetInspect/AutomationProbe.h"

#include <QApplication>
#include <QChildEvent>
#include <QCursor>
#include <QEvent>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QWidget>
#include <utility>

namespace WidgetInspect {

Inspector::Inspector(QObject* parent)
    : QObject(parent)
    , m_modifier(Qt::ControlModifier)
{
}

Inspector::~Inspector()
{
    for (QObject* object : std::as_const(m_filteredObjects)) {
        if (object) {
            object->removeEventFilter(this);
        }
    }
    if (m_infoWindow) {
        delete m_infoWindow;
    }
}

void Inspector::highlightWidget(QWidget* widget)
{
    if (!widget) {
        clearHighlight();
        return;
    }

    QWidget* window = widget->window();
    if (!window) {
        return;
    }

    attachOverlayTo(window);

    if (!m_overlay) {
        return;
    }

    WidgetInfo info = WidgetInfoModel::collect(widget);

    const QPoint topLeft = widget->mapTo(window, QPoint(0, 0));
    QRect relativeRect(topLeft, widget->size());

    m_overlay->setWidgetInfo(info);
    m_overlay->setTargetRect(relativeRect);
    m_overlay->showOverlay();

    m_currentWidget = widget;

    if (auto* infoWindow = ensureInfoWindow(widget->window())) {
        infoWindow->setHierarchyRoot(widget->window(), widget);
        infoWindow->updateInfo(info);
        if (!infoWindow->isVisible()) {
            infoWindow->show();
        }
        infoWindow->raise();
        infoWindow->activateWindow();
    }
    emit widgetInspected(info);
}

void Inspector::clearHighlight()
{
    if (m_overlay) {
        m_overlay->hideOverlay();
    }
    m_currentWidget.clear();
    if (m_infoWindow) {
        m_infoWindow->clearInfo();
    }
}

void Inspector::enableHoverInspection(QWidget* rootWidget, Qt::KeyboardModifier triggerModifier)
{
    if (!rootWidget) {
        return;
    }

    m_modifier = triggerModifier;
    installFilterRecursively(rootWidget);
}

void Inspector::disableHoverInspection(QWidget* rootWidget)
{
    if (!rootWidget) {
        return;
    }

    removeFilterRecursively(rootWidget);
}

void Inspector::showInspectorWindow(QWidget* parent)
{
    if (auto* window = ensureInfoWindow(parent)) {
        window->show();
        window->raise();
        window->activateWindow();
    }
}

void Inspector::hideInspectorWindow()
{
    if (m_infoWindow) {
        m_infoWindow->hide();
    }
}

bool Inspector::inspectExternalWindow(WId windowId)
{
    m_lastError.clear();

    clearHighlight();

    AutomationNodePtr rootNode;
    if (!m_automationProbe.captureWindow(windowId, rootNode)) {
        m_lastError = m_automationProbe.errorString();
        return false;
    }

    if (!rootNode) {
        m_lastError = QStringLiteral("Automation tree was empty");
        return false;
    }

    if (auto* window = ensureInfoWindow(nullptr)) {
        window->showExternalHierarchy(rootNode, windowId);
        if (!window->isVisible()) {
            window->show();
        }
        window->raise();
        window->activateWindow();
    }

    return true;
}

bool Inspector::eventFilter(QObject* watched, QEvent* event)
{
    if (!watched) {
        return QObject::eventFilter(watched, event);
    }

    switch (event->type()) {
    case QEvent::ChildAdded: {
        if (auto* childEvent = static_cast<QChildEvent*>(event)) {
            QObject* child = childEvent->child();
            installFilterRecursively(child);
            if (auto* childWidget = qobject_cast<QWidget*>(child)) {
                if (childWidget != m_overlay && childWidget != m_infoWindow) {
                    emit dynamicWidgetDetected(childWidget);
                }
            }
        }
        break;
    }
    case QEvent::ChildRemoved: {
        if (auto* childEvent = static_cast<QChildEvent*>(event)) {
            removeFilterRecursively(childEvent->child());
        }
        break;
    }
    case QEvent::Destroy:
        m_filteredObjects.remove(watched);
        break;
    case QEvent::MouseMove:
    case QEvent::HoverMove:
    case QEvent::Enter:
    case QEvent::Leave:
    case QEvent::Move:
    case QEvent::Resize:
        break;
    default:
        return QObject::eventFilter(watched, event);
    }

    if (event->type() == QEvent::Move || event->type() == QEvent::Resize) {
        if (auto* current = m_currentWidget.data()) {
            if (watched == current || watched == current->window()) {
                updateOverlayGeometry();
            }
        }
        return QObject::eventFilter(watched, event);
    }

    if (!QApplication::keyboardModifiers().testFlag(m_modifier)) {
        if (event->type() == QEvent::Leave) {
            clearHighlight();
        }
        return QObject::eventFilter(watched, event);
    }

    QWidget* widget = qobject_cast<QWidget*>(watched);
    if (!widget) {
        return QObject::eventFilter(watched, event);
    }

    QPoint globalPos;
    if (auto* mouseEvent = dynamic_cast<QMouseEvent*>(event)) {
        globalPos = mouseEvent->globalPosition().toPoint();
    } else if (auto* hoverEvent = dynamic_cast<QHoverEvent*>(event)) {
        globalPos = widget->mapToGlobal(hoverEvent->position().toPoint());
    } else if (event->type() == QEvent::Enter) {
        globalPos = QCursor::pos();
    }

    QWidget* target = QApplication::widgetAt(globalPos);
    if (target && target != m_overlay) {
        handleMouseMove(target);
    }

    return QObject::eventFilter(watched, event);
}

void Inspector::attachOverlayTo(QWidget* window)
{
    if (!window) {
        return;
    }

    if (!m_overlay) {
        m_overlay = new OverlayHighlighter(window);
        window->installEventFilter(this);
        m_filteredObjects.insert(window);
    }

    if (m_overlay->parentWidget() != window) {
        m_overlay->setParent(window);
        window->installEventFilter(this);
        m_filteredObjects.insert(window);
    }

    m_overlay->resize(window->size());
    m_overlay->move(0, 0);
    m_overlay->raise();

    if (m_infoWindow) {
    const auto scheme = m_infoWindow->theme() == InspectorWindow::Theme::Light ? OverlayHighlighter::ColorScheme::Light : OverlayHighlighter::ColorScheme::Dark;
        m_overlay->setColorScheme(scheme);
    }
}

void Inspector::updateOverlayGeometry()
{
    if (!m_overlay || !m_currentWidget) {
        return;
    }
    QWidget* window = m_currentWidget->window();
    if (!window) {
        return;
    }

    attachOverlayTo(window);
    const QPoint topLeft = m_currentWidget->mapTo(window, QPoint(0, 0));
    m_overlay->setTargetRect(QRect(topLeft, m_currentWidget->size()));
    m_overlay->setWidgetInfo(WidgetInfoModel::collect(m_currentWidget));
    if (!m_overlay->isActive()) {
        m_overlay->showOverlay();
    }
}

void Inspector::handleMouseMove(QWidget* target)
{
    if (!target) {
        return;
    }
    if (target == m_currentWidget) {
        return;
    }
    highlightWidget(target);
}

void Inspector::installFilterRecursively(QObject* object)
{
    if (!object || m_filteredObjects.contains(object)) {
        return;
    }

    object->installEventFilter(this);
    m_filteredObjects.insert(object);

    const QObjectList children = object->children();
    for (QObject* child : children) {
        installFilterRecursively(child);
    }
}

void Inspector::removeFilterRecursively(QObject* object)
{
    if (!object) {
        return;
    }

    if (m_filteredObjects.contains(object)) {
        object->removeEventFilter(this);
        m_filteredObjects.remove(object);
    }

    const QObjectList children = object->children();
    for (QObject* child : children) {
        removeFilterRecursively(child);
    }
}

InspectorWindow* Inspector::ensureInfoWindow(QWidget* parent)
{
    if (!m_infoWindow) {
        m_infoWindow = new InspectorWindow();
        QObject::connect(m_infoWindow, &InspectorWindow::widgetActivated, this, [this](QWidget* widget) {
            if (widget) {
                highlightWidget(widget);
            }
        }, Qt::UniqueConnection);
        QObject::connect(this, &Inspector::dynamicWidgetDetected, m_infoWindow, &InspectorWindow::notifyDynamicWidget, Qt::UniqueConnection);
        QObject::connect(m_infoWindow, &InspectorWindow::themeChanged, this, [this](InspectorWindow::Theme theme) {
            if (m_overlay) {
                const auto scheme = theme == InspectorWindow::Theme::Light ? OverlayHighlighter::ColorScheme::Light : OverlayHighlighter::ColorScheme::Dark;
                m_overlay->setColorScheme(scheme);
                m_overlay->update();
            }
        }, Qt::UniqueConnection);

        QObject::connect(m_infoWindow, &InspectorWindow::externalWindowRequested, this, [this](WId windowId) {
            if (!inspectExternalWindow(windowId)) {
                if (m_infoWindow) {
                    m_infoWindow->showNotification(tr("Failed to inspect external window: %1").arg(m_lastError), InspectorWindow::NotificationLevel::Error);
                }
            } else if (m_infoWindow) {
                m_infoWindow->clearNotification();
            }
        }, Qt::UniqueConnection);

        if (m_overlay) {
            const auto scheme = m_infoWindow->theme() == InspectorWindow::Theme::Light ? OverlayHighlighter::ColorScheme::Light : OverlayHighlighter::ColorScheme::Dark;
            m_overlay->setColorScheme(scheme);
        }
    }

    if (parent) {
        QObject::connect(parent, &QObject::destroyed, m_infoWindow, &QWidget::close, Qt::UniqueConnection);
    }

    return m_infoWindow;
}

} // namespace WidgetInspect
