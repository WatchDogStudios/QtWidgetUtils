#include "WidgetInspect/InspectorWindow.h"

#include "WidgetInspect/AutomationProbe.h"
#include "WidgetInspect/ExternalOverlay.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QCloseEvent>
#include <QColor>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>
#include <QFile>
#include <QSet>
#include <QStringList>
#include <QSizePolicy>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWindow>
#include <QVariant>

#include <functional>
#include <algorithm>

namespace WidgetInspect {

namespace {
QString formattedSize(const QSize& size)
{
	return QString::fromLatin1("%1 by %2").arg(size.width()).arg(size.height());
}

QString formattedGeometry(const QRect& rect)
{
	return QString::fromLatin1("(%1, %2) %3 by %4")
		.arg(rect.x())
		.arg(rect.y())
		.arg(rect.width())
		.arg(rect.height());
}

class LocalWidgetTreeItem : public QTreeWidgetItem {
public:
	explicit LocalWidgetTreeItem(QWidget* widget)
		: QTreeWidgetItem()
		, trackedWidget(widget)
	{
	}

	QPointer<QWidget> trackedWidget;
};

class ExternalTreeItem : public QTreeWidgetItem {
public:
	explicit ExternalTreeItem(const AutomationNodePtr& nodePtr)
		: QTreeWidgetItem()
		, node(nodePtr)
	{
	}

