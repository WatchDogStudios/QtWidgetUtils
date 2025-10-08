#pragma once

#include <QPixmap>
#include <QRect>
#include <QSize>
#include <QString>
#include <QWidget>

namespace WidgetInspect {

struct WidgetInfo {
    QString name;
    QString typeName;
    QSize size;
    QRect globalGeometry;
    QPixmap snapshot;
    QString path;
    QString styleSheet;

    QString toDisplayString() const;
};

class WidgetInfoModel {
public:
    static WidgetInfo collect(QWidget* widget);
};

} // namespace WidgetInspect
