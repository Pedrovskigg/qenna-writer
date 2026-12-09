#include "SpellChecker.h"
#include "AppPaths.h"

#include <QVector>

#include <memory>

#include <hunspell.hxx>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>

namespace {

// Dicionários que o app sabe baixar do repositório do LibreOffice (o mesmo de
// onde saíram os embarcados e o thesaurus). Os nomes não seguem padrão — o
// francês mora numa subpasta e não tem região —, então cada um é mapeado na
// mão. Os três embarcados ficam de fora: já vêm com o app.
// Dicionários do repositório do LibreOffice que o app sabe baixar (09/12/2026: de 2 para 69).
// Ficaram de fora as escritas em que o corretor ainda separa mal as palavras (tailandês, laosiano,
// tibetano, as do sul da Ásia) e as da direita pra esquerda. Os três embarcados não estão aqui.
// enc: 0 = UTF-8; 1, 2, 7, 15 = ISO-8859-x. O corretor conversa com o Hunspell em UTF-8, então os
// que vêm em ISO-8859 são convertidos no download (nenhum deles usa marca de afixo fora do ASCII:
// conferido arquivo por arquivo, por isso a conversão não muda o que o dicionário quer dizer).
struct RemoteDict { const char* lang; const char* aff; const char* dic; int enc; const char* label; };
const RemoteDict kRemoteDicts[] = {
    { "af_ZA", "af_ZA/af_ZA.aff", "af_ZA/af_ZA.dic", 0, "Afrikaans" },
    { "be_BY", "be_BY/be-official.aff", "be_BY/be-official.dic", 0, "Беларуская" },
    { "bg_BG", "bg_BG/bg_BG.aff", "bg_BG/bg_BG.dic", 0, "Български" },
    { "br_FR", "br_FR/br_FR.aff", "br_FR/br_FR.dic", 0, "Brezhoneg" },
    { "bs_BA", "bs_BA/bs_BA.aff", "bs_BA/bs_BA.dic", 2, "Bosanski" },
    { "ca_ES", "ca/dictionaries/ca.aff", "ca/dictionaries/ca.dic", 0, "Català" },
    { "ca_ES_valencia", "ca/dictionaries/ca-valencia.aff", "ca/dictionaries/ca-valencia.dic", 0, "Català (valencià)" },
    { "cs_CZ", "cs_CZ/cs_CZ.aff", "cs_CZ/cs_CZ.dic", 0, "Čeština" },
    { "da_DK", "da_DK/da_DK.aff", "da_DK/da_DK.dic", 0, "Dansk" },
    { "de_DE", "de/de_DE_frami.aff", "de/de_DE_frami.dic", 1, "Deutsch (Deutschland)" },
    { "de_AT", "de/de_AT_frami.aff", "de/de_AT_frami.dic", 1, "Deutsch (Österreich)" },
    { "de_CH", "de/de_CH_frami.aff", "de/de_CH_frami.dic", 1, "Deutsch (Schweiz)" },
    { "el_GR", "el_GR/el_GR.aff", "el_GR/el_GR.dic", 7, "Ελληνικά" },
    { "en_GB", "en/en_GB.aff", "en/en_GB.dic", 0, "English (UK)" },
    { "en_CA", "en/en_CA.aff", "en/en_CA.dic", 0, "English (Canada)" },
    { "en_AU", "en/en_AU.aff", "en/en_AU.dic", 0, "English (Australia)" },
    { "en_ZA", "en/en_ZA.aff", "en/en_ZA.dic", 0, "English (South Africa)" },
    { "eo", "eo/eo.aff", "eo/eo.dic", 0, "Esperanto" },
    { "es_AR", "es/es_AR.aff", "es/es_AR.dic", 0, "Español (Argentina)" },
    { "es_BO", "es/es_BO.aff", "es/es_BO.dic", 0, "Español (Bolivia)" },
    { "es_CL", "es/es_CL.aff", "es/es_CL.dic", 0, "Español (Chile)" },
    { "es_CO", "es/es_CO.aff", "es/es_CO.dic", 0, "Español (Colombia)" },
    { "es_CR", "es/es_CR.aff", "es/es_CR.dic", 0, "Español (Costa Rica)" },
    { "es_CU", "es/es_CU.aff", "es/es_CU.dic", 0, "Español (Cuba)" },
    { "es_DO", "es/es_DO.aff", "es/es_DO.dic", 0, "Español (República Dominicana)" },
    { "es_EC", "es/es_EC.aff", "es/es_EC.dic", 0, "Español (Ecuador)" },
    { "es_GT", "es/es_GT.aff", "es/es_GT.dic", 0, "Español (Guatemala)" },
    { "es_HN", "es/es_HN.aff", "es/es_HN.dic", 0, "Español (Honduras)" },
    { "es_MX", "es/es_MX.aff", "es/es_MX.dic", 0, "Español (México)" },
    { "es_NI", "es/es_NI.aff", "es/es_NI.dic", 0, "Español (Nicaragua)" },
    { "es_PA", "es/es_PA.aff", "es/es_PA.dic", 0, "Español (Panamá)" },
    { "es_PE", "es/es_PE.aff", "es/es_PE.dic", 0, "Español (Perú)" },
    { "es_PR", "es/es_PR.aff", "es/es_PR.dic", 0, "Español (Puerto Rico)" },
    { "es_PY", "es/es_PY.aff", "es/es_PY.dic", 0, "Español (Paraguay)" },
    { "es_SV", "es/es_SV.aff", "es/es_SV.dic", 0, "Español (El Salvador)" },
    { "es_US", "es/es_US.aff", "es/es_US.dic", 0, "Español (Estados Unidos)" },
    { "es_UY", "es/es_UY.aff", "es/es_UY.dic", 0, "Español (Uruguay)" },
    { "es_VE", "es/es_VE.aff", "es/es_VE.dic", 0, "Español (Venezuela)" },
    { "et_EE", "et_EE/et_EE.aff", "et_EE/et_EE.dic", 15, "Eesti" },
    { "fr_FR", "fr_FR/dictionaries/fr.aff", "fr_FR/dictionaries/fr.dic", 0, "Français" },
    { "gd_GB", "gd_GB/gd_GB.aff", "gd_GB/gd_GB.dic", 0, "Gàidhlig" },
    { "gl_ES", "gl/gl_ES.aff", "gl/gl_ES.dic", 0, "Galego" },
    { "hr_HR", "hr_HR/hr_HR.aff", "hr_HR/hr_HR.dic", 0, "Hrvatski" },
    { "hu_HU", "hu_HU/hu_HU.aff", "hu_HU/hu_HU.dic", 0, "Magyar" },
    { "id_ID", "id/id_ID.aff", "id/id_ID.dic", 1, "Bahasa Indonesia" },
    { "is_IS", "is/is.aff", "is/is.dic", 0, "Íslenska" },
    { "it_IT", "it_IT/it_IT.aff", "it_IT/it_IT.dic", 0, "Italiano" },
    { "lt_LT", "lt_LT/lt.aff", "lt_LT/lt.dic", 0, "Lietuvių" },
    { "lv_LV", "lv_LV/lv_LV.aff", "lv_LV/lv_LV.dic", 0, "Latviešu" },
    { "mn_MN", "mn_MN/mn_MN.aff", "mn_MN/mn_MN.dic", 0, "Монгол" },
    { "nb_NO", "no/nb_NO.aff", "no/nb_NO.dic", 0, "Norsk bokmål" },
    { "nl_NL", "nl_NL/nl_NL.aff", "nl_NL/nl_NL.dic", 0, "Nederlands" },
    { "nn_NO", "no/nn_NO.aff", "no/nn_NO.dic", 0, "Norsk nynorsk" },
    { "oc_FR", "oc_FR/oc_FR.aff", "oc_FR/oc_FR.dic", 0, "Occitan" },
    { "pl_PL", "pl_PL/pl_PL.aff", "pl_PL/pl_PL.dic", 2, "Polski" },
    { "pt_PT", "pt_PT/pt_PT.aff", "pt_PT/pt_PT.dic", 0, "Português (Portugal)" },
    { "ro_RO", "ro/ro_RO.aff", "ro/ro_RO.dic", 0, "Română" },
    { "ru_RU", "ru_RU/ru_RU.aff", "ru_RU/ru_RU.dic", 0, "Русский" },
    { "sk_SK", "sk_SK/sk_SK.aff", "sk_SK/sk_SK.dic", 0, "Slovenčina" },
    { "sl_SI", "sl_SI/sl_SI.aff", "sl_SI/sl_SI.dic", 2, "Slovenščina" },
    { "sq_AL", "sq_AL/sq_AL.aff", "sq_AL/sq_AL.dic", 0, "Shqip" },
    { "sr_RS", "sr/sr.aff", "sr/sr.dic", 0, "Српски" },
    { "sr_Latn_RS", "sr/sr-Latn.aff", "sr/sr-Latn.dic", 0, "Srpski (latinica)" },
    { "sv_SE", "sv_SE/dictionaries/sv_SE.aff", "sv_SE/dictionaries/sv_SE.dic", 0, "Svenska" },
    { "sv_FI", "sv_SE/dictionaries/sv_FI.aff", "sv_SE/dictionaries/sv_FI.dic", 0, "Svenska (Finland)" },
    { "sw_TZ", "sw_TZ/sw_TZ.aff", "sw_TZ/sw_TZ.dic", 1, "Kiswahili" },
    { "tr_TR", "tr_TR/tr_TR.aff", "tr_TR/tr_TR.dic", 0, "Türkçe" },
    { "uk_UA", "uk_UA/uk_UA.aff", "uk_UA/uk_UA.dic", 0, "Українська" },
    { "vi_VN", "vi/vi_VN.aff", "vi/vi_VN.dic", 0, "Tiếng Việt" },
};
const char* kRemoteDictBase = "https://raw.githubusercontent.com/LibreOffice/dictionaries/master/";

const RemoteDict* remoteDictFor(const QString& code)
{
    for (const RemoteDict& r : kRemoteDicts)
        if (code == QLatin1String(r.lang)) return &r;
    return nullptr;
}

const char16_t kIso8859_2[96] = {   // 0xA0..0xFF
    0x00A0, 0x0104, 0x02D8, 0x0141, 0x00A4, 0x013D, 0x015A, 0x00A7, 0x00A8, 0x0160, 0x015E, 0x0164,
    0x0179, 0x00AD, 0x017D, 0x017B, 0x00B0, 0x0105, 0x02DB, 0x0142, 0x00B4, 0x013E, 0x015B, 0x02C7,
    0x00B8, 0x0161, 0x015F, 0x0165, 0x017A, 0x02DD, 0x017E, 0x017C, 0x0154, 0x00C1, 0x00C2, 0x0102,
    0x00C4, 0x0139, 0x0106, 0x00C7, 0x010C, 0x00C9, 0x0118, 0x00CB, 0x011A, 0x00CD, 0x00CE, 0x010E,
    0x0110, 0x0143, 0x0147, 0x00D3, 0x00D4, 0x0150, 0x00D6, 0x00D7, 0x0158, 0x016E, 0x00DA, 0x0170,
    0x00DC, 0x00DD, 0x0162, 0x00DF, 0x0155, 0x00E1, 0x00E2, 0x0103, 0x00E4, 0x013A, 0x0107, 0x00E7,
    0x010D, 0x00E9, 0x0119, 0x00EB, 0x011B, 0x00ED, 0x00EE, 0x010F, 0x0111, 0x0144, 0x0148, 0x00F3,
    0x00F4, 0x0151, 0x00F6, 0x00F7, 0x0159, 0x016F, 0x00FA, 0x0171, 0x00FC, 0x00FD, 0x0163, 0x02D9,
};
const char16_t kIso8859_7[96] = {   // 0xA0..0xFF
    0x00A0, 0x2018, 0x2019, 0x00A3, 0x20AC, 0x20AF, 0x00A6, 0x00A7, 0x00A8, 0x00A9, 0x037A, 0x00AB,
    0x00AC, 0x00AD, 0xFFFD, 0x2015, 0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x0384, 0x0385, 0x0386, 0x00B7,
    0x0388, 0x0389, 0x038A, 0x00BB, 0x038C, 0x00BD, 0x038E, 0x038F, 0x0390, 0x0391, 0x0392, 0x0393,
    0x0394, 0x0395, 0x0396, 0x0397, 0x0398, 0x0399, 0x039A, 0x039B, 0x039C, 0x039D, 0x039E, 0x039F,
    0x03A0, 0x03A1, 0xFFFD, 0x03A3, 0x03A4, 0x03A5, 0x03A6, 0x03A7, 0x03A8, 0x03A9, 0x03AA, 0x03AB,
    0x03AC, 0x03AD, 0x03AE, 0x03AF, 0x03B0, 0x03B1, 0x03B2, 0x03B3, 0x03B4, 0x03B5, 0x03B6, 0x03B7,
    0x03B8, 0x03B9, 0x03BA, 0x03BB, 0x03BC, 0x03BD, 0x03BE, 0x03BF, 0x03C0, 0x03C1, 0x03C2, 0x03C3,
    0x03C4, 0x03C5, 0x03C6, 0x03C7, 0x03C8, 0x03C9, 0x03CA, 0x03CB, 0x03CC, 0x03CD, 0x03CE, 0xFFFD,
};
const char16_t kIso8859_15[96] = {   // 0xA0..0xFF
    0x00A0, 0x00A1, 0x00A2, 0x00A3, 0x20AC, 0x00A5, 0x0160, 0x00A7, 0x0161, 0x00A9, 0x00AA, 0x00AB,
    0x00AC, 0x00AD, 0x00AE, 0x00AF, 0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x017D, 0x00B5, 0x00B6, 0x00B7,
    0x017E, 0x00B9, 0x00BA, 0x00BB, 0x0152, 0x0153, 0x0178, 0x00BF, 0x00C0, 0x00C1, 0x00C2, 0x00C3,
    0x00C4, 0x00C5, 0x00C6, 0x00C7, 0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
    0x00D0, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7, 0x00D8, 0x00D9, 0x00DA, 0x00DB,
    0x00DC, 0x00DD, 0x00DE, 0x00DF, 0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7,
    0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF, 0x00F0, 0x00F1, 0x00F2, 0x00F3,
    0x00F4, 0x00F5, 0x00F6, 0x00F7, 0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x00FF,
};

// ISO-8859-x -> UTF-8, trocando a linha SET do .aff. 0x80..0x9F passam como estão (controle).
QByteArray toUtf8Dictionary(const QByteArray& bytes, int enc, bool isAff)
{
    if (enc == 0) return bytes;
    const char16_t* table = enc == 2 ? kIso8859_2 : enc == 7 ? kIso8859_7 : enc == 15 ? kIso8859_15 : nullptr;
    QString text;
    text.reserve(bytes.size());
    for (const char ch : bytes) {
        const uchar b = static_cast<uchar>(ch);
        text.append((table && b >= 0xA0) ? QChar(table[b - 0xA0]) : QChar(b));
    }
    if (isAff) {
        static const QRegularExpression setRe(QStringLiteral("^SET[ \\t]+\\S+"), QRegularExpression::MultilineOption);
        text.replace(setRe, QStringLiteral("SET UTF-8"));
    }
    return text.toUtf8();
}

QString hunspellPathString(const QString& path)
{
    // Hunspell em Windows usa fopen() com const char*. Mantemos paths ASCII-safe
    // já que vivem em src/assets/spell/ (sem caracteres especiais).
    return QDir::toNativeSeparators(path);
}

QString labelFor(const QString& code)
{
    // O nome da tabela primeiro: com Deutsch (Österreich) na lista, "Deutsch" sozinho ficava ambíguo.
    if (const RemoteDict* r = remoteDictFor(code)) return QString::fromUtf8(r->label);
    if (code == QLatin1String("pt_BR")) return QStringLiteral("Português (Brasil)");
    if (code == QLatin1String("pt_PT")) return QStringLiteral("Português (Portugal)");
    if (code == QLatin1String("en_US")) return QStringLiteral("English (US)");
    if (code == QLatin1String("en_GB")) return QStringLiteral("English (UK)");
    if (code == QLatin1String("es_ES")) return QStringLiteral("Español");
    if (code == QLatin1String("fr_FR")) return QStringLiteral("Français");
    if (code == QLatin1String("de_DE")) return QStringLiteral("Deutsch");
    if (code == QLatin1String("it_IT")) return QStringLiteral("Italiano");
    if (code == QLatin1String("ru_RU")) return QStringLiteral("Русский");
    if (code == QLatin1String("pl_PL")) return QStringLiteral("Polski");
    return code;
}

} // namespace