	AutomationNodePtr node;
};

const QString& darkThemeStylesheet()
{
	static const QString qss = QStringLiteral(
		"WidgetInspect--InspectorWindow { background-color: #15151a; color: #f2f2f5; }\n"
		"WidgetInspect--InspectorWindow QLabel { color: #f2f2f5; }\n"
		"WidgetInspect--InspectorWindow QCheckBox { color: #f2f2f5; }\n"
		"WidgetInspect--InspectorWindow QTreeWidget { background: #1d1d24; alternate-background-color: #23232c; color: #f0f0f5; border: 1px solid #2f2f38; }\n"
		"WidgetInspect--InspectorWindow QTreeWidget::item:selected { background: #2f4f6f; color: #ffffff; }\n"
		"WidgetInspect--InspectorWindow QTreeWidget::item:hover { background: #28384f; }\n"
		"WidgetInspect--InspectorWindow QPlainTextEdit { background: #18181f; color: #f5f5f8; border: 1px solid #303038; }\n"
		"WidgetInspect--InspectorWindow QToolButton { background: #272730; color: #f5f5f8; border: 1px solid #35353f; padding: 4px 10px; border-radius: 4px; }\n"
		"WidgetInspect--InspectorWindow QToolButton:disabled { color: #888892; border-color: #2b2b33; }\n"
		"WidgetInspect--InspectorWindow QToolButton:hover:!disabled { background: #30303a; }\n"
		"WidgetInspect--InspectorWindow QComboBox { background: #20202a; color: #f5f5f8; border: 1px solid #34343d; padding: 4px 6px; border-radius: 4px; }\n"
		"WidgetInspect--InspectorWindow QComboBox:disabled { color: #7a7a84; }\n"
		"WidgetInspect--InspectorWindow QComboBox::drop-down { width: 22px; border-left: 1px solid #34343d; }\n"
		"WidgetInspect--InspectorWindow QComboBox QAbstractItemView { background: #1e1e28; color: #f5f5f8; selection-background-color: #2f4f6f; selection-color: #ffffff; }\n"
		"WidgetInspect--InspectorWindow QLabel#SnapshotLabel { background: #0f0f16; border: 1px solid #2f2f36; color: #f5f5f8; }\n"
		"WidgetInspect--InspectorWindow QLabel#NotificationBanner { border-radius: 6px; padding: 6px; font-weight: 500; }\n"
		"WidgetInspect--InspectorWindow QLabel#HierarchyTitle, WidgetInspect--InspectorWindow QLabel#DetailsTitle, WidgetInspect--InspectorWindow QLabel#SnapshotTitle, WidgetInspect--InspectorWindow QLabel#StyleTitle { font-weight: 600; }\n"
	);
	return qss;
}

const QString& lightThemeStylesheet()
{
	static const QString qss = QStringLiteral(
		"WidgetInspect--InspectorWindow { background-color: #f5f7fb; color: #1a1a20; }\n"
		"WidgetInspect--InspectorWindow QLabel { color: #1a1a20; }\n"
		"WidgetInspect--InspectorWindow QCheckBox { color: #1a1a20; }\n"
		"WidgetInspect--InspectorWindow QTreeWidget { background: #ffffff; alternate-background-color: #f0f3f9; color: #1a1a20; border: 1px solid #d0d4dc; }\n"
		"WidgetInspect--InspectorWindow QTreeWidget::item:selected { background: #cfe0ff; color: #11233b; }\n"
		"WidgetInspect--InspectorWindow QTreeWidget::item:hover { background: #e4ecfb; }\n"
		"WidgetInspect--InspectorWindow QPlainTextEdit { background: #ffffff; color: #1a1a20; border: 1px solid #d0d4dc; }\n"
		"WidgetInspect--InspectorWindow QToolButton { background: #e7ebf3; color: #1a1a20; border: 1px solid #ccd2dc; padding: 4px 10px; border-radius: 4px; }\n"
		"WidgetInspect--InspectorWindow QToolButton:disabled { color: #9aa0ad; border-color: #d8dde6; }\n"
		"WidgetInspect--InspectorWindow QToolButton:hover:!disabled { background: #dfe5f0; }\n"
		"WidgetInspect--InspectorWindow QComboBox { background: #ffffff; color: #1a1a20; border: 1px solid #ccd2dc; padding: 4px 6px; border-radius: 4px; }\n"
		"WidgetInspect--InspectorWindow QComboBox:disabled { color: #a6aab5; }\n"
		"WidgetInspect--InspectorWindow QComboBox::drop-down { width: 22px; border-left: 1px solid #ccd2dc; }\n"
		"WidgetInspect--InspectorWindow QComboBox QAbstractItemView { background: #ffffff; color: #1a1a20; selection-background-color: #cfe0ff; selection-color: #11233b; }\n"
		"WidgetInspect--InspectorWindow QLabel#SnapshotLabel { background: #f9fbff; border: 1px solid #d0d4dc; color: #1a1a20; }\n"
		"WidgetInspect--InspectorWindow QLabel#NotificationBanner { border-radius: 6px; padding: 6px; font-weight: 500; }\n"
		"WidgetInspect--InspectorWindow QLabel#HierarchyTitle, WidgetInspect--InspectorWindow QLabel#DetailsTitle, WidgetInspect--InspectorWindow QLabel#SnapshotTitle, WidgetInspect--InspectorWindow QLabel#StyleTitle { font-weight: 600; }\n"
	);
	return qss;
}
} // namespace

InspectorWindow::InspectorWindow(QWidget* parent)
	: QWidget(parent)
	, m_nameValue(nullptr)
	, m_typeValue(nullptr)
	, m_sizeValue(nullptr)
	, m_geometryValue(nullptr)
	, m_pathValue(nullptr)
	, m_snapshotLabel(nullptr)
	, m_styleEditor(nullptr)
	, m_widgetTree(nullptr)
	, m_notificationBanner(nullptr)
	, m_themeSelector(nullptr)
	, m_detachExternalButton(nullptr)
	, m_externalWindowCombo(nullptr)
	, m_refreshExternalButton(nullptr)
	, m_attachExternalButton(nullptr)
{
	setWindowTitle(QStringLiteral("WidgetInspect Details"));
	setWindowFlag(Qt::Window);
	setObjectName(QStringLiteral("WidgetInspect--InspectorWindow"));
	resize(420, 560);
	setupUi();
	applyTheme();
}

void InspectorWindow::updateInfo(const WidgetInfo& info)
{
	displayLocalInfo(info);
	m_externalMode = false;
	updateExternalControlsState();
}

void InspectorWindow::displayLocalInfo(const WidgetInfo& info)
{
	if (m_nameValue) {
		m_nameValue->setText(info.name.isEmpty() ? tr("<unnamed>") : info.name);
	}
	if (m_typeValue) {
		m_typeValue->setText(info.typeName);
	}
	if (m_sizeValue) {
		m_sizeValue->setText(formattedSize(info.size));
	}
	if (m_geometryValue) {
		m_geometryValue->setText(formattedGeometry(info.globalGeometry));
	}
	if (m_pathValue) {
		m_pathValue->setText(info.path);
	}
	updateSnapshot(info.snapshot);
	updateStyleSheet(info.styleSheet);
	hideExternalOverlay();
}

void InspectorWindow::displayAutomationInfo(const AutomationNode& node, const QString& path)
{
	if (m_nameValue) {
		const QString displayName = node.name.isEmpty() ? node.role : node.name;
		m_nameValue->setText(displayName.isEmpty() ? tr("<unnamed>") : displayName);
	}
	if (m_typeValue) {
		m_typeValue->setText(node.role);
	}
	if (m_sizeValue) {
		m_sizeValue->setText(formattedSize(node.bounds.size()));
	}
	if (m_geometryValue) {
		m_geometryValue->setText(formattedGeometry(node.bounds));
	}
	if (m_pathValue) {
		m_pathValue->setText(path);
	}

	m_snapshotLabel->setPixmap(QPixmap());
	m_snapshotLabel->setText(tr("External preview unavailable"));

	if (m_styleEditor) {
		m_styleEditor->setPlainText(QString());
		m_styleEditor->setPlaceholderText(tr("External style information unavailable"));
	}

	showExternalOverlay(node.bounds);
}

void InspectorWindow::clearInfo()
{
	m_currentWidget.clear();
	if (m_nameValue) {
		m_nameValue->clear();
	}
	if (m_typeValue) {
		m_typeValue->clear();
	}
	if (m_sizeValue) {
		m_sizeValue->clear();
	}
	if (m_geometryValue) {
		m_geometryValue->clear();
	}
	if (m_pathValue) {
		m_pathValue->clear();
	}
	updateSnapshot(QPixmap());
	updateStyleSheet(QString());
	hideExternalOverlay();
	clearNotification();
}

void InspectorWindow::setHierarchyRoot(QWidget* rootWidget, QWidget* selectedWidget)
{
	m_externalMode = false;
	m_externalRoot.reset();
	m_externalWindowId = 0;
	if (m_detachExternalButton) {
		m_detachExternalButton->setVisible(false);
	}

	m_hierarchyRoot = rootWidget;
	m_currentWidget = selectedWidget;
	refreshHierarchy(selectedWidget);
	if (!m_externalMode) {
		refreshExternalWindowList();
	}
	updateExternalControlsState();
}

void InspectorWindow::showExternalHierarchy(const AutomationNodePtr& rootNode, WId windowId)
{
	m_externalMode = (rootNode != nullptr);
	m_externalRoot = rootNode;
	m_externalWindowId = windowId;
	if (m_detachExternalButton) {
		m_detachExternalButton->setVisible(m_externalMode);
	}
	refreshExternalWindowList(windowId);
	refreshHierarchy();
	updateExternalControlsState();
}

void InspectorWindow::exitExternalMode()
{
	if (!m_externalMode) {
		return;
	}
	m_externalMode = false;
	m_externalRoot.reset();
	m_externalWindowId = 0;
	if (m_detachExternalButton) {
		m_detachExternalButton->setVisible(false);
	}
	hideExternalOverlay();
	refreshHierarchy();
	refreshExternalWindowList();
	updateExternalControlsState();
}

void InspectorWindow::notifyDynamicWidget(QWidget* widget)
{
	if (m_externalMode || !widget || !m_notificationBanner) {
		return;
	}

	const bool hidden = !widget->isVisible();

	if (m_hierarchyRoot && widget->window() == m_hierarchyRoot) {
		refreshHierarchy(m_currentWidget.data());
	}

	if (!hidden) {
		return;
	}

	QString message = tr("New widget detected: %1 (not yet visible)").arg(widgetDisplayName(widget));
	showNotification(message, NotificationLevel::Warning);

	QTimer::singleShot(6000, this, [self = QPointer<InspectorWindow>(this)]() {
		if (self) {
			self->clearNotification();
		}
	});
}

void InspectorWindow::setTheme(Theme theme)
{
	if (m_theme == theme) {
		return;
	}
	m_theme = theme;
	if (m_themeSelector) {
		const int targetIndex = m_themeSelector->findData(static_cast<int>(theme));
		if (targetIndex >= 0 && targetIndex != m_themeSelector->currentIndex()) {
			QSignalBlocker blocker(m_themeSelector);
			m_themeSelector->setCurrentIndex(targetIndex);
		}
	}
	applyTheme();
	emit themeChanged(theme);
}

void InspectorWindow::closeEvent(QCloseEvent* event)
{
	hideExternalOverlay();
	QWidget::closeEvent(event);
}

void InspectorWindow::setupUi()
{
	auto* mainLayout = new QVBoxLayout(this);
	mainLayout->setContentsMargins(12, 12, 12, 12);
	mainLayout->setSpacing(10);

	setupThemeControls(mainLayout);

	m_notificationBanner = new QLabel(this);
	m_notificationBanner->setObjectName(QStringLiteral("NotificationBanner"));
	m_notificationBanner->setVisible(false);
	m_notificationBanner->setWordWrap(true);
	m_notificationBanner->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	mainLayout->addWidget(m_notificationBanner);

	auto* hierarchyTitle = new QLabel(tr("Widget Hierarchy"), this);
	hierarchyTitle->setObjectName(QStringLiteral("HierarchyTitle"));
	mainLayout->addWidget(hierarchyTitle);

	m_widgetTree = new QTreeWidget(this);
	m_widgetTree->setColumnCount(4);
	m_widgetTree->setHeaderLabels(QStringList{ tr("Widget"), tr("Type"), tr("State"), tr("Size") });
	m_widgetTree->setUniformRowHeights(true);
	m_widgetTree->setAlternatingRowColors(true);
	m_widgetTree->setSelectionMode(QAbstractItemView::SingleSelection);
	m_widgetTree->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_widgetTree->setExpandsOnDoubleClick(true);
	m_widgetTree->setRootIsDecorated(true);
	m_widgetTree->header()->setStretchLastSection(false);
	m_widgetTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
	m_widgetTree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
	m_widgetTree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
	m_widgetTree->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
	mainLayout->addWidget(m_widgetTree, 1);

	auto* detailsTitle = new QLabel(tr("Widget Details"), this);
	detailsTitle->setObjectName(QStringLiteral("DetailsTitle"));
	mainLayout->addWidget(detailsTitle);

	auto* detailContainer = new QWidget(this);
	auto* detailLayout = new QVBoxLayout(detailContainer);
	detailLayout->setContentsMargins(0, 0, 0, 0);
	detailLayout->setSpacing(8);

	auto* formLayout = new QFormLayout();
	formLayout->setLabelAlignment(Qt::AlignTop | Qt::AlignLeft);

	m_nameValue = new QLabel(this);
	m_nameValue->setTextInteractionFlags(Qt::TextSelectableByMouse);
	formLayout->addRow(tr("Name:"), m_nameValue);

	m_typeValue = new QLabel(this);
	m_typeValue->setTextInteractionFlags(Qt::TextSelectableByMouse);
	formLayout->addRow(tr("Type:"), m_typeValue);

	m_sizeValue = new QLabel(this);
	m_sizeValue->setTextInteractionFlags(Qt::TextSelectableByMouse);
	formLayout->addRow(tr("Size:"), m_sizeValue);

	m_geometryValue = new QLabel(this);
	m_geometryValue->setTextInteractionFlags(Qt::TextSelectableByMouse);
	formLayout->addRow(tr("Global geometry:"), m_geometryValue);

	m_pathValue = new QLabel(this);
	m_pathValue->setTextInteractionFlags(Qt::TextSelectableByMouse);
	m_pathValue->setWordWrap(true);
	formLayout->addRow(tr("Widget path:"), m_pathValue);

	detailLayout->addLayout(formLayout);

	auto* snapshotTitle = new QLabel(tr("Snapshot"), this);
	snapshotTitle->setObjectName(QStringLiteral("SnapshotTitle"));
	detailLayout->addWidget(snapshotTitle);

	m_snapshotLabel = new QLabel(this);
	m_snapshotLabel->setObjectName(QStringLiteral("SnapshotLabel"));
	m_snapshotLabel->setAlignment(Qt::AlignCenter);
	m_snapshotLabel->setMinimumSize(QSize(240, 180));
	m_snapshotLabel->setFrameShape(QFrame::StyledPanel);
	m_snapshotLabel->setFrameShadow(QFrame::Sunken);
	m_snapshotLabel->setWordWrap(true);
	detailLayout->addWidget(m_snapshotLabel);

	auto* styleTitle = new QLabel(tr("Style Sheet"), this);
	styleTitle->setObjectName(QStringLiteral("StyleTitle"));
	detailLayout->addWidget(styleTitle);

	m_styleEditor = new QPlainTextEdit(this);
	m_styleEditor->setReadOnly(true);
	m_styleEditor->setPlaceholderText(tr("<none>"));
	m_styleEditor->setMinimumHeight(140);
	m_styleEditor->setFont(QFont(QStringLiteral("Consolas"), 9));
	detailLayout->addWidget(m_styleEditor);

	detailLayout->addStretch(1);
	mainLayout->addWidget(detailContainer);

	connect(m_widgetTree, &QTreeWidget::itemSelectionChanged, this, &InspectorWindow::handleTreeSelectionChanged);
	connect(m_widgetTree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item, int) {
		handleTreeActivation(item);
	});
	connect(m_widgetTree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int) {
		handleTreeActivation(item);
	});
}

