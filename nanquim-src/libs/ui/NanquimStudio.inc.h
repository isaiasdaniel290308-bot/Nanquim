/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Tela de desenho do redesenho ("estúdio"): a página ocupa a tela inteira e as
// ferramentas flutuam por cima, em peças pequenas. Uma coluna só de um lado
// (cor, 5 pincéis, tamanho, opacidade, desfazer e refazer), as camadas do
// outro, o título e as ferramentas em cápsulas no topo e as páginas do
// capítulo embaixo. As barras do Krita (topo, lateral, abas e status) somem.
// ---------------------------------------------------------------------------
const QString STUDIO_TITLE_ID = QStringLiteral("nanquimStudioTitle");
const QString STUDIO_TOOLS_ID = QStringLiteral("nanquimStudioTools");
const QString STUDIO_RAIL_ID = QStringLiteral("nanquimStudioRail");
const QString STUDIO_LAYERS_ID = QStringLiteral("nanquimStudioLayers");
const QString STUDIO_PAGES_ID = QStringLiteral("nanquimStudioPages");
const int STUDIO_SLOTS = 5;      // pincéis na coluna
const int STUDIO_LAYER_MAX = 6;  // miniaturas de camada na faixa

const char *STUDIO_STYLE =
    "QFrame#nanquimStudioTitle, QFrame#nanquimStudioTools, QFrame#nanquimStudioPages {"
    "  background: rgba(36,35,31,0.94); border: 1px solid rgba(238,234,224,0.08); border-radius: 18px; }"
    "QFrame#nanquimStudioRail, QFrame#nanquimStudioLayers {"
    "  background: rgba(46,45,41,0.96); border: 1px solid rgba(238,234,224,0.08); border-radius: 22px; }"
    "QToolButton { border: none; border-radius: 12px; background: transparent; color: #eeeae0; padding: 0px; }"
    "QToolButton:pressed { background: #3a3934; }"
    "QToolButton:checked { background: #2f7568; }"
    "QToolButton:disabled { background: transparent; }"
    "QToolButton::menu-indicator { image: none; width: 0px; }"
    "QLabel { background: transparent; }"
    "QLabel#nanquimStudioName { color: #eeeae0; font-size: 15px; font-weight: 600; }"
    "QLabel#nanquimStudioSub { color: #a8a398; font-size: 12px; }"
    "QLabel#nanquimStudioValue { color: #a8a398; font-size: 12px; }"
    "QLabel#nanquimStudioPage { color: #eeeae0; font-size: 14px; padding: 0px 8px; }"
    "QFrame#nanquimStudioDivider { background: #4a4842; border: none; }"
    "QSlider:vertical { width: 38px; background: transparent; }"
    "QSlider::groove:vertical { width: 6px; border-radius: 3px; background: #4a4842; }"
    "QSlider::add-page:vertical { width: 6px; border-radius: 3px; background: #6fbfad; }"
    "QSlider::sub-page:vertical { width: 6px; border-radius: 3px; background: #4a4842; }"
    "QSlider::handle:vertical { height: 24px; width: 24px; margin: 0px -10px; border-radius: 13px; background: #f4f1e8; border: 2px solid #2f7568; }";

// ícone das peças do estúdio: claro quando solto, branco sobre o verdete quando ativo
QIcon studioIcon(const char *body, int size = 22)
{
    const QString b = QString::fromUtf8(body);
    QIcon icon;
    icon.addPixmap(svgPixmap(b, C_TEXT, size), QIcon::Normal, QIcon::Off);
    icon.addPixmap(svgPixmap(b, QColor(Qt::white), size), QIcon::Normal, QIcon::On);
    icon.addPixmap(svgPixmap(b, C_DISABLED, size), QIcon::Disabled, QIcon::Off);
    icon.addPixmap(svgPixmap(b, C_DISABLED, size), QIcon::Disabled, QIcon::On);
    return icon;
}

QToolButton *studioButton(QWidget *parent, const QString &tip, const char *svg, bool checkable = false, int side = 48)
{
    QToolButton *b = iconButton(parent, tip, svg ? studioIcon(svg) : QIcon(), checkable);
    b->setAccessibleName(tip);
    b->setFixedSize(side, side);
    return b;
}

QFrame *studioDivider(QWidget *parent, bool vertical)
{
    QFrame *d = new QFrame(parent);
    d->setObjectName(QStringLiteral("nanquimStudioDivider"));
    if (vertical) d->setFixedSize(1, 28);
    else d->setFixedSize(40, 1);
    return d;
}

QFrame *studioPiece(KisMainWindow *mw, const QString &id)
{
    QFrame *f = new QFrame(mw);
    f->setObjectName(id);
    f->setAttribute(Qt::WA_StyledBackground);
    f->setStyleSheet(QLatin1String(STUDIO_STYLE));
    f->hide();
    return f;
}

// respiro da barra de status e da barra de navegação do Android
QMargins studioInsets(KisMainWindow *mw)
{
    QScreen *screen = mw->screen();
    if (!screen) return QMargins();
    const QRect avail = screen->availableGeometry();
    const int winTop = mw->mapToGlobal(QPoint(0, 0)).y();
    const int winBottom = mw->mapToGlobal(QPoint(0, mw->height())).y();
    return QMargins(0, qMax(0, avail.top() - winTop), 0, qBound(0, winBottom - (avail.bottom() + 1), 160));
}

// --- cor atual: a cor de frente grande, a de fundo pequena atrás ------------
class StudioColorButton : public QAbstractButton
{
public:
    StudioColorButton(KisMainWindow *mw, QWidget *parent) : QAbstractButton(parent), m_mw(mw)
    {
        setFocusPolicy(Qt::NoFocus);
        setFixedSize(56, 56);
        setToolTip(i18n("Cor"));
        setAccessibleName(i18n("Cor atual. Toque para trocar"));
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QColor fg(0x1b, 0x1a, 0x18), bg(Qt::white);
        KisViewManager *vm = m_mw ? m_mw->viewManager() : nullptr;
        if (vm && vm->canvasResourceProvider()) {
            fg = vm->canvasResourceProvider()->fgColor().toQColor();
            bg = vm->canvasResourceProvider()->bgColor().toQColor();
        }
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QColor ring(0x2e, 0x2d, 0x29);
        g.setPen(QPen(ring, 2));
        g.setBrush(bg);
        g.drawEllipse(QRectF(width() - 27, height() - 27, 22, 22));
        if (isDown()) g.setOpacity(0.85);
        g.setPen(QPen(ring, 2));
        g.setBrush(fg);
        const QRectF big(5, 5, 38, 38);
        g.drawEllipse(big);
        g.setPen(QPen(C_TEXT, 2));
        g.setBrush(Qt::NoBrush);
        g.drawEllipse(big.adjusted(-2, -2, 2, 2));
    }
private:
    QPointer<KisMainWindow> m_mw;
};