SpellChecker::SpellChecker(QObject* parent)
    : QObject(parent)
{
}

SpellChecker::~SpellChecker()
{
    unloadHunspell();
}

QString SpellChecker::dictionaryForAppLanguage()
{
    const QString app = QSettings().value(QStringLiteral("app/language")).toString();
    const QString lang = app.left(2).toLower();
    if (lang == QLatin1String("pt")) return QStringLiteral("pt_BR");
    if (lang == QLatin1String("es")) return QStringLiteral("es_ES");
    if (lang == QLatin1String("it")) return QStringLiteral("it_IT");
    if (lang == QLatin1String("fr")) return QStringLiteral("fr_FR");
    // Sem preferência gravada, o main.cpp resolve a interface para inglês.
    return QStringLiteral("en_US");
}

QString SpellChecker::resolveLanguage(const QString& setting)
{
    return setting == followAppValue() ? dictionaryForAppLanguage() : setting;
}

QString SpellChecker::labelForLanguage(const QString& code)
{
    return labelFor(code);
}

QString SpellChecker::downloadedSpellDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
         + QStringLiteral("/spell");
}

QString SpellChecker::dictionaryDir(const QString& code)
{
    if (code.isEmpty()) return QString();
    // Embarcado primeiro: o baixado nunca substitui o que veio com o app.
    for (const QString& base : { assetsSpellDir(), downloadedSpellDir() }) {
        if (base.isEmpty()) continue;
        const QString dir = base + QStringLiteral("/") + code;
        if (QFile::exists(dir + QStringLiteral("/index.aff"))
            && QFile::exists(dir + QStringLiteral("/index.dic")))
            return dir;
    }
    return QString();
}