void InspectorWindow::setupThemeControls(QVBoxLayout* layout)
{
	auto* themeRow = new QHBoxLayout();
	themeRow->setContentsMargins(0, 0, 0, 0);
	themeRow->setSpacing(6);

	auto* themeLabel = new QLabel(tr("Theme"), this);
	themeLabel->setObjectName(QStringLiteral("ThemeLabel"));
	themeRow->addWidget(themeLabel);

	m_themeSelector = new QComboBox(this);
	m_themeSelector->setToolTip(tr("Choose the inspector color scheme"));
	m_themeSelector->addItem(tr("Light"), static_cast<int>(Theme::Light));
	m_themeSelector->addItem(tr("Dark"), static_cast<int>(Theme::Dark));
	m_themeSelector->addItem(tr("Enfusion"), static_cast<int>(Theme::Enfusion));

	const int initialIndex = m_themeSelector->findData(static_cast<int>(m_theme));
	if (initialIndex >= 0) {
		m_themeSelector->setCurrentIndex(initialIndex);
	}
	themeRow->addWidget(m_themeSelector);

	m_detachExternalButton = new QToolButton(this);
	m_detachExternalButton->setText(tr("Return to local"));
	m_detachExternalButton->setToolTip(tr("Switch back to the in-process widget inspector"));
	m_detachExternalButton->setVisible(false);
	themeRow->addWidget(m_detachExternalButton);

	themeRow->addStretch(1);
	layout->addLayout(themeRow);

	auto* externalRow = new QHBoxLayout();
	externalRow->setContentsMargins(0, 0, 0, 0);
	externalRow->setSpacing(6);

	m_externalWindowCombo = new QComboBox(this);
	m_externalWindowCombo->setEditable(true);
	m_externalWindowCombo->lineEdit()->setReadOnly(true);
	m_externalWindowCombo->lineEdit()->setAlignment(Qt::AlignLeft);
	m_externalWindowCombo->lineEdit()->setPlaceholderText(tr("Select an external Qt application"));
	m_externalWindowCombo->setInsertPolicy(QComboBox::NoInsert);
	m_externalWindowCombo->setSizeAdjustPolicy(QComboBox::AdjustToContentsOnFirstShow);
	m_externalWindowCombo->setMinimumWidth(220);
	m_externalWindowCombo->setToolTip(tr("Choose an active Qt application to inspect"));
	externalRow->addWidget(m_externalWindowCombo, 1);

	m_refreshExternalButton = new QToolButton(this);
	m_refreshExternalButton->setText(tr("Refresh"));
	m_refreshExternalButton->setToolTip(tr("Refresh the list of active Qt windows"));
	externalRow->addWidget(m_refreshExternalButton);

	m_attachExternalButton = new QToolButton(this);
	m_attachExternalButton->setText(tr("Inspect"));
	m_attachExternalButton->setToolTip(tr("Attach to the selected external application"));
	externalRow->addWidget(m_attachExternalButton);

	layout->addLayout(externalRow);

	connect(m_themeSelector, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
		if (index < 0) {
			return;
		}
		const QVariant data = m_themeSelector->itemData(index);
		if (!data.isValid()) {
			return;
		}
		setTheme(static_cast<Theme>(data.toInt()));
	});
	connect(m_detachExternalButton, &QToolButton::clicked, this, [this]() {
		exitExternalMode();
	});
	connect(m_externalWindowCombo, &QComboBox::currentIndexChanged, this, [this](int) {
		updateExternalControlsState();
	});
	connect(m_refreshExternalButton, &QToolButton::clicked, this, [this]() {
		refreshExternalWindowList(m_externalWindowId);
	});
	connect(m_attachExternalButton, &QToolButton::clicked, this, [this]() {
		handleAttachToSelectedWindow();
	});

	refreshExternalWindowList();
}

