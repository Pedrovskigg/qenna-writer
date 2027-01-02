#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonObject>
#include <QJsonArray>
#include <QPair>
#include <QStringList>
#include <functional>

// Fundo da folha (sugestão da Marley, 30/10): uma imagem ou uma cor por baixo
// do texto, por cima da cor da página. O livro dá o padrão; capítulo e cena
// herdam ("") a menos que tenham o deles ou digam "nenhum".
struct PageBackground {
    QString mode;                          // "" herda (no livro: nenhum) · "image" · "color" · "none"
    QString image;                         // "data:image/jpeg;base64,…"
    QString color;                         // hex
    int     opacity = 22;                  // 0..100: quanto aparece através do papel
    int     blur = 0;                      // px
    QString fit = QStringLiteral("cover"); // "cover" (folha toda) · "tile" (repetir) · "top" (só no topo)
    bool    fixed = false;                 // fica parada ao rolar (senão rola com o texto)
    bool isSet() const { return mode == QLatin1String("image") || mode == QLatin1String("color"); }
    bool operator==(const PageBackground& o) const
    {
        return mode == o.mode && image == o.image && color == o.color && opacity == o.opacity
            && blur == o.blur && fit == o.fit && fixed == o.fixed;
    }
};
QJsonObject pageBackgroundToJson(const PageBackground& b);
PageBackground pageBackgroundFromJson(const QJsonObject& o);

struct Variation {
    QString id;
    QString label;
    bool isPrimary = false;
};

struct Scene {
    QString id;
    QString title;
    int order = 0;
    QList<Variation> variations;
    QString activeVariationId;
    QString timeMarker;   // "quando se passa" (tempo da história) — Mira 2
    QString summary;      // resumo opcional — alimenta a descrição na Timeline
    // Gatilho explícito de POV pras ramificações automáticas da Timeline: "esta
    // cena não é do narrador / é de outro POV". Só relevante em obras com um
    // Element narrador definido.
    bool povOther = false;
    // Estágio de produção da cena (WorkStatus::id) — "" = não definido.
    // Só existe pro Outline Mode; o editor ignora.
    QString status;
    PageBackground background;   // "" = herda do capítulo
};

// Tipo de unidade narrativa (Capítulo/Prólogo/Epílogo/Interlúdio). Catálogo
// fixo em código (ver ProjectModel::chapterTypes()), mesmo padrão idiomático
// de ElementType (ElementsStore.h) — id+label, sem enum C++.
struct ChapterType {
    QString id;    // "chapter" | "prologue" | "epilogue" | "interlude"
    QString label; // rótulo fixo, já traduzido
};

// Estágio de produção de um capítulo/cena. Catálogo fixo em código (ver
// ProjectModel::workStatuses()), mesmo padrão idiomático de ChapterType —
// id+label, sem enum C++. Diferente de ChapterType, aqui "" (não definido) é
// um valor legítimo e é o padrão: o app não presume estágio nenhum pra texto
// que o usuário nunca classificou.
struct WorkStatus {
    QString id;    // "draft" | "revised" | "final"
    QString label; // rótulo fixo, já traduzido
    QString color; // cor da pílula na grade do Outline
};

struct Chapter {
    QString id;
    QString manuscriptId;
    QString title;
    QString file;
    int order = 0;
    QList<Scene> scenes;
    QString timeMarker;   // "quando se passa" (tempo da história) — Mira 2
    QString summary;      // resumo opcional — alimenta a descrição na Timeline
    bool povOther = false; // mesmo gatilho de POV, no nível de capítulo (sem cenas)
    QString type = QStringLiteral("chapter"); // ChapterType::id, ou "custom"
    QString typeLabel;    // rótulo livre digitado pelo usuário quando type=="custom"
    // Estágio de produção do capítulo (WorkStatus::id) — "" = não definido.
    QString status;
    // Narrador do capítulo (Element::id) — definido pelo usuário na gaveta de
    // Manuscritos (ferramenta "POV à vista"). "" = não definido.
    QString pov;
    // Vinheta do capítulo (Índice ilustrado, Temporadas): família escolhida
    // ("city", "flames"…; "" = a do livro ou automática) e imagem própria
    // ("data:image/jpeg;base64,…"; vazia = desenho gerado).
    QString vignette;
    QString vignetteImage;
    // Cor do desenho (hex); "" = a da Parte ou a do livro.
    QString vignetteColor;
    PageBackground background;   // "" = herda do livro
};