bool SpellChecker::isInstalled(const QString& code)
{
    return !dictionaryDir(code).isEmpty();
}

bool SpellChecker::isDownloadable(const QString& code)
{
    return remoteDictFor(code) != nullptr;
}

void SpellChecker::setLanguage(const QString& langCode)
{
    if (m_lang == langCode) return;
    m_lang = langCode;
    loadHunspell();
    // Idioma sem dicionário em disco que dá pra baixar: baixa e ativa sozinho.
    // Até terminar, o corretor fica desligado (nada grifado) em vez de corrigir
    // italiano com dicionário português.
    if (!m_hunspell && !m_lang.isEmpty() && !isInstalled(m_lang) && isDownloadable(m_lang))
        downloadDictionary(m_lang);
    emit changed();
}

void SpellChecker::ensureDictionary(const QString& code)
{
    if (!code.isEmpty() && !isInstalled(code) && isDownloadable(code))
        downloadDictionary(code, /*quiet=*/true);
}

void SpellChecker::downloadDictionary(const QString& code, bool quiet)
{
    const RemoteDict* remote = remoteDictFor(code);
    if (!remote || m_downloadingLang == code) return;
    m_downloadingLang = code;
    if (!m_net) m_net = new QNetworkAccessManager(this);
    if (!quiet) emit dictionaryDownloadStarted(code);

    // Dois arquivos; só grava quando os DOIS chegaram. Um .aff sem o .dic
    // correspondente faria isInstalled() mentir e o download nunca mais rodar.
    struct State { QByteArray aff, dic; int pending = 2; bool failed = false; QString error; };
    auto state = std::make_shared<State>();

    auto fetch = [this, code, state, quiet](const char* path, bool isAff) {
        QNetworkRequest req{ QUrl(QLatin1String(kRemoteDictBase) + QLatin1String(path)) };
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply* reply = m_net->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, code, state, reply, isAff, quiet]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                state->failed = true;
                state->error = reply->errorString();
            } else {
                (isAff ? state->aff : state->dic) = reply->readAll();
            }
            if (--state->pending > 0) return;

            m_downloadingLang.clear();
            if (!state->failed && (state->aff.isEmpty() || state->dic.isEmpty())) {
                state->failed = true;
                state->error = tr("Download vazio.");
            }
            if (!state->failed) {
                const QString dir = downloadedSpellDir() + QStringLiteral("/") + code;
                QDir().mkpath(dir);
                // QSaveFile: download interrompido não deixa arquivo pela metade
                // que depois seria carregado como se estivesse completo. O .dic
                // vai por último — é ele que isInstalled() confere junto do .aff.
                const RemoteDict* rd = remoteDictFor(code);
                const int enc = rd ? rd->enc : 0;
                for (const auto& [name, bytes] : { std::pair{ QStringLiteral("index.aff"), toUtf8Dictionary(state->aff, enc, true) },
                                                   std::pair{ QStringLiteral("index.dic"), toUtf8Dictionary(state->dic, enc, false) } }) {
                    QSaveFile out(dir + QStringLiteral("/") + name);
                    if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size()
                        || !out.commit()) {
                        state->failed = true;
                        state->error = tr("Falha ao gravar o arquivo.");
                        break;
                    }
                }
            }
            if (!state->failed && m_lang == code) {
                loadHunspell();
                emit changed();
            }
            if (!quiet) emit dictionaryDownloadFinished(code, !state->failed, state->error);
        });
    };
    fetch(remote->aff, true);
    fetch(remote->dic, false);
}

