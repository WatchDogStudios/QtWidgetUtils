#include "WidgetInspect/OverlayHighlighter.h"

#include <QApplication>
#include <QPainter>
#include <QPointer>

namespace WidgetInspect {

namespace {
constexpr int kShadowPadding = 4;
constexpr int kInfoPadding = 8;
constexpr int kImageSize = 96;
}

OverlayHighlighter::OverlayHighlighter(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setFocusPolicy(Qt::NoFocus);
    hideOverlay();
}

void OverlayHighlighter::setWidgetInfo(const WidgetInfo& info)
{
    m_info = info;
    update();
}

void OverlayHighlighter::setTargetRect(const QRect& rect)
{
    m_targetRect = rect;
    update();
}

void OverlayHighlighter::setColorScheme(ColorScheme scheme)
{
    if (m_scheme == scheme) {
        return;
    }
    m_scheme = scheme;
    update();
}

void OverlayHighlighter::showOverlay()
{
    m_active = true;
    if (parentWidget()) {
        resize(parentWidget()->size());
        move(0, 0);
        raise();
    }
    show();
    update();
}

void OverlayHighlighter::hideOverlay()
{
    m_active = false;
    hide();
    update();
}

void OverlayHighlighter::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    if (!m_active || m_targetRect.isNull()) {
        return;
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRect highlightRect = m_targetRect.adjusted(-kShadowPadding, -kShadowPadding, kShadowPadding, kShadowPadding);

    QColor fillColor;
    QColor borderColor;
    QColor panelColor;
    QColor textColor;

    if (m_scheme == ColorScheme::Dark) {
        fillColor = QColor(42, 130, 218, 55);
        borderColor = QColor(42, 130, 218);
        panelColor = QColor(30, 30, 30, 220);
        textColor = Qt::white;
    } else {
        fillColor = QColor(42, 130, 218, 35);
        borderColor = QColor(38, 102, 185);
        panelColor = QColor(255, 255, 255, 236);
        textColor = QColor(32, 32, 32);
    }

    painter.setPen(QPen(borderColor, 2));
    painter.setBrush(fillColor);
    painter.drawRoundedRect(highlightRect, 6, 6);

    const int infoWidth = 260;
    QRect infoRect(highlightRect.topRight() + QPoint(12, 0), QSize(infoWidth, 140));
    if (infoRect.right() > width() - 12) {
        infoRect.moveRight(highlightRect.left() - 12);
    }
    if (infoRect.bottom() > height() - 12) {
        infoRect.moveBottom(highlightRect.top() - 12);
    }
    if (infoRect.top() < 12) {
        infoRect.moveTop(highlightRect.bottom() + 12);
    }

    painter.setPen(Qt::NoPen);
    painter.setBrush(panelColor);
    painter.drawRoundedRect(infoRect, 8, 8);

    painter.setPen(textColor);
    painter.setFont(QFont(QStringLiteral("Segoe UI"), 9));

    QRect textRect = infoRect.adjusted(kInfoPadding, kInfoPadding, -kInfoPadding, -kInfoPadding);

    QPixmap snapshot = m_info.snapshot;
    if (!snapshot.isNull()) {
        const QRect imageRect(textRect.topLeft(), QSize(kImageSize, kImageSize));
        painter.drawPixmap(imageRect, snapshot.scaled(imageRect.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        textRect.setLeft(imageRect.right() + kInfoPadding);
    }

    const QString infoText = m_info.toDisplayString();
    painter.drawText(textRect, Qt::AlignTop | Qt::TextWordWrap, infoText);
}

} // namespace WidgetInspect
