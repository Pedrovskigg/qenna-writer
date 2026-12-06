#include "DropCap.h"

#include <QFontDatabase>
#include <QSettings>

namespace DropCap {

namespace {
const QString kEnabledKey = QStringLiteral("editor/dropCap");
const QString kLinesKey = QStringLiteral("editor/dropCapLines");
const QString kFamilyKey = QStringLiteral("editor/dropCapFamily");

template <typename T>
void store(const QString& key, T value, T current)
{
    if (value == current) return;
    QSettings().setValue(key, value);
    emit notifier()->changed();
}

bool isOpeningQuote(QChar c)
{
    switch (c.unicode()) {
    case u'"': case u'\'': case 0x201C: case 0x2018: case 0x00AB: case 0x201E: case 0x2039:
        return true;
    default:
        return false;
    }
}

bool isDash(QChar c)
{
    switch (c.unicode()) {
    case u'-': case 0x2010: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212:
        return true;
    default:
        return false;
    }
}
} // namespace

bool enabled() { return QSettings().value(kEnabledKey, true).toBool(); }
void setEnabled(bool on) { store(kEnabledKey, on, enabled()); }


int lines() { return QSettings().value(kLinesKey, 3).toInt() == 2 ? 2 : 3; }
void setLines(int n) { store(kLinesKey, n == 2 ? 2 : 3, lines()); }

QString defaultFamily() { return QStringLiteral("Playfair Display"); }
QString family()
{
    const QString f = QSettings().value(kFamilyKey).toString().trimmed();
    return f.isEmpty() ? defaultFamily() : f;
}
void setFamily(const QString& f) { store(kFamilyKey, f.trimmed(), family()); }

QString spacerFamily()
{
    static const QString family = [] {
        const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/QennaDropCapSpacer.ttf"));
        const QStringList f = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList();
        return f.isEmpty() ? QStringLiteral("Qenna Drop Cap Spacer") : f.first();
    }();
    return family;
}

qreal scale() { return lines() == 2 ? 2.2 : 3.0; }

bool span(const QString& text, int* start, int* length)
{
    int i = 0;
    const int n = text.size();
    while (i < n && text.at(i).isSpace()) ++i;
    if (i >= n || isDash(text.at(i))) return false;
    const int from = i;
    while (i < n && isOpeningQuote(text.at(i))) ++i;
    if (i >= n || !text.at(i).isLetterOrNumber()) return false;
    *start = from;
    *length = i - from + 1;
    return true;
}

Notifier* notifier()
{
    static Notifier n;
    return &n;
}

} // namespace DropCap