void InspectorWindow::updateSnapshot(const QPixmap& pixmap)
{
	if (!m_snapshotLabel) {
		return;
	}

	if (pixmap.isNull()) {
		m_snapshotLabel->setPixmap(QPixmap());
		m_snapshotLabel->setText(tr("No snapshot"));
		return;
	}

	m_snapshotLabel->setText(QString());
	QSize targetSize = m_snapshotLabel->contentsRect().size();
	targetSize -= QSize(8, 8);
	if (targetSize.width() <= 0 || targetSize.height() <= 0) {
		targetSize = QSize(240, 180);
	}
	const QPixmap scaled = pixmap.scaled(targetSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
	m_snapshotLabel->setPixmap(scaled);
}

void InspectorWindow::updateStyleSheet(const QString& styleSheet)
{
	if (!m_styleEditor) {
		return;
	}

	if (styleSheet.isEmpty()) {
		m_styleEditor->setPlainText(QString());
		m_styleEditor->setPlaceholderText(tr("<none>"));
		return;
	}

	m_styleEditor->setPlainText(styleSheet);
}

void InspectorWindow::showNotification(const QString& message, NotificationLevel level)
{
	if (!m_notificationBanner) {
		return;
	}

	m_currentNotificationLevel = level;
	QString background;
	QString border;
	switch (level) {
	case NotificationLevel::Error:
		background = (m_theme == Theme::Dark) ? QStringLiteral("rgba(220, 53, 69, 0.22)") : QStringLiteral("rgba(220, 53, 69, 0.15)");
		border = QStringLiteral("#c4183c");
		break;
	case NotificationLevel::Warning:
		background = (m_theme == Theme::Dark) ? QStringLiteral("rgba(255, 193, 7, 0.22)") : QStringLiteral("rgba(255, 193, 7, 0.2)");
		border = QStringLiteral("#b88600");
		break;
	case NotificationLevel::Info:
	default:
		background = (m_theme == Theme::Dark) ? QStringLiteral("rgba(56, 132, 255, 0.22)") : QStringLiteral("rgba(56, 132, 255, 0.16)");
		border = QStringLiteral("#3a74d2");
		break;
	}

	m_notificationBanner->setText(message);
	m_notificationBanner->setVisible(true);
	m_notificationBanner->setStyleSheet(QStringLiteral(
		"border-radius: 6px;"
		"padding: 6px;"
		"font-weight: 500;"
		"background-color: %1;"
		"border: 1px solid %2;").arg(background, border));
}

void InspectorWindow::clearNotification()
{
	if (!m_notificationBanner) {
		return;
	}
	m_notificationBanner->clear();
	m_notificationBanner->setVisible(false);
	m_currentNotificationLevel = NotificationLevel::Info;
}

void InspectorWindow::refreshExternalWindowList(WId preferredSelection)
{
	if (!m_externalWindowCombo) {
		return;
	}

	auto windows = AutomationProbe::enumerateTopLevelWindows();
	std::sort(windows.begin(), windows.end(), [](const QPair<QString, WId>& a, const QPair<QString, WId>& b) {
		return QString::localeAwareCompare(a.first, b.first) < 0;
	});
	QSet<WId> localWindows;
	const auto topLevels = QApplication::topLevelWidgets();
	for (QWidget* widget : topLevels) {
		if (!widget) {
			continue;
		}
		localWindows.insert(widget->winId());
	}

	m_externalWindowCombo->blockSignals(true);
	m_externalWindowCombo->clear();
	m_externalWindowHandles.clear();

	for (const auto& pair : windows) {
		const WId windowId = pair.second;
		if (localWindows.contains(windowId)) {
			continue;
		}
		m_externalWindowHandles.push_back(windowId);
		m_externalWindowCombo->addItem(pair.first);
	}

	if (m_externalWindowHandles.isEmpty()) {
		m_externalWindowCombo->setEnabled(false);
		if (auto* lineEdit = m_externalWindowCombo->lineEdit()) {
			lineEdit->clear();
			lineEdit->setPlaceholderText(tr("No eligible Qt windows detected"));
		}
	} else {
		m_externalWindowCombo->setEnabled(true);
		int targetIndex = -1;
		if (preferredSelection != 0) {
			targetIndex = m_externalWindowHandles.indexOf(preferredSelection);
		}
		if (targetIndex < 0) {
			targetIndex = 0;
		}
		m_externalWindowCombo->setCurrentIndex(targetIndex);
		if (auto* lineEdit = m_externalWindowCombo->lineEdit()) {
			lineEdit->setText(m_externalWindowCombo->currentText());
			lineEdit->setPlaceholderText(tr("Select an external Qt application"));
		}
	}

	m_externalWindowCombo->blockSignals(false);
	updateExternalControlsState();
}

void InspectorWindow::handleAttachToSelectedWindow()
{
	if (!m_externalWindowCombo) {
		return;
	}
	const int index = m_externalWindowCombo->currentIndex();
	if (index < 0 || index >= m_externalWindowHandles.size()) {
		showNotification(tr("Please choose an external window before inspecting."), NotificationLevel::Info);
		return;
	}

	clearNotification();
	emit externalWindowRequested(m_externalWindowHandles.at(index));
}

void InspectorWindow::updateExternalControlsState()
{
	const bool hasSelection = m_externalWindowCombo && m_externalWindowCombo->isEnabled() && m_externalWindowCombo->currentIndex() >= 0 && m_externalWindowCombo->currentIndex() < m_externalWindowHandles.size();
	if (m_attachExternalButton) {
		m_attachExternalButton->setEnabled(hasSelection);
	}
	if (m_refreshExternalButton) {
		m_refreshExternalButton->setEnabled(true);
	}
	if (m_detachExternalButton) {
		m_detachExternalButton->setEnabled(m_externalMode);
	}
}

void InspectorWindow::refreshHierarchy(QWidget* preferredSelection)
{
	if (!m_widgetTree) {
		return;
	}

	m_blockTreeSelection = true;
	m_widgetTree->clear();

	QTreeWidgetItem* selectedItem = nullptr;

	if (m_externalMode && m_externalRoot) {
		populateExternalTree(selectedItem);
	} else if (m_hierarchyRoot) {
		m_currentWidget = preferredSelection ? preferredSelection : m_currentWidget.data();
		populateLocalTree(m_currentWidget.data(), selectedItem);
	}

	if (selectedItem) {
		m_widgetTree->setCurrentItem(selectedItem);
		for (auto* parent = selectedItem->parent(); parent; parent = parent->parent()) {
			parent->setExpanded(true);
		}
		m_widgetTree->scrollToItem(selectedItem);
	} else if (m_widgetTree->topLevelItemCount() > 0) {
		auto* first = m_widgetTree->topLevelItem(0);
		m_widgetTree->setCurrentItem(first);
		first->setExpanded(true);
	}

	m_blockTreeSelection = false;
	handleTreeSelectionChanged();
}

void InspectorWindow::populateLocalTree(QWidget* selection, QTreeWidgetItem*& selectedItem)
{
	if (!m_hierarchyRoot) {
		return;
	}

	std::function<QTreeWidgetItem*(QWidget*)> buildItem = [&](QWidget* widget) -> QTreeWidgetItem* {
		if (!widget) {
			return nullptr;
		}

		auto* item = new LocalWidgetTreeItem(widget);
		item->setText(0, widgetDisplayName(widget));
		item->setText(1, QString::fromLatin1(widget->metaObject()->className()));
		item->setText(2, statusTextFor(widget));
		item->setText(3, formattedSize(widget->size()));
		item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);

		const QColor stateColor = statusColorFor(widget);
		item->setData(2, Qt::ForegroundRole, stateColor);
		if (!(widget->isVisible() && widget->isEnabled())) {
			item->setData(0, Qt::ForegroundRole, QColor(150, 150, 150));
		}

		item->setToolTip(0, QStringLiteral("%1\nPos: (%2, %3)  Size: %4")
							   .arg(widgetDisplayName(widget))
							   .arg(widget->pos().x())
							   .arg(widget->pos().y())
							   .arg(formattedSize(widget->size())));

		if (widget == selection) {
			selectedItem = item;
		}

		const QObjectList childList = widget->children();
		for (QObject* child : childList) {
			if (auto* childWidget = qobject_cast<QWidget*>(child)) {
				if (auto* childItem = buildItem(childWidget)) {
					item->addChild(childItem);
				}
			}
		}

		return item;
	};

	if (auto* rootItem = buildItem(m_hierarchyRoot.data())) {
		m_widgetTree->addTopLevelItem(rootItem);
		rootItem->setExpanded(true);
	}
}

