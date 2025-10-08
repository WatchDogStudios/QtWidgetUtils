// Copyright (c) 2025-present Mikael K. Aboagye. All Rights Reserved. Licensed under the MIT license.
#pragma once

#include <QColor>
#include <QPointer>
#include <QWidget>

#include <memory>

#include "WidgetInspect/AutomationProbe.h"
#include "WidgetInspect/WidgetInfoModel.h"

class QComboBox;
class QLabel;
class QPlainTextEdit;
class QTreeWidget;
class QTreeWidgetItem;
class QToolButton;
class QVBoxLayout;

namespace WidgetInspect {

class ExternalOverlay;

class InspectorWindow : public QWidget {
    Q_OBJECT

public:
    enum class Theme {
        Light,
        Dark,
        Enfusion
    };

    enum class NotificationLevel {
        Info,
        Warning,
        Error
    };

    explicit InspectorWindow(QWidget* parent = nullptr);

    void updateInfo(const WidgetInfo& info);
    void clearInfo();

    void setHierarchyRoot(QWidget* rootWidget, QWidget* selectedWidget);
    void showExternalHierarchy(const AutomationNodePtr& rootNode, WId windowId);
    void exitExternalMode();
    void notifyDynamicWidget(QWidget* widget);

    void setTheme(Theme theme);
    Theme theme() const { return m_theme; }

    void showNotification(const QString& message, NotificationLevel level = NotificationLevel::Info);
    void clearNotification();

    void refreshExternalWindowList(WId preferredSelection = 0);

signals:
    void widgetActivated(QWidget* widget);
    void themeChanged(Theme theme);
    void externalWindowRequested(WId windowId);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUi();
    void setupThemeControls(QVBoxLayout* layout);
    void updateSnapshot(const QPixmap& pixmap);
    void updateStyleSheet(const QString& styleSheet);
    void refreshHierarchy(QWidget* preferredSelection = nullptr);
    void populateLocalTree(QWidget* selection, QTreeWidgetItem*& selectedItem);
    QString stylesheetForTheme(Theme theme) const;
    QString loadResourceText(const QString& resourcePath) const;
    void populateExternalTree(QTreeWidgetItem*& selectedItem);
    void handleTreeActivation(QTreeWidgetItem* item);
    void handleTreeSelectionChanged();
    QString statusTextFor(QWidget* widget) const;
    QColor statusColorFor(QWidget* widget) const;
    QString widgetDisplayName(QWidget* widget) const;
    void displayAutomationInfo(const AutomationNode& node, const QString& path);
    void displayLocalInfo(const WidgetInfo& info);
    QString externalStatusText(const AutomationNode& node) const;
    QColor externalStatusColor(const AutomationNode& node) const;
    void applyTheme();
    void updatePaletteForTheme();
    void hideExternalOverlay();
    void showExternalOverlay(const QRect& bounds);
    void handleAttachToSelectedWindow();
    void updateExternalControlsState();

    QLabel* m_nameValue;
    QLabel* m_typeValue;
    QLabel* m_sizeValue;
    QLabel* m_geometryValue;
    QLabel* m_pathValue;
    QLabel* m_snapshotLabel;
    QPlainTextEdit* m_styleEditor;
    QTreeWidget* m_widgetTree;
    QLabel* m_notificationBanner;
    QComboBox* m_themeSelector;
    QToolButton* m_detachExternalButton;
    QComboBox* m_externalWindowCombo;
    QToolButton* m_refreshExternalButton;
    QToolButton* m_attachExternalButton;
    QVector<WId> m_externalWindowHandles;

    QPointer<QWidget> m_hierarchyRoot;
    QPointer<QWidget> m_currentWidget;
    AutomationNodePtr m_externalRoot;
    WId m_externalWindowId = 0;
    bool m_externalMode = false;
    bool m_blockTreeSelection = false;
    Theme m_theme = Theme::Dark;
    NotificationLevel m_currentNotificationLevel = NotificationLevel::Info;
    std::unique_ptr<ExternalOverlay> m_externalOverlay;
};

} // namespace WidgetInspect
