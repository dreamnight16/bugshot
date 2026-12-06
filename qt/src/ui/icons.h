#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

namespace bugshot::ui {

QIcon toolIcon(const QString &name, const QColor &color = QColor(QStringLiteral("#F6EEDB")));

} // namespace bugshot::ui