void InspectorWindow::populateExternalTree(QTreeWidgetItem*& selectedItem)
{
	if (!m_externalRoot) {
		return;
	}

	std::function<QTreeWidgetItem*(const AutomationNodePtr&, QString)> buildItem = [&](const AutomationNodePtr& nodePtr, const QString& parentPath) -> QTreeWidgetItem* {
		if (!nodePtr) {
			return nullptr;
		}

		const QString displayName = nodePtr->name.isEmpty() ? nodePtr->role : nodePtr->name;
		const QString currentPath = parentPath.isEmpty() ? displayName : parentPath + QStringLiteral("/") + displayName;

		auto* item = new ExternalTreeItem(nodePtr);
		item->setText(0, displayName);
		item->setText(1, nodePtr->role);
		item->setText(2, externalStatusText(*nodePtr));
		item->setText(3, formattedSize(nodePtr->bounds.size()));
		item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
		item->setData(0, Qt::UserRole, currentPath);
		item->setData(2, Qt::ForegroundRole, externalStatusColor(*nodePtr));

		for (const auto& child : nodePtr->children) {
			if (auto* childItem = buildItem(child, currentPath)) {
				item->addChild(childItem);
			}
		}

		if (!selectedItem) {
			selectedItem = item;
		}

		return item;
	};

	if (auto* rootItem = buildItem(m_externalRoot, QString())) {
		m_widgetTree->addTopLevelItem(rootItem);
		rootItem->setExpanded(true);
	}
}