// Parte (ou ato) de um manuscrito: começa num capítulo e vai até o começo da
// próxima parte. Guardar só o INÍCIO mantém a gaveta sempre na ordem de
// leitura — reordenar capítulos muda quem está em cada parte, sem nunca
// embaralhar a lista.
struct ManuscriptPart {
    QString id;
    QString title;
    QString color;          // hex
    QString startChapterId;
};

struct Manuscript {
    QString id;
    QString title;
    QString html;
    QString storyStartMarker; // "quando a história se passa" — data-base da Timeline
    QString synopsis;         // sinopse própria, opcional — vazio cai no fallback do projeto
    QString coverDataUrl;     // capa própria, opcional — "data:image/jpeg;base64,..."
    QList<ManuscriptPart> parts; // partes/atos (gaveta de Manuscritos), na ordem de leitura
    QString vignette;         // família de vinheta do livro todo; "" = automática por capítulo
    PageBackground background; // fundo de todos os capítulos ("Usar em todos os capítulos")
};

// Grupo de documentos (LeftBar → Grupos; território do mapa). Desde 27/10 é uma
// árvore: um grupo pode morar dentro de outro, e os documentos do pai valem pros
// filhos ("Vindo de cima"). Lugar = tem chão (reino, vila, planeta); Social =
// gente (família, facção, ordem). "Atua em": lugares onde um grupo se espalha
// sem morar lá (a Liga Mercante mora em Ardena e atua em Quime).
struct Group {
    QString id;
    QString title;
    QString color;
    QString parentId;                          // vazio = solto, no topo
    QString kind = QStringLiteral("place");    // "place" · "social"
    bool map = false;                          // o grupo de um mapa (os territórios nascem dentro dele)
    QStringList actsIn;                        // ids de grupos Lugar
    bool social() const { return kind == QLatin1String("social"); }
};

struct Folder {
    QString id;
    QString title;
    QString parentId;
    QString markerId;
};

// Campo de uma ficha de personagem estruturada (formulário). Ver CharacterSheet.
struct SheetField {
    QString id;
    QString label;                            // rótulo exibido em negrito
    QString kind = QStringLiteral("text");    // "data" (linha curta) | "text" (área rica/html)
    QString value;                            // texto puro p/ "data"; html p/ "text"
    QString column = QStringLiteral("left");  // "left" | "right" (distribuição entre colunas)
    int order = 0;                            // ordem dentro da coluna
};

// Ficha estruturada de personagem: alternativa ao documento livre (html).
// Foto/nome/apelido NÃO ficam aqui — vêm do Element vinculado (elementId).
struct CharacterSheet {
    int columns = 2;            // leiaute antigo (1 ou 2 colunas); só lido pra compatibilidade
    // Forma de exibição: "dossie" | "infobox" | "prontuario" | "revista" | "abas". Vazio = ainda não
    // escolhida (a ficha adota a última forma usada ao abrir).
    QString layout;
    // A fala em destaque da forma Revista, escolhida no botão direito ("Usar como destaque").
    // Vazio = a primeira fala da seção de diálogos.
    QString quote;
    QList<SheetField> fields;
    bool isEmpty() const { return fields.isEmpty(); }
};

struct DrawerItem {
    QString id;
    QString title;
    QString folderId;
    QString markerId;
    QString elementId;
    QString elementType;
    QString elementIcon;
    QString file;
    QString html;
    bool hasInlineHtml = false;
    bool isChapter = false;
    QString chapterRef;
    QString role;
    // Campos de consistência narrativa (só usados em gavetas de personagem)
    QString charStatus;
    QString charStatusDetail;
    QString charLocation;
    // Origem/Local atual do Criador de Mundos — guardam o ID do Território
    // (TerritorioStore::Territorio), não o nome em texto solto como
    // charLocation acima. O label é sempre resolvido ao vivo a partir do ID,
    // então renomear o território não deixa referência órfã/desatualizada.
    QString origemTerritorioId;
    QString localAtualTerritorioId;
    // Ficha estruturada (formulário). Quando isSheet=true, o documento é a ficha
    // (sheet) em vez do html livre.
    bool isSheet = false;
    CharacterSheet sheet;
    // Tags livres (29/10): "guerra", "monarquia"... A mesma tag em documentos,
    // lugares e sistemas do Criador de Mundos e memórias do Pensário; o Explorar
    // do mapa filtra por ela.
    QStringList tags;
};

