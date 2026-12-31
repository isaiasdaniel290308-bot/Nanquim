/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_LINES_H
#define NANQUIM_LINES_H

#include <QBitArray>
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QSharedPointer>
#include <QVector>

#include <KoColor.h>
#include <kis_types.h>
#include <kundo2magicstring.h>

#include "NanquimLineGeometry.h"
#include "kritaui_export.h"

class KisFreehandStrokeInfo;
class KisResourcesSnapshot;
class KisStrokeStrategy;
class KisStrokeJobData;
class KUndo2Command;
class KisPostExecutionUndoAdapter;
class KisTransaction;

// ---------------------------------------------------------------------------
// Camada de traço. É uma camada de pintura comum (abre em qualquer Krita) que
// também lembra cada linha: por onde a caneta passou, com que pincel, e a
// imagem que aquela linha deixou. Pintar custa o mesmo que numa camada normal;
// apagar ou corrigir uma linha refaz só os pedaços da página que ela toca,
// a partir das imagens guardadas, sem pintar as outras de novo.
//
// O estado é imutável e mora numa propriedade do nó: duplicar ou copiar a
// camada leva as linhas junto, e desfazer é trocar um ponteiro.
// ---------------------------------------------------------------------------
namespace NanquimLine
{

const int TILE = 64;
inline qint64 tileKey(int col, int row) { return (qint64(col) << 32) | quint32(row); }
inline int tileCol(qint64 key) { return int(key >> 32); }
inline int tileRow(qint64 key) { return int(quint32(key & 0xffffffff)); }

/// O pincel de uma linha, guardado uma vez só para todas que o usaram.
struct Pen {
    QByteArray id;   ///< resumo do conteúdo
    QByteArray xml;  ///< pincel completo, compactado
    QString name;
    qreal size = 0;
};
using PenSP = QSharedPointer<const Pen>;

struct Line {
    enum Kind { Stroke, Patch };
    Kind kind = Stroke;
    quint64 id = 0;          ///< vale nesta sessão, para a ferramenta lembrar o que escolheu
    Path path;               ///< vazio = restos sem dono (só a imagem)
    PenSP pen;
    KoColor color, back;
    QString op;
    float opacity = 1;
    QBitArray flags;
    /// a imagem da linha: só a opacidade, ou os pontos inteiros se ela tem mais de uma cor.
    /// Na pintura de fora (Patch), os pontos e quais deles valem.
    QHash<qint64, QByteArray> tiles;
    const KoColorSpace *pixels = nullptr; ///< nulo = só opacidade
    quint64 seal = 0;        ///< a soma das imagens logo que ela foi pintada. Igual à de agora: ninguém apagou nada

    Samples samples;         ///< o caminho em pedacinhos, pronto para comparar
    QRectF box;

    bool editable() const { return kind == Stroke && !path.isEmpty() && pen; }
    void prepare();
};
using LineSP = QSharedPointer<const Line>;

struct State {
    QVector<LineSP> items;   ///< de baixo para cima
    KRITAUI_EXPORT int strokes() const;
};
using StateSP = QSharedPointer<const State>;

enum EraserMode { EraseNormal, EraseToCrossing, EraseWhole, EraserModeCount };
enum EditMode { Pull, Thicker, Thinner, Smoother, Join, Pick, Push, EditModeCount }; // vai para a configuração: novos no fim

class KRITAUI_EXPORT Options : public QObject
{
    Q_OBJECT
public:
    static Options *instance();
    EraserMode eraser() const { return m_eraser; }
    EditMode mode() const { return m_mode; }
    int reach() const { return m_reach; } ///< alcance na tela: 0 curto, 1 médio, 2 longo
    void setEraser(EraserMode mode);
    void setMode(EditMode mode);
    void setReach(int reach);

    /// as linhas escolhidas na ferramenta (valem para a camada ativa)
    const QSet<quint64> &chosen() const { return m_chosen; }
    void choose(const QSet<quint64> &ids);