void InspectorWindow::handleTreeActivation(QTreeWidgetItem* item)
{
	if (auto* localItem = dynamic_cast<LocalWidgetTreeItem*>(item)) {
		if (QWidget* widget = localItem->trackedWidget.data()) {
			emit widgetActivated(widget);
		}
	}
}

void InspectorWindow::handleTreeSelectionChanged()
{
	if (m_blockTreeSelection || !m_widgetTree) {
		return;
	}

	QTreeWidgetItem* current = m_widgetTree->currentItem();
	if (!current) {
		clearInfo();
		return;
	}

	if (auto* localItem = dynamic_cast<LocalWidgetTreeItem*>(current)) {
		if (QWidget* widget = localItem->trackedWidget.data()) {
			m_currentWidget = widget;
			WidgetInfo info = WidgetInfoModel::collect(widget);
			displayLocalInfo(info);
			return;
		}
	}

	if (auto* externalItem = dynamic_cast<ExternalTreeItem*>(current)) {
		if (externalItem->node) {
			const QString path = current->data(0, Qt::UserRole).toString();
			displayAutomationInfo(*externalItem->node, path);
		}
		return;
	}

	clearInfo();
}

QString InspectorWindow::statusTextFor(QWidget* widget) const
{
	if (!widget) {
		return tr("Unknown");
	}

	const bool visible = widget->isVisible();
	const bool enabled = widget->isEnabled();

	if (visible && enabled) {
		return tr("Active");
	}
	if (!visible && !enabled) {
		return tr("Hidden & Disabled");
	}
	if (!visible) {
		return tr("Hidden");
	}
	if (!enabled) {
		return tr("Disabled");
	}
	return tr("Inactive");
}

