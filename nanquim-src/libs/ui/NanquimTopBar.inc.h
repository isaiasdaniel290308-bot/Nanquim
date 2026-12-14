/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Barra do topo (design "Desenho"): galeria, título, desfazer/refazer, painéis
// ---------------------------------------------------------------------------
const char *TOP_STYLE =
    "QToolBar#nanquimTop { background: #2e2d29; border: none; border-bottom: 1px solid #4a4842;"
    "  spacing: 4px; padding: 4px 10px; }"
    "QToolBar#nanquimTop QToolButton { border: none; border-radius: 10px; padding: 9px; color: #eeeae0;"
    "  min-width: 26px; min-height: 26px; }"
    "QToolBar#nanquimTop QToolButton:hover { background: rgba(255,255,255,0.06); }"
    "QToolBar#nanquimTop QToolButton:pressed { background: #4a4842; }"
    "QToolBar#nanquimTop QToolButton:checked { background: #2f4a43; border: 1px solid #3e8e7e; }"
    "QToolBar#nanquimTop QToolButton::menu-indicator { image: none; width: 0px; }"
    "QToolBar#nanquimTop QToolButton[nanquimHover=\"true\"]:!checked { background: rgba(255,255,255,0.08); }"
    "QToolBar#nanquimTop QLabel#nanquimTitle { color: #eeeae0; font-size: 15px; font-weight: 600; }"
    "QToolBar#nanquimTop QLabel#nanquimInfo { color: #6fbfad; font-size: 11px; font-weight: 600; }"
    "QToolBar#nanquimTop QToolButton#nanquimBack { color: #eeeae0; font-size: 14px; font-weight: 600;"
    "  padding: 8px 14px; border: 1px solid #4a4842; background: #34332e; }";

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
    top->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(TOP_STYLE))
                       + QStringLiteral("QToolBar#nanquimTop { padding-top: %1px; }").arg(4 + inset)
                       + NanquimTheme::panelTextureRule(QStringLiteral("QToolBar#nanquimTop")));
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
