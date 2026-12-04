#include "SystemKit.h"

#include "WorldCatalog.h"

#include <QCoreApplication>
#include <functional>

#ifndef QT_TRANSLATE_NOOP
#define QT_TRANSLATE_NOOP(ctx, s) s
#endif

namespace SystemKit {

namespace {

QString tr(const char* s) { return QCoreApplication::translate("SystemKit", s); }

struct RawRule { const char* name; const char* hint; };
struct RawSection { const char* name; QList<RawRule> rules; };

const QHash<QString, QList<RawSection>>& raw()
{
    static const QHash<QString, QList<RawSection>> t{
        {QStringLiteral("magic"), {
            {QT_TRANSLATE_NOOP("SystemKit", "A fonte"), {
                {QT_TRANSLATE_NOOP("SystemKit", "De onde vem"),
                 QT_TRANSLATE_NOOP("SystemKit", "De onde vem o poder? É dom, estudo, herança ou pacto?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Quem pode usar"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem nasce com o dom, e quem nunca vai ter?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "O uso"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Como se faz"),
                 QT_TRANSLATE_NOOP("SystemKit", "Gesto, palavra, objeto, ritual? O que o leitor vê acontecer?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Como se aprende"),
                 QT_TRANSLATE_NOOP("SystemKit", "Escola, mestre ou sozinho? Quanto tempo leva?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "O preço"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Custo"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que a pessoa perde ao usar? Força, calor, memória, anos de vida?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Limites"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que essa magia não consegue fazer de jeito nenhum?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "No mundo"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Como o mundo reage"),
                 QT_TRANSLATE_NOOP("SystemKit", "É crime, é sagrado, é coisa de todo dia?")}}}}},
        {QStringLiteral("politics"), {
            {QT_TRANSLATE_NOOP("SystemKit", "O poder"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Quem governa"),
                 QT_TRANSLATE_NOOP("SystemKit", "Uma pessoa, um conselho, uma assembleia?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Como se chega ao poder"),
                 QT_TRANSLATE_NOOP("SystemKit", "Nascimento, voto, força, compra?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Quem tem voz"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem pode votar, opinar ou pedir audiência?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "Os limites"), {
                {QT_TRANSLATE_NOOP("SystemKit", "O que o governante não pode"),
                 QT_TRANSLATE_NOOP("SystemKit", "Existe lei acima dele?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Como se tira alguém do poder"),
                 QT_TRANSLATE_NOOP("SystemKit", "Eleição, golpe, morte, julgamento?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "A lei"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Crimes graves"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que é crime grave e qual é a pena?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Quem julga"),
                 QT_TRANSLATE_NOOP("SystemKit", "Juízes, sacerdotes, o próprio governante?")}}}}},
        {QStringLiteral("religion"), {
            {QT_TRANSLATE_NOOP("SystemKit", "A crença"), {
                {QT_TRANSLATE_NOOP("SystemKit", "O que se adora"),
                 QT_TRANSLATE_NOOP("SystemKit", "Um deus, vários, um princípio, os ancestrais?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Como o mundo começou"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que a fé conta sobre a origem de tudo?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "A prática"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Ritos e festas"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que os fiéis fazem, e quando?")},
                {QT_TRANSLATE_NOOP("SystemKit", "O clero"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem fala pela fé, e como se entra?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Proibições"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que o fiel não pode fazer de jeito nenhum?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "No mundo"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Fé e poder"),
                 QT_TRANSLATE_NOOP("SystemKit", "A religião manda no governo, obedece ou briga com ele?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Quem abandona a fé"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que acontece com o apóstata?")}}}}},
        {QStringLiteral("social"), {
            {QT_TRANSLATE_NOOP("SystemKit", "A estrutura"), {
                {QT_TRANSLATE_NOOP("SystemKit", "As camadas"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quais são as camadas da sociedade, de cima a baixo?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Onde se nasce"),
                 QT_TRANSLATE_NOOP("SystemKit", "Como se decide em qual camada alguém nasce?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Subir ou cair"),
                 QT_TRANSLATE_NOOP("SystemKit", "Dá pra mudar de camada? Como?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "O convívio"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Família e casamento"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem casa com quem? Quem decide?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Honra e vergonha"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que dá honra? O que envergonha uma família inteira?")}}}}},
        {QStringLiteral("economy"), {
            {QT_TRANSLATE_NOOP("SystemKit", "A base"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Moeda"),
                 QT_TRANSLATE_NOOP("SystemKit", "Com o que se paga? Metal, sal, troca, crédito?")},
                {QT_TRANSLATE_NOOP("SystemKit", "O que se produz"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que esta terra faz bem, e o que precisa comprar de fora?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "As regras"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Impostos"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem cobra, de quem e quanto?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Propriedade"),
                 QT_TRANSLATE_NOOP("SystemKit", "A terra é de quem? Dá pra comprar e vender?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "As pessoas"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Ricos e pobres"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem enriquece, e por quê?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Comércio de fora"),
                 QT_TRANSLATE_NOOP("SystemKit", "Com quem se negocia, e por qual caminho?")}}}}},
        {QStringLiteral("military"), {
            {QT_TRANSLATE_NOOP("SystemKit", "A força"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Tamanho"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quantos lutam, e de que tipo? Infantaria, cavalaria, navios?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Quem serve"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem pode ou é obrigado a servir? Como se entra?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "O comando"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Hierarquia"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem manda em quem?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Quem declara guerra"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem decide ir à guerra, e quem pode impedir?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "A guerra"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Armas e táticas"),
                 QT_TRANSLATE_NOOP("SystemKit", "Como esse povo luta?")},
                {QT_TRANSLATE_NOOP("SystemKit", "O que é proibido"),
                 QT_TRANSLATE_NOOP("SystemKit", "Existe código de guerra? O que é covardia?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Desertores"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que acontece com quem foge?")}}}}},
        {QStringLiteral("technology"), {
            {QT_TRANSLATE_NOOP("SystemKit", "O nível"), {
                {QT_TRANSLATE_NOOP("SystemKit", "O que existe"),
                 QT_TRANSLATE_NOOP("SystemKit", "Até onde chegou a técnica? Metal, máquinas, energia?")},
                {QT_TRANSLATE_NOOP("SystemKit", "O que ainda não existe"),
                 QT_TRANSLATE_NOOP("SystemKit", "Pólvora, imprensa, eletricidade? O que o leitor pode esperar e não vai ver?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "O uso"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Quem tem acesso"),
                 QT_TRANSLATE_NOOP("SystemKit", "A técnica é de todos ou de poucos?")},
                {QT_TRANSLATE_NOOP("SystemKit", "O que move as máquinas"),
                 QT_TRANSLATE_NOOP("SystemKit", "Água, vento, vapor, magia, músculo?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "A mudança"), {
                {QT_TRANSLATE_NOOP("SystemKit", "O que está nascendo"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que está sendo inventado agora?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Como o mundo vê a novidade"),
                 QT_TRANSLATE_NOOP("SystemKit", "Medo, entusiasmo, proibição?")}}}}},
        {QStringLiteral("cosmology"), {
            {QT_TRANSLATE_NOOP("SystemKit", "A forma"), {
                {QT_TRANSLATE_NOOP("SystemKit", "O mundo"),
                 QT_TRANSLATE_NOOP("SystemKit", "Plano, redondo, uma ilha no vazio, um entre muitos?")},
                {QT_TRANSLATE_NOOP("SystemKit", "O que há além do céu"),
                 QT_TRANSLATE_NOOP("SystemKit", "Estrelas, deuses, outros mundos, nada?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "As leis"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Tempo e estações"),
                 QT_TRANSLATE_NOOP("SystemKit", "O tempo corre igual em todo lugar? Como são as estações?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Depois da morte"),
                 QT_TRANSLATE_NOOP("SystemKit", "Para onde vai quem morre? Alguém já voltou?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "As forças"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Deuses e forças"),
                 QT_TRANSLATE_NOOP("SystemKit", "Os deuses existem de verdade, ou só na fé?")}}}}},
        {QStringLiteral("faction"), {
            {QT_TRANSLATE_NOOP("SystemKit", "Quem são"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Propósito"),
                 QT_TRANSLATE_NOOP("SystemKit", "Pra que essa organização existe?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Como se entra"),
                 QT_TRANSLATE_NOOP("SystemKit", "Convite, prova, nascimento, compra?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Como se sai"),
                 QT_TRANSLATE_NOOP("SystemKit", "Dá pra sair? O que custa?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "O comando"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Hierarquia"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quais são os postos, de cima a baixo?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Como se decide"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem dá a palavra final?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "Os segredos"), {
                {QT_TRANSLATE_NOOP("SystemKit", "O que só os de dentro sabem"),
                 QT_TRANSLATE_NOOP("SystemKit", "Qual é o segredo da casa?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Sinais e símbolos"),
                 QT_TRANSLATE_NOOP("SystemKit", "Como um membro reconhece outro?")}}}}},
        {QStringLiteral("lineage"), {
            {QT_TRANSLATE_NOOP("SystemKit", "Quem herda"), {
                {QT_TRANSLATE_NOOP("SystemKit", "A regra"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem herda primeiro?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Sem herdeiro"),
                 QT_TRANSLATE_NOOP("SystemKit", "Se a linha direta acaba, pra quem vai?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Mulheres herdam?"),
                 QT_TRANSLATE_NOOP("SystemKit", "Herdam, herdam depois, ou nunca?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "As exceções"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Bastardos e adotados"),
                 QT_TRANSLATE_NOOP("SystemKit", "Contam na linha, ou não?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Herdeiro criança"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem governa até ele crescer?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "A perda"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Como se perde o direito"),
                 QT_TRANSLATE_NOOP("SystemKit", "Crime, renúncia, loucura, exílio?")}}}}},
        {QStringLiteral("mythology"), {
            {QT_TRANSLATE_NOOP("SystemKit", "Os mitos"), {
                {QT_TRANSLATE_NOOP("SystemKit", "A criação"),
                 QT_TRANSLATE_NOOP("SystemKit", "Como o mito conta o começo de tudo?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Heróis e monstros"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem são as figuras das lendas?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "A verdade"), {
                {QT_TRANSLATE_NOOP("SystemKit", "O que é verdade"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que aconteceu mesmo, e o que é exagero? Só você sabe.")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "O uso"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Quem conta"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem guarda essas histórias, e quando elas são contadas?")}}}}},
        {QStringLiteral("other"), {
            {QT_TRANSLATE_NOOP("SystemKit", "A base"), {
                {QT_TRANSLATE_NOOP("SystemKit", "O que é"),
                 QT_TRANSLATE_NOOP("SystemKit", "Em uma frase, o que é este sistema?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Como funciona"),
                 QT_TRANSLATE_NOOP("SystemKit", "Qual é o mecanismo, passo a passo?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "Os limites"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Regras que não se quebram"),
                 QT_TRANSLATE_NOOP("SystemKit", "O que nunca pode acontecer?")},
                {QT_TRANSLATE_NOOP("SystemKit", "Exceções"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quando a regra cede, e por quê?")}}},
            {QT_TRANSLATE_NOOP("SystemKit", "No mundo"), {
                {QT_TRANSLATE_NOOP("SystemKit", "Quem é afetado"),
                 QT_TRANSLATE_NOOP("SystemKit", "Quem vive sob este sistema, e o que sente?")}}}}},
    };
    return t;
}

} // namespace

const ConstrutorStore::Category& category(const QString& id)
{
    const auto& all = ConstrutorStore::categories();
    for (const auto& c : all) if (c.id == id) return c;
    return all.last();   // "other"
}

QColor color(const QString& categoryId)
{
    static const QHash<QString, QColor> c{
        {"magic", QColor("#c7a3d9")}, {"politics", QColor("#6e9bd1")}, {"religion", QColor("#e3b56b")},
        {"social", QColor("#e39a8a")}, {"economy", QColor("#d6c08a")}, {"military", QColor("#e0604f")},
        {"technology", QColor("#8fb3c9")}, {"cosmology", QColor("#9aa6e0")}, {"faction", QColor("#b98fd6")},
        {"lineage", QColor("#d97757")}, {"mythology", QColor("#8fbf9f")}, {"other", QColor("#aca69a")}};
    return c.value(category(categoryId).id, QColor("#aca69a"));
}

QPixmap icon(const QString& categoryId, const QColor& col, int px, qreal dpr)
{
    return WorldCatalog::icon(QStringLiteral("c_") + category(categoryId).id, col, px, dpr);
}

QString usersLabel(const QString& categoryId)
{
    static const QHash<QString, const char*> l{
        {"magic", QT_TRANSLATE_NOOP("SystemKit", "Praticantes")}, {"politics", QT_TRANSLATE_NOOP("SystemKit", "Quem exerce")},
        {"religion", QT_TRANSLATE_NOOP("SystemKit", "Clero")}, {"social", QT_TRANSLATE_NOOP("SystemKit", "Quem está no topo")},
        {"economy", QT_TRANSLATE_NOOP("SystemKit", "Quem lucra")}, {"military", QT_TRANSLATE_NOOP("SystemKit", "Comandantes")},
        {"technology", QT_TRANSLATE_NOOP("SystemKit", "Quem domina")}, {"cosmology", QT_TRANSLATE_NOOP("SystemKit", "Quem estuda")},
        {"faction", QT_TRANSLATE_NOOP("SystemKit", "Membros")}, {"lineage", QT_TRANSLATE_NOOP("SystemKit", "Herdeiros")},
        {"mythology", QT_TRANSLATE_NOOP("SystemKit", "Quem conta")}, {"other", QT_TRANSLATE_NOOP("SystemKit", "Quem usa")}};
    return tr(l.value(category(categoryId).id, QT_TRANSLATE_NOOP("SystemKit", "Quem usa")));
}

int middleStop(const QString& categoryId)
{
    return qMax(0, int(category(categoryId).waypoints.size() - 1) / 2);
}

int clampStop(const QString& categoryId, int index)
{
    return qBound(0, index, qMax(0, int(category(categoryId).waypoints.size()) - 1));
}

QList<TplSection> templateFor(const QString& categoryId)
{
    QList<TplSection> out;
    const auto& t = raw();
    auto it = t.constFind(category(categoryId).id);
    if (it == t.cend()) it = t.constFind(QStringLiteral("other"));
    for (const auto& s : *it) {
        TplSection sec{tr(s.name), {}};
        for (const auto& r : s.rules) sec.rules.append({tr(r.name), tr(r.hint)});
        out.append(sec);
    }
    return out;
}

int templateRuleCount(const QString& categoryId)
{
    int n = 0;
    for (const auto& s : templateFor(categoryId)) n += s.rules.size();
    return n;
}

QList<ConstrutorStore::Draft> templateDrafts(const QString& categoryId)
{
    QList<ConstrutorStore::Draft> out;
    for (const auto& s : templateFor(categoryId)) {
        ConstrutorStore::Draft sec;
        sec.name = s.name;
        sec.type = ConstrutorStore::NodeType::Section;
        for (const auto& r : s.rules) {
            ConstrutorStore::Draft d;
            d.name = r.name;
            d.hint = r.hint;
            d.type = ConstrutorStore::NodeType::Rule;
            sec.children.append(d);
        }
        out.append(sec);
    }
    return out;
}

QString roman(int index)
{
    static const QStringList r{"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII",
                               "XIII", "XIV", "XV", "XVI", "XVII", "XVIII", "XIX", "XX"};
    return index >= 0 && index < r.size() ? r[index] : QString::number(index + 1);
}

QHash<QString, QString> numbering(const QList<ConstrutorStore::Node>& nodes)
{
    using NT = ConstrutorStore::NodeType;
    QHash<QString, QString> m;
    int art = 0;
    // seção filha (Construtor antigo) é transparente: leva "§" e as regras dela
    // seguem a contagem de quem está em volta
    std::function<void(const QList<ConstrutorStore::Node>&, const QString&, int&)> sub =
        [&](const QList<ConstrutorStore::Node>& list, const QString& pre, int& k) {
            for (const auto& r : list) {
                if (r.type == NT::Section) { m.insert(r.id, QStringLiteral("§")); sub(r.children, pre, k); continue; }
                const QString no = pre + QLatin1Char('.') + QString::number(++k);
                m.insert(r.id, no);
                int kk = 0;
                sub(r.children, no, kk);
            }
        };
    std::function<void(const QList<ConstrutorStore::Node>&)> top = [&](const QList<ConstrutorStore::Node>& list) {
        for (const auto& r : list) {
            if (r.type == NT::Section) { m.insert(r.id, QStringLiteral("§")); top(r.children); continue; }
            m.insert(r.id, tr("Art. %1").arg(++art));
            int k = 0;
            sub(r.children, QString::number(art), k);
        }
    };
    int si = 0;
    for (const auto& n : nodes) {
        if (n.type == NT::Section) {
            m.insert(n.id, roman(si++));
            top(n.children);
        } else {
            m.insert(n.id, tr("Art. %1").arg(++art));
            int k = 0;
            sub(n.children, QString::number(art), k);
        }
    }
    return m;
}

int countRules(const QList<ConstrutorStore::Node>& nodes, bool hideSecret)
{
    int n = 0;
    for (const auto& x : nodes) {
        if (hideSecret && x.secret) continue;
        if (x.type == ConstrutorStore::NodeType::Rule) ++n;
        n += countRules(x.children, hideSecret);
    }
    return n;
}

int countSections(const QList<ConstrutorStore::Node>& nodes)
{
    int n = 0;
    for (const auto& x : nodes) if (x.type == ConstrutorStore::NodeType::Section) ++n;
    return n;
}

QString ruleLabel(const ConstrutorStore::System& sys, const QString& nodeId)
{
    const auto m = numbering(sys.nodes);
    const QString no = m.value(nodeId);
    if (no.isEmpty()) return {};
    const auto* n = ConstrutorStore::findNodeIn(sys.nodes, nodeId);
    return n && !n->name.trimmed().isEmpty() ? no + QStringLiteral(" · ") + n->name : no;
}

} // namespace SystemKit