    /// as linhas de alguma camada mudaram (traço, borracha, desfazer); chega na linha da tela
    void notifyLines() { Q_EMIT linesChanged(); }
Q_SIGNALS:
    void changed();
    void linesChanged();
private:
    Options();
    void save() const;
    EraserMode m_eraser {EraseToCrossing};
    EditMode m_mode {Pull};
    int m_reach {1};
    QSet<quint64> m_chosen;
};

KRITAUI_EXPORT bool isLineLayer(KisNodeSP node);
KRITAUI_EXPORT bool hasLines(KisNodeSP node); ///< é uma camada de traço e já tem alguma linha
KRITAUI_EXPORT bool hasChosen(KisNodeSP node); ///< alguma das linhas escolhidas está nesta camada
KRITAUI_EXPORT StateSP stateOf(KisNodeSP node);
/// transforma uma camada de pintura vazia (ou recém-criada) em camada de traço
KRITAUI_EXPORT void makeLineLayer(KisNodeSP node, StateSP state = StateSP());
/// volta a ser uma camada comum; o desenho não muda. Dá para desfazer.
KRITAUI_EXPORT KUndo2Command *forgetLinesCommand(KisNodeSP node);
KRITAUI_EXPORT KUndo2Command *keepLinesCommand(KisNodeSP node); ///< o que já estava pintado vira fundo das linhas

/// pincéis que precisam ler o que está embaixo não têm como virar linha
KRITAUI_EXPORT bool brushWorks(KisPaintOpPresetSP preset);
/// chamado antes de pintar: verdadeiro se este pincel não serve nesta camada (já avisa)
KRITAUI_EXPORT QString refusal(KisNodeSP node, KisPaintOpPresetSP preset);

/// o traço de qualquer ferramenta que usa o pincel (pincel, linha, elipse…)
KRITAUI_EXPORT KisStrokeStrategy *newStroke(KisSharedPtr<KisResourcesSnapshot> resources,
                                            const QVector<KisFreehandStrokeInfo*> &infos,
                                            const KUndo2MagicString &name, int flags);

/// a maior diferença, de 0 a 255, entre a imagem da camada e as linhas guardadas (para testes)
KRITAUI_EXPORT int worstDifference(KisNodeSP node);

/// lê as linhas guardadas no arquivo e passa a guardá-las ao salvar
KRITAUI_EXPORT void attach(KisImageSP image);

// ---------------------------------------------------------------------------
// Mudar as linhas de uma camada. Tudo roda dentro de um traço da imagem.
// ---------------------------------------------------------------------------
/// confere a imagem da camada com as linhas; o que outra ferramenta mudou entra na conta
KRITAUI_EXPORT StateSP synced(KisNodeSP node);

/// desenha a linha de novo com o pincel dela. Pode demorar: nunca na tela.
KRITAUI_EXPORT LineSP redrawn(const Line &from, const Path &path);

class KRITAUI_EXPORT LiveEdit
{
public:
    explicit LiveEdit(KisNodeSP node);
    ~LiveEdit();
    StateSP before() const { return m_before; }
    StateSP now() const { return m_now; }
    void show(StateSP next);
    /// falso se nada mudou
    bool commit(KisPostExecutionUndoAdapter *undo, const KUndo2MagicString &name);
    void revert();

private:
    KisNodeSP m_node;
    KisPaintDeviceSP m_dev;
    StateSP m_before, m_now;
    QScopedPointer<KisTransaction> m_transaction;
    bool m_touched {false};
};

/// várias de uma vez, em paralelo. Quem não puder ser refeita volta como estava.
KRITAUI_EXPORT QVector<LineSP> redrawnAll(const QVector<QPair<LineSP, Path>> &lines);
/// As linhas em outro tamanho ou ângulo, **pintadas de novo** com o pincel delas: a borda continua nítida.
/// O que a borracha já tinha comido continua comido. Quem não tem caminho (pintura de fora) é esticado.
KRITAUI_EXPORT QVector<LineSP> remade(const QVector<LineSP> &lines, const QTransform &t);
/// Uma linha em correção: como estava, e o caminho novo, ponto a ponto com o de antes.
class Bites;
struct Reshape {
    LineSP from;
    Path base, path;
    QSharedPointer<const Bites> bites; ///< o que a borracha já tinha comido (nulo = nada)
    bool checked = false;              ///< já foi conferido; acontece uma vez por correção
};
using ReshapeSP = QSharedPointer<Reshape>;
/// Pinta as linhas nos caminhos novos. O que a borracha comeu acompanha a linha. Nulo onde não deu.
KRITAUI_EXPORT QVector<LineSP> reshaped(const QVector<ReshapeSP> &lines);
/// a mesma linha em outro lugar, sem pintar de novo: os pontos são os mesmos
KRITAUI_EXPORT LineSP shifted(const Line &line, const QPoint &delta);

/// um número novo para uma linha
KRITAUI_EXPORT quint64 newLineId();
KRITAUI_EXPORT PenSP penFor(KisPaintOpPresetSP preset);
/// Monta os pincéis para refazer linhas. Chame na linha da tela, antes de começar a correção.
/// Falso: esta linha não dá para refazer (ainda dá para apagar e mover).
KRITAUI_EXPORT bool prepareBrush(const PenSP &pen);
KRITAUI_EXPORT void prepareBrushes(const StateSP &state);
KRITAUI_EXPORT LineSP lineById(const StateSP &state, quint64 id);
/// troca linhas pelo id (uma lista vazia apaga) e põe outras por cima
KRITAUI_EXPORT StateSP replaced(const StateSP &state, const QHash<quint64, QVector<LineSP>> &lines,
                                const QVector<LineSP> &extra = QVector<LineSP>());

/// Uma correção em andamento: um traço da imagem em que cada passo recebe as linhas de antes e
/// as de agora e devolve as próximas. Vira um passo só do desfazer.
using EditStep = std::function<StateSP(const StateSP &before, const StateSP &now)>;
KRITAUI_EXPORT KisStrokeStrategy *newEdit(KisNodeSP node, KisPostExecutionUndoAdapter *undo, const KUndo2MagicString &name);
KRITAUI_EXPORT KisStrokeJobData *newEditStep(const EditStep &step);

/// tira de `state` o trecho de cada linha encostada por a-b até o cruzamento mais próximo
KRITAUI_EXPORT StateSP erasedToCrossing(StateSP state, const QPointF &a, const QPointF &b, qreal radius, bool whole);

} // namespace NanquimLine

#endif // NANQUIM_LINES_H