void SpellChecker::setProjectRoot(const QString& root)
{
    if (m_projectRoot == root) return;
    m_projectRoot = root;
    m_personal.clear();
    loadPersonalDictionary();
    // Re-adiciona personal words ao Hunspell (em RAM).
    if (m_hunspell) {
        for (const QString& w : m_personal) {
            m_hunspell->add(w.toStdString());
        }
    }
    emit changed();
}

bool SpellChecker::isCorrect(const QString& word) const
{
    if (!m_hunspell) return true;
    if (word.isEmpty()) return true;
    if (m_glossary.contains(word)) return true;
    if (m_personal.contains(word)) return true;
    return m_hunspell->spell(word.toStdString());
}

QStringList SpellChecker::suggest(const QString& word) const
{
    QStringList result;
    if (!m_hunspell || word.isEmpty()) return result;
    const auto suggestions = m_hunspell->suggest(word.toStdString());
    result.reserve(static_cast<int>(suggestions.size()));
    for (const auto& s : suggestions) {
        result.append(QString::fromStdString(s));
    }
    return result;
}

QString SpellChecker::stemOf(const QString& word) const
{
    if (!m_hunspell || word.isEmpty()) return QString();
    const std::vector<std::string> roots =
        m_hunspell->stem(word.toLower().toStdString());
    if (roots.empty()) return QString();
    // O hunspell pode devolver várias raízes (ambiguidade morfológica). A
    // primeira é a análise mais provável.
    return QString::fromStdString(roots.front());
}