struct Drawer {
    QString key;
    QString title;
    QString color;
    QString drawerIcon;
    QString drawerElementType;
    QString drawerElementIcon;
    QList<Folder> folders;
    QList<DrawerItem> items;
    // false: pastas em ordem alfabética (o de sempre). Vira true na primeira vez
    // que a pessoa arrasta uma pasta: aí vale a ordem da lista.
    bool manualFolderOrder = false;
};

struct CharacterBond {
    QString id;
    QString drawerKey;
    QString fromItemId;
    QString toItemId;
    QString type;
    QString description;
    QString color;
};

class ProjectModel : public QObject {
    Q_OBJECT
public:
    explicit ProjectModel(QObject* parent = nullptr);

    QString projectName() const { return m_projectName; }
    const QList<Manuscript>& manuscripts() const { return m_manuscripts; }
    const QList<Chapter>& chapters() const { return m_chapters; }
    const QList<Drawer>& drawers() const { return m_drawers; }
    QString activeManuscriptId() const { return m_activeManuscriptId; }
    QString activeChapterId() const { return m_activeChapterId; }
    QJsonObject settings() const { return m_settings; }
    QJsonObject ui() const { return m_ui; }
    QJsonObject dataExtras() const { return m_dataExtras; }

    bool firstLineIndentEnabled() const;
    void setFirstLineIndentEnabled(bool enabled);

    int paragraphSpacingBefore() const;
    void setParagraphSpacingBefore(int px);

    int paragraphSpacingAfter() const;
    void setParagraphSpacingAfter(int px);

    int lineHeightPercent() const;
    void setLineHeightPercent(int percent);

    QString fontFamily() const;
    void setFontFamily(const QString& family);

    qreal fontSize() const;
    void setFontSize(qreal pt);

    // "" = corretor desligado; "pt_BR", "en_US", ... = idioma do dicionário;
    // "app" = acompanha o idioma da interface (padrão de projeto novo).
    // spellLanguage() já devolve o código resolvido, pronto pra usar;
    // spellLanguageSetting() devolve o valor cru, pra mostrar a escolha na UI.
    QString spellLanguage() const;
    QString spellLanguageSetting() const;
    void setSpellLanguage(const QString& code);

    // Mostrar popup de marcador/resumo ao criar cena nova via "----". Pode ser
    // desligado com "não mostrar novamente" no próprio popup e religado aqui.
    bool showScenePopupOnHr() const;
    void setShowScenePopupOnHr(bool enabled);

    // Trilhas automáticas de personagem (legado) — substituídas pela presença
    // exibida direto no evento de capítulo/cena + filtro por personagem.
    // Desligado por padrão; pode ser religado na topbar da Timeline.
    bool legacyCharacterTracksEnabled() const;
    void setLegacyCharacterTracksEnabled(bool enabled);

    void setProjectName(const QString& name);
    void setManuscripts(const QList<Manuscript>& list);
    void setChapters(const QList<Chapter>& list);
    void setDrawers(const QList<Drawer>& list);
    void setActiveManuscriptId(const QString& id);
    void setActiveChapterId(const QString& id);
    void setGroups(const QList<Group>& list);
    void setSettings(const QJsonObject& s);
    // Só a chave "wordCounter". O contador grava o progresso enquanto a pessoa
    // escreve: o settingsChanged faria o Manuscrito reconstruir a lista de
    // capítulos a cada gravação (135 ms por segundo de digitação num Pentium).
    void setWordCounterSettings(const QJsonObject& wc);
    void setUi(const QJsonObject& u);
    void setDataExtras(const QJsonObject& d);

