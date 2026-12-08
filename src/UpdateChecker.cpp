#include "UpdateChecker.h"

#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStringList>
#include <QUrl>

namespace {
// O instalador de cada sistema, entre os arquivos da release. No Linux,
// quem instalou pelo .deb (o app mora em /opt/qenna-writer, fora de um
// AppImage) recebe o .deb novo; o resto, o AppImage.
QString installerSuffix()
{
#ifdef Q_OS_MACOS
    return QStringLiteral(".dmg");
#elif defined(Q_OS_LINUX)
    if (qEnvironmentVariableIsEmpty("APPIMAGE")
        && QCoreApplication::applicationDirPath().startsWith(QLatin1String("/opt/qenna-writer")))
        return QStringLiteral(".deb");
    return QStringLiteral(".AppImage");
#else
    return QStringLiteral(".exe");
#endif
}
const char* kLatestReleaseUrl     = "https://api.github.com/repos/Pedrovskigg/qenna-writer/releases/latest";
}

UpdateChecker::UpdateChecker(QObject* parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
}

void UpdateChecker::check()
{
    if (m_pending) return;
    m_pending = true;

    QNetworkRequest req(QUrl(QString::fromLatin1(kLatestReleaseUrl)));
    req.setHeader(QNetworkRequest::UserAgentHeader, QByteArray("mira-writing-update-checker"));
    req.setRawHeader("Accept", "application/vnd.github+json");

    QNetworkReply* reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onReplyFinished(reply);
        reply->deleteLater();
    });
}

void UpdateChecker::onReplyFinished(QNetworkReply* reply)
{
    m_pending = false;

    auto done = [this]() { emit checkFinished(); };

    if (reply->error() != QNetworkReply::NoError) { done(); return; }

    const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
    if (!doc.isObject()) { done(); return; }
    const QJsonObject obj = doc.object();

    QString tag = obj.value(QStringLiteral("tag_name")).toString();
    if (tag.isEmpty()) { done(); return; }
    if (tag.startsWith(QLatin1Char('v')) || tag.startsWith(QLatin1Char('V'))) tag = tag.mid(1);

    const QString current = QApplication::applicationVersion();
    const int cmp = compareVersions(tag, current);
    if (cmp < 0 || (cmp == 0 && !m_offerSameVersion)) { done(); return; }

    QString downloadUrl;
    for (const QJsonValue& av : obj.value(QStringLiteral("assets")).toArray()) {
        const QJsonObject asset = av.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        if (name.endsWith(installerSuffix(), Qt::CaseInsensitive)) {
            downloadUrl = asset.value(QStringLiteral("browser_download_url")).toString();
            break;
        }
    }
    if (downloadUrl.isEmpty()) { done(); return; }

    emit updateAvailable(tag, downloadUrl,
                         obj.value(QStringLiteral("html_url")).toString(),
                         obj.value(QStringLiteral("body")).toString());
    done();
}


int UpdateChecker::compareVersions(const QString& a, const QString& b)
{
    const QStringList pa = a.split(QLatin1Char('.'));
    const QStringList pb = b.split(QLatin1Char('.'));
    const int n = qMax(pa.size(), pb.size());
    for (int i = 0; i < n; ++i) {
        const int va = i < pa.size() ? pa.at(i).toInt() : 0;
        const int vb = i < pb.size() ? pb.at(i).toInt() : 0;
        if (va != vb) return va < vb ? -1 : 1;
    }
    return 0;
}