// --- pincel da coluna: o traço de amostra do próprio pincel -----------------
// versão sem ler as configurações do pincel (paintOpSize derrubava o app ao abrir páginas)
BrushItem itemForPresetSafe(const KisPaintOpPresetSP &preset)
{
    BrushItem item;
    item.preset = preset;
    item.id = preset->resourceId();
    const QString filename = preset->filename();
    for (const NanquimBrush &b : NANQUIM_BRUSHES) {
        const QString file = QString::fromUtf8(b.file);
        if (file.endsWith(QLatin1Char('*')) ? filename.startsWith(file.left(file.size() - 1)) : filename == file) {
            item.name = QString::fromUtf8(b.name);
            item.shortName = QString::fromUtf8(b.shortName);
            item.style = b.style;
            item.weight = b.weight;
            return item;
        }
    }
    item.name = filename.section(QLatin1Char('.'), 0, 0).replace(QLatin1Char('_'), QLatin1Char(' '));
    item.shortName = item.name;
    item.weight = 0.5;
    return item;
}

class StudioBrushSlot : public QAbstractButton
{
public:
    explicit StudioBrushSlot(QWidget *parent) : QAbstractButton(parent)
    {
        setFocusPolicy(Qt::NoFocus);
        setFixedSize(56, 48);
        setCheckable(true);
    }
    void setPreset(const KisPaintOpPresetSP &preset)
    {
        m_preset = preset;
        if (preset) {
            m_item = itemForPresetSafe(preset);
            setToolTip(m_item.name);
            setAccessibleName(m_item.name);
        }
        setVisible(bool(preset));
        update();
    }
    int presetId() const { return m_preset ? m_preset->resourceId() : -1; }
    KisPaintOpPresetSP preset() const { return m_preset; }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        if (isChecked()) {
            g.setPen(QPen(NanquimTheme::palette().accentLight, 2));
            g.setBrush(NanquimTheme::palette().surface2);
            g.drawRoundedRect(r.adjusted(1, 1, -1, -1), 12, 12);
        } else if (isDown()) {
            g.setPen(Qt::NoPen);
            g.setBrush(NanquimTheme::palette().surface2);
            g.drawRoundedRect(r, 12, 12);
        }
        if (!m_preset) return;
        const QRectF strokeRect = r.adjusted(4, 6, -4, -6);
        const QImage real = strokePreview(m_preset, strokeRect.size(), C_TEXT, this);
        if (!real.isNull()) g.drawImage(strokeRect, real);
        else paintStrokeSample(g, r.adjusted(8, 10, -8, -10), m_item.style, qMax<qreal>(0.12, m_item.weight), C_TEXT);
    }
private:
    KisPaintOpPresetSP m_preset;
    BrushItem m_item;
};

// os 5 pincéis da coluna: favoritos primeiro, depois os usados há pouco
QVector<KisPaintOpPresetSP> studioBrushes()
{
    QVector<KisPaintOpPresetSP> out;
    QSet<int> seen;
    // favoritos desligados na coluna por enquanto: investigando a queda ao abrir páginas
    const bool STUDIO_USA_FAVORITOS = false;
    if (STUDIO_USA_FAVORITOS) {
        Q_FOREACH (const KisPaintOpPresetSP &p, favoritePresets()) {
            if (out.size() >= STUDIO_SLOTS) break;
            if (p && !seen.contains(p->resourceId())) { out << p; seen.insert(p->resourceId()); }
        }
    }
    KisUsageLogger::log(QStringLiteral("[Nanquim] pincéis: recentes"));
    for (int i = 0; i < s_recentBrushes.size() && out.size() < STUDIO_SLOTS; i++) {
        KisPaintOpPresetSP p = presetForId(s_recentBrushes[i]);
        if (p && !seen.contains(p->resourceId())) { out << p; seen.insert(p->resourceId()); }
    }
    if (out.size() < STUDIO_SLOTS) {
        KisUsageLogger::log(QStringLiteral("[Nanquim] pincéis: do pacote"));
        Q_FOREACH (const BrushItem &b, nanquimBrushItems(QString(), true)) {
            if (out.size() >= STUDIO_SLOTS) break;
            if (b.preset && !seen.contains(b.id)) { out << b.preset; seen.insert(b.id); }
        }
    }
    return out;
}

void refreshStudioBrushes(KisMainWindow *mw)
{
    QFrame *rail = mw->findChild<QFrame*>(STUDIO_RAIL_ID);
    if (!rail) return;
    const QList<StudioBrushSlot*> slots = rail->findChildren<StudioBrushSlot*>();
    const QVector<KisPaintOpPresetSP> brushes = studioBrushes();
    KisUsageLogger::log(QStringLiteral("[Nanquim] pincéis: %1 achados").arg(brushes.size()));
    KisViewManager *vm = mw->viewManager();
    KisPaintOpPresetSP cur = vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->currentPreset() : KisPaintOpPresetSP();
    KisUsageLogger::log(QStringLiteral("[Nanquim] pincéis: pincel atual lido"));
    for (int i = 0; i < slots.size(); i++) {
        KisUsageLogger::log(QStringLiteral("[Nanquim] pincéis: espaço %1").arg(i));
        slots[i]->setPreset(i < brushes.size() ? brushes[i] : KisPaintOpPresetSP());
        KisUsageLogger::log(QStringLiteral("[Nanquim] pincéis: espaço %1 pronto").arg(i));
        slots[i]->setChecked(cur && slots[i]->preset() && slots[i]->preset()->resourceId() == cur->resourceId());
    }
}