    // Semeia drawers iniciais do projeto a partir de um template. Compat com
    // os templates do Mira 1 (buildTemplateDrawers em App.jsx).
    // templateId: "blank" | "basic" | "advanced".
    void seedFromTemplate(const QString& templateId);

    void addDrawer(const Drawer& drawer);
    bool addDrawerItem(const QString& drawerKey, const DrawerItem& item);
    bool addDrawerFolder(const QString& drawerKey, const Folder& folder);
    bool moveDrawerItem(const QString& drawerKey, const QString& itemId, const QString& newFolderId);
    bool moveDrawerItemToDrawer(const QString& srcDrawerKey, const QString& itemId,
                                const QString& destDrawerKey, const QString& destFolderId);
    bool moveDrawerFolder(const QString& drawerKey, const QString& folderId, const QString& newParentId);
    bool renameDrawerFolder(const QString& drawerKey, const QString& folderId, const QString& title);
    // Arrasta a pasta pra antes/depois de outra (e pro mesmo nível dela).
    bool reorderDrawerFolder(const QString& drawerKey, const QString& folderId,
                             const QString& targetFolderId, bool before);
    // Pastas filhas de parentId na ordem em que aparecem na tela.
    static QList<Folder> childFolders(const Drawer& d, const QString& parentId);
    bool reorderDrawer(const QString& drawerKey, int targetIndex);
    bool reorderDrawerItem(const QString& drawerKey, const QString& itemId, int targetIndex);
    bool removeDrawerItem(const QString& itemId);
    // Lixeira dos itens (14/12): o item sai da gaveta com os vínculos dele e fica guardado no projeto
    // (data.drawerTrash). Restaurar devolve pra mesma gaveta (ou pra uma do mesmo tipo) e os vínculos voltam.
    // extra: o que quem manda guarda junto (o Criador guarda o elemento) e recebe de volta ao restaurar.
    struct TrashedItem { QString id, title, elementType, drawerKey, role, image; bool isSheet = false; qint64 trashedAt = 0; };
    QList<TrashedItem> trashedDrawerItems() const;
    bool trashDrawerItem(const QString& itemId, const QJsonObject& extra = {});
    // fallbackKey: se a gaveta de origem não existe mais, volta pra esta (a que abriu a lixeira).
    bool restoreDrawerItem(const QString& itemId, QJsonObject* extraOut = nullptr, const QString& fallbackKey = QString());
    // "Excluir de vez", só de dentro da lixeira: some da lixeira (o arquivo do texto, se houver, fica no disco).
    bool purgeDrawerItem(const QString& itemId);
    bool removeDrawerFolder(const QString& drawerKey, const QString& folderId);
    bool removeDrawer(const QString& drawerKey);
    bool drawerIsEmpty(const QString& drawerKey) const;
    bool updateDrawer(const QString& drawerKey, const QString& title, const QString& color,
                      const QString& iconId, const QString& elementType, const QString& elementIcon);
    const Drawer* findDrawer(const QString& key) const;

    // Detalhes da obra (autor, gêneros, sinopse, capa). Compat com Mira 1:
    // ficam em data.projectDetails no JSON, preservados pelo m_dataExtras.
    QString projectAuthor() const;
    QString projectGenres() const;
    QString projectSynopsis() const;
    QString projectCoverDataUrl() const;
    void setProjectDetails(const QString& name, const QString& author,
                           const QString& genres, const QString& synopsis,
                           const QString& coverDataUrl);
    // Capa rápida (QuickCover): a versão sem texto (coverBg, a textura do menu
    // principal) e os ajustes pra reabrir. Chamar DEPOIS de setProjectDetails,
    // que apaga os dois quando a capa muda por outro caminho.
    void setProjectCoverExtras(const QString& coverBgDataUrl, const QJsonObject& quickCover);
    QJsonObject projectQuickCover() const;

    // Título/sinopse/capa "em vigor" de um manuscrito: o próprio dado do
    // manuscrito se preenchido, senão o do projeto. manuscriptId vazio ou
    // não encontrado também cai no fallback do projeto.
    QString manuscriptEffectiveTitle(const QString& manuscriptId) const;
    QString manuscriptEffectiveSynopsis(const QString& manuscriptId) const;
    QString manuscriptEffectiveCoverDataUrl(const QString& manuscriptId) const;