QColor InspectorWindow::statusColorFor(QWidget* widget) const
{
	if (!widget) {
		return QColor(Qt::darkGray);
	}

	if (widget->isVisible() && widget->isEnabled()) {
		return QColor(46, 204, 113);
	}
	if (!widget->isVisible()) {
		return QColor(127, 143, 166);
	}
	return QColor(230, 126, 34);
}

QString InspectorWindow::widgetDisplayName(QWidget* widget) const
{
	if (!widget) {
		return QString();
	}

	QString name = widget->objectName();
	if (name.isEmpty()) {
		name = QString::fromLatin1(widget->metaObject()->className());
	}
	return name;
}

QString InspectorWindow::externalStatusText(const AutomationNode& node) const
{
	if (!node.enabled) {
		return tr("Disabled");
	}
	if (node.offscreen) {
		return tr("Off-screen");
	}
	return tr("Visible");
}

QColor InspectorWindow::externalStatusColor(const AutomationNode& node) const
{
	if (!node.enabled) {
		return QColor(230, 126, 34);
	}
	if (node.offscreen) {
		return QColor(127, 143, 166);
	}
	return QColor(46, 204, 113);
}

QString InspectorWindow::stylesheetForTheme(Theme theme) const
{
	switch (theme) {
	case Theme::Light:
		return lightThemeStylesheet();
	case Theme::Dark:
		return darkThemeStylesheet();
	case Theme::Enfusion: {
		const QString qss = loadResourceText(QStringLiteral(":/widgetinspect/themes/enfusion_dark.qss"));
		if (!qss.isEmpty()) {
			return qss;
		}
		return darkThemeStylesheet();
	}
	}
	return QString();
}