// --- camadas: miniaturas das de cima, a ativa com anel ----------------------
class StudioLayerThumb : public QAbstractButton
{
public:
    explicit StudioLayerThumb(QWidget *parent) : QAbstractButton(parent)
    {
        setFocusPolicy(Qt::NoFocus);
        setFixedSize(52, 64);
        setCheckable(true);
    }
    KisNodeSP node;
    QImage thumb;
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF r = QRectF(rect()).adjusted(3, 3, -3, -3);
        QPainterPath clip;
        clip.addRoundedRect(r, 5, 5);
        g.fillPath(clip, QColor(0xf3, 0xee, 0xe3));
        if (!thumb.isNull()) {
            g.save();
            g.setClipPath(clip);
            const QSizeF s = QSizeF(thumb.size()).scaled(r.size(), Qt::KeepAspectRatio);
            g.drawImage(QRectF(r.center().x() - s.width() / 2, r.center().y() - s.height() / 2, s.width(), s.height()), thumb);
            g.restore();
        }
        if (node && !node->visible()) {
            g.fillPath(clip, nqAlpha(NanquimTheme::palette().bg, 150));
        }
        g.setBrush(Qt::NoBrush);
        if (isChecked()) {
            g.setPen(QPen(NanquimTheme::palette().accentLight, 2.5));
            g.drawRoundedRect(r.adjusted(-1.5, -1.5, 1.5, 1.5), 6, 6);
        } else {
            g.setPen(QPen(NanquimTheme::palette().line, 1));
            g.drawRoundedRect(r, 5, 5);
        }
    }
};

// thumbs: refaz as miniaturas; onlyActive: só a da camada ativa (depois de um traço)
void refreshStudioLayers(KisMainWindow *mw, bool thumbs, bool onlyActive = false)
{
    QFrame *strip = mw->findChild<QFrame*>(STUDIO_LAYERS_ID);
    if (!strip || !strip->isVisible()) return;
    KisView *view = mw->activeView();
    KisImageSP image;
    if (view) image = view->image();
    const QList<StudioLayerThumb*> items = strip->findChildren<StudioLayerThumb*>();
    QVector<KisNodeSP> nodes;
    if (image && image->root()) {
        // de cima para baixo, como o painel de camadas mostra
        for (KisNodeSP n = image->root()->lastChild(); n && nodes.size() < items.size(); n = n->prevSibling()) {
            if (n->inherits("KisSelectionMask")) continue;
            nodes << n;
        }
    }
    KisNodeSP active = mw->viewManager() ? mw->viewManager()->activeNode() : KisNodeSP();
    for (int i = 0; i < items.size(); i++) {
        StudioLayerThumb *t = items[i];
        KisNodeSP n = i < nodes.size() ? nodes[i] : KisNodeSP();
        const bool changed = t->node != n;
        t->node = n;
        t->setVisible(bool(n));
        if (!n) continue;
        t->setToolTip(n->name());
        t->setAccessibleName(i18n("Camada %1", n->name()));
        t->setChecked(active && (active == n || active->parent() == n));
        const bool wanted = thumbs && (!onlyActive || t->isChecked());
        if (wanted || changed || t->thumb.isNull()) {
            // limites aproximados: em página grande, a miniatura sai sem varrer a camada inteira
            const qreal dpr = qApp->devicePixelRatio();
            t->thumb = n->createThumbnail(qRound(46 * dpr), qRound(58 * dpr), Qt::KeepAspectRatio,
                                          KisThumbnailBoundsMode::Coarse);
        }
        t->update();
    }
}

// --- título: nome da página e, se ela for de um capítulo, onde ela fica -----
void refreshStudioTitle(KisMainWindow *mw)
{
    QFrame *pill = mw->findChild<QFrame*>(STUDIO_TITLE_ID);
    if (!pill || !pill->isVisible()) return;
    QLabel *name = pill->findChild<QLabel*>(QStringLiteral("nanquimStudioName"));
    QLabel *sub = pill->findChild<QLabel*>(QStringLiteral("nanquimStudioSub"));
    KisView *view = mw->activeView();
    if (!name || !sub || !view || !view->document() || !view->image()) return;
    const QString path = view->document()->path();
    QString title = path.isEmpty() ? view->document()->caption().trimmed() : displayNameFor(path);
    if (title.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) title.chop(4);
    if (title.isEmpty()) title = i18n("Página nova");
    const ChapterStore::PageInfo info = ChapterStore::instance()->info(path);
    const QString detail = info.chapterId.isEmpty()
            ? QStringLiteral("%1 × %2 px").arg(view->image()->width()).arg(view->image()->height())
            : i18n("%1, página %2", info.chapterName, info.index + 1);
    const QFontMetrics fm(name->font());
    const QString shown = fm.elidedText(title, Qt::ElideRight, 260);
    if (name->text() != shown) name->setText(shown);
    if (sub->text() != detail) sub->setText(detail);
}

// --- páginas do capítulo, embaixo ------------------------------------------
void refreshStudioPages(KisMainWindow *mw)
{
    QFrame *nav = mw->findChild<QFrame*>(STUDIO_PAGES_ID);
    if (!nav) return;
    KisView *view = mw->activeView();
    const QString path = view && view->document() ? view->document()->path() : QString();
    const ChapterStore::PageInfo info = ChapterStore::instance()->info(path);
    const bool onCanvas = mw->property("nanquimStudioOn").toBool();
    if (info.chapterId.isEmpty() || !onCanvas) {
        nav->hide();
        return;
    }
    const QStringList pages = ChapterStore::instance()->chapter(info.chapterId).pages;
    const int i = pages.indexOf(path);
    nav->setProperty("nanquimChapter", info.chapterId);
    nav->setProperty("nanquimPrev", i > 0 ? pages.at(i - 1) : QString());
    nav->setProperty("nanquimNext", i >= 0 && i + 1 < pages.size() ? pages.at(i + 1) : QString());
    if (QLabel *label = nav->findChild<QLabel*>(QStringLiteral("nanquimStudioPage"))) {
        label->setText(i18n("Página %1 de %2", qMax(1, i + 1), qMax(1, pages.size())));
    }
    if (QToolButton *prev = nav->findChild<QToolButton*>(QStringLiteral("nanquimStudioPrev"))) prev->setEnabled(i > 0);
    if (QToolButton *next = nav->findChild<QToolButton*>(QStringLiteral("nanquimStudioNext"))) next->setEnabled(i >= 0 && i + 1 < pages.size());
    nav->adjustSize();
    nav->show();
    nav->raise();
}

