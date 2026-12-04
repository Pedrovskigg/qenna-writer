#include "ConstrutorStore.h"

#include <functional>

#include <QRegularExpression>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUuid>

// ── Categoria definitions ─────────────────────────────────────────────────────

static QList<ConstrutorStore::Category> buildCategories()
{
    using W = ConstrutorStore::CategoryWaypoint;
    using C = ConstrutorStore::Category;
    QList<C> cats;

    cats << C{QStringLiteral("magic"), QObject::tr("Magia"), {
        {QObject::tr("Soft"),         QObject::tr("A magia é atmosférica e misteriosa. Sem regras explícitas — funciona por sentimento e narrativa."),
         QStringList{QObject::tr("Mistério"), QObject::tr("Mais liberdade criativa"), QObject::tr("Excelente para mundos enigmáticos"), QObject::tr("Foco no impacto emocional em vez da mecânica"), QObject::tr("Permite reviravoltas surpreendentes sem preparação técnica"), QObject::tr("Reforça a sensação de maravilhoso e sagrado"), QObject::tr("Ótimo para temas de fé, destino e o desconhecido"), QObject::tr("Menos pesquisa e planejamento de regras antes de escrever"), QObject::tr("Personagens podem reagir com espanto genuíno, não cálculo"), QObject::tr("Aproxima a magia da experiência do leitor com o sobrenatural real")},
         QStringList{QObject::tr("Cuidado para não parecer arbitrário"), QObject::tr("O leitor pode ter dificuldade em prever consequências"), QObject::tr("Pode gerar inconsistências se não for tratado com cuidado"), QObject::tr("Risco de deus ex machina em momentos de clímax"), QObject::tr("Dificulta criar tensão através de limitações claras"), QObject::tr("Exige disciplina de tom para manter a magia crível mesmo sem regras"), QObject::tr("Resoluções de conflito por magia podem parecer batota"), QObject::tr("Menos satisfatório para leitores que gostam de antecipar soluções"), QObject::tr("Difícil sustentar duelos ou disputas mágicas com apostas claras"), QObject::tr("Precisa de outras fontes de tensão (política, relacionamentos) para compensar a imprevisibilidade")}},
        {QObject::tr("Branda"),         QObject::tr("Existem algumas regras gerais, mas exceções são aceitas quando servem à história."),
         QStringList{QObject::tr("Preserva parte do mistério com algum senso de lógica"), QObject::tr("Flexibilidade para a trama sem parecer totalmente aleatória"), QObject::tr("Permite exceções que geram surpresa sem quebrar a confiança do leitor"), QObject::tr("Boa para magia ligada a emoção, vontade ou intuição do personagem"), QObject::tr("Espaço para lendas e variações regionais da magia"), QObject::tr("Facilita introduzir poderes novos sem longas explicações"), QObject::tr("Ainda favorece atmosfera de encantamento"), QObject::tr("Permite que mentores expliquem só o essencial"), QObject::tr("Dá liberdade para ajustar a magia conforme a história evolui"), QObject::tr("Serve bem a histórias com tom entre o épico e o intimista")},
         QStringList{QObject::tr("As exceções precisam ser raras e bem justificadas"), QObject::tr("Risco de o leitor sentir que as regras mudam para salvar o herói"), QObject::tr("Exige coerência interna mesmo sem sistema formalizado"), QObject::tr("Cuidado para não acumular contradições entre capítulos"), QObject::tr("Precisa sinalizar com antecedência quando algo foge do padrão"), QObject::tr("Difícil equilibrar surpresa com credibilidade"), QObject::tr("Menos eficaz para climaxes que dependem de regras claras"), QObject::tr("Autor precisa lembrar decisões mágicas anteriores para não se contradizer"), QObject::tr("Personagens não podem usar a magia como atalho fácil demais"), QObject::tr("Exige um fio condutor mínimo (temas, custos, símbolos) para não virar caos")}},
        {QObject::tr("Equilibrada"),         QObject::tr("A magia tem regras claras, mas há margem para o inesperado e o inexplicável."),
         QStringList{QObject::tr("Combina surpresa com previsibilidade"), QObject::tr("Boa para histórias que misturam mistério e resolução lógica"), QObject::tr("Permite momentos de assombro sem abandonar a lógica interna"), QObject::tr("Serve tanto a tramas de descoberta quanto a duelos estratégicos"), QObject::tr("Dá espaço para o inexplicável sem parecer descuido"), QObject::tr("Funciona bem quando magia e mundo ainda estão sendo explorados pelos personagens"), QObject::tr("Flexível para diferentes subtramas com necessidades distintas"), QObject::tr("Permite ambiguidade proposital em pontos específicos da lore"), QObject::tr("Bom meio-termo para atrair leitores de fantasia soft e hard"), QObject::tr("Dá margem para revelar regras aos poucos, como parte do enredo")},
         QStringList{QObject::tr("Exige decidir com clareza o que é regra fixa e o que é mistério proposital"), QObject::tr("O leitor pode confundir inconsistência com mistério intencional"), QObject::tr("Precisa de disciplina para não deslizar para o caos ao longo da série"), QObject::tr("Cuidado ao introduzir exceções para não minar a lógica já estabelecida"), QObject::tr("Exige um mapa mental (mesmo informal) de limites e custos"), QObject::tr("Risco de zonas cinzentas mal definidas gerarem plot holes"), QObject::tr("Personagens espertos podem expor lacunas se as regras forem vagas demais"), QObject::tr("Precisa sinalizar ao leitor quais mistérios serão resolvidos e quais não"), QObject::tr("Difícil manter esse equilíbrio em obras longas ou coletivas"), QObject::tr("Exige revisão constante para garantir que o 'inexplicável' não vire desculpa")}},
        {QObject::tr("Estruturada"),         QObject::tr("As regras são bem definidas e consistentes. Exceções são raras e precisam de justificativa."),
         QStringList{QObject::tr("Cria previsibilidade que gera tensão genuína"), QObject::tr("Ótima para conflitos e duelos com apostas claras"), QObject::tr("Permite ao leitor antecipar soluções e se sentir recompensado"), QObject::tr("Favorece protagonistas que resolvem problemas com inteligência"), QObject::tr("Boa base para academias de magia, treinos e progressão de poder"), QObject::tr("Facilita construir hierarquias e especializações mágicas"), QObject::tr("Sustenta arcos longos de aprendizado e maestria"), QObject::tr("Ajuda a evitar acusações de deus ex machina"), QObject::tr("Serve bem a narrativas com múltiplos usuários de magia competindo ou cooperando"), QObject::tr("Cria oportunidades de humor e ironia quando regras são usadas de forma criativa")},
         QStringList{QObject::tr("Exceções são raras e precisam de justificativa"), QObject::tr("Exige planejamento prévio consistente das regras e seus limites"), QObject::tr("Menos espaço para o mistério puro e o sobrenatural inexplicável"), QObject::tr("Erros de continuidade ficam mais visíveis ao leitor atento"), QObject::tr("Precisa documentar custos, limites e exceções para não se contradizer"), QObject::tr("Corre o risco de a magia parecer mecânica ou fria demais"), QObject::tr("Exige mais texto explicativo, o que pode pesar o ritmo"), QObject::tr("Personagens onisciente sobre a magia podem reduzir a surpresa"), QObject::tr("Difícil introduzir poderes novos sem alterar o sistema já estabelecido"), QObject::tr("Fãs tendem a testar e cobrar coerência linha a linha")}},
        {QObject::tr("Hard"),         QObject::tr("A magia funciona como uma ciência. Regras rígidas, custos claros e consequências previsíveis."),
         QStringList{QObject::tr("Magia funciona como ferramenta de resolução de conflitos verificável"), QObject::tr("Excelente para clímax construídos com lógica e antecipação"), QObject::tr("Recompensa leitores atentos que deduzem soluções antes do personagem"), QObject::tr("Ideal para tramas de mistério, investigação ou competição mágica"), QObject::tr("Reforça personagens que vencem pela inteligência, não sorte"), QObject::tr("Cria consistência que sustenta séries longas e worldbuilding denso"), QObject::tr("Permite subverter expectativas dentro das próprias regras, de forma justa"), QObject::tr("Favorece economias, guerras e tecnologias baseadas na magia"), QObject::tr("Dá ao leitor sensação de domínio e controle sobre o mundo"), QObject::tr("Ótima para gêneros como fantasia científica ou litRPG")},
         QStringList{QObject::tr("Regras rígidas, custos claros e consequências previsíveis exigem planejamento extenso"), QObject::tr("Qualquer inconsistência é facilmente notada e cobrada pelo leitor"), QObject::tr("Menos espaço para mistério, espanto ou o verdadeiramente inexplicável"), QObject::tr("Exige diagramas, tabelas ou notas para manter tudo coerente"), QObject::tr("Cenas de resolução podem parecer cálculo técnico em vez de emoção"), QObject::tr("Difícil introduzir poder novo sem reescrever ou remendar o sistema"), QObject::tr("Sacrifica a sensação de sobrenatural em troca de lógica"), QObject::tr("Personagens limitados demais pelas regras podem parecer sem saída de forma artificial"), QObject::tr("Exige tempo de exposição para ensinar o sistema ao leitor"), QObject::tr("Risco de a magia competir com a trama por atenção, tornando-se o verdadeiro protagonista")}},
    }};

    cats << C{QStringLiteral("politics"), QObject::tr("Política"), {
        {QObject::tr("Anarquia"),         QObject::tr("Ausência de governo central. Poder distribuído ou inexistente; organização emerge do coletivo."),
         QStringList{QObject::tr("Liberdade máxima para os personagens agirem sem amarras institucionais"), QObject::tr("Excelente para explorar comunidades autônomas e experimentos sociais"), QObject::tr("Facilita histórias sobre reconstrução após o colapso de um Estado"), QObject::tr("Permite múltiplos centros de poder local competindo ou cooperando"), QObject::tr("Bom terreno para heróis que resolvem problemas por conta própria"), QObject::tr("Realça temas de solidariedade, cooperativismo e autogestão"), QObject::tr("Cria espaço narrativo para líderes informais carismáticos surgirem"), QObject::tr("Favorece conflitos entre visões concorrentes de organização coletiva"), QObject::tr("Permite contrastar comunidades anárquicas bem-sucedidas com o caos externo"), QObject::tr("Bom pano de fundo para críticas ao autoritarismo de outras facções")},
         QStringList{QObject::tr("Explicar como bens públicos básicos (água, segurança) são providos sem Estado"), QObject::tr("Risco de o cenário parecer caótico ou implausível sem regras claras"), QObject::tr("Exige mostrar mecanismos reais de resolução de conflitos entre indivíduos"), QObject::tr("Pode confundir leitores acostumados a associar ausência de governo a violência"), QObject::tr("Precisa distinguir anarquia organizada de mera desordem ou terra sem lei"), QObject::tr("Difícil sustentar em larga escala sem soar ingênuo ou instável"), QObject::tr("Exige cuidado para não transformar a trama em apologia panfletária"), QObject::tr("Vilões externos (Estados vizinhos) podem parecer necessários demais para gerar conflito"), QObject::tr("Requer worldbuilding econômico consistente sobre trocas e propriedade"), QObject::tr("Pode limitar cenas de poder político tradicional (cortes, ministérios, tronos)")}},
        {QObject::tr("Democracia"),         QObject::tr("O poder emana do povo. Eleições, pluralismo e direitos civis são os pilares."),
         QStringList{QObject::tr("Leitores reconhecem facilmente as regras do jogo político"), QObject::tr("Rico terreno para intrigas eleitorais, campanhas e escândalos"), QObject::tr("Permite personagens comuns influenciarem o destino coletivo pelo voto"), QObject::tr("Bom para explorar manipulação da opinião pública e mídia"), QObject::tr("Facilita arcos de ascensão e queda de líderes populares"), QObject::tr("Cria tensão natural entre maiorias e minorias dentro da trama"), QObject::tr("Permite múltiplos partidos como fontes de conflito secundário"), QObject::tr("Boa base para temas de corrupção institucional e accountability"), QObject::tr("Favorece personagens ativistas, jornalistas e reformistas"), QObject::tr("Facilita crises de legitimidade quando resultados são contestados")},
         QStringList{QObject::tr("Exige coerência sobre quem vota e quem é excluído do processo"), QObject::tr("Processos deliberativos podem desacelerar o ritmo da trama"), QObject::tr("Corre risco de soar anacrônico em cenários pré-modernos sem justificativa"), QObject::tr("Precisa de instituições (parlamento, tribunais) minimamente detalhadas"), QObject::tr("Exige explicar como decisões urgentes são tomadas sem lentidão excessiva"), QObject::tr("Pode diluir o protagonismo se o poder depender de consenso amplo"), QObject::tr("Cuidado para não retratar a democracia como ingenuamente perfeita"), QObject::tr("Exige verossimilhança sobre fraude, propaganda e polarização"), QObject::tr("Grupos de interesse e lobbies precisam ser coerentes com o poder que têm"), QObject::tr("Pode exigir subtramas eleitorais que competem por espaço com o enredo principal")}},
        {QObject::tr("República"),         QObject::tr("Governo representativo com instituições formais e separação de poderes."),
         QStringList{QObject::tr("Equilíbrio entre estabilidade institucional e conflito político"), QObject::tr("Separação de poderes cria múltiplos palcos para a trama (senado, tribunais, executivo)"), QObject::tr("Bom para tramas de conspiração dentro de instituições formais"), QObject::tr("Permite personagens ambiciosos disputando cargos por vias legítimas"), QObject::tr("Facilita contrastar retórica pública com jogo de bastidores"), QObject::tr("Terreno fértil para dilemas entre lei e ambição pessoal"), QObject::tr("Cria hierarquias de poder claras sem depender de um único governante"), QObject::tr("Bom para explorar checks and balances como fonte de suspense"), QObject::tr("Favorece personagens-magistrados, senadores e burocratas como protagonistas"), QObject::tr("Permite crises constitucionais como grandes pontos de virada")},
         QStringList{QObject::tr("Exige mapear claramente quem detém cada poder e seus limites"), QObject::tr("Pode parecer burocrático demais se as instituições não tiverem rosto humano"), QObject::tr("Precisa de nomes e funções consistentes para cargos e instituições"), QObject::tr("Risco de o leitor se perder entre múltiplos órgãos e siglas"), QObject::tr("Exige justificar por que a lei é respeitada mesmo por poderosos"), QObject::tr("Corrupção institucional precisa ser plausível dentro das regras estabelecidas"), QObject::tr("Exige cuidado ao equilibrar tempo de tela entre diferentes poderes"), QObject::tr("Reformas e emendas constitucionais pedem tempo narrativo para se desenrolar"), QObject::tr("Pode exigir pesquisa sobre sistemas reais para soar consistente"), QObject::tr("Personagens fora das instituições podem parecer marginais à trama central")}},
        {QObject::tr("Oligarquia"),         QObject::tr("Poder concentrado em um grupo seleto: elite econômica, nobre ou militar."),
         QStringList{QObject::tr("Conflitos claros entre um punhado de famílias, casas ou corporações rivais"), QObject::tr("Excelente para intrigas de bastidores e alianças secretas"), QObject::tr("Permite personagens poderosos com motivações pessoais muito nítidas"), QObject::tr("Facilita tramas sobre desigualdade e exploração da maioria"), QObject::tr("Bom terreno para heróis que desafiam uma elite fechada"), QObject::tr("Cria dinastias e legados que atravessam gerações na trama"), QObject::tr("Favorece cenários de guerra fria interna entre blocos de poder"), QObject::tr("Permite mostrar como riqueza e política se entrelaçam"), QObject::tr("Bom para revelar hipocrisia entre discurso público e interesse privado"), QObject::tr("Facilita reviravoltas quando um oligarca trai os próprios pares")},
         QStringList{QObject::tr("Exige definir claramente quem compõe o grupo dominante e por quê"), QObject::tr("Precisa mostrar como o grupo se mantém coeso apesar de interesses distintos"), QObject::tr("Risco de o povo comum virar cenário passivo em vez de força narrativa"), QObject::tr("Exige cuidado para não tornar todos os oligarcas intercambiáveis"), QObject::tr("Pode exigir subtramas econômicas (comércio, terras, monopólios) bem definidas"), QObject::tr("Precisa explicar como novos membros entram ou são excluídos do grupo"), QObject::tr("Corre risco de simplificar demais a resistência popular contra a elite"), QObject::tr("Exige verossimilhança sobre como a elite reprime ou coopta opositores"), QObject::tr("Pode pedir múltiplos pontos de vista para não soar unilateral"), QObject::tr("Requer cuidado para que a ganância não pareça motivação rasa demais")}},
        {QObject::tr("Monarquia"),         QObject::tr("Poder centralizado em um governante hereditário, com ou sem representação popular."),
         QStringList{QObject::tr("Decisões rápidas e claras vindas de uma única autoridade"), QObject::tr("Centralização de poder facilita tramas de corte, sucessão e traição"), QObject::tr("Excelente para conflitos de linhagem, herança e legitimidade"), QObject::tr("Cria um símbolo humano (o monarca) para lealdade ou rebelião"), QObject::tr("Favorece cerimônias, protocolo e hierarquia como recursos de ambientação"), QObject::tr("Bom para explorar o fardo pessoal do poder absoluto"), QObject::tr("Facilita alianças e casamentos políticos como mecanismos de trama"), QObject::tr("Permite arcos claros de ascensão, reinado e queda de um governante"), QObject::tr("Bom terreno para conselheiros, regentes e intrigas palacianas"), QObject::tr("Cria tensão natural entre vontade do povo e vontade da coroa")},
         QStringList{QObject::tr("Enredo pode depender demais da sorte ou caráter de um único personagem"), QObject::tr("Pouco espaço institucional para disputas fora da corte, salvo se criado"), QObject::tr("Depende de uma linha de sucessão clara e de suas regras de herança"), QObject::tr("Exige justificar por que a nobreza aceita ou tolera o monarca atual"), QObject::tr("Risco de o reino parecer monolítico sem regiões e facções internas"), QObject::tr("Precisa mostrar como decisões do topo afetam a vida do povo comum"), QObject::tr("Exige cuidado para que a lealdade dos súditos não pareça automática"), QObject::tr("Pode exigir explicar a economia que sustenta corte, exército e nobreza"), QObject::tr("Sucessões e regências pedem timeline consistente de idades e parentescos"), QObject::tr("Corre risco de romantizar o absolutismo se não houver contraponto crítico")}},
        {QObject::tr("Totalitarismo"),         QObject::tr("Controle absoluto do Estado sobre todos os aspectos da vida pública e privada."),
         QStringList{QObject::tr("Antagonista sistêmico pronto, ideal para tramas de resistência e opressão"), QObject::tr("Permite explorar vigilância, propaganda e controle da informação"), QObject::tr("Cria altíssima tensão para qualquer ato de desobediência"), QObject::tr("Bom terreno para heróis que arriscam tudo por pequenas liberdades"), QObject::tr("Favorece contrastes fortes entre discurso oficial e realidade vivida"), QObject::tr("Facilita tramas sobre doutrinação, memória e reescrita da história"), QObject::tr("Cria estrutura clara de poder para o leitor entender rapidamente quem manda"), QObject::tr("Bom para explorar cumplicidade, delação e sobrevivência moral"), QObject::tr("Permite câmaras de eco e culto de personalidade como recursos dramáticos"), QObject::tr("Favorece arcos de despertar de consciência política em personagens comuns")},
         QStringList{QObject::tr("Exige cuidado para não banalizar sofrimento real associado a regimes históricos"), QObject::tr("Corre risco de o Estado parecer onisciente e onipotente demais para gerar suspense"), QObject::tr("Precisa mostrar rachaduras internas para que a resistência pareça plausível"), QObject::tr("Exige explicar como o regime mantém lealdade de seus próprios agentes"), QObject::tr("Pode exigir pesquisa histórica para evitar clichês rasos de vilania"), QObject::tr("Risco de personagens secundários virarem meros símbolos, sem humanidade"), QObject::tr("Exige equilíbrio entre desesperança da opressão e esperança narrativa"), QObject::tr("Precisa justificar como o regime chegou ao poder e o que o sustenta"), QObject::tr("Pode pedir cuidado extra ao lidar com violência e trauma na narrativa"), QObject::tr("Corre risco de simplificar demais motivações dos que colaboram com o regime")}},
    }};

    cats << C{QStringLiteral("religion"), QObject::tr("Religião"), {
        {QObject::tr("Animista"),         QObject::tr("Espiritualidade difusa. Forças da natureza e ancestrais sem estrutura formal."),
         QStringList{QObject::tr("Atmosfera de mistério e reverência pela natureza"), QObject::tr("Liberdade para criar espíritos, tabus e rituais locais sem doutrina fixa"), QObject::tr("Fácil justificar magia, presságios e sincronicidades no enredo"), QObject::tr("Cada vilarejo pode ter crenças únicas, enriquecendo o mapa cultural"), QObject::tr("Conflitos sutis entre tradição oral e mudança (ex: colonização, modernidade)"), QObject::tr("Personagens xamãs/curandeiros ganham autoridade narrativa orgânica"), QObject::tr("Bom pano de fundo para temas ecológicos e ancestralidade"), QObject::tr("Permite ambiguidade sobre o sobrenatural ser real ou simbólico"), QObject::tr("Facilita fusão de crenças quando povos diferentes se encontram"), QObject::tr("Rituais de passagem e luto tornam-se ganchos emocionais fortes")},
         QStringList{QObject::tr("Sem textos sagrados, você precisa mostrar a crença por costume e comportamento, não por dogma citado"), QObject::tr("Risco de parecer genérico ('espiritualidade indígena difusa') se não detalhar espíritos e tabus específicos"), QObject::tr("Difícil gerar conflito religioso institucional (não há instituição)"), QObject::tr("Autoridade espiritual é informal, então cisões dependem de carisma pessoal, não de doutrina"), QObject::tr("Consistência exige lembrar quais lugares/objetos são sagrados e por quê"), QObject::tr("Não há clero para antagonizar; vilões religiosos exigem outro tipo de ameaça (profanação, desequilíbrio)"), QObject::tr("Fácil escorregar em estereótipos de 'povo primitivo' se não houver profundidade cultural"), QObject::tr("Sucessão de conhecimento (quem vira o próximo xamã) precisa de lógica própria"), QObject::tr("Leitor pode não perceber a crença como 'religião' se for pouco explicitada"), QObject::tr("Escalar o sistema para reinos grandes exige explicar por que não virou algo mais institucional")}},
        {QObject::tr("Popular"),         QObject::tr("Fé prática e cultural, mistura de crenças. Sem ortodoxia rígida."),
         QStringList{QObject::tr("Realismo: reflete como a maioria das pessoas realmente vive a fé, em camadas"), QObject::tr("Sincretismo permite misturar deuses, santos e superstições sem contradição grave"), QObject::tr("Personagens podem ser devotos e céticos ao mesmo tempo, com nuance"), QObject::tr("Fácil inserir festas, feriados e costumes que dão textura ao mundo"), QObject::tr("Tensão natural entre fé 'oficial' e fé 'de rua' sem precisar de vilão"), QObject::tr("Bom para humor e calor humano (bênçãos caseiras, amuletos, ditados populares)"), QObject::tr("Múltiplas seitas e variações podem coexistir sem parecer inconsistência"), QObject::tr("Facilita que cada região/família tenha seu 'jeito' de praticar"), QObject::tr("Aproxima o leitor por familiaridade com religiosidade popular do mundo real"), QObject::tr("Permite crítica social leve (hipocrisia, comércio da fé) sem virar tese")},
         QStringList{QObject::tr("Falta de ortodoxia torna difícil criar heresia como conflito central"), QObject::tr("Precisa estabelecer limites: o que é aceitável variar e o que soa errado até para os fiéis populares"), QObject::tr("Risco de a fé virar só 'decoração de cena' sem peso dramático real"), QObject::tr("Autoridade religiosa (padres, pajés, benzedeiras) tem poder informal, difícil de medir em disputas de poder"), QObject::tr("Múltiplas crenças simultâneas podem confundir o leitor sobre o que o mundo 'realmente' acredita"), QObject::tr("Personagens religiosos podem parecer inconsistentes se a mistura de crenças não for coerente internamente"), QObject::tr("Menos previsível prever reação de uma comunidade a um evento sobrenatural"), QObject::tr("Difícil ancorar profecias ou magia em regras fixas vindas da fé"), QObject::tr("Exige pesquisa ou criação cuidadosa de sincretismos para não soar arbitrário"), QObject::tr("Menor grandiosidade épica comparado a religiões dogmáticas centralizadas")}},
        {QObject::tr("Tradicional"),         QObject::tr("Práticas e textos estabelecidos. Alguma hierarquia, abertura à interpretação local."),
         QStringList{QObject::tr("Equilíbrio entre estrutura reconhecível e espaço para variação regional"), QObject::tr("Textos e práticas estabelecidos dão munição para citações, rituais e cenas de culto"), QObject::tr("Hierarquia moderada permite conflitos internos sem quebrar a fé toda"), QObject::tr("Fácil criar personagens que interpretam a doutrina de formas diferentes, gerando debate"), QObject::tr("Templos, sacerdócio e calendário religioso enriquecem worldbuilding sem exigir dogmatismo"), QObject::tr("Boa base para arcos de fé pessoal (dúvida, reforma, redescoberta)"), QObject::tr("Permite que reinos vizinhos compartilhem a religião mas a pratiquem diferente"), QObject::tr("Serve de ponte crível entre um sistema caótico (popular) e um rígido (conservador)"), QObject::tr("Autoridade religiosa pode mediar conflitos políticos sem dominar a trama"), QObject::tr("Dá espaço para reformistas e tradicionalistas coexistirem sem cisma imediato")},
         QStringList{QObject::tr("Precisa definir a textura da doutrina para não ficar genérica ('uma religião com templos')"), QObject::tr("Abertura à interpretação local exige mostrar pelo menos duas leituras distintas do mesmo texto"), QObject::tr("Hierarquia moderada pede clareza sobre até onde vai a autoridade central"), QObject::tr("Risco de ficar 'no meio do caminho' sem tensão forte se não houver um gatilho de conflito"), QObject::tr("Exige worldbuilding de rituais e textos sagrados específicos, não apenas menção genérica"), QObject::tr("Precisa estabelecer o que conta como desvio aceitável versus heresia real"), QObject::tr("Sacerdotes/clero precisam de motivações e política interna, não só cenário"), QObject::tr("Fica fácil demais resolver conflitos religiosos sem custo real se a fé for complacente demais"), QObject::tr("Leitor pode achar a religião pouco relevante se ela não interferir em decisões dos personagens"), QObject::tr("Equilíbrio entre tradição e abertura exige manutenção constante ao longo da trama")}},
        {QObject::tr("Conservadora"),         QObject::tr("Apego forte à doutrina e tradição. Mudanças são lentas e contestadas."),
         QStringList{QObject::tr("Gera atrito natural entre gerações e entre reforma e tradição"), QObject::tr("Boa fonte de antagonismo institucional sem precisar de vilão caricato"), QObject::tr("Personagens presos entre fé herdada e desejo de mudança ganham profundidade"), QObject::tr("Mudanças lentas dão tempo narrativo para escaladas de tensão crível"), QObject::tr("Facilita subtramas de heresia, dissidência e perseguição religiosa moderada"), QObject::tr("Instituição forte pode servir de obstáculo político-social recorrente"), QObject::tr("Rituais rígidos criam cenas visuais fortes (julgamentos, cerimônias, punições sociais)"), QObject::tr("Contraste eficaz com personagens de fora que desafiam costumes"), QObject::tr("Dá peso real a escolhas de personagens que rompem com a tradição"), QObject::tr("Boa base para explorar temas de identidade, pertencimento e exclusão")},
         QStringList{QObject::tr("Autoridade religiosa precisa de rosto e hierarquia claros para sustentar o conflito"), QObject::tr("Mudança lenta exige paciência narrativa; reviravoltas religiosas rápidas soam inconsistentes"), QObject::tr("Contestação interna precisa de motivos concretos, não apenas 'personagem é rebelde'"), QObject::tr("Risco de vilanizar a fé inteira em vez de mostrar nuance entre fiéis moderados e extremistas"), QObject::tr("Exige mostrar consequências sociais reais para quem desafia a doutrina"), QObject::tr("Precisa distinguir conservadorismo de crueldade gratuita para não soar unidimensional"), QObject::tr("Sistema de punição a desvios deve ser coerente e usado com peso dramático real"), QObject::tr("Facilmente cai em clichê de 'religião opressora' se não houver fiéis genuinamente convictos e simpáticos"), QObject::tr("Exige estabelecer quem interpreta a doutrina e como isso muda com o tempo"), QObject::tr("Precisa equilibrar crítica social com respeito à fé dos personagens que a vivem sinceramente")}},
        {QObject::tr("Dogmática"),         QObject::tr("Doutrina imutável e absoluta. Heresia é punida. Autoridade religiosa centralizada."),
         QStringList{QObject::tr("Máxima clareza moral e institucional: certo e errado são definidos pela doutrina"), QObject::tr("Excelente motor de conflito épico (guerra santa, inquisição, cisma)"), QObject::tr("Autoridade centralizada dá um antagonista institucional pronto e coerente"), QObject::tr("Perseguição a heresia cria apostas altas e urgência para os personagens"), QObject::tr("Doutrina imutável facilita profecias, leis divinas e regras mágicas ligadas à fé"), QObject::tr("Bom para explorar fanatismo, dúvida e coragem de romper com o sistema"), QObject::tr("Hierarquia rígida permite intrigas de poder dentro do próprio clero"), QObject::tr("Símbolos, hinos e liturgia fixos dão identidade visual e sonora forte ao mundo"), QObject::tr("Fácil justificar mobilização em massa (cruzadas, recrutamento, sacrifício)"), QObject::tr("Contraste poderoso quando um personagem interno começa a duvidar da doutrina")},
         QStringList{QObject::tr("Doutrina 'imutável' exige justificar por que nunca mudou apesar de séculos de história"), QObject::tr("Risco de criar um vilão religioso raso se não houver fiéis sinceros e comovidos por dentro do sistema"), QObject::tr("Precisa definir claramente quem tem autoridade para declarar heresia e com que critério"), QObject::tr("Punições precisam ser mostradas com peso real, não apenas mencionadas"), QObject::tr("Excesso de rigidez pode tornar o mundo previsível se toda desobediência tiver o mesmo desfecho"), QObject::tr("Exige construir uma teologia coerente o bastante para resistir a perguntas do leitor"), QObject::tr("Fácil recair em alegoria simplista de 'religião = opressão' sem nuance"), QObject::tr("Cismas e heresias precisam de lógica interna, não só servir à trama do herói"), QObject::tr("Autoridade centralizada demanda mostrar como ela se mantém (exército, riqueza, medo, fé genuína)"), QObject::tr("Personagens devem lidar com o custo real de desafiar um sistema que controla vidas e mortes")}},
    }};

    cats << C{QStringLiteral("social"), QObject::tr("Social"), {
        {QObject::tr("Igualitário"),         QObject::tr("Todos têm direitos e oportunidades equivalentes. Hierarquias são mínimas."),
         QStringList{QObject::tr("Foco narrativo pode ficar em mérito, escolhas e caráter em vez de status herdado"), QObject::tr("Facilita protagonistas de qualquer origem ascenderem sem exigir explicação especial"), QObject::tr("Bom pano de fundo para utopias, experimentos sociais ou pós-revolução"), QObject::tr("Conflitos internos (ambição, inveja, corrupção sutil) substituem opressão estrutural óbvia"), QObject::tr("Permite explorar como a igualdade formal ainda esconde desigualdades informais"), QObject::tr("Dá espaço para personagens questionarem se a igualdade é real ou só discurso"), QObject::tr("Facilita relações entre personagens de 'classes' diferentes sem tabu automático"), QObject::tr("Bom terreno para mostrar como se chegou à igualdade (revolução, reforma, colapso do antigo regime)"), QObject::tr("Permite comparação crítica com sociedades vizinhas mais hierárquicas"), QObject::tr("Reduz a necessidade de explicar sistemas de título e precedência a cada cena social")},
         QStringList{QObject::tr("Precisa mostrar mecanismos concretos que sustentam a igualdade (leis, cultura, economia), não só afirmar que existe"), QObject::tr("Risco de soar utópico e sem tensão se nenhuma desigualdade informal for explorada"), QObject::tr("Conflito de poder precisa de outra fonte (ideologia, recursos, talento) já que hierarquia não é o motor óbvio"), QObject::tr("Exige cuidado para não tornar a sociedade chata por falta de estratificação dramática"), QObject::tr("Leitor pode estranhar se personagens carismáticos não acumulam vantagem alguma"), QObject::tr("Precisa explicar como decisões coletivas são tomadas sem virar um vácuo de poder"), QObject::tr("Igualdade formal demais pode mascarar preguiça de worldbuilding se não houver nuance"), QObject::tr("Exige mostrar tensões econômicas ou de recursos que a igualdade social não resolve sozinha"), QObject::tr("Personagens ambiciosos precisam de outro caminho para poder além de status herdado"), QObject::tr("Sistemas igualitários grandes historicamente exigem justificar como escalam sem burocracia opressora")}},
        {QObject::tr("Meritocrático"),         QObject::tr("Status conquistado por desempenho e talento, não por nascimento."),
         QStringList{QObject::tr("Motor natural para arcos de ascensão e provação do protagonista"), QObject::tr("Justifica competições, provas, torneios e testes como estrutura de enredo"), QObject::tr("Permite personagens de origem humilde competirem de forma crível por poder"), QObject::tr("Cria tensão entre talento genuíno e acesso desigual a oportunidades"), QObject::tr("Bom para explorar o custo pessoal do sucesso (sacrifício, obsessão, isolamento)"), QObject::tr("Vilões podem ser produtos legítimos do sistema, não apenas usurpadores"), QObject::tr("Fácil gerar rivalidades entre personagens que competem pelo mesmo topo"), QObject::tr("Permite crítica social sutil sobre quem define o que conta como 'mérito'"), QObject::tr("Dá lógica interna a academias, guildas e ordens baseadas em desempenho"), QObject::tr("Facilita reviravoltas quando um personagem 'talentoso' cai por escolhas próprias")},
         QStringList{QObject::tr("Precisa definir quem avalia o mérito e com que critérios, ou o sistema soa arbitrário"), QObject::tr("Risco de ocultar privilégio disfarçado de talento (quem teve acesso a treino, recursos, mentores)"), QObject::tr("Exige mostrar consequências para quem fracassa nas provas de mérito"), QObject::tr("Fácil virar clichê de torneio se não houver apostas emocionais reais"), QObject::tr("Precisa de nuance: mérito puro raramente existe sem vantagens de partida — ignorar isso soa ingênuo"), QObject::tr("Sistemas de avaliação precisam ser consistentes ao longo da história para não parecer arbitrários por conveniência de trama"), QObject::tr("Personagens perdedores/eliminados merecem arcos próprios, não apenas desaparecer da trama"), QObject::tr("Corrupção do sistema (nepotismo disfarçado de mérito) precisa ser plantada com cuidado se for revelada depois"), QObject::tr("Exige equilíbrio entre celebrar conquista individual e mostrar custos coletivos da competição"), QObject::tr("Meritocracias em grande escala pedem instituições (exames, guildas) com história e peso próprios")}},
        {QObject::tr("Aristocrático"),         QObject::tr("Prestígio determinado por família, linhagem ou títulos. Mobilidade social limitada."),
         QStringList{QObject::tr("Rica fonte de intriga política: linhagem, casamento, honra e reputação como moeda de poder"), QObject::tr("Justifica títulos, protocolos e etiqueta que dão textura e verossimilhança de época"), QObject::tr("Cria tensão automática entre nascimento e mérito individual"), QObject::tr("Bom terreno para romances proibidos, heranças disputadas e segredos de família"), QObject::tr("Vilões e aliados podem vir prontos com motivação (preservar ou romper a linhagem)"), QObject::tr("Facilita cortes, salões e cerimônias como palco narrativo recorrente"), QObject::tr("Mobilidade limitada dá peso dramático real a qualquer ascensão social conquistada"), QObject::tr("Fácil ancorar conflitos regionais em rivalidades entre casas nobres"), QObject::tr("Sobrenomes e brasões funcionam como atalho narrativo para identidade e alianças"), QObject::tr("Permite explorar decadência e ascensão de famílias ao longo de gerações")},
         QStringList{QObject::tr("Exige mapear ao menos as principais casas/famílias e suas relações para manter consistência"), QObject::tr("Mobilidade social limitada precisa de justificativa em cena, não apenas ser mencionada"), QObject::tr("Personagens de baixo nascimento enfrentam barreiras estruturais que a trama não pode ignorar sem explicação"), QObject::tr("Protocolo e etiqueta exigem pesquisa ou criação cuidadosa para soar autêntico e não decorativo"), QObject::tr("Risco de a nobreza virar cenário estático sem consequências reais para quem a desafia"), QObject::tr("Precisa decidir com clareza como títulos são herdados, revogados ou conferidos"), QObject::tr("Fácil recair em romantização da aristocracia sem mostrar o custo para quem está fora dela"), QObject::tr("Conflitos de honra e reputação exigem regras sociais claras sobre o que é aceitável ou vergonhoso"), QObject::tr("Ascensão social conquistada precisa de caminho plausível (casamento, favor real, feito extraordinário)"), QObject::tr("Exige equilíbrio entre glamour da corte e crítica às desigualdades que ela sustenta")}},
        {QObject::tr("Castas"),         QObject::tr("Divisão social rígida e hereditária. Mobilidade entre grupos é praticamente impossível."),
         QStringList{QObject::tr("Máxima clareza estrutural: cada personagem nasce com um papel e limite social definido"), QObject::tr("Excelente motor para temas de opressão, resistência e revolução"), QObject::tr("Justifica desigualdades extremas sem precisar de vilão individual — o sistema é o antagonista"), QObject::tr("Cria apostas altíssimas para qualquer transgressão de casta (amor proibido, ascensão ilegal)"), QObject::tr("Permite mundos com divisão de trabalho, magia ou função social muito clara e visual"), QObject::tr("Bom para explorar solidariedade e cultura própria dentro de castas oprimidas"), QObject::tr("Facilita tramas de infiltração, disfarce e passagem entre mundos sociais"), QObject::tr("Rituais de nascimento, casamento e morte podem reforçar a casta visualmente"), QObject::tr("Dá peso dramático elevado a qualquer aliança entre castas diferentes"), QObject::tr("Permite crítica social contundente sobre hereditariedade e destino imposto")},
         QStringList{QObject::tr("Exige justificar a origem e manutenção do sistema (religião, lei, magia, medo) para não soar arbitrário"), QObject::tr("Risco de simplismo se todas as castas menos a protagonista forem rasas ou só vítimas/vilões"), QObject::tr("Precisa mostrar mecanismos concretos de controle (leis, violência, crença) que impedem mobilidade"), QObject::tr("Personagens de casta alta precisam de motivação real para manter ou desafiar o sistema"), QObject::tr("Fácil recair em alegoria didática demais se a crítica social abafar a história pessoal dos personagens"), QObject::tr("Exige cuidado redobrado ao inspirar-se em sistemas de castas reais para não reproduzir estereótipos ofensivos"), QObject::tr("Transgressões de casta precisam de consequências palpáveis e consistentes ao longo da trama"), QObject::tr("Sistema precisa de nuances internas (castas não são blocos monolíticos) para evitar achatamento"), QObject::tr("Requer mostrar como a economia e o trabalho cotidiano dependem da separação de castas"), QObject::tr("Qualquer final que resolva a opressão precisa parecer conquistado, não apenas decretado pelo enredo")}},
    }};

    cats << C{QStringLiteral("economy"), QObject::tr("Econômico"), {
        {QObject::tr("Livre Mercado"),         QObject::tr("Economia autorregulada. Preços, produção e distribuição pela oferta e demanda."),
         QStringList{QObject::tr("Liberdade para personagens empreenderem e ascenderem rapidamente"), QObject::tr("Contraste rico entre extrema riqueza e extrema pobreza"), QObject::tr("Justifica ascensão meteórica de um protagonista humilde"), QObject::tr("Corrupção e cartéis surgem organicamente como vilões"), QObject::tr("Cenários urbanos vibrantes, feiras e comércio pulsante"), QObject::tr("Boa base para sátira do capitalismo desenfreado"), QObject::tr("Personagens definidos pela ambição e pelo risco"), QObject::tr("Desigualdade se justifica sozinha, sem precisar de decreto estatal"), QObject::tr("Espaço fértil para golpes, especulação e ruína súbita"), QObject::tr("Dinamismo econômico realista sem exigir exposição sobre o Estado")},
         QStringList{QObject::tr("Exige explicar por que o Estado não intervém nos abusos"), QObject::tr("Risco de romantizar exploração sem crítica"), QObject::tr("Leitor vai esperar consequências sociais (greves, revoltas) visíveis"), QObject::tr("Precisa mostrar os perdedores do sistema, não só os vencedores"), QObject::tr("Fácil cair em anacronismo se a época não sustenta mercado livre"), QObject::tr("Requer coerência entre preços, escassez e geografia do mundo"), QObject::tr("Pode exigir justificar a ausência de proteção trabalhista"), QObject::tr("Corrupção e crime organizado precisam de lógica própria, não só pano de fundo"), QObject::tr("Sem conflito de classe visível, o sistema vira cenário decorativo"), QObject::tr("Precisa evitar que a riqueza pareça surgir sem esforço narrativo correspondente")}},
        {QObject::tr("Liberal"),         QObject::tr("Mercado livre com alguma regulação estatal para garantir concorrência e direitos básicos."),
         QStringList{QObject::tr("Equilíbrio crível entre liberdade individual e proteção social"), QObject::tr("Permite personagens de classes variadas coexistirem sem colapso social"), QObject::tr("Bom pano de fundo para conflitos entre reguladores e grandes empresas"), QObject::tr("Sindicatos, imprensa livre e ONGs ganham papel narrativo natural"), QObject::tr("Fácil ambientar em cenários urbanos modernos e reconhecíveis"), QObject::tr("Permite crítica social sutil sem precisar de distopia"), QObject::tr("Personagens podem prosperar por mérito sem soar implausível"), QObject::tr("Espaço para escândalos corporativos investigados por heróis"), QObject::tr("Sustenta arcos de ascensão social mais plausíveis que o livre mercado puro"), QObject::tr("Facilita comparação com o mundo real, orientando o leitor rapidamente")},
         QStringList{QObject::tr("Exige mostrar onde termina a liberdade e começa a regulação"), QObject::tr("Risco de parecer neutro demais se não houver tensão visível"), QObject::tr("Leitor vai esperar instituições (justiça, imprensa) coerentes e funcionais"), QObject::tr("Precisa justificar por que a regulação não elimina todos os abusos"), QObject::tr("Fácil deslizar para clichê de 'sistema atual com outro nome'"), QObject::tr("Exige coerência entre leis trabalhistas e o cotidiano dos personagens"), QObject::tr("Burocracia regulatória, se aparecer, precisa ter lógica própria"), QObject::tr("Corrupção em agências reguladoras precisa ser construída, não presumida"), QObject::tr("Um equilíbrio perfeito demais tira a tensão dramática do sistema"), QObject::tr("Precisa decidir que setores são 'estratégicos' o bastante para regulação")}},
        {QObject::tr("Misto"),         QObject::tr("Equilíbrio entre iniciativa privada e participação do Estado em setores estratégicos."),
         QStringList{QObject::tr("Permite conflito direto entre estatais e empresas privadas"), QObject::tr("Rico terreno para tramas de licitações, contratos públicos e lobby"), QObject::tr("Facilita personagens que transitam entre setor público e privado"), QObject::tr("Bom para explorar a burocracia estatal como obstáculo ou aliada"), QObject::tr("Setores estratégicos (energia, saúde) dão ganchos de trama concretos"), QObject::tr("Permite mostrar o Estado como provedor de rede de segurança social"), QObject::tr("Espaço para crítica à ineficiência estatal sem virar distopia"), QObject::tr("Sustenta enredos de privatização, nacionalização e seus escândalos"), QObject::tr("Riqueza privada e serviço público coexistindo gera atrito social natural"), QObject::tr("Boa base para thrillers político-econômicos de propina e cartéis estatais")},
         QStringList{QObject::tr("Exige distinguir claramente o que é estatal e o que é privado"), QObject::tr("Risco de soar burocrático demais se explicado em excesso"), QObject::tr("Leitor vai esperar tensão entre eficiência privada e função social do Estado"), QObject::tr("Precisa justificar o critério de quais setores o Estado escolheu controlar"), QObject::tr("Fácil cair em contradição se estatais competem sem explicar subsídios"), QObject::tr("Exige mostrar as consequências de trocas de governo sobre a economia"), QObject::tr("Corrupção em contratos públicos precisa de mecanismo crível"), QObject::tr("Sem uma crise que teste o equilíbrio, ele vira decoração institucional"), QObject::tr("Precisa lidar com a percepção pública de favoritismo estatal"), QObject::tr("Exige coerência de longo prazo entre política econômica e enredo")}},
        {QObject::tr("Dirigido"),         QObject::tr("O Estado orienta fortemente a economia, definindo prioridades e controlando setores-chave."),
         QStringList{QObject::tr("Estado como personagem coletivo com agenda e prioridades claras"), QObject::tr("Ótimo para tramas de planejamento industrial, metas e prazos"), QObject::tr("Permite conflitos entre burocratas visionários e empresários resistentes"), QObject::tr("Justifica grandes projetos de infraestrutura movidos por decreto"), QObject::tr("Sustenta arcos de mobilização nacional (guerra, reconstrução, corrida espacial)"), QObject::tr("Corrupção e favoritismo na escolha de 'setores-chave' viram fonte de tensão"), QObject::tr("Facilita antagonistas tecnocratas de boas intenções e métodos duros"), QObject::tr("Bom terreno para o culto à eficiência e ao sacrifício coletivo"), QObject::tr("Permite contrastar o discurso oficial de progresso com o custo humano real"), QObject::tr("Dá ao Estado poder visível de moldar cidades, empregos e destinos")},
         QStringList{QObject::tr("Exige um centro de poder claro que define as prioridades econômicas"), QObject::tr("Risco de personagens comuns perderem agência diante do plano estatal"), QObject::tr("Leitor vai querer ver o custo de quem fica fora das prioridades escolhidas"), QObject::tr("Precisa mostrar os mecanismos de controle (cotas, metas, fiscalização)"), QObject::tr("Fácil soar didático se o 'plano' for só pano de fundo sem consequência"), QObject::tr("Exige coerência entre o discurso de progresso e a realidade cotidiana"), QObject::tr("Dissidência ou mercado paralelo precisa de lógica própria"), QObject::tr("Um direcionamento infalível tira a credibilidade dramática do sistema"), QObject::tr("Precisa justificar por que setores fora do foco estatal ainda funcionam"), QObject::tr("Exige clareza sobre quem decide as prioridades e com que legitimidade")}},
        {QObject::tr("Planificado"),         QObject::tr("Economia totalmente controlada pelo Estado. Produção, distribuição e preços centralizados."),
         QStringList{QObject::tr("Cenário fértil para distopia, escassez e mercado negro"), QObject::tr("Justifica racionamento, filas e burocracia como parte do cotidiano"), QObject::tr("Ótimo para tramas de dissidência, contrabando e economia paralela"), QObject::tr("Estado onipresente cria antagonista estrutural sem precisar de vilão único"), QObject::tr("Permite explorar o contraste entre propaganda oficial e vida real"), QObject::tr("Sustenta arcos de sobrevivência e improviso diante da escassez"), QObject::tr("Bom terreno para personagens que sobem na hierarquia do partido ou burocracia"), QObject::tr("Facilita crítica social contundente sobre poder centralizado"), QObject::tr("Rende conflitos claros entre lealdade ao sistema e sobrevivência pessoal"), QObject::tr("O planejamento central dá à trama um 'relógio' visível (metas, planos quinquenais)")},
         QStringList{QObject::tr("Exige construir a burocracia que sustenta o controle central"), QObject::tr("Risco de virar clichê de distopia genérica sem particularidade própria"), QObject::tr("Leitor vai esperar ver as rachaduras do sistema (mercado negro, corrupção interna)"), QObject::tr("Precisa explicar como preços e produção são de fato decididos"), QObject::tr("Fácil perder verossimilhança se a escassez não afetar ninguém importante"), QObject::tr("Exige mostrar o aparato de vigilância e punição por trás do controle"), QObject::tr("Personagens leais ao sistema precisam de motivação além do medo"), QObject::tr("Se tudo funcionar bem demais, o sistema perde tensão dramática"), QObject::tr("Precisa decidir se o colapso do sistema é destino inevitável da trama"), QObject::tr("Exige coerência entre a ideologia oficial e as decisões econômicas mostradas")}},
    }};

    cats << C{QStringLiteral("military"), QObject::tr("Militar"), {
        {QObject::tr("Pacifista"),         QObject::tr("Rejeição ativa da guerra. Conflitos resolvidos por diplomacia. Forças armadas mínimas."),
         QStringList{QObject::tr("Realça a diplomacia, negociação e inteligência como armas principais"), QObject::tr("Bom contraste moral frente a facções vizinhas mais agressivas"), QObject::tr("Permite heróis que vencem por astúcia em vez de força bruta"), QObject::tr("Favorece tramas sobre construção de alianças e tratados"), QObject::tr("Cria tensão quando a paz é testada por ameaças externas"), QObject::tr("Bom terreno para explorar o custo humano da guerra pela ausência dela"), QObject::tr("Facilita personagens diplomatas, mediadores e negociadores como protagonistas"), QObject::tr("Permite mostrar sociedade civil forte e investimento em cultura, não em armas"), QObject::tr("Cria dilemas éticos ricos quando a não-violência é posta à prova"), QObject::tr("Bom para subverter expectativas em gêneros normalmente bélicos")},
         QStringList{QObject::tr("Exige explicar como o grupo se defende de ameaças reais sem exército forte"), QObject::tr("Risco de parecer ingênuo se nunca houver custo real pela fragilidade militar"), QObject::tr("Pode exigir aliados poderosos ou geografia favorável como explicação plausível"), QObject::tr("Precisa equilibrar idealismo com consequências práticas de decisões pacifistas"), QObject::tr("Exige cuidado para que a paz não pareça apenas ausência de conflito na trama"), QObject::tr("Corre risco de reduzir tensão dramática se nunca houver ameaça crível"), QObject::tr("Pode exigir subtramas sobre dissidentes internos que defendem militarização"), QObject::tr("Exige justificar como conflitos internos são resolvidos sem força armada"), QObject::tr("Precisa mostrar preço histórico ou cultural que levou à escolha pacifista"), QObject::tr("Corre risco de personagens pacifistas parecerem passivos demais na trama")}},
        {QObject::tr("Defensivo"),         QObject::tr("Exército existe para proteger o território. Sem ambição expansionista."),
         QStringList{QObject::tr("Equilíbrio entre segurança plausível e ausência de agressividade gratuita"), QObject::tr("Bom para heróis que lutam apenas quando o lar é ameaçado"), QObject::tr("Facilita narrativas de cerco, invasão e resistência territorial"), QObject::tr("Cria clareza moral: o grupo reage, não inicia o conflito"), QObject::tr("Favorece fortificações, muralhas e estratégias defensivas como cenário"), QObject::tr("Bom terreno para explorar sacrifício coletivo pela proteção do território"), QObject::tr("Permite mostrar exército como instituição respeitada, não temida"), QObject::tr("Facilita alianças defensivas mútuas entre nações vizinhas"), QObject::tr("Cria tensão gradual conforme ameaças externas se aproximam das fronteiras"), QObject::tr("Bom para arcos de personagens que se tornam soldados por necessidade, não ambição")},
         QStringList{QObject::tr("Exige justificar por que o grupo nunca expande apesar de ter força militar"), QObject::tr("Precisa de uma ameaça externa plausível para justificar a existência do exército"), QObject::tr("Risco de parecer passivo demais se nunca entrar em ação"), QObject::tr("Exige cuidado para não tornar toda guerra externa automaticamente injusta"), QObject::tr("Pode exigir explicar limites claros entre defesa e retaliação ofensiva"), QObject::tr("Precisa de fronteiras e geografia bem definidas para justificar postura defensiva"), QObject::tr("Corre risco de personagens militares parecerem genéricos sem ambição própria"), QObject::tr("Exige mostrar como recursos são mobilizados rapidamente em caso de ataque"), QObject::tr("Pode pedir subtramas sobre tentação interna de virar ofensiva"), QObject::tr("Precisa equilibrar cenas de tensão constante sem cansar o leitor")}},
        {QObject::tr("Intervencionista"),         QObject::tr("Disposto a usar força militar fora de seu território por causas políticas ou humanitárias."),
         QStringList{QObject::tr("Justifica presença militar em múltiplos cenários e territórios da história"), QObject::tr("Bom para explorar dilemas morais entre ajudar e invadir"), QObject::tr("Cria oportunidades de aliança com facções distantes que pedem socorro"), QObject::tr("Favorece personagens idealistas que defendem intervir por justiça"), QObject::tr("Permite mostrar contradições entre motivos humanitários e interesses ocultos"), QObject::tr("Bom terreno para conflitos entre diferentes potências com a mesma bandeira de ajuda"), QObject::tr("Facilita tramas sobre ocupação, reconstrução e suas consequências"), QObject::tr("Cria espaço para debates internos sobre até onde vale a pena intervir"), QObject::tr("Permite heróis e vilões nascerem do mesmo ato de intervenção, sob óticas opostas"), QObject::tr("Bom para explorar imprensa, opinião pública e legitimação de intervenções")},
         QStringList{QObject::tr("Exige justificar o critério usado para escolher onde e quando intervir"), QObject::tr("Risco de o grupo parecer hipócrita se os motivos declarados forem só fachada"), QObject::tr("Precisa mostrar consequências de longo prazo das intervenções na trama"), QObject::tr("Exige cuidado ao tratar territórios intervencionados como cenário, não só pano de fundo"), QObject::tr("Pode pedir vozes locais para não reduzir o intervencionismo a olhar externo"), QObject::tr("Precisa equilibrar sucesso e fracasso das intervenções ao longo da história"), QObject::tr("Exige explicar custo interno (recursos, vidas, opinião pública) de intervir constantemente"), QObject::tr("Corre risco de simplificar conflitos alheios como pano de fundo para o herói"), QObject::tr("Pode exigir subtramas diplomáticas para justificar cada nova intervenção"), QObject::tr("Precisa cuidado para que a linha entre ajuda e dominação fique clara na trama")}},
        {QObject::tr("Expansionista"),         QObject::tr("A conquista territorial e o domínio militar são objetivos centrais."),
         QStringList{QObject::tr("Motor natural de conflito: fronteiras sempre em disputa"), QObject::tr("Bom para tramas épicas de conquista, campanha e território"), QObject::tr("Favorece antagonistas ambiciosos com metas territoriais claras"), QObject::tr("Cria pressão constante sobre povos e nações vizinhas"), QObject::tr("Facilita arcos de generais, estrategistas e conquistadores como protagonistas"), QObject::tr("Permite mostrar ascensão e queda de impérios ao longo da narrativa"), QObject::tr("Bom terreno para explorar o custo humano da glória militar"), QObject::tr("Cria dilemas entre lealdade ao império e resistência local"), QObject::tr("Favorece riqueza narrativa em múltiplas culturas conquistadas ou anexadas"), QObject::tr("Permite tensão entre ambição do topo e exaustão das tropas na base")},
         QStringList{QObject::tr("Exige justificar economicamente como conquistas contínuas são sustentadas"), QObject::tr("Risco de o expansionismo parecer gratuito sem motivação política ou ideológica clara"), QObject::tr("Precisa mostrar resistência interna e externa proporcional à ambição do grupo"), QObject::tr("Exige cuidado para não romantizar conquista sem mostrar seu custo humano"), QObject::tr("Pode exigir logística plausível de suprimento, exército e administração territorial"), QObject::tr("Precisa de limites geográficos ou políticos que expliquem onde a expansão para"), QObject::tr("Exige vozes dos povos conquistados para evitar visão unilateral do conflito"), QObject::tr("Corre risco de o vilão expansionista soar raso sem motivações além do poder"), QObject::tr("Pode pedir subtramas sobre rebeliões e revoltas em territórios anexados"), QObject::tr("Precisa equilibrar vitórias militares com desgaste político e social ao longo do tempo")}},
    }};

    cats << C{QStringLiteral("technology"), QObject::tr("Tecnologia"), {
        {QObject::tr("Primitivo"),         QObject::tr("Ferramentas simples, sem escrita ou metalurgia avançada. Sociedade de subsistência."),
         QStringList{QObject::tr("Sobrevivência e escassez como motor natural de conflito"), QObject::tr("Aproxima personagens da natureza, com temas de respeito ou medo do desconhecido"), QObject::tr("Bom para explorar comunidade, tradição oral e transmissão de conhecimento"), QObject::tr("Justifica isolamento geográfico e mundos pouco conectados"), QObject::tr("Permite explorar mito e superstição como resposta ao incompreendido"), QObject::tr("Cada ferramenta ou descoberta pode virar um evento narrativo significativo"), QObject::tr("Corpo e habilidade física ganham peso dramático maior que a tecnologia"), QObject::tr("Bom terreno para histórias de origem de civilizações ou povos"), QObject::tr("Ambientes hostis (clima, fauna) tornam-se antagonistas naturais"), QObject::tr("Facilita contraste forte se outro povo do mundo for mais avançado")},
         QStringList{QObject::tr("Exige coerência sobre o que a comunidade sabe e o que não sabe fazer"), QObject::tr("Risco de simplificar a cultura como 'primitiva' em sentido pejorativo"), QObject::tr("Leitor vai esperar explicações de como resolvem problemas básicos (comida, saúde, defesa)"), QObject::tr("Precisa evitar anacronismo de conhecimento que o povo não teria como ter"), QObject::tr("Fácil cair em estereótipo se a sociedade não tiver complexidade social própria"), QObject::tr("Exige pensar nos limites reais de comunicação e deslocamento"), QObject::tr("Doenças, fome e desastres naturais precisam ter peso condizente"), QObject::tr("Se magia ou sorte substituir toda limitação tecnológica, o cenário perde lógica"), QObject::tr("Precisa decidir como o conhecimento se preserva sem escrita, se for o caso"), QObject::tr("Exige cuidado para não infantilizar a cultura em contraste com o 'moderno'")}},
        {QObject::tr("Medieval"),         QObject::tr("Metalurgia, agricultura organizada, primeiras cidades. Tecnologia limitada pela tradição."),
         QStringList{QObject::tr("Estrutura social hierárquica pronta para conflitos de classe e poder"), QObject::tr("Boa base para tramas de honra, lealdade e código de cavalaria"), QObject::tr("Cidades, feudos e castelos oferecem cenários ricos e variados"), QObject::tr("Religião organizada pode ser força política central na trama"), QObject::tr("Guerra, cerco e duelo têm peso ritual e dramático natural"), QObject::tr("Comércio entre cidades cria rotas, rivalidades e intriga"), QObject::tr("Ofícios e guildas dão identidade e conflito a personagens comuns"), QObject::tr("Fácil justificar lendas e superstições coexistindo com a razão prática"), QObject::tr("Sustenta arcos de ascensão social improvável, do camponês ao nobre"), QObject::tr("Tecnologia limitada torna cada avanço (pólvora, imprensa) um evento de peso")},
         QStringList{QObject::tr("Exige coerência entre a tecnologia disponível e o que os personagens conseguem fazer"), QObject::tr("Risco de cair em clichê genérico de 'fantasia medieval europeia'"), QObject::tr("Leitor vai esperar consequências realistas de guerra, fome e doença"), QObject::tr("Precisa justificar os limites de comunicação e viagem entre regiões"), QObject::tr("Fácil ignorar o peso da tradição sobre decisões hoje consideradas simples"), QObject::tr("Exige pensar em como o conhecimento técnico se transmite (guildas, mosteiros)"), QObject::tr("O papel da religião no cotidiano precisa ser mais que cenário"), QObject::tr("Sem atrito, a hierarquia social vira decoração"), QObject::tr("Precisa decidir o grau de mobilidade social realista para a época"), QObject::tr("Exige coerência entre a economia agrária e a escala dos eventos da trama")}},
        {QObject::tr("Industrial"),         QObject::tr("Máquinas a vapor, produção em massa, urbanização acelerada."),
         QStringList{QObject::tr("Urbanização acelerada cria contraste rico entre riqueza fabril e miséria operária"), QObject::tr("Ótimo pano de fundo para lutas de classe e movimentos trabalhistas"), QObject::tr("Máquinas e fábricas dão à trama um ritmo de progresso tangível"), QObject::tr("Ferrovias e navios a vapor abrem o mundo a viagens e conexões novas"), QObject::tr("Poluição e degradação ambiental oferecem conflito moral concreto"), QObject::tr("Novas invenções podem ser motores de trama plausíveis"), QObject::tr("Sustenta arcos de empreendedores ambiciosos e magnatas implacáveis"), QObject::tr("Bom terreno para espionagem industrial e corrida tecnológica entre nações"), QObject::tr("Cidades em expansão criam bairros, guetos e desigualdade visível"), QObject::tr("Permite justificar mudança social rápida dentro da vida de um personagem")},
         QStringList{QObject::tr("Exige mostrar o custo humano da industrialização, não só o progresso"), QObject::tr("Risco de romantizar a modernização sem examinar quem paga o preço"), QObject::tr("Leitor vai esperar condições de trabalho, sindicatos e greves coerentes"), QObject::tr("Precisa justificar o ritmo de inovação tecnológica dentro do mundo"), QObject::tr("Fácil cair em anacronismo se avanços surgirem fora de ordem lógica"), QObject::tr("Exige pensar em infraestrutura (energia, transporte) sustentando a trama"), QObject::tr("Poluição e saúde pública precisam de consequências narrativas reais"), QObject::tr("Se todos se beneficiam igualmente do progresso, perde-se a tensão social"), QObject::tr("Precisa decidir como o Estado reage, ou não, aos excessos da industrialização"), QObject::tr("Exige coerência entre a escala das fábricas e o tamanho do mundo narrado")}},
        {QObject::tr("Moderno"),         QObject::tr("Computação, energia elétrica, comunicação global e medicina avançada."),
         QStringList{QObject::tr("Comunicação instantânea permite tramas globais e coordenação complexa"), QObject::tr("Medicina avançada abre espaço para dilemas éticos (transplantes, genética inicial)"), QObject::tr("Mundo reconhecível facilita a imersão imediata do leitor"), QObject::tr("Redes de informação criam terreno fértil para investigação e conspiração"), QObject::tr("Mobilidade urbana e viagens rápidas ampliam o alcance geográfico da trama"), QObject::tr("Boa base para thrillers, espionagem e crimes tecnológicos"), QObject::tr("Diversidade de profissões especializadas enriquece o elenco de personagens"), QObject::tr("Vigilância e privacidade tornam-se temas narrativos naturais"), QObject::tr("Acesso fácil à informação torna a ignorância do personagem uma escolha, não uma limitação"), QObject::tr("Permite ambientar crises (pandemias, colapsos financeiros) com verossimilhança atual")},
         QStringList{QObject::tr("Exige justificar por que a informação instantânea não resolve o conflito rápido demais"), QObject::tr("Risco de a tecnologia 'resolver' problemas que deveriam ser dramáticos"), QObject::tr("Leitor vai notar inconsistências com a tecnologia real se faltar pesquisa"), QObject::tr("Precisa decidir os limites de vigilância, dados e privacidade no seu mundo"), QObject::tr("Fácil datar a história rapidamente se depender de tecnologia específica"), QObject::tr("Exige coerência entre o acesso à informação e o que os personagens realmente sabem"), QObject::tr("Celular e internet exigem explicação de por que não encurtam todo o conflito"), QObject::tr("Sem limitação de acesso à tecnologia entre personagens, perde-se tensão social"), QObject::tr("Precisa pensar em como a burocracia moderna interfere nas ações dos personagens"), QObject::tr("Exige cuidado para não sufocar o mistério com solução tecnológica fácil demais")}},
        {QObject::tr("Pós-humano"),         QObject::tr("IA, engenharia genética, colonização espacial. Tecnologia transcende os limites biológicos."),
         QStringList{QObject::tr("Permite questionar identidade, corpo e consciência de forma literal"), QObject::tr("IA e engenharia genética dão margem a antagonistas ou aliados não humanos"), QObject::tr("Colonização espacial abre escala épica de mundo e civilizações"), QObject::tr("Ótimo terreno para explorar imortalidade, upload de mente e suas consequências éticas"), QObject::tr("Sustenta tramas sobre desigualdade entre aprimorados e não aprimorados"), QObject::tr("Tecnologia quase mágica permite reviravoltas de escala cósmica"), QObject::tr("Bom para questionar o que define 'humano' através da narrativa"), QObject::tr("Espaço fértil para utopias ambíguas com custos ocultos"), QObject::tr("Facilita antagonistas sistêmicos (IA, corporações pós-humanas) sem vilão único"), QObject::tr("Permite explorar consequências de longo prazo (gerações, séculos) de decisões atuais")},
         QStringList{QObject::tr("Exige regras claras sobre os limites da tecnologia para evitar deus ex machina"), QObject::tr("Risco de a onipotência tecnológica eliminar toda a tensão dramática"), QObject::tr("Leitor vai esperar consequências sociais e éticas da transcendência biológica"), QObject::tr("Precisa justificar por que problemas 'simples' não são resolvidos instantaneamente"), QObject::tr("Fácil perder a identificação do leitor se os personagens deixarem de ser reconhecíveis"), QObject::tr("Exige coerência entre o nível tecnológico e a escala política do mundo"), QObject::tr("IA avançada precisa de limites e motivações, não ser um recurso narrativo vago"), QObject::tr("Se tudo for possível, é preciso ancorar a trama em uma limitação central clara"), QObject::tr("Precisa decidir quem tem acesso à tecnologia pós-humana e quem fica de fora"), QObject::tr("Exige cuidado para que temas filosóficos não substituam conflito e personagem")}},
    }};

    cats << C{QStringLiteral("cosmology"), QObject::tr("Cosmologia"), {
        {QObject::tr("Caótico"),         QObject::tr("O universo não tem ordem ou propósito. Forças imprevisíveis dominam a existência."),
         QStringList{QObject::tr("Imprevisibilidade genuína"), QObject::tr("Ótimo para tons de horror cósmico e desespero existencial"), QObject::tr("Libera o autor de explicar por que coisas ruins acontecem"), QObject::tr("Favorece heróis que criam sentido próprio num universo indiferente"), QObject::tr("Bom para temas de sobrevivência e resiliência humana"), QObject::tr("Permite eventos catastróficos sem necessidade de causa maior"), QObject::tr("Reforça a sensação de pequenez do indivíduo frente ao cosmos"), QObject::tr("Serve bem a narrativas niilistas ou existencialistas"), QObject::tr("Dá liberdade total para reviravoltas de mundo sem justificativa cósmica"), QObject::tr("Cria atmosfera de tensão constante, já que nada é garantido")},
         QStringList{QObject::tr("Cuidado para não parecer falta de planejamento do próprio autor"), QObject::tr("O leitor pode sentir que nada no enredo tem peso real"), QObject::tr("Risco de o final da história parecer arbitrário ou insatisfatório"), QObject::tr("Difícil construir profecias, destinos ou arcos de redenção coerentes"), QObject::tr("Exige compensar a falta de ordem com forte caracterização"), QObject::tr("Personagens precisam de motivações internas fortes, já que o universo não oferece propósito"), QObject::tr("Pode cansar leitores que buscam algum tipo de justiça poética"), QObject::tr("Exige clareza de tom para diferenciar caos temático de erro de escrita"), QObject::tr("Difícil sustentar sequências ou continuidade de mundo entre livros"), QObject::tr("Fácil escorregar para deus ex machina disfarçado de 'aleatoriedade'")}},
        {QObject::tr("Emergente"),         QObject::tr("Padrões surgem do caos, mas sem um plano divino ou determinismo rígido."),
         QStringList{QObject::tr("Padrões que surgem organicamente da história"), QObject::tr("Bom equilíbrio entre surpresa e coerência temática"), QObject::tr("Permite ordem local sem exigir plano cósmico central"), QObject::tr("Favorece culturas e sistemas de crença diversos e conflitantes"), QObject::tr("Dá margem a temas de causalidade sem determinismo rígido"), QObject::tr("Serve bem a tramas sobre construção de civilizações e sociedades"), QObject::tr("Personagens podem interpretar padrões de formas diferentes, gerando conflito"), QObject::tr("Permite ambiguidade sobre se há ou não um propósito maior"), QObject::tr("Bom para narrativas que exploram ciência e mito lado a lado"), QObject::tr("Cria espaço para coincidências significativas sem exigir explicação divina")},
         QStringList{QObject::tr("Exige coerência interna nos padrões que você escolhe mostrar"), QObject::tr("O leitor pode questionar se as coincidências são intencionais ou falha de plot"), QObject::tr("Precisa decidir com clareza os limites entre acaso e padrão emergente"), QObject::tr("Risco de o mundo parecer indeciso entre caos e ordem"), QObject::tr("Exige sutileza para não revelar demais a 'mecânica' por trás da ordem"), QObject::tr("Personagens que buscam sentido podem ficar sem resposta satisfatória se mal calibrado"), QObject::tr("Difícil equilibrar múltiplas culturas com cosmovisões diferentes sem confundir o leitor"), QObject::tr("Precisa sustentar esse equilíbrio ao longo de toda a obra ou série"), QObject::tr("Exige pistas consistentes se os padrões forem relevantes ao clímax"), QObject::tr("Risco de leitores mais exigentes cobrarem uma explicação definitiva que você não pretende dar")}},
        {QObject::tr("Ordenado"),         QObject::tr("O universo segue leis naturais ou divinas consistentes e compreensíveis."),
         QStringList{QObject::tr("Leis naturais ou divinas consistentes e compreensíveis"), QObject::tr("Facilita profecias, ciclos e destinos que realmente se cumprem"), QObject::tr("Bom para heróis que descobrem e usam as regras do universo a seu favor"), QObject::tr("Sustenta cosmogonias e mitologias de criação elaboradas"), QObject::tr("Favorece temas de equilíbrio, justiça cósmica e consequência moral"), QObject::tr("Cria satisfação quando o enredo confirma a ordem estabelecida"), QObject::tr("Serve bem a fantasia épica clássica e alta fantasia"), QObject::tr("Permite construir religiões coerentes com o funcionamento real do mundo"), QObject::tr("Dá previsibilidade que ajuda o leitor a se orientar em mundos complexos"), QObject::tr("Bom terreno para explorar o que acontece quando alguém rompe essa ordem")},
         QStringList{QObject::tr("Exige planejamento das leis cósmicas antes de usá-las na trama"), QObject::tr("Menos espaço para o caos genuíno e o imprevisível"), QObject::tr("Cuidado para a ordem não tornar o enredo previsível demais"), QObject::tr("Precisa justificar rupturas da ordem com peso narrativo real"), QObject::tr("Exige coerência entre cosmologia, magia e religião do mundo"), QObject::tr("Risco de personagens parecerem meros executores do destino, sem agência"), QObject::tr("Difícil surpreender o leitor sem quebrar a própria lógica estabelecida"), QObject::tr("Exige que consequências de violar a ordem sejam mostradas com consistência"), QObject::tr("Fãs atentos vão cobrar explicações quando exceções aparecerem"), QObject::tr("Sustentar isso em séries longas exige documentação cuidadosa da cosmologia")}},
        {QObject::tr("Determinístico"),         QObject::tr("Tudo é predeterminado. O livre-arbítrio é ilusório; o cosmos segue um roteiro fixo."),
         QStringList{QObject::tr("Tudo é predeterminado, o que cria tensão trágica poderosa"), QObject::tr("Excelente para explorar livre-arbítrio como ilusão e seus dilemas morais"), QObject::tr("Favorece estruturas de profecia inescapável e ironia dramática"), QObject::tr("Cria satisfação estética quando peças do destino se encaixam"), QObject::tr("Bom para tramas circulares, loops temporais e repetição significativa"), QObject::tr("Serve bem a tons trágicos, épicos ou religiosos rigorosos"), QObject::tr("Permite ao leitor releituras que revelam pistas do destino já fixado"), QObject::tr("Reforça temas de aceitação, resistência inútil e sentido diante do inevitável"), QObject::tr("Dá o cosmos como antagonista silencioso e onipresente"), QObject::tr("Cria oportunidade de personagens questionarem se resistir vale a pena")},
         QStringList{QObject::tr("O livre-arbítrio é ilusório, o que pode esvaziar decisões dos personagens"), QObject::tr("Risco de a trama parecer sem tensão real, já que o fim já está escrito"), QObject::tr("Exige justificar por que o leitor deve se importar com escolhas que não mudam nada"), QObject::tr("Difícil surpreender sem parecer contradição da própria premissa"), QObject::tr("Precisa de forte trabalho emocional para compensar a falta de suspense de resultado"), QObject::tr("Personagens podem parecer passivos ou reféns do enredo"), QObject::tr("Exige coerência rígida entre profecias e eventos, sem furos"), QObject::tr("Risco de leitores rejeitarem o desfecho por sentirem que 'nada importou'"), QObject::tr("Difícil conciliar com arcos de crescimento pessoal genuíno"), QObject::tr("Exige clareza sobre o que resta de agência humana dentro do roteiro fixo")}},
    }};

    cats << C{QStringLiteral("faction"), QObject::tr("Organização/Facção"), {
        {QObject::tr("Horizontal"),         QObject::tr("Sem hierarquia formal. Decisões por consenso ou rotatividade."),
         QStringList{QObject::tr("Favorece elenco coral, sem um único protagonista dominando decisões"), QObject::tr("Bom para explorar temas de comunidade, pertencimento e cooperação"), QObject::tr("Cria conflitos internos ricos sobre como o consenso deve ser alcançado"), QObject::tr("Permite personagens comuns terem peso real nas decisões do grupo"), QObject::tr("Facilita tramas sobre resistência e movimentos de base"), QObject::tr("Bom terreno para mostrar solidariedade diante de ameaças externas"), QObject::tr("Favorece diversidade de vozes e pontos de vista dentro da facção"), QObject::tr("Cria espaço para debates internos como cenas de tensão dramática"), QObject::tr("Permite lideranças temporárias emergirem organicamente em crises"), QObject::tr("Bom para contrastar com facções rivais mais rígidas e hierárquicas")},
         QStringList{QObject::tr("Exige explicar como decisões urgentes são tomadas sem comando único"), QObject::tr("Risco de o grupo parecer lento ou indeciso em momentos de ação"), QObject::tr("Precisa de mecanismos claros de consenso ou rotatividade de liderança"), QObject::tr("Exige cuidado para que múltiplas vozes não confundam o leitor"), QObject::tr("Pode exigir cenas extras só para mostrar o processo deliberativo"), QObject::tr("Precisa mostrar como discordâncias internas são resolvidas sem fragmentar o grupo"), QObject::tr("Exige justificar coesão do grupo apesar da ausência de hierarquia formal"), QObject::tr("Corre risco de personagens carismáticos dominarem a cena mesmo sem cargo oficial"), QObject::tr("Pode pedir worldbuilding sobre tradições e normas informais que sustentam a estrutura"), QObject::tr("Precisa equilibrar tempo de tela entre vários membros sem diluir o protagonismo")}},
        {QObject::tr("Democrática"),         QObject::tr("Liderança eleita pelos membros. Prestação de contas e representação."),
         QStringList{QObject::tr("Legitimidade clara da liderança perante os próprios membros"), QObject::tr("Bom para tramas de disputa interna por eleição ou reeleição"), QObject::tr("Facilita accountability: líderes podem ser cobrados e substituídos"), QObject::tr("Cria tensão narrativa em torno de campanhas e alianças internas"), QObject::tr("Permite personagens ambiciosos disputarem liderança por vias legítimas"), QObject::tr("Favorece subtramas sobre facções internas dentro da própria organização"), QObject::tr("Bom terreno para explorar promessas, traições e cumprimento de mandato"), QObject::tr("Cria oportunidades de reviravolta quando a base vota contra a liderança"), QObject::tr("Permite mostrar organização crescendo em complexidade institucional"), QObject::tr("Facilita contraste entre líder popular e líder tecnicamente mais capaz")},
         QStringList{QObject::tr("Exige definir regras claras de eleição, mandato e destituição"), QObject::tr("Precisa mostrar consequências de decisões impopulares tomadas pela maioria"), QObject::tr("Risco de parecer burocrático demais para uma facção pequena ou clandestina"), QObject::tr("Exige cuidado para não tornar a votação apenas um recurso de trama pontual"), QObject::tr("Pode exigir subtramas sobre manipulação de voto ou fraude interna"), QObject::tr("Precisa equilibrar tempo entre processo eleitoral e ação da trama principal"), QObject::tr("Exige justificar por que os membros aceitam resultados que não os favorecem"), QObject::tr("Corre risco de liderança eleita parecer fraca em momentos de crise urgente"), QObject::tr("Pode pedir explicar como divergências entre líder e base são geridas"), QObject::tr("Precisa mostrar identidade coletiva forte o bastante para sustentar o processo democrático")}},
        {QObject::tr("Hierárquica"),         QObject::tr("Cadeia de comando clara. Autoridade flui de cima para baixo."),
         QStringList{QObject::tr("Cadeia de comando clara facilita cenas de ação coordenada"), QObject::tr("Bom para explorar ambição, promoção e disputa por posições"), QObject::tr("Cria conflitos ricos entre lealdade pessoal e ordens superiores"), QObject::tr("Favorece protagonistas que sobem de patente ao longo da trama"), QObject::tr("Permite mostrar contraste entre líderes distantes e tropa na linha de frente"), QObject::tr("Bom terreno para tramas de traição, insubordinação e motins"), QObject::tr("Facilita worldbuilding com títulos, ranks e códigos de conduta"), QObject::tr("Cria tensão dramática quando ordens entram em conflito com a moral do personagem"), QObject::tr("Permite estrutura organizacional reconhecível (militar, corporativa, religiosa)"), QObject::tr("Bom para explorar como informação é filtrada ao subir ou descer na hierarquia")},
         QStringList{QObject::tr("Exige definir claramente níveis de comando e suas responsabilidades"), QObject::tr("Risco de personagens de baixo escalão parecerem descartáveis ou sem voz"), QObject::tr("Precisa mostrar como a organização lida com líderes incompetentes ou corruptos"), QObject::tr("Exige cuidado para que ordens superiores não pareçam arbitrárias sem contexto"), QObject::tr("Pode exigir subtramas sobre ascensão e queda dentro da própria hierarquia"), QObject::tr("Precisa justificar lealdade dos subordinados apesar de eventuais abusos de poder"), QObject::tr("Exige consistência nos títulos e protocolos ao longo de toda a narrativa"), QObject::tr("Corre risco de engessar a trama se toda ação depender de aprovação superior"), QObject::tr("Pode pedir explicar como comunicação flui entre topo e base em momentos de crise"), QObject::tr("Precisa equilibrar rigidez estrutural com espaço para iniciativa individual")}},
        {QObject::tr("Autocrática"),         QObject::tr("Poder absoluto nas mãos de um líder ou núcleo muito restrito."),
         QStringList{QObject::tr("Decisões instantâneas de um único líder aceleram o ritmo da trama"), QObject::tr("Cria um alvo humano claro para lealdade, medo ou rebelião interna"), QObject::tr("Bom para explorar culto de personalidade e carisma como armas de poder"), QObject::tr("Favorece conflitos entre o líder e conselheiros que discordam em segredo"), QObject::tr("Permite arcos de ascensão meteórica ou queda brutal de um único personagem"), QObject::tr("Bom terreno para tramas de golpe, sucessão forçada ou assassinato político"), QObject::tr("Cria tensão constante sobre até onde a lealdade dos subordinados realmente vai"), QObject::tr("Facilita explorar o isolamento psicológico de quem detém poder absoluto"), QObject::tr("Permite decisões unilaterais surpreenderem tanto aliados quanto leitores"), QObject::tr("Bom para contrastar eficiência autocrática com o custo humano de sua rigidez")},
         QStringList{QObject::tr("Exige justificar como o líder conquistou e mantém controle absoluto"), QObject::tr("Risco de a organização parecer frágil demais caso o líder seja removido"), QObject::tr("Precisa mostrar mecanismos de controle que impedem revoltas internas"), QObject::tr("Exige cuidado para que o líder não pareça vilão raso sem profundidade"), QObject::tr("Pode exigir subtramas sobre sucessão e disputa pelo vácuo de poder"), QObject::tr("Precisa equilibrar medo e lealdade genuína entre os subordinados"), QObject::tr("Exige mostrar consequências de erros do líder, já que não há checagem interna"), QObject::tr("Corre risco de outros personagens parecerem meros executores sem agência própria"), QObject::tr("Pode pedir explicar como dissidência é identificada e neutralizada"), QObject::tr("Precisa cuidado para que o desfecho da autocracia não pareça resolvido fácil demais")}},
    }};

    cats << C{QStringLiteral("lineage"), QObject::tr("Linhagem"), {
        {QObject::tr("Meritocrática"),         QObject::tr("Herdeiro escolhido por competência e realizações, não por parentesco."),
         QStringList{QObject::tr("Sucessão vira arco narrativo: provas, disputas e provação de competência"), QObject::tr("Qualquer personagem pode ser candidato plausível ao poder, ampliando o elenco possível"), QObject::tr("Cria tensão constante entre candidatos rivais buscando legitimidade por feitos"), QObject::tr("Justifica testes, missões ou conselhos avaliadores como estrutura de enredo"), QObject::tr("Permite reviravoltas quando um favorito perde para um azarão mais competente"), QObject::tr("Reduz a necessidade de árvores genealógicas complexas para justificar o poder"), QObject::tr("Bom para temas de merecimento, sacrifício e prova de caráter do herdeiro"), QObject::tr("Facilita que o protagonista dispute a sucessão vindo de fora do círculo tradicional"), QObject::tr("Vilões podem ser candidatos legítimos com métodos questionáveis, não usurpadores óbvios"), QObject::tr("Dá liberdade para matar herdeiros 'óbvios' sem quebrar a lógica de sucessão")},
         QStringList{QObject::tr("Precisa definir com clareza quem avalia o mérito e por quais critérios, sob risco de parecer arbitrário"), QObject::tr("Exige mostrar como o sistema evita ser manipulado por quem já tem poder ou recursos"), QObject::tr("Corrupção do critério de mérito (subornar avaliadores, sabotar rivais) precisa ser plantada com cuidado"), QObject::tr("Falta de linha de sangue fixa exige outra fonte de legitimidade aos olhos do povo (feitos públicos, testemunhas)"), QObject::tr("Disputas sucessórias meritocráticas tendem a se repetir a cada geração, exigindo variação para não ficar formulaico"), QObject::tr("Personagens sem talento óbvio mas com direito moral ao poder criam tensão que precisa ser resolvida com cuidado"), QObject::tr("Exige clareza sobre o que acontece com candidatos que perdem (exílio, submissão, revolta)"), QObject::tr("Sistema pede instituição ou tradição que sustente as provas ao longo de gerações"), QObject::tr("Risco de mérito virar só disfarce narrativo para 'quem o enredo já escolheu' sem tensão real"), QObject::tr("Precisa equilibrar admiração pelo vencedor com simpatia pelos que ficaram pelo caminho")}},
        {QObject::tr("Eletiva"),         QObject::tr("Sucessores escolhidos por um conselho ou grupo de pares dentro da linhagem."),
         QStringList{QObject::tr("Rica fonte de política interna: alianças, votos, barganhas e traições entre pares"), QObject::tr("Justifica conselhos, câmaras ou colégios eleitorais como palco narrativo recorrente"), QObject::tr("Permite candidatos com agendas e ideologias diferentes disputando a mesma cadeira"), QObject::tr("Cria tensão entre legitimidade formal (eleito) e ambição pessoal (quem 'merecia' vencer)"), QObject::tr("Bom para explorar corrupção, compra de votos e pressão de facções"), QObject::tr("Facilita reviravoltas de última hora (traições, mudanças de lado, escândalos)"), QObject::tr("Dá peso dramático a cada conselheiro/eleitor como personagem com interesse próprio"), QObject::tr("Permite crises de sucessão prolongadas (empates, impasses, disputas judiciais)"), QObject::tr("Abre espaço para outsiders conquistarem apoio através de discurso, favor ou necessidade"), QObject::tr("Facilita comentário social sobre legitimidade do poder e vontade coletiva")},
         QStringList{QObject::tr("Exige mapear quem compõe o corpo eleitor e por que eles têm esse poder"), QObject::tr("Precisa estabelecer regras claras de elegibilidade para o leitor não achar o processo arbitrário"), QObject::tr("Risco de a eleição virar só um evento único sem repercussão política duradoura"), QObject::tr("Alianças e barganhas exigem elenco de conselheiros com motivações próprias, não apenas figurantes"), QObject::tr("Corrupção do processo (fraude, coação) precisa de consequências narrativas se for revelada"), QObject::tr("Legitimidade eleita pode ser contestada por facções tradicionalistas, exigindo esse conflito ser resolvido"), QObject::tr("Sistema pede explicação de como evita golpes ou eleições permanentemente manipuladas por uma facção"), QObject::tr("Ritmo narrativo da eleição (campanha, votação, resultado) precisa ser dosado para não arrastar a trama"), QObject::tr("Precisa decidir o que acontece entre eleições — vácuos de poder ou estabilidade — e mostrar isso"), QObject::tr("Perdedores da eleição precisam de arco próprio (aceitação, revolta, exílio político)")}},
        {QObject::tr("Aristocrática"),         QObject::tr("Primogenitura ou títulos determinam a herança, mas o mérito ainda tem peso."),
         QStringList{QObject::tr("Equilíbrio dramático entre linhagem de sangue e mérito pessoal do herdeiro"), QObject::tr("Primogenitura dá previsibilidade que pode ser dramaticamente quebrada por mortes, bastardia ou desonra"), QObject::tr("Justifica conflitos clássicos de herança: irmãos rivais, primos ambiciosos, tios usurpadores"), QObject::tr("Boa base para tramas de educação e formação do herdeiro (provar-se digno do título)"), QObject::tr("Permite exceções à regra (nomeação por feito excepcional) sem quebrar o sistema todo"), QObject::tr("Cria tensão quando o herdeiro por sangue não é o mais competente para o cargo"), QObject::tr("Facilita subtramas de legitimidade contestada (filhos ilegítimos, adoções, promessas antigas)"), QObject::tr("Título e linhagem dão atalho narrativo de identidade e expectativa social ao herdeiro"), QObject::tr("Permite avós, conselhos de regência e tutores como figuras de autoridade intermediária"), QObject::tr("Bom terreno para explorar o peso da expectativa familiar sobre um protagonista jovem")},
         QStringList{QObject::tr("Exige uma árvore genealógica clara o bastante para o leitor acompanhar quem tem direito ao quê"), QObject::tr("Precisa decidir com precisão as regras de precedência (primogenitura, gênero, legitimidade) e aplicá-las com consistência"), QObject::tr("Risco de confundir o leitor se houver excesso de candidatos com reivindicações simultâneas"), QObject::tr("Quebras da ordem de sucessão (mérito, nomeação) precisam de justificativa forte para não parecer deus ex machina"), QObject::tr("Personagens fora da linha de sucessão direta precisam de motivação clara se desejarem o poder"), QObject::tr("Exige mostrar consequências reais para reivindicações ilegítimas ou contestadas"), QObject::tr("Tempo de regência (herdeiro menor de idade) demanda estabelecer quem manda nesse meio-tempo"), QObject::tr("Fácil recair em previsibilidade se a linha de sucessão for óbvia demais sem reviravoltas plantadas"), QObject::tr("Requer equilíbrio entre respeitar a tradição de sangue e permitir que mérito tenha peso real"), QObject::tr("Casamentos e alianças dinásticas exigem consistência ao longo de gerações para não contradizer a genealogia estabelecida")}},
        {QObject::tr("Hereditária Pura"),         QObject::tr("Sangue é lei. A linhagem determina tudo; desvios são ilegítimos."),
         QStringList{QObject::tr("Clareza absoluta de legitimidade: o sangue decide, sem ambiguidade de critério"), QObject::tr("Excelente motor para tragédia (herdeiro incompetente, cruel ou relutante que não pode ser substituído)"), QObject::tr("Justifica dinastias de longa duração como pano de fundo histórico estável"), QObject::tr("Cria apostas altíssimas para bastardia, adoção ou troca de bebês como reviravoltas"), QObject::tr("Facilita profecias e destinos ligados ao sangue (linhagens abençoadas ou amaldiçoadas)"), QObject::tr("Bom para explorar o peso do dever versus desejo pessoal do herdeiro nascido para o trono"), QObject::tr("Vilões podem ser legítimos por sangue mas ilegítimos por caráter, gerando dilema moral real"), QObject::tr("Permite tramas de usurpação como transgressão clara e grave, com peso simbólico forte"), QObject::tr("Dá solidez histórica ao mundo (registros, títulos, brasões passam sem disputa formal)"), QObject::tr("Facilita crises quando a linhagem se extingue, criando vácuo de poder dramático")},
         QStringList{QObject::tr("Exige justificar por que ninguém contesta um sistema que pode entregar poder a alguém incompetente ou cruel"), QObject::tr("Precisa mostrar mecanismos de controle sobre o herdeiro fraco (regentes, conselheiros, tutores) sem enfraquecer a regra do sangue"), QObject::tr("Risco de o enredo ficar refém de uma única linha de sucessão, limitando quem pode legitimamente competir pelo poder"), QObject::tr("Exige árvore genealógica precisa e consistente, sob risco de contradições graves na trama"), QObject::tr("Bastardia, adoção ou traição na linhagem precisam de regras claras sobre legitimidade"), QObject::tr("Sistema pede explicação para o que acontece se a linhagem se extinguir sem herdeiro"), QObject::tr("Usurpação torna-se o único caminho de mudança de poder, exigindo justificar sua raridade ou dificuldade"), QObject::tr("Personagens fora do sangue real ficam estruturalmente impedidos do poder máximo, limitando certos arcos sem gambiarra narrativa"), QObject::tr("Exige mostrar o custo humano de nascer 'destinado' a um papel que não escolheu"), QObject::tr("Risco de previsibilidade se a ordem de sucessão for óbvia demais sem mortes, segredos ou reviravoltas que a alterem")}},
    }};

    cats << C{QStringLiteral("mythology"), QObject::tr("Mitologia"), {
        {QObject::tr("Filosófica"),         QObject::tr("Mitos como metáforas para verdades humanas. Sem crença literal em deuses ou eventos."),
         QStringList{QObject::tr("Mitos como metáforas para verdades humanas profundas"), QObject::tr("Boa para explorar temas universais sem dogma religioso"), QObject::tr("Permite múltiplas interpretações válidas dos mesmos mitos"), QObject::tr("Favorece protagonistas céticos ou racionalistas"), QObject::tr("Serve bem a narrativas de cunho filosófico ou introspectivo"), QObject::tr("Cria espaço para crítica social através da releitura de mitos"), QObject::tr("Dá liberdade para misturar tradições mitológicas diferentes como metáfora"), QObject::tr("Bom para mundos onde a fé é pessoal e não institucionalizada"), QObject::tr("Permite ambiguidade sobre se deuses realmente existem"), QObject::tr("Reforça temas de busca de sentido em vez de busca de verdade literal")},
         QStringList{QObject::tr("Sem crença literal em deuses ou eventos, o que exige outra fonte de maravilhamento"), QObject::tr("Cuidado para não tornar a mitologia decorativa ou irrelevante à trama"), QObject::tr("Exige profundidade temática para justificar a ausência de mitos literais"), QObject::tr("Risco de leitores de fantasia sentirem falta de estakes sobrenaturais concretos"), QObject::tr("Precisa de clareza sobre o que os mitos simbolizam dentro da história"), QObject::tr("Difícil criar milagres ou intervenções divinas críveis nesse registro"), QObject::tr("Exige personagens capazes de sustentar debates filosóficos sem soar didático"), QObject::tr("Menos espaço para clímax baseado em poder divino literal"), QObject::tr("Risco de o worldbuilding parecer abstrato demais para o leitor médio"), QObject::tr("Exige equilíbrio entre metáfora e enredo concreto para não perder o ritmo narrativo")}},
        {QObject::tr("Simbólica"),         QObject::tr("Histórias sagradas interpretadas como símbolos culturais, não como fatos históricos."),
         QStringList{QObject::tr("Histórias sagradas ricas em significado cultural sem exigir fé literal"), QObject::tr("Boa para explorar como diferentes povos interpretam os mesmos eventos"), QObject::tr("Permite rituais e tradições com peso emocional genuíno"), QObject::tr("Favorece personagens que usam mitos como guia moral, não lei"), QObject::tr("Serve bem a mundos com múltiplas culturas e cosmovisões coexistindo"), QObject::tr("Cria espaço para arte, poesia e canções dentro da narrativa com função simbólica"), QObject::tr("Dá liberdade para o leitor decidir o que é 'verdade' dentro da ficção"), QObject::tr("Bom equilíbrio entre mistério espiritual e realismo"), QObject::tr("Permite ironia entre o que o mito diz e o que realmente aconteceu"), QObject::tr("Reforça a ideia de identidade cultural construída por narrativas compartilhadas")},
         QStringList{QObject::tr("Histórias sagradas interpretadas como símbolos culturais exigem clareza sobre limites"), QObject::tr("Precisa manter consistência sobre o que é lenda e o que é história factual no mundo"), QObject::tr("Cuidado para não confundir o leitor sobre quais eventos místicos realmente ocorreram"), QObject::tr("Exige pesquisa ou criação cuidadosa de tradições culturais coerentes"), QObject::tr("Risco de personagens parecerem incoerentes se tratarem símbolos ora como reais, ora não"), QObject::tr("Difícil equilibrar respeito cultural com liberdade criativa ao inventar mitos"), QObject::tr("Exige sutileza para revelar gradualmente a distância entre mito e fato"), QObject::tr("Menos direto para cenas de ação com poder divino explícito"), QObject::tr("Precisa sustentar múltiplas camadas de leitura sem sobrecarregar o texto"), QObject::tr("Exige atenção para que diferentes culturas do mundo tenham vozes distintas e não uma mitologia genérica")}},
        {QObject::tr("Literal"),         QObject::tr("Os mitos são história real. Deuses, heróis e eventos são tratados como fatos."),
         QStringList{QObject::tr("Deuses, heróis e eventos tratados como fatos concretos da história"), QObject::tr("Excelente para intervenções divinas diretas na trama"), QObject::tr("Favorece heróis de linhagem divina e destinos épicos"), QObject::tr("Cria estakes claros quando deuses podem punir ou recompensar personagens"), QObject::tr("Bom para conflitos entre panteões ou entre mortais e divindades"), QObject::tr("Serve bem a alta fantasia e épicos de tom mítico"), QObject::tr("Permite artefatos e locais sagrados com poder real e verificável"), QObject::tr("Dá ao leitor certeza sobre as regras do sobrenatural no mundo"), QObject::tr("Reforça temas de hybris, favor divino e provação"), QObject::tr("Cria oportunidades de profecias que realmente se cumprem")},
         QStringList{QObject::tr("Tratar mitos como fatos exige coerência rígida entre lore e eventos da trama"), QObject::tr("Risco de deuses ativos resolverem conflitos por conta própria, esvaziando a agência dos personagens"), QObject::tr("Exige explicar por que deuses nem sempre intervêm quando poderiam"), QObject::tr("Precisa equilibrar poder divino com tensão dramática real"), QObject::tr("Difícil manter mistério quando o sobrenatural é confirmado e visível"), QObject::tr("Exige worldbuilding consistente sobre hierarquia e limites dos deuses"), QObject::tr("Personagens desafiando deuses precisam de justificativa forte para não parecer tolice"), QObject::tr("Risco de a presença constante do divino tornar milagres banais"), QObject::tr("Exige cuidado para que cada panteão tenha lógica interna própria"), QObject::tr("Fãs vão cobrar coerência sobre poderes e limites divinos ao longo da obra")}},
        {QObject::tr("Dogmática"),         QObject::tr("Textos sagrados são a verdade absoluta. Questioná-los é heresia."),
         QStringList{QObject::tr("Textos sagrados como verdade absoluta criam conflitos morais poderosos"), QObject::tr("Excelente para explorar fanatismo, fé cega e opressão religiosa"), QObject::tr("Favorece tramas sobre heresia, dissidência e reforma religiosa"), QObject::tr("Cria antagonistas ideológicos complexos e ameaçadores"), QObject::tr("Bom para explorar o custo humano de sistemas de crença rígidos"), QObject::tr("Serve bem a narrativas políticas entrelaçadas com religião de estado"), QObject::tr("Permite personagens presos entre fé herdada e dúvida pessoal"), QObject::tr("Dá peso dramático a rituais, julgamentos e punições religiosas"), QObject::tr("Reforça temas de poder institucional e controle social pela fé"), QObject::tr("Cria terreno fértil para revoluções e cismas dentro da própria religião")},
         QStringList{QObject::tr("Questionar os textos sagrados é heresia, o que limita a liberdade de personagens dentro da ordem estabelecida"), QObject::tr("Exige cuidado para não simplificar fé em vilania unidimensional"), QObject::tr("Risco de o dogma parecer caricatura se não houver nuance nos fiéis"), QObject::tr("Precisa mostrar por que pessoas genuinamente acreditam, não só por que a instituição oprime"), QObject::tr("Exige coerência entre doutrina oficial e prática mostrada na trama"), QObject::tr("Difícil equilibrar crítica à instituição com respeito à espiritualidade dos personagens"), QObject::tr("Personagens hereges precisam de consequências plausíveis e proporcionais"), QObject::tr("Exige clareza sobre quem controla a interpretação dos textos e por quê"), QObject::tr("Risco de o tema pesar demais o tom da obra se não for essa a intenção"), QObject::tr("Sustentar esse sistema em série longa exige mapear facções, cismas e hierarquias internas com cuidado")}},
    }};

    cats << C{QStringLiteral("other"), QObject::tr("Outro"), {
        {QObject::tr("Aberto"),         QObject::tr("Estrutura flexível, sem regras rígidas. Adaptável ao contexto."),
         QStringList{QObject::tr("Máxima liberdade criativa para adaptar o sistema conforme a trama exige"), QObject::tr("Facilita improviso e reviravoltas sem contradizer regras estabelecidas"), QObject::tr("Bom para sistemas que ainda estão sendo descobertos pelos personagens"), QObject::tr("Permite que diferentes grupos usem o sistema de formas distintas"), QObject::tr("Reduz o risco de contradição por excesso de regras fixas"), QObject::tr("Sustenta o mistério sobre como o sistema realmente funciona"), QObject::tr("Fácil introduzir exceções sem quebrar a lógica interna"), QObject::tr("Bom terreno para personagens que reinterpretam ou subvertem o sistema"), QObject::tr("Permite crescimento orgânico do sistema ao longo de uma série longa"), QObject::tr("Dá ao autor margem para corrigir o rumo sem reescrever regras anteriores")},
         QStringList{QObject::tr("Exige disciplina para não parecer que 'vale tudo' sem lógica alguma"), QObject::tr("Risco de o leitor sentir que as regras mudam só para servir à trama"), QObject::tr("Leitor pode ter dificuldade em prever as consequências das ações dos personagens"), QObject::tr("Precisa manter um núcleo de coerência mesmo com flexibilidade nas bordas"), QObject::tr("Fácil perder tensão se nada tiver custo ou limite reconhecível"), QObject::tr("Exige cuidado extra ao apresentar o sistema pela primeira vez ao leitor"), QObject::tr("A ausência de regras claras pode enfraquecer resoluções de conflito"), QObject::tr("Se usado por vilões, precisa ficar claro por que eles não abusam sem limites"), QObject::tr("Precisa registrar internamente o que é e não é possível, mesmo sem explicitar ao leitor"), QObject::tr("Exige revisão cuidadosa para não contradizer o próprio sistema em capítulos posteriores")}},
        {QObject::tr("Semiflexível"),         QObject::tr("Algumas diretrizes existem, mas há espaço para variação e interpretação."),
         QStringList{QObject::tr("Equilíbrio entre previsibilidade e espaço para surpresas"), QObject::tr("Permite exceções pontuais sem comprometer a credibilidade do sistema"), QObject::tr("Bom para mostrar personagens testando os limites das diretrizes"), QObject::tr("Sustenta conflitos entre tradicionalistas e reformistas dentro do próprio sistema"), QObject::tr("Facilita nuance: personagens podem discordar sobre como interpretar as regras"), QObject::tr("Dá margem para zonas cinzentas moralmente interessantes"), QObject::tr("Permite que o sistema evolua ao longo da trama sem parecer arbitrário"), QObject::tr("Bom terreno para personagens especialistas em achar brechas do sistema"), QObject::tr("Sustenta subculturas ou correntes distintas dentro do mesmo sistema"), QObject::tr("Facilita revelações graduais sobre até onde as regras realmente vão")},
         QStringList{QObject::tr("Exige definir claramente o que é diretriz e o que é exceção"), QObject::tr("Risco de parecer inconsistente se as regras mudarem sem explicação"), QObject::tr("Leitor pode questionar por que certas exceções são aceitas e outras não"), QObject::tr("Precisa mostrar quem decide os limites da interpretação do sistema"), QObject::tr("Fácil confundir o leitor se a flexibilidade não tiver padrão reconhecível"), QObject::tr("Exige coerência entre a interpretação de diferentes personagens do mesmo sistema"), QObject::tr("Zonas cinzentas exigem consequências, não só ambiguidade decorativa"), QObject::tr("Se toda regra tiver exceção conveniente, o sistema perde credibilidade"), QObject::tr("Precisa estabelecer um limite absoluto que nunca é quebrado, como âncora"), QObject::tr("Exige cuidado para que 'interpretação livre' não vire desculpa para inconsistência")}},
        {QObject::tr("Estruturado"),         QObject::tr("Regras claras e estabelecidas que guiam o funcionamento do sistema."),
         QStringList{QObject::tr("Regras claras dão ao leitor ferramentas para prever e torcer pelas soluções"), QObject::tr("Bom para tramas de resolução de problemas dentro de limites conhecidos"), QObject::tr("Sustenta rivalidades e competições com critérios objetivos e justos"), QObject::tr("Facilita world-building consistente ao longo de obras longas ou séries"), QObject::tr("Permite plantar pistas que pagam de forma satisfatória depois"), QObject::tr("Bom terreno para personagens que dominam o sistema como especialistas"), QObject::tr("Estrutura clara facilita ensinar o sistema ao leitor sem exposição excessiva"), QObject::tr("Sustenta conflitos sobre quem controla ou administra as regras estabelecidas"), QObject::tr("Permite comparar personagens pela forma como usam o mesmo sistema"), QObject::tr("Facilita consequências lógicas e satisfatórias para as escolhas dos personagens")},
         QStringList{QObject::tr("Exige manter consistência rígida das regras do início ao fim da obra"), QObject::tr("Risco de a trama parecer mecânica ou previsível demais"), QObject::tr("Leitor vai notar e cobrar qualquer contradição às regras estabelecidas"), QObject::tr("Precisa planejar com antecedência as implicações do sistema em cada arco"), QObject::tr("Fácil limitar a criatividade das soluções se as regras forem citadas com rigidez excessiva"), QObject::tr("Exige explicar o sistema ao leitor sem cair em excesso de exposição"), QObject::tr("Personagens não podem burlar as regras sem justificativa dentro da própria lógica"), QObject::tr("Se o sistema for complexo demais, exige cuidado para não sobrecarregar o leitor"), QObject::tr("Precisa decidir quem tem autoridade para mudar ou administrar as regras"), QObject::tr("Exige revisão cuidadosa para eliminar furos de lógica antes da publicação")}},
        {QObject::tr("Rígido"),         QObject::tr("Sistema inflexível com regras absolutas. Desvios não são tolerados."),
         QStringList{QObject::tr("Regras absolutas criam tensão dramática forte quando personagens as desafiam"), QObject::tr("Ótimo para tramas sobre rebelião contra um sistema opressor de regras"), QObject::tr("Consequências previsíveis tornam as escolhas dos personagens mais significativas"), QObject::tr("Sustenta antagonistas que são o próprio sistema, sem precisar de vilão pessoal"), QObject::tr("Bom terreno para sacrifício, punição e dilemas morais de alto risco"), QObject::tr("Facilita a construção de instituições ou ordens com identidade forte e reconhecível"), QObject::tr("Permite explorar o custo de romper tradições ou leis inquebrantáveis"), QObject::tr("A rigidez cria contraste dramático com personagens que buscam exceção ou liberdade"), QObject::tr("Sustenta arcos de desobediência civil ou heresia dentro do sistema"), QObject::tr("Regras absolutas facilitam apostas claras: quebrar ou obedecer, sem meio-termo")},
         QStringList{QObject::tr("Exige justificar por que ninguém encontrou brechas antes dos personagens da trama"), QObject::tr("Risco de o sistema parecer arbitrário se a rigidez não tiver razão de ser"), QObject::tr("Leitor vai esperar punições reais e consistentes para quem desafia as regras"), QObject::tr("Precisa mostrar quem impõe e fiscaliza o cumprimento das regras absolutas"), QObject::tr("Fácil sufocar a agência dos personagens se tudo for determinado pelo sistema"), QObject::tr("Exige coerência total: uma única exceção não explicada quebra a credibilidade"), QObject::tr("Desvios não tolerados exigem definir claramente o que conta como desvio"), QObject::tr("Se a rigidez for só pano de fundo, sem consequência na trama, perde força"), QObject::tr("Precisa decidir se o sistema rígido pode ou não evoluir ao longo da história"), QObject::tr("Exige cuidado para que a inflexibilidade não torne a leitura previsível demais")}},
    }};

    return cats;
}

