#include "TypewriterMode.h"

#include <QSettings>
#include <QTimer>

#include "ScriptTheme.h"
#include "Theme.h"
#include "Typist.h"

namespace TypewriterMode {

namespace {
const QString kKey = QStringLiteral("editor/typewriterMode");
}

bool enabled() { return QSettings().value(kKey, false).toBool(); }

bool blockedByTheme()
{
    const QString scene = Theme::Manager::instance()->current().animScene;
    return scene == Typist::kScene || scene == ScriptTheme::kScene;
}

void setEnabled(bool on)
{
    if (on && blockedByTheme()) on = false;
    if (on == enabled()) return;
    QSettings().setValue(kKey, on);
    emit notifier()->changed();
}

Notifier* notifier()
{
    static Notifier n;
    static const bool wired = [] {
        auto off = [] { if (enabled() && blockedByTheme()) setEnabled(false); };
        QObject::connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, &n, off);
        QTimer::singleShot(0, &n, off);   // o app abriu com a Penina e o modo ligado
        return true;
    }();
    Q_UNUSED(wired);
    return &n;
}

} // namespace TypewriterMode