    // Capítulos do manuscrito dado, na ordem de leitura (campo order). Capítulos
    // com manuscriptId vazio são tratados como pertencentes ao manuscrito cujo
    // id bate (compatibilidade com projetos de manuscrito único legado).
    QList<const Chapter*> orderedChaptersForManuscript(const QString& manuscriptId) const;

    // Tipo do projeto: "book" (padrão) ou "screenplay".
    QString projectType() const { return m_projectType; }
    bool isScreenplay() const { return m_projectType == QStringLiteral("screenplay"); }
    void setProjectType(const QString& type);

    // Alinhamento padrão por escopo (int = Qt::AlignmentFlag value).
    // 0 = não definido (usa Left como fallback no editor).
    int defaultManuscriptAlignment() const;
    void setDefaultManuscriptAlignment(int alignment);
    int defaultDrawerAlignment() const;
    void setDefaultDrawerAlignment(int alignment);

    bool updateDrawerItemHtml(const QString& itemId, const QString& html);
    bool updateDrawerItemSheet(const QString& itemId, const CharacterSheet& sheet);
    bool updateDrawerItemMeta(const QString& itemId, const QString& title, const QString& role);
    bool setDrawerItemElement(const QString& itemId, const QString& elementType,
                              const QString& elementIcon, const QString& elementId);
    bool updateDrawerItemConsistency(const QString& itemId, const QString& status,
                                     const QString& statusDetail, const QString& location);
    // Origem/Local atual (Criador de Mundos) — guardam ID de Território, não
    // texto solto (ver comentário em DrawerItem). String vazia = sem território.
    bool updateDrawerItemTerritorios(const QString& itemId, const QString& origemTerritorioId,
                                     const QString& localAtualTerritorioId);
    // Limpa referências a um Território excluído (ver TerritorioStore::changed
    // orquestrado em MainWindow) — evita reproduzir com ID o mesmo bug que
    // charLocation tem com texto solto (referência que nunca se limpa).
    void clearTerritorioReferences(const QString& territorioId);
    const DrawerItem* findDrawerItem(const QString& itemId, QString* outDrawerKey = nullptr) const;

    const QList<Group>& groups() const { return m_groups; }
    const Group* findGroup(const QString& id) const;
    QString addGroup(const QString& title, const QString& color, const QString& parentId = QString(),
                     const QString& kind = QStringLiteral("place"));
    bool updateGroup(const QString& id, const QString& title, const QString& color);
    bool removeGroup(const QString& id);       // os filhos sobem um nível; os documentos ficam sem grupo
    // árvore
    bool setGroupParent(const QString& id, const QString& parentId);   // recusa ciclo (pai dentro do filho)
    bool setGroupKind(const QString& id, const QString& kind);
    bool setGroupMap(const QString& id, bool map);
    bool setGroupActsIn(const QString& id, const QStringList& places);
    QList<const Group*> groupChildren(const QString& parentId) const;   // na ordem do projeto; vazio = os soltos
    QList<const Group*> groupPath(const QString& id) const;             // da raiz até ele
    bool groupIsInside(const QString& id, const QString& ancestorId) const;   // ele mesmo conta
    QString groupPathText(const QString& id) const;                     // "Ardena › Império do Sol › Wely"
    // a lista em ordem de árvore (pai, filhos, netos...), com a profundidade de cada um
    QList<QPair<const Group*, int>> groupTree() const;
    bool setDrawerItemGroup(const QString& itemId, const QString& groupId);
    bool setDrawerItemTags(const QString& itemId, const QStringList& tags);
    // Vários itens de uma vez (seleção da gaveta, 01/01/2027): um aviso só no fim.
    struct ItemPlace { QString drawerKey; int index = -1; DrawerItem item; };
    QList<ItemPlace> drawerItemPlaces(const QStringList& ids) const;          // pra desfazer
    bool restoreDrawerItemPlaces(const QList<ItemPlace>& places);             // pasta, lugar na fila, grupo e tags
    bool moveDrawerItems(const QStringList& ids, const QString& destDrawerKey, const QString& destFolderId);
    bool reorderDrawerItems(const QString& drawerKey, const QStringList& ids, int targetIndex);
    bool editDrawerItems(const QStringList& ids, const std::function<void(DrawerItem&)>& fn);
    bool setDrawerFolderGroup(const QString& drawerKey, const QString& folderId, const QString& groupId);