// ── Helpers — JSON ────────────────────────────────────────────────────────────

static QJsonObject nodeToJson(const ConstrutorStore::Node& node)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"),   node.id);
    o.insert(QStringLiteral("name"), node.name);
    o.insert(QStringLiteral("type"), node.type == ConstrutorStore::NodeType::Rule
                                         ? QStringLiteral("rule")
                                         : QStringLiteral("section"));
    if (!node.content.isEmpty())
        o.insert(QStringLiteral("content"), node.content);
    if (!node.tags.isEmpty())
        o.insert(QStringLiteral("tags"), QJsonArray::fromStringList(node.tags));
    o.insert(QStringLiteral("updatedAt"), node.updatedAt);
    if (node.secret) o.insert(QStringLiteral("secret"), true);
    if (!node.hint.isEmpty()) o.insert(QStringLiteral("hint"), node.hint);
    if (!node.children.isEmpty()) {
        QJsonArray children;
        for (const auto& c : node.children)
            children.append(nodeToJson(c));
        o.insert(QStringLiteral("children"), children);
    }
    return o;
}

static ConstrutorStore::Node nodeFromJson(const QJsonObject& o)
{
    ConstrutorStore::Node node;
    node.id      = o.value(QStringLiteral("id")).toString();
    node.name    = o.value(QStringLiteral("name")).toString();
    node.type    = o.value(QStringLiteral("type")).toString() == QLatin1String("rule")
                       ? ConstrutorStore::NodeType::Rule
                       : ConstrutorStore::NodeType::Section;
    node.content = o.value(QStringLiteral("content")).toString();
    for (const auto& tv : o.value(QStringLiteral("tags")).toArray())
        if (!tv.toString().trimmed().isEmpty()) node.tags.append(tv.toString().trimmed());
    node.updatedAt = o.value(QStringLiteral("updatedAt")).toVariant().toLongLong();
    node.secret = o.value(QStringLiteral("secret")).toBool();
    node.hint = o.value(QStringLiteral("hint")).toString();
    for (const auto& v : o.value(QStringLiteral("children")).toArray())
        node.children.append(nodeFromJson(v.toObject()));
    return node;
}

