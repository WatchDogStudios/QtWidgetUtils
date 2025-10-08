// Copyright (c) 2025-present Mikael K. Aboagye. All Rights Reserved. Licensed under the MIT license.
#include <QApplication>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QTextEdit>

#include "WidgetInspect/Inspector.h"

using namespace WidgetInspect;

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("WidgetInspect Demo"));

    auto* central = new QWidget(&window);
    auto* layout = new QGridLayout(central);

    auto* nameLabel = new QLabel(QStringLiteral("Name:"), central);
    auto* nameEdit = new QLineEdit(central);
    nameEdit->setPlaceholderText(QStringLiteral("Enter your name"));
    nameEdit->setStyleSheet(QStringLiteral(
        "QLineEdit {"
        "  border: 2px solid #2a82da;"
        "  border-radius: 4px;"
        "  padding: 4px;"
        "}"));

    auto* bioLabel = new QLabel(QStringLiteral("Bio:"), central);
    auto* bioEdit = new QTextEdit(central);
    bioEdit->setPlaceholderText(QStringLiteral("Tell us something fun"));

    auto* okButton = new QPushButton(QStringLiteral("Show Highlight"), central);
    okButton->setStyleSheet(QStringLiteral(
        "QPushButton {"
        "  background-color: #2a82da;"
        "  color: white;"
        "  padding: 6px 12px;"
        "  border-radius: 4px;"
        "}"
        "QPushButton:hover {"
        "  background-color: #1b5f99;"
        "}"));

    auto* themeButton = new QPushButton(QStringLiteral("Cycle Theme"), central);
    auto* externalButton = new QPushButton(QStringLiteral("Attach External Qt Window"), central);

    layout->addWidget(nameLabel, 0, 0);
    layout->addWidget(nameEdit, 0, 1);
    layout->addWidget(bioLabel, 1, 0);
    layout->addWidget(bioEdit, 1, 1, 2, 1);
    layout->addWidget(themeButton, 3, 0, Qt::AlignLeft);
    layout->addWidget(okButton, 3, 1, Qt::AlignRight);
    layout->addWidget(externalButton, 4, 1, Qt::AlignRight);

    central->setLayout(layout);
    window.setCentralWidget(central);

    Inspector inspector;
    inspector.enableHoverInspection(&window);
    inspector.showInspectorWindow();

    QObject::connect(okButton, &QPushButton::clicked, [&]() {
        inspector.highlightWidget(nameEdit);
    });

    QObject::connect(themeButton, &QPushButton::clicked, [&]() {
        if (auto* panel = inspector.inspectorWindow()) {
            InspectorWindow::Theme next = InspectorWindow::Theme::Light;
            switch (panel->theme()) {
            case InspectorWindow::Theme::Light:
                next = InspectorWindow::Theme::Dark;
                break;
            case InspectorWindow::Theme::Dark:
                next = InspectorWindow::Theme::Enfusion;
                break;
            case InspectorWindow::Theme::Enfusion:
                next = InspectorWindow::Theme::Light;
                break;
            }
            panel->setTheme(next);
        }
    });

    QObject::connect(externalButton, &QPushButton::clicked, [&]() {
        if (auto* panel = inspector.inspectorWindow()) {
            panel->show();
            panel->raise();
            panel->activateWindow();
#ifdef Q_OS_WIN
            panel->refreshExternalWindowList();
        panel->showNotification(InspectorWindow::tr("Pick an external Qt application from the menu to start inspecting."), InspectorWindow::NotificationLevel::Info);
#else
            QMessageBox::information(&window, QStringLiteral("WidgetInspect"),
                                     QStringLiteral("External inspection currently requires Windows UI Automation."));
#endif
        }
    });

    window.resize(600, 400);
    window.show();

    return app.exec();
}
