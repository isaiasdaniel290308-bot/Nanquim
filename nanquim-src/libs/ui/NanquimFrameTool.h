/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_FRAME_TOOL_H
#define NANQUIM_FRAME_TOOL_H

#include <QObject>
#include <QString>

#include "NanquimFrameGeometry.h"

class KisViewManager;

// ---------------------------------------------------------------------------
// Ferramenta Requadro: corta a página com um risco, desenha quadros soltos e
// ajusta cantos e bordas. Os quadros são formas vetoriais na camada
// "Requadros", a mesma da janela de arranjos prontos: tudo que edita vetor no
// Krita continua valendo para eles.
// ---------------------------------------------------------------------------
namespace NanquimFrame
{

const char *const TOOL_ID = "NanquimFrameTool";

enum Mode { Cut, Rect, Corners, Hand, Adjust, Erase, ModeCount };
enum Size { None, Thin, Medium, Wide, SizeCount };   // calha e borda, em proporção da página

class Options : public QObject
{
    Q_OBJECT
public:
    static Options *instance();

    Mode mode() const { return m_mode; }
    Size gutter() const { return m_gutter; }
    Size border() const { return m_border; }
    bool linked() const { return m_linked; }
    void setMode(Mode mode);
    void setGutter(Size size);
    void setBorder(Size size);
    void setLinked(bool on);
    /// a página mudou por fora da ferramenta (tampa ligada, documento trocado)
    void touch() { Q_EMIT changed(); }

Q_SIGNALS:
    void changed();

private:
    Options();
    void save() const;
    Mode m_mode {Cut};
    Size m_gutter {Medium};
    Size m_border {Medium};
    bool m_linked {true};
};

/// Chamado uma vez, junto com as outras ferramentas (KisApplication::loadPlugins)
void registerTool();

/// Muda a borda de todos os quadros da página
bool applyBorder(KisViewManager *vm);

/// A tampa: branco em tudo o que está fora dos quadros, para esconder a arte
/// que passa da borda. Fica na camada Requadros, atrás das bordas.
bool hasCover(KisViewManager *vm);
bool setCover(KisViewManager *vm, bool on);
/// refaz a tampa se ela existe (depois de criar quadros por outro caminho)
void refreshCover(KisViewManager *vm);

} // namespace NanquimFrame

#endif // NANQUIM_FRAME_TOOL_H