    const QList<CharacterBond>& characterBonds() const { return m_characterBonds; }
    QList<CharacterBond> characterBondsForDrawer(const QString& drawerKey) const;
    // Todos os vínculos onde este item (personagem) participa, de qualquer
    // lado (from ou to) — usado pela área de Estatísticas (drill-down).
    QList<CharacterBond> characterBondsForItem(const QString& itemId) const;
    QString addCharacterBond(const QString& drawerKey, const QString& fromItemId,
                             const QString& toItemId, const QString& type,
                             const QString& description, const QString& color);
    bool updateCharacterBond(const QString& bondId, const QString& type,
                             const QString& description, const QString& color);
    bool removeCharacterBond(const QString& bondId);
    void removeBondsForItem(const QString& itemId);
    bool restoreCharacterBond(const CharacterBond& b);   // o desfazer: volta com o mesmo id (a direção pai/filho vem junto)
    void removeBondsForDrawer(const QString& drawerKey);
    const CharacterBond* findCharacterBond(const QString& bondId) const;

    void addManuscript(const Manuscript& manuscript);
    bool updateManuscriptTitle(const QString& id, const QString& title);
    bool updateManuscriptStoryStart(const QString& id, const QString& marker);
    bool updateManuscriptSynopsis(const QString& id, const QString& synopsis);
    bool updateManuscriptBackground(const QString& id, const PageBackground& bg);
    bool updateManuscriptCover(const QString& id, const QString& coverDataUrl);
    bool setManuscriptParts(const QString& id, const QList<ManuscriptPart>& parts);
    bool setManuscriptVignette(const QString& id, const QString& family);
    bool removeManuscript(const QString& id);
    const Manuscript* findManuscript(const QString& id) const;
    void addChapter(const Chapter& chapter);
    // Reatribui o manuscrito de um capítulo já existente e recalcula o
    // caminho de arquivo esperado — usado pra "adotar" um capítulo criado
    // solto (manuscriptId vazio, ver "Nova Ideia") assim que um manuscrito
    // de verdade é criado pra ele.
    bool reassignChapterManuscript(const QString& chapterId, const QString& newManuscriptId);
    bool updateChapterScenes(const QString& chapterId, const QList<Scene>& scenes);
    bool updateChapterTitle(const QString& chapterId, const QString& title);
    bool updateChapterTimeMarker(const QString& chapterId, const QString& marker);
    bool updateChapterSummary(const QString& chapterId, const QString& summary);
    bool updateChapterPovOther(const QString& chapterId, bool value);
    bool updateChapterType(const QString& chapterId, const QString& type, const QString& typeLabel);
    // "" limpa o estágio. Id fora do catálogo é recusado (retorna false) pra
    // não gravar lixo que a grade depois não sabe rotular.
    bool updateChapterStatus(const QString& chapterId, const QString& status);
    bool updateChapterPov(const QString& chapterId, const QString& elementId);
    bool updateChapterVignette(const QString& chapterId, const QString& family);
    bool updateChapterVignetteImage(const QString& chapterId, const QString& dataUrl);
    bool updateChapterVignetteColor(const QString& chapterId, const QString& color);
    bool updateChapterBackground(const QString& chapterId, const PageBackground& bg);
    // O fundo que vale de fato: a cena (sceneIndex >= 0) herda do capítulo, que
    // herda do livro. "nenhum" no caminho volta com mode "none" (folha lisa,
    // nem o do tema); vazio = ninguém escolheu, vale o do tema.
    PageBackground effectiveBackground(const QString& chapterId, int sceneIndex = -1) const;
    bool removeChapter(const QString& chapterId);