QStringList SpellChecker::stemsOf(const QString& word) const
{
    QStringList out;
    if (!m_hunspell || word.isEmpty()) return out;
    for (const std::string& r : m_hunspell->stem(word.toLower().toStdString()))
        out << QString::fromStdString(r);
    return out;
}

QString SpellChecker::inflectLike(const QString& lemma, const QString& inflected,
                                  const QString& baseLemma) const
{
    if (!m_hunspell) return QString();
    const QString target = lemma.trimmed().toLower();
    const QString form = inflected.trimmed().toLower();
    const QString base = baseLemma.trimmed().toLower();
    if (target.isEmpty() || form.isEmpty() || base.isEmpty()) return QString();
    if (form == base) return target; // não estava flexionado

    static const QStringList kInf = { QStringLiteral("ar"), QStringLiteral("er"),
                                      QStringLiteral("ir"), QStringLiteral("or") };

    // Radical vem de CORTAR A TERMINAÇÃO DO INFINITIVO, não do prefixo comum
    // entre lema e forma: "chegar"/"chegando" compartilham "chega", o que
    // deixaria o sufixo como "ndo" e não casaria com nada.
    QString baseStem;
    for (const QString& inf : kInf) {
        if (base.endsWith(inf)) { baseStem = base.left(base.size() - inf.size()); break; }
    }
    if (baseStem.isEmpty() || !form.startsWith(baseStem)) return QString();

    const QString formSuffix = form.mid(baseStem.size()); // "ando", "ou", "aria"
    if (formSuffix.isEmpty()) return QString();

    // Mesmo tempo escrito nas três conjugações — sem isto um sinônimo de outra
    // conjugação ("seguir" para "chegando") viraria "seguando".
    static const QVector<QStringList> kGroups = {
        { QStringLiteral("ar"),    QStringLiteral("er"),    QStringLiteral("ir")    },
        { QStringLiteral("ando"),  QStringLiteral("endo"),  QStringLiteral("indo")  },
        { QStringLiteral("ado"),   QStringLiteral("ido")   },
        { QStringLiteral("ada"),   QStringLiteral("ida")   },
        { QStringLiteral("ados"),  QStringLiteral("idos")  },
        { QStringLiteral("adas"),  QStringLiteral("idas")  },
        { QStringLiteral("ou"),    QStringLiteral("eu"),    QStringLiteral("iu")    },
        { QStringLiteral("ava"),   QStringLiteral("ia")    },
        { QStringLiteral("avam"),  QStringLiteral("iam")   },
        { QStringLiteral("ava"),   QStringLiteral("ia")    },
        { QStringLiteral("aria"),  QStringLiteral("eria"), QStringLiteral("iria")  },
        { QStringLiteral("ariam"), QStringLiteral("eriam"),QStringLiteral("iriam") },
        { QStringLiteral("aram"),  QStringLiteral("eram"), QStringLiteral("iram")  },
        { QStringLiteral("asse"),  QStringLiteral("esse"), QStringLiteral("isse")  },
        { QStringLiteral("assem"), QStringLiteral("essem"),QStringLiteral("issem") },
        { QStringLiteral("ei"),    QStringLiteral("i")     },
        { QStringLiteral("amos"),  QStringLiteral("emos"), QStringLiteral("imos")  },
        { QStringLiteral("aremos"),QStringLiteral("eremos"),QStringLiteral("iremos")},
        { QStringLiteral("ará"),   QStringLiteral("erá"),  QStringLiteral("irá")   },
        { QStringLiteral("arão"),  QStringLiteral("erão"), QStringLiteral("irão")  },
        { QStringLiteral("am"),    QStringLiteral("em")    },
        { QStringLiteral("a"),     QStringLiteral("e")     },
        { QStringLiteral("as"),    QStringLiteral("es")    },
    };

    QStringList suffixes { formSuffix };
    for (const QStringList& g : kGroups) {
        if (!g.contains(formSuffix)) continue;
        for (const QString& alt : g)
            if (!suffixes.contains(alt)) suffixes << alt;
    }

    QString targetStem;
    for (const QString& inf : kInf) {
        if (target.endsWith(inf)) { targetStem = target.left(target.size() - inf.size()); break; }
    }
    // Alvo que não é verbo não tem como receber flexão verbal.
    if (targetStem.isEmpty()) return QString();

    for (const QString& suf : suffixes) {
        const QString cand = targetStem + suf;
        if (cand == target) continue;
        // O dicionário é o juiz: nunca sai palavra inventada.
        if (isCorrect(cand)) return cand;
    }
    return QString();
}

