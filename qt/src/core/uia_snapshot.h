#pragma once

#include <QMetaType>
#include <QRect>
#include <QString>
#include <vector>

namespace bugshot {

// A ControlView subtree captured from one window. Names and automation ids are
// kept as the automation provider returned them; bounds use the provider's
// physical screen pixels.
struct UiaNode {
    QString name;
    QString controlType;
    QString automationId;
    QString className;
    QRect bounds;
    std::vector<UiaNode> children;
};

struct UiaSnapshot {
    bool available = false;
    QString error;
    QString windowTitle;
    QRect windowBounds;
    std::vector<UiaNode> roots;
    qint64 elapsedMs = 0;
    bool truncated = false;

    int nodeCount() const;
};

} // namespace bugshot

Q_DECLARE_METATYPE(bugshot::UiaSnapshot)