QString InspectorWindow::loadResourceText(const QString& resourcePath) const
{
	QFile file(resourcePath);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		return QString();
	}
	return QString::fromUtf8(file.readAll());
}

void InspectorWindow::applyTheme()
{
	const QString style = stylesheetForTheme(m_theme);
	if (!style.isEmpty()) {
		setStyleSheet(style);
	} else {
		setStyleSheet(QString());
	}
	updatePaletteForTheme();
	if (m_notificationBanner && m_notificationBanner->isVisible()) {
		const QString message = m_notificationBanner->text();
		showNotification(message, m_currentNotificationLevel);
	}
	if (m_externalOverlay) {
		const auto scheme = (m_theme == Theme::Light) ? OverlayHighlighter::ColorScheme::Light : OverlayHighlighter::ColorScheme::Dark;
		m_externalOverlay->setColorScheme(scheme);
	}
}

void InspectorWindow::updatePaletteForTheme()
{
	QPalette pal = palette();
	if (m_theme == Theme::Dark) {
		pal.setColor(QPalette::Window, QColor(22, 22, 26));
		pal.setColor(QPalette::WindowText, QColor(240, 240, 240));
		pal.setColor(QPalette::Base, QColor(28, 28, 34));
		pal.setColor(QPalette::AlternateBase, QColor(35, 35, 40));
		pal.setColor(QPalette::Text, QColor(240, 240, 240));
		pal.setColor(QPalette::Button, QColor(45, 45, 50));
		pal.setColor(QPalette::ButtonText, QColor(240, 240, 240));
	} else if (m_theme == Theme::Enfusion) {
		pal.setColor(QPalette::Window, QColor(26, 29, 35));
		pal.setColor(QPalette::WindowText, QColor(222, 226, 237));
		pal.setColor(QPalette::Base, QColor(24, 27, 33));
		pal.setColor(QPalette::AlternateBase, QColor(32, 36, 43));
		pal.setColor(QPalette::Text, QColor(224, 228, 240));
		pal.setColor(QPalette::Button, QColor(42, 47, 55));
		pal.setColor(QPalette::ButtonText, QColor(230, 234, 244));
	} else {
		pal.setColor(QPalette::Window, QColor(245, 247, 251));
		pal.setColor(QPalette::WindowText, QColor(26, 26, 26));
		pal.setColor(QPalette::Base, QColor(255, 255, 255));
		pal.setColor(QPalette::AlternateBase, QColor(244, 246, 248));
		pal.setColor(QPalette::Text, QColor(26, 26, 26));
		pal.setColor(QPalette::Button, QColor(236, 239, 243));
		pal.setColor(QPalette::ButtonText, QColor(26, 26, 26));
	}
	setPalette(pal);
	setAutoFillBackground(true);
}

void InspectorWindow::hideExternalOverlay()
{
	if (m_externalOverlay) {
		m_externalOverlay->hideHighlight();
	}
}

void InspectorWindow::showExternalOverlay(const QRect& bounds)
{
	if (!bounds.isValid()) {
		hideExternalOverlay();
		return;
	}

	if (!m_externalOverlay) {
		m_externalOverlay = std::make_unique<ExternalOverlay>();
		const auto scheme = (m_theme == Theme::Light) ? OverlayHighlighter::ColorScheme::Light : OverlayHighlighter::ColorScheme::Dark;
		m_externalOverlay->setColorScheme(scheme);
	}

	m_externalOverlay->showHighlight(bounds);
}

} // namespace WidgetInspect