bool SpellChecker::addToPersonalDictionary(const QString& word)
{
    const QString trimmed = word.trimmed();
    if (trimmed.isEmpty()) return false;
    if (m_personal.contains(trimmed)) return true;
    m_personal.insert(trimmed);
    if (m_hunspell) {
        m_hunspell->add(trimmed.toStdString());
    }
    savePersonalDictionary();
    emit changed();
    return true;
}

void SpellChecker::setGlossaryWords(const QSet<QString>& words)
{
    if (m_glossary == words) return;
    m_glossary = words;
    emit changed();
}

QList<QPair<QString, QString>> SpellChecker::downloadableLanguages()
{
    QList<QPair<QString, QString>> result;
    for (const RemoteDict& r : kRemoteDicts) {
        const QString code = QString::fromLatin1(r.lang);
        if (!isInstalled(code)) result.append({code, QString::fromUtf8(r.label)});
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return QString::localeAwareCompare(a.second, b.second) < 0;
    });
    return result;
}

QList<QPair<QString, QString>> SpellChecker::availableLanguages()
{
    QList<QPair<QString, QString>> result;
    QStringList vistos;
    for (const QString& base : { assetsSpellDir(), downloadedSpellDir() }) {
        if (base.isEmpty()) continue;
        QDir d(base);
        const QStringList subdirs = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString& sub : subdirs) {
            if (vistos.contains(sub) || !isInstalled(sub)) continue;
            vistos.append(sub);
            result.append({sub, labelFor(sub)});
        }
    }
    std::sort(result.begin(), result.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    return result;
}

