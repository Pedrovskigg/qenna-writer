#include "TypewriterMode.h"

#include <QSettings>

namespace TypewriterMode {

namespace {
const QString kKey = QStringLiteral("editor/typewriterMode");
}

bool enabled() { return QSettings().value(kKey, false).toBool(); }

void setEnabled(bool on)
{
    if (on == enabled()) return;
    QSettings().setValue(kKey, on);
    emit notifier()->changed();
}

Notifier* notifier()
{
    static Notifier n;
    return &n;
}

} // namespace TypewriterMode