    // Catálogo fixo de tipos de capítulo (Capítulo/Prólogo/Epílogo/Interlúdio).
    // "custom" não entra aqui — não tem label fixo, usa Chapter::typeLabel.
    static QList<ChapterType> chapterTypes();
    // Catálogo fixo de estágios de produção (Rascunho/Revisado/Final), usado
    // pela coluna Status do Outline. "" (sem estágio) não entra aqui — é a
    // ausência de valor, não um item do catálogo.
    static QList<WorkStatus> workStatuses();
    // Label do estágio, ou string vazia pra "" e pra id desconhecido. Mesma
    // razão de retornar por valor que findChapterTypeLabel (ver lá).
    static QString findWorkStatusLabel(const QString& id);
    static QString findWorkStatusColor(const QString& id);
    // Label do tipo, ou string vazia se id desconhecido/"custom". Retorna por
    // valor (não ponteiro) de propósito: chapterTypes() monta uma lista nova
    // a cada chamada (ver comentário no .cpp), então um ponteiro pra dentro
    // dela ficaria pendurado assim que a função retornasse.
    static QString findChapterTypeLabel(const QString& id);
    // Nome do tipo sem número (label fixo do catálogo, ou typeLabel quando custom).
    QString chapterTypeName(const Chapter& chapter) const;
    // Rótulo de exibição completo: tipo + número, omitindo o número quando é
    // o único capítulo do seu tipo dentro do manuscrito (Capítulo é exceção:
    // sempre numerado, mesmo sozinho, igual ao comportamento anterior).
    QString chapterDisplayLabel(const Chapter& chapter) const;
    QString chapterDisplayLabel(const QString& chapterId) const;
    // Só o número formatado (arábico ou romano, ver romanChapterNumbers()),
    // sem a palavra do tipo — string vazia quando o capítulo não é numerado
    // (tipo especial sozinho no manuscrito). Usado quando o capítulo TEM
    // título: sidebar mostra "3 - Título" em vez de "Capítulo 3 — Título".
    QString chapterNumberLabel(const Chapter& chapter) const;
    static QString toRomanNumeral(int n);
    // Prévia do rótulo padrão pra um capítulo que ainda não existe (diálogo
    // de criação) ou que pode mudar de tipo antes de salvar (diálogo de
    // edição) — mesma regra de numeração de chapterDisplayLabel, mas sem
    // exigir que o capítulo já esteja em chapters(). excludeChapterId: id do
    // capítulo sendo editado (pra não contar ele duas vezes no bucket); vazio
    // no caso de criação.
    QString previewChapterDisplayLabel(const QString& manuscriptId, const QString& type,
                                        const QString& typeLabel, const QString& excludeChapterId) const;

    // Preferência de exibição (projeto): numerais romanos em vez de arábicos
    // pro número do capítulo. Afeta chapterDisplayLabel/chapterNumberLabel.
    bool romanChapterNumbers() const;
    void setRomanChapterNumbers(bool enabled);

    bool reorderChapter(const QString& chapterId, int targetIndex);
    bool updateSceneTitle(const QString& chapterId, int sceneIndex, const QString& title);
    bool updateSceneTimeMarker(const QString& chapterId, int sceneIndex, const QString& marker);
    bool updateSceneSummary(const QString& chapterId, int sceneIndex, const QString& summary);
    bool updateScenePovOther(const QString& chapterId, int sceneIndex, bool value);
    bool updateSceneBackground(const QString& chapterId, int sceneIndex, const PageBackground& bg);
    bool updateSceneStatus(const QString& chapterId, int sceneIndex, const QString& status);

    // Move a CENA (metadados) de um capítulo pro outro. Só mexe no modelo — o
    // HTML da cena é movido por quem chama (MainWindow::moveSceneAcrossChapters),
    // porque texto vive no DocCache/disco, não aqui. Chamar este método sozinho
    // deixa metadado e texto fora de sincronia; não é API pra uso direto da UI.
    // dstIndex é a posição final desejada dentro do capítulo de destino.
    bool moveSceneMetaToChapter(const QString& srcChapterId, int srcIndex,
                                const QString& dstChapterId, int dstIndex);

    // Suprime chaptersChanged() enquanto ativo, coalescendo em uma única
    // emissão no fim — usado por edições em lote (ex.: Gerador de Timeline)
    // pra não disparar um resync completo da Timeline por campo alterado.
    // Chamadas aninhadas não são suportadas (não precisa hoje).
    void beginBatchUpdate();
    void endBatchUpdate();