void SpellChecker::loadHunspell()
{
    unloadHunspell();
    if (m_lang.isEmpty()) return;

    const QString dir = dictionaryDir(m_lang);
    if (dir.isEmpty()) {
        qWarning("SpellChecker: dictionary not found for '%s'", qUtf8Printable(m_lang));
        return;
    }
    const QString affPath = dir + QStringLiteral("/index.aff");
    const QString dicPath = dir + QStringLiteral("/index.dic");

    const QByteArray affBytes = hunspellPathString(affPath).toLocal8Bit();
    const QByteArray dicBytes = hunspellPathString(dicPath).toLocal8Bit();
    m_hunspell = new Hunspell(affBytes.constData(), dicBytes.constData());

    // Reaplica palavras do dicionário pessoal já carregado.
    for (const QString& w : m_personal) {
        m_hunspell->add(w.toStdString());
    }
}

void SpellChecker::unloadHunspell()
{
    if (m_hunspell) {
        delete m_hunspell;
        m_hunspell = nullptr;
    }
}

QString SpellChecker::personalDictPath() const
{
    if (m_projectRoot.isEmpty()) return QString();
    return m_projectRoot + QStringLiteral("/spell/custom.dic");
}

void SpellChecker::loadPersonalDictionary()
{
    const QString path = personalDictPath();
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.exists() || !f.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QTextStream ts(&f);
    ts.setEncoding(QStringConverter::Utf8);
    while (!ts.atEnd()) {
        const QString line = ts.readLine().trimmed();
        if (!line.isEmpty() && !line.startsWith(QLatin1Char('#'))) {
            m_personal.insert(line);
        }
    }
}

void SpellChecker::savePersonalDictionary()
{
    const QString path = personalDictPath();
    if (path.isEmpty()) return;
    QFileInfo fi(path);
    QDir().mkpath(fi.absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        qWarning("SpellChecker: failed to write %s", qUtf8Printable(path));
        return;
    }
    QTextStream ts(&f);
    ts.setEncoding(QStringConverter::Utf8);
    ts << "# Qenna Writer — dicionário pessoal do projeto\n";
    QStringList sorted = m_personal.values();
    sorted.sort(Qt::CaseInsensitive);
    for (const QString& w : sorted) {
        ts << w << "\n";
    }
}

QString SpellChecker::assetsSpellDir()
{
    QString dir = appAssetsDir() + QStringLiteral("/spell");
    if (QDir(dir).exists()) return dir;
#ifdef DEV_ASSETS_DIR
    dir = QString::fromUtf8(DEV_ASSETS_DIR) + QStringLiteral("/spell");
    if (QDir(dir).exists()) return dir;
#endif
    return QString();
}
