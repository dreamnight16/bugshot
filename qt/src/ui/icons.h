#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

namespace bugshot::ui {

// An invalid colour means the current DNDL ink token.
QIcon toolIcon(const QString &name, const QColor &color = QColor());

// The application icon uses the same generated capture glyph as the tray icon.
// There is no separate .ico asset in the repository.
QIcon applicationIcon();

} // namespace bugshot::ui
