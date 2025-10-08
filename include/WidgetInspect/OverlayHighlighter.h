// Copyright (c) 2025-present Mikael K. Aboagye. All Rights Reserved. Licensed under the MIT license.
#pragma once

#include <QWidget>

#include "WidgetInspect/WidgetInfoModel.h"

namespace WidgetInspect {

class OverlayHighlighter : public QWidget {
    Q_OBJECT

public:
    enum class ColorScheme {
        Light,
        Dark
    };

    explicit OverlayHighlighter(QWidget* parent = nullptr);

    void setWidgetInfo(const WidgetInfo& info);
    void setTargetRect(const QRect& rect);
    void setColorScheme(ColorScheme scheme);

    void showOverlay();
    void hideOverlay();

    bool isActive() const { return m_active; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    WidgetInfo m_info;
    QRect m_targetRect;
    bool m_active = false;
    ColorScheme m_scheme = ColorScheme::Dark;
};

} // namespace WidgetInspect