static QJsonObject mentionToJson(const ConstrutorStore::Mention& m)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"),   m.id);
    o.insert(QStringLiteral("text"), m.text);
    if (!m.nodeId.isEmpty())       o.insert(QStringLiteral("nodeId"), m.nodeId);
    if (!m.sourceType.isEmpty())   o.insert(QStringLiteral("sourceType"), m.sourceType);
    if (!m.sourceLabel.isEmpty()) o.insert(QStringLiteral("sourceLabel"), m.sourceLabel);
    if (!m.chapterId.isEmpty())    o.insert(QStringLiteral("chapterId"), m.chapterId);
    if (m.sceneIndex >= 0)         o.insert(QStringLiteral("sceneIndex"), m.sceneIndex);
    if (!m.manuscriptId.isEmpty()) o.insert(QStringLiteral("manuscriptId"), m.manuscriptId);
    if (!m.itemId.isEmpty())       o.insert(QStringLiteral("itemId"), m.itemId);
    o.insert(QStringLiteral("createdAt"), m.createdAt);
    return o;
}

static ConstrutorStore::Mention mentionFromJson(const QJsonObject& o)
{
    ConstrutorStore::Mention m;
    m.id           = o.value(QStringLiteral("id")).toString();
    m.text         = o.value(QStringLiteral("text")).toString();
    m.nodeId       = o.value(QStringLiteral("nodeId")).toString();
    m.sourceType   = o.value(QStringLiteral("sourceType")).toString();
    m.sourceLabel  = o.value(QStringLiteral("sourceLabel")).toString();
    m.chapterId    = o.value(QStringLiteral("chapterId")).toString();
    m.sceneIndex   = o.value(QStringLiteral("sceneIndex")).toInt(-1);
    m.manuscriptId = o.value(QStringLiteral("manuscriptId")).toString();
    m.itemId       = o.value(QStringLiteral("itemId")).toString();
    m.createdAt    = qint64(o.value(QStringLiteral("createdAt")).toDouble());
    return m;
}

