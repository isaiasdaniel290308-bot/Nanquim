/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_LINE_TOOL_H
#define NANQUIM_LINE_TOOL_H

#include <kis_types.h>

class KisViewManager;

// ---------------------------------------------------------------------------
// Ferramenta "Corrigir linha": puxa, engrossa, afina, suaviza, liga e escolhe
// as linhas de uma camada de traço (NanquimLines.h).
// ---------------------------------------------------------------------------
namespace NanquimLine
{

const char *const TOOL_ID = "NanquimLineTool";

/// Chamado uma vez, junto com as outras ferramentas (KisApplication::loadPlugins)
void registerTool();

/// a camada de traço ativa, se dá para mexer nela
KisNodeSP activeLineLayer(KisViewManager *vm);

/// cria uma camada de traço logo acima da ativa e passa a usá-la
bool addLineLayer(KisViewManager *vm);

/// Escolhe o que a ferramenta Transformar pegaria: as linhas dentro da seleção, ou todas se não há
/// seleção. Falso se não há linha nenhuma para escolher.
bool chooseForTransform(KisViewManager *vm);

enum ChosenAction { UseColor, UseBrush, Duplicate, Remove, ChooseAll, ChooseNone };
/// age nas linhas escolhidas. Falso se não havia o que fazer.
bool applyToChosen(KisViewManager *vm, ChosenAction action);

} // namespace NanquimLine

#endif // NANQUIM_LINE_TOOL_H
