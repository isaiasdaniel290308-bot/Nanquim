/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Barra do topo (protótipo final): galeria, título e estado do salvamento, ajuda;
// à direita pincel, borracha, seleção, ferramentas, quadrinhos, camadas e cor
// ---------------------------------------------------------------------------
const char *TOP_STYLE =
    // barra do protótipo final: fundo grafite, linha fina embaixo, botões de
    // 44 px com canto de 8 px; ativo = borda na cor de destaque (sem sombra)
    "QToolBar#nanquimTop { background: #24231f; border: none; border-bottom: 1px solid #4a4842;"
    "  spacing: 4px; padding: 6px 10px; }"
    "QToolBar#nanquimTop::separator { background: #4a4842; width: 1px; margin: 8px 6px; }"
    "QToolBar#nanquimTop QToolButton { border: 1px solid transparent; border-radius: 10px; padding: 10px;"
    "  color: #eeeae0; min-width: 22px; min-height: 22px; }"
    "QToolBar#nanquimTop QToolButton:hover { background: rgba(255,255,255,0.05); }"
    "QToolBar#nanquimTop QToolButton:pressed { background: #34332e; }"
    "QToolBar#nanquimTop QToolButton:checked { background: #2a3d38; border: 1px solid #3e8e7e; }"
    "QToolBar#nanquimTop QToolButton::menu-indicator { image: none; width: 0px; }"
    "QToolBar#nanquimTop QToolButton[nanquimHover=\"true\"]:!checked { background: rgba(255,255,255,0.08); }"
    "QToolBar#nanquimTop QToolButton#nanquimBrushButton { padding: 4px 12px 4px 4px; font-size: 14px;"
    "  font-weight: 700; color: #eeeae0; background: #34332e; border: 1px solid #4a4842; }"
    "QToolBar#nanquimTop QToolButton#nanquimBrushButton:checked { background: #34332e; border: 1px solid #524f48; }"
    "QToolBar#nanquimTop QToolButton#nanquimBrushButton[nanquimPanelOpen=\"true\"] { border: 1px solid #3e8e7e; background: #2a3d38; }"
    "QToolBar#nanquimTop QToolButton#nanquimTitleBox { padding: 2px 4px; }"
    "QToolBar#nanquimTop QLabel#nanquimTitle { color: #eeeae0; font-size: 16px; font-weight: 600; }"
    "QToolBar#nanquimTop QLabel#nanquimInfo { color: #a8a398; font-size: 12px; font-weight: 400; }"
    "QToolBar#nanquimTop QFrame#nanquimSaveDot { border-radius: 3px; background: #3e8e7e; }"
    "QToolBar#nanquimTop QFrame#nanquimSaveDot[estado=\"salvando\"] { background: #e6b45a; }"
    "QToolBar#nanquimTop QFrame#nanquimSaveDot[estado=\"alterado\"] { background: #e6b45a; }"
    "QToolBar#nanquimTop QToolButton#nanquimBack { color: #eeeae0; font-size: 14px; font-weight: 600;"
    "  padding: 8px 14px; border: 1px solid #4a4842; background: #34332e; }";

QString topBarStyle(int inset)
{
    const NanquimTheme::Palette &tp = NanquimTheme::palette();
    QString s = NanquimTheme::recolorStyle(QLatin1String(TOP_STYLE));
    // ponto de "alterado" e "salvando" usa a cor de aviso do tema (âmbar no Nanquim, Hanko no Sumi-ê)
    s += QStringLiteral(
        "QToolBar#nanquimTop QFrame#nanquimSaveDot[estado=\"alterado\"],"
        "QToolBar#nanquimTop QFrame#nanquimSaveDot[estado=\"salvando\"] { background: %1; }")
        .arg(tp.warning.name());
    if (NanquimTheme::isFloatingLayout()) {
        s += QStringLiteral(
            "QToolBar#nanquimTop { background: transparent; border: none;"
            "  padding: %1px 14px 6px 14px; spacing: 4px; }")
            .arg(6 + inset);
    } else {
        s += QStringLiteral("QToolBar#nanquimTop { padding-top: %1px; }").arg(4 + inset);
    }
    s += NanquimTheme::panelTextureRule(QStringLiteral("QToolBar#nanquimTop"));
    return s;
}

// Se a janela começa por baixo da barra de status do Android, a barra do topo
// ganha um respiro do tamanho dela (senão o relógio fica por cima do título).
void updateSafeTop(KisMainWindow *mw)
{
    QScreen *screen = mw->screen();
    if (!screen) {
        return;
    }
    const int availTop = screen->availableGeometry().top();
    const int winTop = mw->mapToGlobal(QPoint(0, 0)).y();
    const int inset = qMax(0, availTop - winTop);
    // embaixo: a barra de navegação ou a barra de tarefas da Samsung não cobrem
    // a grade da tela inicial nem a do capítulo
    {
        const int winBottom = mw->mapToGlobal(QPoint(0, mw->height())).y();
        const int bottomInset = qBound(0, winBottom - (screen->availableGeometry().bottom() + 1), 160);
        for (const char *id : {"nanquimHomePage", "nanquimChapterPage"}) {
            QWidget *page = mw->findChild<QWidget*>(QLatin1String(id));
            if (page && page->layout()) page->layout()->setContentsMargins(0, 0, 0, bottomInset);
        }
    }
    if (QWidget *header = mw->findChild<QWidget*>(QStringLiteral("nanquimGalleryHeader"))) {
        header->setFixedHeight(64 + inset);
        if (header->layout()) {
            header->layout()->setContentsMargins(28, inset, 20, 0);
        }
    }
    QToolBar *top = mw->findChild<QToolBar*>(TOP_ID);
    if (!top) {
        return;   // modo Clássico: não há barra do Nanquim
    }
    if (top->property("nanquimInset").toInt() == inset && !top->styleSheet().isEmpty()) {
        return;
    }
    top->setProperty("nanquimInset", inset);
    top->setStyleSheet(topBarStyle(inset));
}

QIcon colorSwatchIcon(const QColor &c)
{
    const qreal dpr = qApp->devicePixelRatio();
    QPixmap pm(QSize(26, 26) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(QPen(C_TEXT, 2));
    g.setBrush(c);
    g.drawEllipse(QRectF(2, 2, 22, 22));
    g.end();
    return QIcon(pm);
}