void placeStudio(KisMainWindow *mw)
{
    QWidget *central = mw->centralWidget();
    if (!central || !mw->property("nanquimStudioOn").toBool()) return;
    const QMargins inset = studioInsets(mw);
    const QRect area = QRect(central->mapTo(mw, QPoint(0, 0)), central->size()).marginsRemoved(inset);
    const int m = 12;
    const bool right = railOnRight();
    int top = area.top() + m;
    int below = top;
    if (QFrame *title = mw->findChild<QFrame*>(STUDIO_TITLE_ID)) {
        title->adjustSize();
        title->move(area.left() + m, top);
        below = qMax(below, title->geometry().bottom() + 1);
    }
    if (QFrame *tools = mw->findChild<QFrame*>(STUDIO_TOOLS_ID)) {
        tools->adjustSize();
        tools->move(area.right() - m - tools->width() + 1, top);
        below = qMax(below, tools->geometry().bottom() + 1);
    }
    below += m;
    const int maxH = area.bottom() - m - below + 1;
    if (QFrame *rail = mw->findChild<QFrame*>(STUDIO_RAIL_ID)) {
        rail->setFixedWidth(76);
        rail->setFixedHeight(qMax(200, qMin(rail->layout() ? rail->layout()->sizeHint().height() : 700, maxH)));
        rail->move(right ? area.right() - m - rail->width() + 1 : area.left() + m, below);
    }
    if (QFrame *layers = mw->findChild<QFrame*>(STUDIO_LAYERS_ID)) {
        layers->setFixedWidth(76);
        layers->adjustSize();
        layers->setFixedHeight(qMin(layers->sizeHint().height(), maxH));
        layers->move(right ? area.left() + m : area.right() - m - layers->width() + 1, below);
    }
    if (QFrame *pages = mw->findChild<QFrame*>(STUDIO_PAGES_ID)) {
        pages->adjustSize();
        pages->move(area.center().x() - pages->width() / 2, area.bottom() - m - pages->height() + 1);
    }
    for (const QString &id : {STUDIO_TITLE_ID, STUDIO_TOOLS_ID, STUDIO_RAIL_ID, STUDIO_LAYERS_ID, STUDIO_PAGES_ID}) {
        if (QWidget *w = mw->findChild<QWidget*>(id)) if (w->isVisible()) w->raise();
    }
}

// entrada das peças ao chegar na tela de desenho: foto leve (NanquimOverlay)
// em vez de QGraphicsOpacityEffect sobre a tela OpenGL (docs/AUDITORIA-interface.md)
void animateStudioIn(KisMainWindow *mw)
{
    if (!mw || reducedMotionEnabled()) return;
    struct Piece { QString id; QPoint offset; int delay; };
    const int railDx = railOnRight() ? 12 : -12;
    const QList<Piece> pieces = {
        {STUDIO_RAIL_ID, QPoint(railDx, 0), 0},
        {STUDIO_TITLE_ID, QPoint(0, -8), 40},
        {STUDIO_TOOLS_ID, QPoint(0, -8), 40},
        {STUDIO_LAYERS_ID, QPoint(-railDx, 0), 70},
        {STUDIO_PAGES_ID, QPoint(0, 8), 100},
    };
    for (const Piece &pc : pieces) {
        QWidget *w = mw->findChild<QWidget*>(pc.id);
        if (!w || !w->isVisible() || w->width() <= 0 || w->height() <= 0) continue;
        const QPixmap shot = lightShot(w->grab());
        if (shot.isNull()) continue;
        const QRect targetRect = w->geometry();
        const QRect startRect = targetRect.translated(pc.offset);
        const QRect bounds = targetRect.united(startRect);
        const QPoint targetLocal = targetRect.topLeft() - bounds.topLeft();
        const QPoint startLocal = startRect.topLeft() - bounds.topLeft();
        w->hide();
        QPointer<QWidget> wg(w);
        QPointer<KisMainWindow> mwg(mw);
        QTimer::singleShot(pc.delay, mw, [mwg, wg, shot, bounds, startLocal, targetLocal]() {
            if (!mwg || !wg) return;
            NanquimOverlay *ov = new NanquimOverlay(mwg, bounds,
                [shot, startLocal, targetLocal](QPainter &g, const QRect &, qreal p) {
                    const QPoint pos(qRound(startLocal.x() + (targetLocal.x() - startLocal.x()) * p),
                                     qRound(startLocal.y() + (targetLocal.y() - startLocal.y()) * p));
                    g.setOpacity(p);
                    g.drawPixmap(pos, shot);
                });
            QVariantAnimation *a = new QVariantAnimation(ov);
            a->setStartValue(0.0);
            a->setEndValue(1.0);
            a->setDuration(NanquimTheme::Ui::MotionMedium);
            a->setEasingCurve(uiEaseOut());
            QObject::connect(a, &QVariantAnimation::valueChanged, ov, [ov](const QVariant &v) {
                ov->setProgress(v.toReal());
            });
            QObject::connect(a, &QVariantAnimation::finished, ov, [ov, wg]() {
                if (wg) {
                    wg->show();
                    wg->raise();
                }
                ov->deleteLater();
            });
            nqTrackAnimation(a, QStringLiteral("Entrada do modo Estúdio"));
            a->start();
        });
    }
}

void setStudioVisible(KisMainWindow *mw, bool on)
{
    if (!mw || !mw->findChild<QFrame*>(STUDIO_RAIL_ID)) return;
    const bool was = mw->property("nanquimStudioOn").toBool();
    mw->setProperty("nanquimStudioOn", on);
    for (const QString &id : {STUDIO_TITLE_ID, STUDIO_TOOLS_ID, STUDIO_RAIL_ID, STUDIO_LAYERS_ID}) {
        if (QWidget *w = mw->findChild<QWidget*>(id)) w->setVisible(on);
    }
    if (!on) {
        if (QWidget *pages = mw->findChild<QWidget*>(STUDIO_PAGES_ID)) pages->hide();
        return;
    }
    // rastro no log de uso: se o app cair aqui, a última linha diz em que passo
    KisUsageLogger::log(QStringLiteral("[Nanquim] estúdio: título"));
    refreshStudioTitle(mw);
    KisUsageLogger::log(QStringLiteral("[Nanquim] estúdio: pincéis"));
    refreshStudioBrushes(mw);
    KisUsageLogger::log(QStringLiteral("[Nanquim] estúdio: páginas"));
    refreshStudioPages(mw);
    KisUsageLogger::log(QStringLiteral("[Nanquim] estúdio: posição"));
    flushLayouts();
    placeStudio(mw);
    KisUsageLogger::log(QStringLiteral("[Nanquim] estúdio: camadas"));
    refreshStudioLayers(mw, !was);
    KisUsageLogger::log(QStringLiteral("[Nanquim] estúdio: entrada"));
    if (!was) animateStudioIn(mw);
    KisUsageLogger::log(QStringLiteral("[Nanquim] estúdio: pronto"));
}