static QJsonObject systemToJson(const ConstrutorStore::System& sys)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"),          sys.id);
    o.insert(QStringLiteral("name"),         sys.name);
    o.insert(QStringLiteral("categoryId"),   sys.categoryId);
    o.insert(QStringLiteral("sliderIndex"),  sys.sliderIndex);
    o.insert(QStringLiteral("createdAt"),    sys.createdAt);
    o.insert(QStringLiteral("updatedAt"),    sys.updatedAt);
    if (sys.trashedAt) o.insert(QStringLiteral("trashedAt"), sys.trashedAt);
    if (!sys.content.isEmpty())
        o.insert(QStringLiteral("content"), sys.content);
    if (!sys.territoryIds.isEmpty()) {
        QJsonArray tids;
        for (const auto& tid : sys.territoryIds) tids.append(tid);
        o.insert(QStringLiteral("territoryIds"), tids);
    }
    if (!sys.tags.isEmpty())
        o.insert(QStringLiteral("tags"), QJsonArray::fromStringList(sys.tags));
    QJsonArray nodes;
    for (const auto& n : sys.nodes)
        nodes.append(nodeToJson(n));
    o.insert(QStringLiteral("nodes"), nodes);
    QJsonArray mentions;
    for (const auto& m : sys.mentions)
        mentions.append(mentionToJson(m));
    o.insert(QStringLiteral("mentions"), mentions);
    if (!sys.trash.isEmpty()) {
        QJsonArray trash;
        for (const auto& t : sys.trash)
            trash.append(QJsonObject{{QStringLiteral("node"), nodeToJson(t.node)}, {QStringLiteral("parentId"), t.parentId},
                                     {QStringLiteral("index"), t.index}, {QStringLiteral("trashedAt"), t.trashedAt}});
        o.insert(QStringLiteral("trash"), trash);
    }
    return o;
}

