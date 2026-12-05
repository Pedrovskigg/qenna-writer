#include "AiGate.h"

#include <QCoreApplication>
#include <QSettings>

AiGate::AiGate(QObject* parent)
    : QObject(parent)
    , m_on(readKey())
{
}

AiGate* AiGate::instance()
{
    static AiGate* gate = new AiGate(QCoreApplication::instance());
    return gate;
}

bool AiGate::enabled()
{
    return instance()->m_on;
}

bool AiGate::readKey()
{
    return !QSettings().value(QStringLiteral("ai/apiKey")).toString().trimmed().isEmpty();
}

void AiGate::refresh()
{
    const bool on = readKey();
    if (on == m_on) return;
    m_on = on;
    emit enabledChanged(on);
}