// as barras do Krita (abas dos documentos e barra de status): somem no estúdio
// e também no modo foco para deixar a página 100% limpa de borda a borda
QString hiddenTabBarStyle()
{
    return QStringLiteral(
        "QTabBar { max-height: 0px; min-height: 0px; margin: 0px; padding: 0px; border: none; }"
        "QTabBar::tab { height: 0px; max-height: 0px; min-height: 0px; margin: 0px; padding: 0px; border: none; }");
}

void collapseKritaTabBar(QTabBar *tabs, bool hidden)
{
    if (!tabs) return;
    if (hidden) {
        const QString zeroStyle = hiddenTabBarStyle();
        if (tabs->minimumHeight() != 0) tabs->setMinimumHeight(0);
        if (tabs->maximumHeight() != 0) tabs->setMaximumHeight(0);
        if (tabs->styleSheet() != zeroStyle) tabs->setStyleSheet(zeroStyle);
        if (tabs->isVisible()) tabs->hide();
    } else {
        if (tabs->maximumHeight() == 0) tabs->setMaximumHeight(QWIDGETSIZE_MAX);
        if (tabs->styleSheet() == hiddenTabBarStyle()) tabs->setStyleSheet(QString());
        if (!tabs->isVisible()) tabs->show();
    }
    if (QWidget *parent = tabs->parentWidget()) {
        parent->updateGeometry();
        QCoreApplication::postEvent(parent, new QEvent(QEvent::LayoutRequest));
    }
}

void setKritaChromeHidden(KisMainWindow *mw, bool hidden)
{
    if (!mw) return;
    // No modo Tablet as abas de documento e a barra de status do Krita nunca
    // aparecem: o título, o status de salvamento e a troca de página já estão
    // na barra do topo e na tira de páginas. Só o modo Clássico mostra.
    if (!isClassicMode()) hidden = true;
    mw->setProperty("nanquimHideChrome", hidden);
    QPointer<KisMainWindow> mwGuard(mw);
    auto watchAndSet = [mwGuard, hidden](QWidget *w) {
        if (!w) return;
        const bool isTabBar = qobject_cast<QTabBar*>(w) != nullptr;
        if (!w->property("nanquimChromeWatched").toBool()) {
            w->setProperty("nanquimChromeWatched", true);
            w->installEventFilter(new EventFn(w, [mwGuard, isTabBar](QObject *o, QEvent *e) {
                const QEvent::Type t = e->type();
                const bool relevant = (t == QEvent::Show) || (isTabBar && t == QEvent::StyleChange);
                if (relevant && !isClassicMode() && mwGuard
                        && (NANQUIM_ESTUDIO || mwGuard->property("nanquimHideChrome").toBool())) {
                    QPointer<QWidget> wg(static_cast<QWidget*>(o));
                    if (isTabBar) {
                        QTabBar *tb = static_cast<QTabBar*>(o);
                        if (tb->isVisible() || tb->maximumHeight() != 0 || tb->styleSheet() != hiddenTabBarStyle()) {
                            QTimer::singleShot(0, wg.data(), [wg]() {
                                if (QTabBar *b = qobject_cast<QTabBar*>(wg.data())) {
                                    collapseKritaTabBar(b, true);
                                }
                            });
                        }
                    } else {
                        QTimer::singleShot(0, wg.data(), [wg]() { if (wg) wg->hide(); });
                    }
                }
                return false;
            }));
        }
        if (isTabBar) {
            collapseKritaTabBar(static_cast<QTabBar*>(w), hidden);
        } else {
            w->setVisible(!hidden);
        }
    };
    watchAndSet(mw->statusBar());
    if (QWidget *central = mw->centralWidget()) {
        Q_FOREACH (QTabBar *tabs, central->findChildren<QTabBar*>()) {
            watchAndSet(tabs);
        }
    }
}

void hideKritaChrome(KisMainWindow *mw)
{
    setKritaChromeHidden(mw, true);
}

// mantém as peças no lugar quando a área de desenho muda (rotação, janela dividida)
class StudioWatcher : public QObject
{
public:
    explicit StudioWatcher(KisMainWindow *mw) : QObject(mw), m_mw(mw) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Move || e->type() == QEvent::LayoutRequest) {
            if (m_mw && (o == m_mw || o == m_mw->centralWidget())) {
                QPointer<KisMainWindow> guard(m_mw);
                QTimer::singleShot(0, m_mw, [guard]() { if (guard) placeStudio(guard); });
            }
        }
        return false;
    }
private:
    QPointer<KisMainWindow> m_mw;
};