static ConstrutorStore::System systemFromJson(const QJsonObject& o)
{
    ConstrutorStore::System sys;
    sys.id          = o.value(QStringLiteral("id")).toString();
    sys.name        = o.value(QStringLiteral("name")).toString();
    sys.categoryId  = o.value(QStringLiteral("categoryId")).toString();
    sys.sliderIndex = o.value(QStringLiteral("sliderIndex")).toInt(0);
    sys.createdAt   = o.value(QStringLiteral("createdAt")).toVariant().toLongLong();
    sys.updatedAt   = o.value(QStringLiteral("updatedAt")).toVariant().toLongLong();
    sys.trashedAt   = o.value(QStringLiteral("trashedAt")).toVariant().toLongLong();
    sys.content     = o.value(QStringLiteral("content")).toString();
    for (const auto& tv : o.value(QStringLiteral("territoryIds")).toArray())
        sys.territoryIds.append(tv.toString());
    for (const auto& tv : o.value(QStringLiteral("tags")).toArray())
        if (!tv.toString().trimmed().isEmpty()) sys.tags.append(tv.toString().trimmed());
    for (const auto& nv : o.value(QStringLiteral("nodes")).toArray())
        sys.nodes.append(nodeFromJson(nv.toObject()));
    for (const auto& mv : o.value(QStringLiteral("mentions")).toArray())
        sys.mentions.append(mentionFromJson(mv.toObject()));
    for (const auto& tv : o.value(QStringLiteral("trash")).toArray()) {
        const QJsonObject t = tv.toObject();
        ConstrutorStore::TrashedNode tn;
        tn.node = nodeFromJson(t.value(QStringLiteral("node")).toObject());
        tn.parentId = t.value(QStringLiteral("parentId")).toString();
        tn.index = t.value(QStringLiteral("index")).toInt();
        tn.trashedAt = t.value(QStringLiteral("trashedAt")).toVariant().toLongLong();
        if (!tn.node.id.isEmpty()) sys.trash.append(tn);
    }
    return sys;
}

