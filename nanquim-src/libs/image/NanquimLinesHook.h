/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_LINES_HOOK_H
#define NANQUIM_LINES_HOOK_H

#include <functional>

#include "kis_types.h"
#include "kritaimage_export.h"

class QTransform;
class KisUndoAdapter;

// O motor de imagem do Krita não conhece a camada de traço (libs/ui/NanquimLines.cpp). Estes são os
// dois lugares em que ele precisa avisar: a imagem inteira se transforma, ou duas camadas se juntam.
struct KRITAIMAGE_EXPORT NanquimLinesHook {
    /// a camada, a transformação e como aplicá-la aos pontos; falso = seguir como sempre
    static std::function<bool(KisNode *, const QTransform &, const std::function<void(KisPaintDeviceSP)> &, KisUndoAdapter *)> transform;
    /// na linha da tela, antes de um comando que transforma a imagem
    static std::function<void()> prepare;
    /// a camada nova já tem os pontos das duas; `above` pode ser nulo
    static std::function<void(KisNode *to, KisNode *below, KisNode *above)> merge;
};

#endif // NANQUIM_LINES_HOOK_H