void buildStudio(KisMainWindow *mw)
{
    QPointer<KisMainWindow> guard(mw);
    KisViewManager *vm = mw->viewManager();

    // --- título ---------------------------------------------------------------
    QFrame *title = studioPiece(mw, STUDIO_TITLE_ID);
    {
        QHBoxLayout *l = new QHBoxLayout(title);
        l->setContentsMargins(4, 4, 16, 4);
        l->setSpacing(4);
        QToolButton *back = studioButton(title, i18n("Voltar para a página inicial"), Svg::BACK);
        QObject::connect(back, &QToolButton::clicked, mw, [guard]() { if (guard) showGalleryAnimated(guard); });
        l->addWidget(back);
        // o título abre a faixa com as páginas do capítulo
        QToolButton *box = new QToolButton(title);
        box->setFocusPolicy(Qt::NoFocus);
        box->setAutoRaise(true);
        box->setAccessibleName(i18n("Páginas do capítulo"));
        box->setMinimumHeight(48);
        QVBoxLayout *tl = new QVBoxLayout(box);
        tl->setContentsMargins(6, 4, 6, 4);
        tl->setSpacing(1);
        QLabel *name = new QLabel(box);
        name->setObjectName(QStringLiteral("nanquimStudioName"));
        name->setAttribute(Qt::WA_TransparentForMouseEvents);
        QLabel *sub = new QLabel(box);
        sub->setObjectName(QStringLiteral("nanquimStudioSub"));
        sub->setAttribute(Qt::WA_TransparentForMouseEvents);
        tl->addWidget(name);
        tl->addWidget(sub);
        QObject::connect(box, &QToolButton::clicked, mw, [guard]() { if (guard) toggleFilmstripDrawer(guard); });
        l->addWidget(box);
        QObject::connect(mw, &KisMainWindow::activeViewChanged, title, [guard, title]() {
            if (guard && title->isVisible()) refreshStudioTitle(guard);
        });
        QTimer *timer = new QTimer(title);
        timer->setInterval(2000);
        QObject::connect(timer, &QTimer::timeout, title, [guard, title]() {
            if (guard && title->isVisible()) refreshStudioTitle(guard);
        });
        timer->start();
    }

    // --- ferramentas ----------------------------------------------------------
    QFrame *tools = studioPiece(mw, STUDIO_TOOLS_ID);
    {
        QHBoxLayout *l = new QHBoxLayout(tools);
        l->setContentsMargins(4, 4, 4, 4);
        l->setSpacing(2);
        const QList<ToolEntry> entries = {
            {"Pincel", Svg::PEN, "KritaShape/KisToolBrush", false},
            {"Borracha", Svg::ERASER, "KritaShape/KisToolBrush", true},
            {"Balde", Svg::BUCKET, "KritaFill/KisToolFill", false},
            {"Seleção", Svg::SELECT, "KisToolSelectRectangular", false},
            {"Transformar", Svg::TRANSFORM, "KisToolTransform", false},
        };
        QAction *erase = act(mw, "erase_action");
        KoToolManager *toolManager = KoToolManager::instance();
        QList<QPair<QToolButton*, ToolEntry>> buttons;
        Q_FOREACH (const ToolEntry &t, entries) {
            QAction *toolAction = act(mw, t.toolId);
            if (!toolAction || (t.eraser && !erase)) continue;
            QToolButton *b = studioButton(tools, i18n(t.tip), t.svg, true);
            QObject::connect(b, &QToolButton::clicked, mw, [toolAction, erase, t]() {
                toolAction->trigger();
                if (erase && QLatin1String(t.toolId) == QLatin1String("KritaShape/KisToolBrush")
                        && erase->isChecked() != t.eraser) {
                    erase->trigger();
                }
            });
            l->addWidget(b);
            buttons << qMakePair(b, t);
        }
        auto sync = [buttons, erase, toolManager]() {
            const QString active = toolManager->activeToolId();
            const bool erasing = erase && erase->isChecked();
            for (const auto &pair : buttons) {
                const bool isBrush = QLatin1String(pair.second.toolId) == QLatin1String("KritaShape/KisToolBrush");
                pair.first->setChecked(active == QLatin1String(pair.second.toolId) && (!isBrush || pair.second.eraser == erasing));
            }
        };
        QObject::connect(toolManager, &KoToolManager::changedTool, tools, [sync](KoCanvasController *) { sync(); });
        if (erase) QObject::connect(erase, &QAction::toggled, tools, [sync](bool) { sync(); });
        QTimer::singleShot(0, tools, sync);

        QToolButton *balloon = studioButton(tools, i18n("Balões de fala"), Svg::BALLOON);
        QObject::connect(balloon, &QToolButton::clicked, mw, [guard]() { if (guard) showComicsSheet(guard, 1); });
        l->addWidget(balloon);
        QToolButton *frames = studioButton(tools, i18n("Requadros"), Svg::PANELS);
        QObject::connect(frames, &QToolButton::clicked, mw, [guard]() { if (guard) showComicsSheet(guard, 0); });
        l->addWidget(frames);
        l->addSpacing(4);
        l->addWidget(studioDivider(tools, true), 0, Qt::AlignVCenter);
        l->addSpacing(4);

        if (QDockWidget *layersDock = findDock(mw, {QStringLiteral("KisLayerBox")})) {
            QToolButton *b = studioButton(tools, i18n("Camadas"), Svg::LAYERS, true);
            b->setObjectName(QStringLiteral("nanquimStudioLayersButton"));
            b->setProperty("nanquimPopup", QStringLiteral("below"));
            QObject::connect(b, &QToolButton::clicked, mw, [guard, layersDock, b]() {
                if (!guard) return;
                togglePanelFrom(guard, layersDock, b);
                b->setChecked(panelOpen(guard, layersDock));
            });
            QObject::connect(layersDock->toggleViewAction(), &QAction::toggled, b, [b](bool on) { if (!on) b->setChecked(false); });
            l->addWidget(b);
        }

        // Mais: o que não cabe na cápsula, mais o menu completo do Krita
        QToolButton *more = studioButton(tools, i18n("Mais opções"), Svg::MORE);
        more->setProperty("nanquimPopup", QStringLiteral("below"));
        QMenu *menu = new QMenu(more);
        QObject::connect(menu, &QMenu::aboutToShow, mw, [guard, menu, more]() {
            if (!guard) return;
            KisMainWindow *w = guard;
            menu->clear();
            menu->addAction(designIcon(Svg::ALL_TOOLS, 18), i18n("Todas as ferramentas"), w, [w]() { setFlyoutVisible(w, true); });
            if (QAction *text = act(w, "SvgTextTool")) {
                menu->addAction(designIcon(Svg::TEXT, 18), i18n("Texto"), w, [text]() { text->trigger(); });
            }
            if (QDockWidget *options = findDock(w, {QStringLiteral("sharedtooldocker")})) {
                menu->addAction(designIcon(Svg::OPTIONS, 18), i18n("Opções da ferramenta"), w, [w, options, more]() {
                    togglePanelFrom(w, options, more);
                });
            }
            menu->addAction(designIcon(Svg::BRUSH, 18), i18n("Ajustes do pincel"), w, [w]() { showBrushSettings(w); });
            QMenu *rulers = menu->addMenu(designIcon(Svg::RULER, 18), i18n("Quadrinhos e réguas"));
            populateRulersMenu(w, rulers, more);
            if (act(w, "import_layer_as_paint_layer")) {
                menu->addAction(designIcon(Svg::INSERT_IMAGE, 18), i18n("Inserir imagem como camada"), w, [w]() { insertImageAsLayer(w); });
            }
            if (QAction *ref = act(w, "ToolReferenceImages")) {
                menu->addAction(designIcon(Svg::REFERENCE, 18), i18n("Imagem de referência"), w, [ref]() { ref->trigger(); });
            }
            menu->addAction(designIcon(Svg::EXPORT, 18), i18n("Exportar"), w, [w]() { showExport(w); });
            menu->addAction(designIcon(Svg::TIMELAPSE, 18), i18n("Time-lapse"), w, [w]() { showTimelapse(w); });
            if (QAction *full = act(w, "view_show_canvas_only")) {
                menu->addAction(i18n("Só a página (quatro dedos)"), w, [full]() { full->trigger(); });
            }
            menu->addSeparator();
            QMenu *krita = menu->addMenu(i18n("Menu do Krita"));
            Q_FOREACH (QAction *a, w->menuBar()->actions()) krita->addAction(a);
        });
        more->setMenu(menu);
        more->setPopupMode(QToolButton::InstantPopup);
        l->addWidget(more);
    }

    // --- coluna: cor, pincéis, tamanho, opacidade, desfazer -----------------
    QFrame *rail = studioPiece(mw, STUDIO_RAIL_ID);
    {
        QVBoxLayout *l = new QVBoxLayout(rail);
        l->setContentsMargins(10, 12, 10, 12);
        l->setSpacing(8);
        StudioColorButton *color = new StudioColorButton(mw, rail);
        color->setObjectName(QStringLiteral("nanquimStudioColor"));
        color->setProperty("nanquimPopup", QStringLiteral("rail"));
        QObject::connect(color, &QAbstractButton::clicked, mw, [guard, color]() {
            if (!guard) return;
            if (QDockWidget *dw = findDock(guard, {COLOR_DOCK_ID, QStringLiteral("ColorSelectorNg")})) togglePanelFrom(guard, dw, color);
        });
        if (vm && vm->canvasResourceProvider()) {
            QObject::connect(vm->canvasResourceProvider(), &KisCanvasResourceProvider::sigFGColorChanged, color,
                             [color](const KoColor &) { color->update(); });
            QObject::connect(vm->canvasResourceProvider(), &KisCanvasResourceProvider::sigBGColorChanged, color,
                             [color](const KoColor &) { color->update(); });
        }
        l->addWidget(color, 0, Qt::AlignHCenter);
        l->addWidget(studioDivider(rail, false), 0, Qt::AlignHCenter);

        for (int i = 0; i < STUDIO_SLOTS; i++) {
            StudioBrushSlot *slot = new StudioBrushSlot(rail);
            slot->setProperty("nanquimPopup", QStringLiteral("rail"));
            QObject::connect(slot, &QAbstractButton::clicked, mw, [guard, slot]() {
                if (!guard) return;
                KisViewManager *v = guard->viewManager();
                KisPaintOpPresetSP cur = v && v->canvasResourceProvider() ? v->canvasResourceProvider()->currentPreset() : KisPaintOpPresetSP();
                const bool active = cur && slot->preset() && slot->preset()->resourceId() == cur->resourceId();
                if (active) {
                    // tocar no pincel ativo abre a lista de pincéis ao lado da coluna
                    QFrame *panel = guard->findChild<QFrame*>(BRUSH_PANEL_ID);
                    guard->setProperty("nanquimBrushAnchorY", slot->mapTo(guard, QPoint(0, 0)).y());
                    setBrushPanelVisible(guard, !(panel && panel->isVisible()));
                    slot->setChecked(true);
                    return;
                }
                if (slot->preset() && v && v->canvasResourceProvider()) {
                    v->canvasResourceProvider()->setPaintOpPreset(slot->preset());
                }
                refreshStudioBrushes(guard);
            });
            l->addWidget(slot, 0, Qt::AlignHCenter);
        }
        l->addWidget(studioDivider(rail, false), 0, Qt::AlignHCenter);

        auto sliderBox = [rail](QSlider *s, QLabel *label, int minH, int stretch, QVBoxLayout *into) {
            label->setObjectName(QStringLiteral("nanquimStudioValue"));
            label->setAlignment(Qt::AlignHCenter);
            s->setMinimumHeight(minH);
            s->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
            into->addWidget(label, 0, Qt::AlignHCenter);
            into->addWidget(s, stretch, Qt::AlignHCenter);
            Q_UNUSED(rail);
        };
        QSlider *size = new QSlider(Qt::Vertical, rail);
        size->setRange(0, 1000);
        size->setAccessibleName(i18n("Tamanho do pincel"));
        QLabel *sizeLabel = new QLabel(QStringLiteral("—"), rail);
        QSlider *opacity = new QSlider(Qt::Vertical, rail);
        opacity->setRange(0, 100);
        opacity->setAccessibleName(i18n("Opacidade do pincel"));
        QLabel *opacityLabel = new QLabel(QStringLiteral("100%"), rail);
        sliderBox(size, sizeLabel, 64, 3, l);
        sliderBox(opacity, opacityLabel, 48, 2, l);
        QObject::connect(size, &QSlider::valueChanged, mw, [guard, sizeLabel](int v) {
            if (!guard) return;
            const qreal px = sliderToSize(v);
            sizeLabel->setText(QString::number(qRound(px)));
            setBrushResourceThrottled(guard, KoCanvasResource::Size, px);
        });
        QObject::connect(opacity, &QSlider::valueChanged, mw, [guard, opacityLabel](int v) {
            if (!guard) return;
            opacityLabel->setText(QStringLiteral("%1%").arg(v));
            setBrushResourceThrottled(guard, KoCanvasResource::Opacity, v / 100.0);
        });
        auto pull = [guard, size, sizeLabel, opacity, opacityLabel]() {
            KoCanvasResourceProvider *r = guard ? resources(guard) : nullptr;
            if (!r) return;
            const QVariant s = r->resource(KoCanvasResource::Size);
            if (s.isValid()) {
                QSignalBlocker block(size);
                size->setValue(sizeToSlider(s.toReal()));
                sizeLabel->setText(QString::number(qRound(s.toReal())));
            }
            const QVariant o = r->resource(KoCanvasResource::Opacity);
            if (o.isValid()) {
                QSignalBlocker block(opacity);
                opacity->setValue(qRound(o.toReal() * 100));
                opacityLabel->setText(QStringLiteral("%1%").arg(qRound(o.toReal() * 100)));
            }
        };
        if (KoCanvasResourceProvider *r = resources(mw)) {
            QObject::connect(r, &KoCanvasResourceProvider::canvasResourceChanged, rail, [guard, pull](int key, const QVariant &) {
                if (key == KoCanvasResource::Size || key == KoCanvasResource::Opacity
                        || key == KoCanvasResource::CurrentPaintOpPreset) {
                    pull();
                }
                if (key == KoCanvasResource::CurrentPaintOpPreset && guard) refreshStudioBrushes(guard);
            });
        }
        QObject::connect(KoToolManager::instance(), &KoToolManager::changedTool, rail, [pull](KoCanvasController *) { pull(); });
        QTimer::singleShot(0, rail, pull);

        l->addWidget(studioDivider(rail, false), 0, Qt::AlignHCenter);
        for (const char *name : {"edit_undo", "edit_redo"}) {
            QAction *a = act(mw, name);
            const bool undo = QLatin1String(name) == QLatin1String("edit_undo");
            QToolButton *b = studioButton(rail, undo ? i18n("Desfazer") : i18n("Refazer"), undo ? Svg::UNDO : Svg::REDO);
            if (a) {
                QObject::connect(b, &QToolButton::clicked, a, &QAction::trigger);
                b->setEnabled(a->isEnabled());
                QObject::connect(a, &QAction::changed, b, [a, b]() { b->setEnabled(a->isEnabled()); });
            }
            l->addWidget(b, 0, Qt::AlignHCenter);
        }
    }

    // --- camadas -------------------------------------------------------------
    QFrame *layers = studioPiece(mw, STUDIO_LAYERS_ID);
    {
        QVBoxLayout *l = new QVBoxLayout(layers);
        l->setContentsMargins(12, 14, 12, 12);
        l->setSpacing(10);
        QDockWidget *layersDock = findDock(mw, {QStringLiteral("KisLayerBox")});
        for (int i = 0; i < STUDIO_LAYER_MAX; i++) {
            StudioLayerThumb *t = new StudioLayerThumb(layers);
            t->setProperty("nanquimPopup", QStringLiteral("strip"));
            QObject::connect(t, &QAbstractButton::clicked, mw, [guard, t, layersDock]() {
                if (!guard || !t->node) return;
                KisViewManager *v = guard->viewManager();
                const bool active = v && v->activeNode() == t->node;
                if (active && layersDock) {
                    // a camada ativa abre o painel de camadas, ao lado da faixa
                    togglePanelFrom(guard, layersDock, t);
                } else if (v && v->nodeManager()) {
                    v->nodeManager()->slotNonUiActivatedNode(t->node);
                }
                refreshStudioLayers(guard, false);
            });
            l->addWidget(t, 0, Qt::AlignHCenter);
        }
        QToolButton *add = studioButton(layers, i18n("Nova camada"), "<path d='M12 5v14M5 12h14'/>", false, 44);
        if (QAction *a = act(mw, "add_new_paint_layer")) {
            QObject::connect(add, &QToolButton::clicked, a, &QAction::trigger);
        }
        l->addWidget(add, 0, Qt::AlignHCenter);
        l->addStretch(1);

        // miniaturas: na troca de camada na hora; o desenho, um pouco depois do traço
        QTimer *later = new QTimer(layers);
        later->setSingleShot(true);
        later->setInterval(900);
        // depois de um traço só a camada ativa mudou: só ela é refeita
        QObject::connect(later, &QTimer::timeout, layers, [guard]() { if (guard) refreshStudioLayers(guard, true, true); });
        auto connectImage = [guard, later, layers]() {
            if (!guard) return;
            KisView *view = guard->activeView();
            if (!view || !view->image()) return;
            KisImageSP image = view->image();
            if (image->property("nanquimStudioHooked").toBool()) return;
            image->setProperty("nanquimStudioHooked", true);
            // espera a mão parar (0,9 s sem mudança) para não pesar durante o desenho
            QObject::connect(image.data(), &KisImage::sigImageUpdated, layers, [later](const QRect &) {
                later->start();
            });
            QObject::connect(image.data(), &KisImage::sigLayersChangedAsync, layers, [guard]() {
                if (guard) refreshStudioLayers(guard, true);
            });
        };
        QObject::connect(mw, &KisMainWindow::activeViewChanged, layers, [guard, connectImage]() {
            connectImage();
            if (guard) {
                refreshStudioLayers(guard, true);
                refreshStudioTitle(guard);
                refreshStudioPages(guard);
            }
        });
        if (vm->nodeManager()) {
            QObject::connect(vm->nodeManager(), &KisNodeManager::sigNodeActivated, layers, [guard](KisNodeSP) {
                if (guard) refreshStudioLayers(guard, false);
            });
        }
    }

    // --- páginas do capítulo -------------------------------------------------
    QFrame *pages = studioPiece(mw, STUDIO_PAGES_ID);
    {
        QHBoxLayout *l = new QHBoxLayout(pages);
        l->setContentsMargins(4, 4, 4, 4);
        l->setSpacing(4);
        QToolButton *prev = studioButton(pages, i18n("Página anterior"), Svg::BACK);
        prev->setObjectName(QStringLiteral("nanquimStudioPrev"));
        QLabel *label = new QLabel(pages);
        label->setObjectName(QStringLiteral("nanquimStudioPage"));
        QToolButton *next = studioButton(pages, i18n("Próxima página"), Svg::FORWARD);
        next->setObjectName(QStringLiteral("nanquimStudioNext"));
        QToolButton *add = studioButton(pages, i18n("Adicionar página ao capítulo"), "<path d='M12 5v14M5 12h14'/>");
        l->addWidget(prev);
        l->addWidget(label);
        l->addWidget(next);
        l->addSpacing(2);
        l->addWidget(studioDivider(pages, true), 0, Qt::AlignVCenter);
        l->addSpacing(2);
        l->addWidget(add);
        QObject::connect(prev, &QToolButton::clicked, mw, [guard, pages]() {
            const QString p = pages->property("nanquimPrev").toString();
            if (guard && !p.isEmpty()) openPageWithFeedback(guard, p);
        });
        QObject::connect(next, &QToolButton::clicked, mw, [guard, pages]() {
            const QString p = pages->property("nanquimNext").toString();
            if (guard && !p.isEmpty()) openPageWithFeedback(guard, p);
        });
        QObject::connect(add, &QToolButton::clicked, mw, [pages]() {
            const QString id = pages->property("nanquimChapter").toString();
            if (id.isEmpty()) return;
            s_pendingChapter = id;
            createPage(CHAPTER_FORMATS[ChapterStore::instance()->format(id)]);
        });
        ChapterStore::instance()->listeners << [guard]() { if (guard) refreshStudioPages(guard); };
    }

    mw->installEventFilter(new StudioWatcher(mw));
    if (QWidget *central = mw->centralWidget()) central->installEventFilter(new StudioWatcher(mw));
}
