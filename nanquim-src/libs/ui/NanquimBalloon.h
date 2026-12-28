/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_BALLOON_H
#define NANQUIM_BALLOON_H

#include <QObject>
#include <QString>

#include "NanquimBalloonShapes.h"

class KisViewManager;

// ---------------------------------------------------------------------------
// Ferramenta Balão. Desenha o contorno com o pincel atual, preenche o miolo e
// junta com o que encosta. O resultado mora num grupo "Balão N" com duas
// camadas de pintura, "Linha" e "Fundo", que valem em qualquer programa que
// abra .kra ou PSD.
// ---------------------------------------------------------------------------
namespace NanquimBalloon
{

const char *const TOOL_ID = "NanquimBalloonTool";

enum FillColor { White, Background, Foreground, FillColorCount };

/// O que a barra e as opções da ferramenta mostram. Fica guardado entre sessões.
class Options : public QObject
{
    Q_OBJECT
public:
    static Options *instance();

    Kind kind() const { return m_kind; }
    Meet meet() const { return m_meet; }
    FillColor fillColor() const { return m_fill; }
    void setKind(Kind kind);
    void setMeet(Meet meet);
    void setFillColor(FillColor fill);

    /// a próxima forma começa outro balão, por cima do atual
    bool startsNew() const { return m_startsNew; }
    void setStartsNew(bool on);

Q_SIGNALS:
    void changed();

private:
    Options();
    void save() const;
    Kind m_kind {Pen};
    Meet m_meet {Join};
    FillColor m_fill {White};
    bool m_startsNew {false};
};

/// Chamado uma vez, junto com as outras ferramentas (KisApplication::loadPlugins)
void registerTool();

/// Camada para colorir entre a linha e o fundo do balão ativo, presa ao
/// contorno (herda o alfa do Fundo). Falso se a camada ativa não é de um balão.
bool addColorLayer(KisViewManager *vm);

} // namespace NanquimBalloon

#endif // NANQUIM_BALLOON_H