    const Chapter* findChapter(const QString& chapterId) const;
    const Scene* findScene(const QString& chapterId, int sceneIndex) const;

    QString createSceneVariation(const QString& chapterId, int sceneIndex, const QString& label);
    bool switchActiveVariation(const QString& chapterId, int sceneIndex, const QString& variationId);
    bool setPrimaryVariation(const QString& chapterId, int sceneIndex, const QString& variationId);
    bool removeVariation(const QString& chapterId, int sceneIndex, const QString& variationId);

    static QList<Scene> buildScenesFromHtml(const QString& html, const QList<Scene>& existing);

    QJsonObject toJson() const;
    void loadFromJson(const QJsonObject& root);
    void clear();

    static QString uid();
    static QString chapterDefaultFile(const QString& manuscriptId, const QString& chapterId);

    // Ficha padrão de personagem: campos básicos (esquerda) + blocos narrativos (direita).
    static CharacterSheet defaultCharacterSheet();
    static CharacterSheet defaultElementSheet(const QString& elementType);

    // Renderiza uma ficha como HTML legível (para RefMenu, exportação, busca).
    // name/aliases/imageDataUrl podem vir vazios; campos seguem a ordem da ficha.
    static QString characterSheetToHtml(const CharacterSheet& sheet, const QString& name,
                                        const QString& aliases, const QString& imageDataUrl);

    // (De)serialização de CharacterSheet — usada tb. por SheetTemplatesStore.
    static QJsonObject characterSheetToJson(const CharacterSheet& sheet);
    static CharacterSheet characterSheetFromJson(const QJsonObject& obj);

signals:
    void projectNameChanged();
    void manuscriptsChanged();
    void chaptersChanged();
    void drawersChanged();
    void groupsChanged();
    void characterBondsChanged();
    // A ficha estruturada de um item mudou (só ela: não redesenha a gaveta). Quem mostra a mesma
    // ficha em outra janela (editor × Criador de Mundos) relê.
    void drawerItemSheetChanged(const QString& itemId);
    void activeManuscriptChanged();
    void activeChapterChanged();
    void settingsChanged();
    void wordCounterSettingsChanged();
    void uiChanged();
    void projectDetailsChanged();
    void loaded();

private:
    // Recria manuscritos que sumiram de data.manuscripts mas ainda têm
    // capítulos apontando pra eles. Chamado no loadFromJson.
    void recoverOrphanManuscripts();
    QString m_projectName;
    QString m_projectType = QStringLiteral("book");
    QList<Manuscript> m_manuscripts;
    QList<Chapter> m_chapters;
    QList<Drawer> m_drawers;
    QString m_activeManuscriptId;
    QString m_activeChapterId;
    QJsonObject m_settings;
    QJsonObject m_ui;
    QJsonObject m_dataExtras;
    QList<Group> m_groups;
    QList<CharacterBond> m_characterBonds;

    void notifyChaptersChanged();
    // Chave de agrupamento por tipo (id fixo, ou "custom:<rótulo em minúsculas>"
    // pra tipos customizados com rótulos diferentes não compartilharem numeração).
    QString chapterBucketKey(const Chapter& chapter) const;
    // Núcleo compartilhado de chapterNumberInBucket/previewChapterDisplayLabel:
    // posição (1-based) de `probe` dentro do bucket do seu tipo, comparando
    // com os capítulos reais do mesmo manuscrito — exceto `excludeId` (o
    // próprio capítulo, se já existir, pra não contar duas vezes). 0 = não
    // numerado (tipo especial sozinho no manuscrito, exceto "chapter" que é
    // sempre numerado).
    int bucketPosition(const Chapter& probe, const QString& excludeId) const;
    // Posição (1-based) do capítulo dentro do bucket de mesmo tipo no mesmo
    // manuscrito; 0 = não numerado (tipo especial sozinho, ver chapterDisplayLabel).
    int chapterNumberInBucket(const Chapter& chapter) const;
    bool m_batching = false;
    bool m_batchChaptersDirty = false;
};