// ── ConstrutorStore ───────────────────────────────────────────────────────────

ConstrutorStore::ConstrutorStore(QObject* parent)
    : QObject(parent)
{
}

void ConstrutorStore::setProjectRoot(const QString& root)
{
    if (m_root == root) return;
    m_root = root;
    m_systems.clear();
    m_trashedSystems.clear();
}

QString ConstrutorStore::sidecarPath() const
{
    if (m_root.isEmpty()) return {};
    return QDir::cleanPath(m_root + QStringLiteral("/construtor.json"));
}

bool ConstrutorStore::load()
{
    m_systems.clear();
    m_trashedSystems.clear();
    const QString path = sidecarPath();
    if (path.isEmpty()) return false;
    QFile f(path);
    if (!f.exists()) return true;
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray data = f.readAll();
    f.close();

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;

    for (const auto& v : doc.object().value(QStringLiteral("systems")).toArray()) {
        System sys = systemFromJson(v.toObject());
        if (!sys.id.isEmpty()) m_systems.append(std::move(sys));
    }
    for (const auto& v : doc.object().value(QStringLiteral("trashedSystems")).toArray()) {
        System sys = systemFromJson(v.toObject());
        if (!sys.id.isEmpty()) m_trashedSystems.append(std::move(sys));
    }
    return true;
}

