#include "WidgetInspect/ExternalOverlay.h"

#include <QApplication>
#include <QPainter>
#include <QScreen>

namespace WidgetInspect {

ExternalOverlay::ExternalOverlay(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setWindowFlag(Qt::Tool, true);
    setWindowFlag(Qt::FramelessWindowHint, true);
    setWindowFlag(Qt::WindowStaysOnTopHint, true);
    setWindowFlag(Qt::BypassWindowManagerHint, true);
    hide();
}

void ExternalOverlay::showHighlight(const QRect& screenRect)
{
    if (!screenRect.isValid()) {
        hideHighlight();
        return;
    }

    m_screenRect = screenRect;
    m_visible = true;
    const QRect adjusted = screenRect.adjusted(-4, -4, 4, 4);
    setGeometry(adjusted);
    show();
    raise();
    update();
}

void ExternalOverlay::hideHighlight()
{
    m_visible = false;
    m_screenRect = QRect();
    hide();
}

void ExternalOverlay::setColorScheme(OverlayHighlighter::ColorScheme scheme)
{
    if (m_scheme == scheme) {
        return;
    }
    m_scheme = scheme;
    update();
}

void ExternalOverlay::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    if (!m_visible || m_screenRect.isNull()) {
        return;
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRect localRect = rect().adjusted(2, 2, -2, -2);

    QColor borderColor;
    QColor fillColor;

    if (m_scheme == OverlayHighlighter::ColorScheme::Dark) {
        borderColor = QColor(42, 130, 218);
        fillColor = QColor(42, 130, 218, 60);
    } else {
        borderColor = QColor(38, 102, 185);
        fillColor = QColor(42, 130, 218, 35);
    }

    painter.setPen(QPen(borderColor, 2));
    painter.setBrush(fillColor);
    painter.drawRoundedRect(localRect, 6, 6);
}

} // namespace WidgetInspect
