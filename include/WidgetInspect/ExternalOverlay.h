#pragma once

#include <QPointer>
#include <QWidget>

#include "WidgetInspect/OverlayHighlighter.h"

namespace WidgetInspect {

class ExternalOverlay : public QWidget {
    Q_OBJECT

public:
    explicit ExternalOverlay(QWidget* parent = nullptr);

    void showHighlight(const QRect& screenRect);
    void hideHighlight();
    void setColorScheme(OverlayHighlighter::ColorScheme scheme);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QRect m_screenRect;
    bool m_visible = false;
    OverlayHighlighter::ColorScheme m_scheme = OverlayHighlighter::ColorScheme::Dark;
};

} // namespace WidgetInspect
