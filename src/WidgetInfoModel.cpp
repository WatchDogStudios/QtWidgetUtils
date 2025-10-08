#include "WidgetInspect/WidgetInfoModel.h"

#include <QColor>
#include <QFont>
#include <QMetaObject>
#include <QObject>
#include <QPainter>
#include <QPen>
#include <QPointer>
#include <QStringList>
#include <QtGlobal>

namespace WidgetInspect {

namespace {
QString buildPath(QWidget* widget)
{
    QStringList parts;
    QObject* current = widget;
    while (current) {
        QString name = current->objectName();
        if (name.isEmpty()) {
            name = QString::fromLatin1(current->metaObject()->className());
        }
        parts.prepend(name);
        current = current->parent();
    }
    return parts.join(QString::fromLatin1("/"));
}

QPixmap createPlaceholderPixmap(const QSize& sizeHint, const QString& message)
{
    QSize canvas = sizeHint;
    if (canvas.width() <= 0 || canvas.height() <= 0) {
        canvas = QSize(200, 140);
    }
    canvas.setWidth(qBound(120, canvas.width(), 360));
    canvas.setHeight(qBound(100, canvas.height(), 360));

    QPixmap placeholder(canvas);
    placeholder.fill(QColor(32, 32, 32));

    QPainter painter(&placeholder);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(220, 220, 220)));
    QFont font = painter.font();
    font.setBold(true);
    font.setPointSizeF(qMax(9.0, font.pointSizeF()));
    painter.setFont(font);
    painter.drawText(placeholder.rect().adjusted(10, 10, -10, -10), Qt::AlignCenter | Qt::TextWordWrap, message);

    return placeholder;
}
} // namespace

QString WidgetInfo::toDisplayString() const
{
    const QString sizeString = QString::fromLatin1("%1 x %2")
                                   .arg(size.width())
                                   .arg(size.height());
    QString styleSummary;
    if (styleSheet.isEmpty()) {
        styleSummary = QString::fromLatin1("<none>");
    } else {
        QString trimmed = styleSheet;
        trimmed = trimmed.simplified();
        if (trimmed.size() > 120) {
            trimmed = trimmed.left(117) + QStringLiteral("...");
        }
        styleSummary = trimmed;
    }

    return QString::fromLatin1("Name: %1\nType: %2\nSize: %3\nStyle: %4")
        .arg(name.isEmpty() ? QString::fromLatin1("<unnamed>") : name)
        .arg(typeName)
        .arg(sizeString)
        .arg(styleSummary);
}

WidgetInfo WidgetInfoModel::collect(QWidget* widget)
{
    WidgetInfo info;
    if (!widget) {
        return info;
    }

    info.name = widget->objectName();
    info.typeName = QString::fromLatin1(widget->metaObject()->className());
    info.size = widget->size();

    const QPoint globalTopLeft = widget->mapToGlobal(QPoint(0, 0));
    info.globalGeometry = QRect(globalTopLeft, widget->size());

    const bool visible = widget->isVisible();
    if (visible) {
        info.snapshot = widget->grab();
    }

    if (info.snapshot.isNull()) {
        QString placeholderText;
        if (!visible) {
            placeholderText = QObject::tr("Hidden widget – snapshot unavailable");
        } else if (!widget->isEnabled()) {
            placeholderText = QObject::tr("Disabled widget – snapshot unavailable");
        } else {
            placeholderText = QObject::tr("Snapshot unavailable");
        }
        info.snapshot = createPlaceholderPixmap(widget->size(), placeholderText);
    }
    info.path = buildPath(widget);
    info.styleSheet = widget->styleSheet();

    return info;
}

} // namespace WidgetInspect