bool ConstrutorStore::save() const
{
    const QString path = sidecarPath();
    if (path.isEmpty()) return false;

    QJsonArray systems;
    for (const System& sys : m_systems) systems.append(systemToJson(sys));
    QJsonArray trashed;
    for (const System& sys : m_trashedSystems) trashed.append(systemToJson(sys));
    QJsonObject root;
    root.insert(QStringLiteral("systems"), systems);
    if (!trashed.isEmpty()) root.insert(QStringLiteral("trashedSystems"), trashed);

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

// ── Static lookup ─────────────────────────────────────────────────────────────

const QList<ConstrutorStore::Category>& ConstrutorStore::categories()
{
    static const QList<Category> cats = buildCategories();
    return cats;
}

const ConstrutorStore::Category* ConstrutorStore::categoryById(const QString& id)
{
    for (const Category& c : categories())
        if (c.id == id) return &c;
    return nullptr;
}

// ── Systems CRUD ──────────────────────────────────────────────────────────────

ConstrutorStore::System* ConstrutorStore::findSystem(const QString& id)
{
    for (System& s : m_systems)
        if (s.id == id) return &s;
    return nullptr;
}

const ConstrutorStore::System* ConstrutorStore::system(const QString& id) const
{
    for (const System& s : m_systems)
        if (s.id == id) return &s;
    return nullptr;
}

QString ConstrutorStore::addSystem(const QString& name, const QString& categoryId,
                                    int sliderIndex)
{
    System sys;
    sys.id          = QUuid::createUuid().toString(QUuid::WithoutBraces);
    sys.name        = name;
    sys.categoryId  = categoryId;
    sys.sliderIndex = sliderIndex;
    sys.createdAt   = QDateTime::currentMSecsSinceEpoch();
    sys.updatedAt   = sys.createdAt;
    m_systems.append(std::move(sys));
    save();
    emit changed();
    return m_systems.last().id;
}

bool ConstrutorStore::updateSystem(const QString& id, const QString& name, int sliderIndex)
{
    System* sys = findSystem(id);
    if (!sys) return false;
    sys->name        = name;
    sys->sliderIndex = sliderIndex;
    sys->updatedAt   = QDateTime::currentMSecsSinceEpoch();
    save();
    emit changed();
    return true;
}

bool ConstrutorStore::setSystemTags(const QString& id, const QStringList& tags)
{
    System* sys = findSystem(id);
    if (!sys || sys->tags == tags) return false;
    sys->tags = tags;
    save();
    emit changed();
    return true;
}

bool ConstrutorStore::setNodeTags(const QString& systemId, const QString& nodeId, const QStringList& tags)
{
    System* sys = findSystem(systemId);
    Node* node = sys ? findNode(sys->nodes, nodeId) : nullptr;
    if (!node || node->tags == tags) return false;
    node->tags = tags;
    save();
    emit changed();
    return true;
}

bool ConstrutorStore::updateSystemContent(const QString& id, const QString& content)
{
    System* sys = findSystem(id);
    if (!sys || sys->content == content) return false;
    sys->content   = content;
    sys->updatedAt = QDateTime::currentMSecsSinceEpoch();
    save();
    emit changed();
    return true;
}

bool ConstrutorStore::updateSystemTerritories(const QString& id, const QStringList& territoryIds)
{
    System* sys = findSystem(id);
    if (!sys) return false;
    sys->territoryIds = territoryIds;
    sys->updatedAt     = QDateTime::currentMSecsSinceEpoch();
    save();
    emit changed();
    return true;
}

void ConstrutorStore::removeTerritoryFromAllSystems(const QString& territorioId)
{
    if (territorioId.isEmpty()) return;
    bool anyChanged = false;
    for (auto& sys : m_systems) {
        if (sys.territoryIds.removeAll(territorioId) > 0) {
            sys.updatedAt = QDateTime::currentMSecsSinceEpoch();
            anyChanged = true;
        }
    }
    if (anyChanged) {
        save();
        emit changed();
    }
}

bool ConstrutorStore::removeSystem(const QString& id)
{
    for (int i = 0; i < m_systems.size(); ++i) {
        if (m_systems[i].id != id) continue;
        System sys = m_systems.takeAt(i);
        sys.trashedAt = QDateTime::currentMSecsSinceEpoch();
        m_trashedSystems.append(std::move(sys));
        commit();
        return true;
    }
    return false;
}

bool ConstrutorStore::restoreSystem(const QString& id)
{
    for (int i = 0; i < m_trashedSystems.size(); ++i) {
        if (m_trashedSystems[i].id != id) continue;
        System sys = m_trashedSystems.takeAt(i);
        sys.trashedAt = 0;
        sys.updatedAt = QDateTime::currentMSecsSinceEpoch();
        m_systems.append(std::move(sys));
        commit();
        return true;
    }
    return false;
}

bool ConstrutorStore::setSystemCategory(const QString& id, const QString& categoryId, int sliderIndex)
{
    System* sys = findSystem(id);
    if (!sys || (sys->categoryId == categoryId && sys->sliderIndex == sliderIndex)) return false;
    sys->categoryId = categoryId;
    sys->sliderIndex = sliderIndex;
    sys->updatedAt = QDateTime::currentMSecsSinceEpoch();
    commit();
    return true;
}

bool ConstrutorStore::renameSystem(const QString& id, const QString& name)
{
    System* sys = findSystem(id);
    if (!sys || sys->name == name || name.trimmed().isEmpty()) return false;
    sys->name = name;
    sys->updatedAt = QDateTime::currentMSecsSinceEpoch();
    commit();
    return true;
}

bool ConstrutorStore::setSliderIndex(const QString& id, int sliderIndex)
{
    System* sys = findSystem(id);
    if (!sys || sys->sliderIndex == sliderIndex) return false;
    sys->sliderIndex = sliderIndex;
    sys->updatedAt = QDateTime::currentMSecsSinceEpoch();
    commit();
    return true;
}

void ConstrutorStore::commit()
{
    save();
    emit changed();
}

// ── Nodes CRUD ────────────────────────────────────────────────────────────────

ConstrutorStore::Node* ConstrutorStore::findNode(QList<Node>& nodes, const QString& id)
{
    for (Node& n : nodes) {
        if (n.id == id) return &n;
        Node* c = findNode(n.children, id);
        if (c) return c;
    }
    return nullptr;
}

bool ConstrutorStore::removeNodeRecursive(QList<Node>& nodes, const QString& id)
{
    for (int i = 0; i < nodes.size(); ++i) {
        if (nodes[i].id == id) {
            nodes.removeAt(i);
            return true;
        }
        if (removeNodeRecursive(nodes[i].children, id)) return true;
    }
    return false;
}

QString ConstrutorStore::addNode(const QString& systemId, const QString& parentNodeId,
                                  NodeType type, const QString& name, int index, const QString& hint)
{
    System* sys = findSystem(systemId);
    if (!sys) return {};

    Node newNode;
    newNode.id        = QUuid::createUuid().toString(QUuid::WithoutBraces);
    newNode.name      = name;
    newNode.type      = type;
    newNode.updatedAt = QDateTime::currentMSecsSinceEpoch();
    newNode.hint      = hint;

    QList<Node>* list = &sys->nodes;
    if (!parentNodeId.isEmpty()) {
        Node* parent = findNode(sys->nodes, parentNodeId);
        if (!parent) return {};
        list = &parent->children;
    }
    if (index < 0 || index > list->size()) list->append(newNode);
    else list->insert(index, newNode);

    save();
    emit changed();
    return newNode.id;
}

bool ConstrutorStore::updateNode(const QString& systemId, const QString& nodeId,
                                  const QString& name, const QString& content)
{
    System* sys = findSystem(systemId);
    if (!sys) return false;
    Node* node = findNode(sys->nodes, nodeId);
    if (!node) return false;
    node->name      = name;
    node->content   = content;
    node->updatedAt = QDateTime::currentMSecsSinceEpoch();
    save();
    emit changed();
    return true;
}

namespace {
// Acha a lista que contém o nó, o índice nela e o id do pai (vazio = raiz).
bool locate(QList<ConstrutorStore::Node>& list, const QString& id, const QString& parentId,
            QList<ConstrutorStore::Node>** outList, int* outIndex, QString* outParent)
{
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].id == id) { *outList = &list; *outIndex = i; *outParent = parentId; return true; }
        if (locate(list[i].children, id, list[i].id, outList, outIndex, outParent)) return true;
    }
    return false;
}
}

