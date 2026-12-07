#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

namespace bugshot::ui {

// An invalid colour means the current DNDL ink token.
QIcon toolIcon(const QString &name, const QColor &color = QColor());

} // namespace bugshot::ui