bool ConstrutorStore::removeNode(const QString& systemId, const QString& nodeId)
{
    System* sys = findSystem(systemId);
    if (!sys) return false;
    QList<Node>* list = nullptr;
    int index = -1;
    QString parent;
    if (!locate(sys->nodes, nodeId, QString(), &list, &index, &parent)) return false;
    TrashedNode t;
    t.node = list->takeAt(index);
    t.parentId = parent;
    t.index = index;
    t.trashedAt = QDateTime::currentMSecsSinceEpoch();
    sys->trash.append(t);
    sys->updatedAt = t.trashedAt;
    commit();
    return true;
}

bool ConstrutorStore::restoreNode(const QString& systemId, const QString& nodeId)
{
    System* sys = findSystem(systemId);
    if (!sys) return false;
    for (int i = sys->trash.size() - 1; i >= 0; --i) {
        if (sys->trash[i].node.id != nodeId) continue;
        TrashedNode t = sys->trash.takeAt(i);
        QList<Node>* list = &sys->nodes;
        if (!t.parentId.isEmpty())
            if (Node* p = findNode(sys->nodes, t.parentId)) list = &p->children;   // pai sumiu = volta pra raiz
        list->insert(qBound(0, t.index, int(list->size())), t.node);
        sys->updatedAt = QDateTime::currentMSecsSinceEpoch();
        commit();
        return true;
    }
    return false;
}

bool ConstrutorStore::moveNode(const QString& systemId, const QString& nodeId, int delta)
{
    System* sys = findSystem(systemId);
    if (!sys || !delta) return false;
    QList<Node>* list = nullptr;
    int index = -1;
    QString parent;
    if (!locate(sys->nodes, nodeId, QString(), &list, &index, &parent)) return false;
    const int to = index + delta;
    if (to < 0 || to >= list->size()) return false;
    list->swapItemsAt(index, to);
    sys->updatedAt = QDateTime::currentMSecsSinceEpoch();
    commit();
    return true;
}

bool ConstrutorStore::setNodeSecret(const QString& systemId, const QString& nodeId, bool secret)
{
    System* sys = findSystem(systemId);
    Node* node = sys ? findNode(sys->nodes, nodeId) : nullptr;
    if (!node || node->secret == secret) return false;
    node->secret = secret;
    node->updatedAt = QDateTime::currentMSecsSinceEpoch();
    commit();
    return true;
}

bool ConstrutorStore::addNodes(const QString& systemId, const QList<Draft>& drafts)
{
    System* sys = findSystem(systemId);
    if (!sys || drafts.isEmpty()) return false;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    std::function<Node(const Draft&)> make = [&](const Draft& d) {
        Node n;
        n.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        n.name = d.name;
        n.type = d.type;
        n.hint = d.hint;
        n.updatedAt = now;
        for (const auto& c : d.children) n.children.append(make(c));
        return n;
    };
    for (const auto& d : drafts) sys->nodes.append(make(d));
    sys->updatedAt = now;
    commit();
    return true;
}

const ConstrutorStore::Node* ConstrutorStore::findNodeIn(const QList<Node>& nodes, const QString& id)
{
    for (const Node& n : nodes) {
        if (n.id == id) return &n;
        if (const Node* c = findNodeIn(n.children, id)) return c;
    }
    return nullptr;
}

// ── Mentions CRUD ─────────────────────────────────────────────────────────────

int ConstrutorStore::replaceInMentionTexts(const QVector<QPair<QString, QString>>& terms)
{
    if (terms.isEmpty()) return 0;

    QVector<QPair<QRegularExpression, QString>> compiled;
    compiled.reserve(terms.size());
    for (const auto& t : terms) {
        if (t.first.isEmpty() || t.first == t.second) continue;
        compiled.append({ QRegularExpression(
                              QStringLiteral("(?<![\\p{L}\\p{N}_])%1(?![\\p{L}\\p{N}_])")
                                  .arg(QRegularExpression::escape(t.first)),
                              QRegularExpression::UseUnicodePropertiesOption),
                          t.second });
    }
    if (compiled.isEmpty()) return 0;

    int touched = 0;
    for (System& it : m_systems) {
        for (Mention& mn : it.mentions) {
            const QString before = mn.text;
            for (const auto& c : compiled) mn.text.replace(c.first, c.second);
            if (mn.text != before) ++touched;
        }
    }

    if (touched > 0) {
        save();
        emit changed();
    }
    return touched;
}

QString ConstrutorStore::addMention(const QString& systemId, const Mention& mention)
{
    System* sys = findSystem(systemId);
    if (!sys) return {};

    Mention m = mention;
    m.id        = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m.createdAt = QDateTime::currentMSecsSinceEpoch();
    sys->mentions.append(std::move(m));

    save();
    emit changed();
    return sys->mentions.last().id;
}

bool ConstrutorStore::removeMention(const QString& systemId, const QString& mentionId)
{
    System* sys = findSystem(systemId);
    if (!sys) return false;
    const int before = sys->mentions.size();
    sys->mentions.erase(std::remove_if(sys->mentions.begin(), sys->mentions.end(),
                                        [&](const Mention& m) { return m.id == mentionId; }),
                         sys->mentions.end());
    if (sys->mentions.size() == before) return false;
    save();
    emit changed();
    return true;
}
