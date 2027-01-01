/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Tela inicial (build 74): grade de páginas, como numa mesa de desenho.
// Cada papel com sombra é desenhado uma vez e guardado; ao rolar, a grade só
// cola as imagens prontas (antes cada quadro reescalava as miniaturas de
// 512 px, e a rolagem caía para uns 20 quadros por segundo).
// ---------------------------------------------------------------------------
QPixmap cachedPaper(const QIcon &icon, const QSize &area, int radius)
{
    const qreal dpr = qApp->devicePixelRatio();
    const QString key = QStringLiteral("nqpaper-%1-%2x%3-%4").arg(icon.isNull() ? 0 : icon.cacheKey())
            .arg(area.width()).arg(area.height()).arg(radius);
    QPixmap pm;
    if (QPixmapCache::find(key, &pm)) return pm;
    pm = QPixmap((QSizeF(area) * dpr).toSize());
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::Antialiasing);
    g.setRenderHint(QPainter::SmoothPixmapTransform);
    paintPage(&g, QRect(QPoint(0, 0), area).adjusted(4, 0, -4, -6), icon, radius);
    g.end();
    QPixmapCache::insert(key, pm);
    return pm;
}

QColor stageColor(int s)
{
    return s == 2 ? QColor(0x5e, 0xc9, 0x8c) : s == 1 ? NanquimTheme::palette().accentLight : QColor(0xe6, 0xb4, 0x5a);
}

QString stageName(int s)
{
    return s == 2 ? i18n("Pronta") : s == 1 ? i18n("Arte-final") : i18n("Rascunho");
}

// pílula escura com bolinha colorida (etapa) ou em degradê (Continuar)
void paintPill(QPainter *g, const QRectF &pill, const QString &text, const QColor &dot, bool accent, const QFont &base)
{
    QFont f = base;
    f.setPixelSize(11);
    f.setWeight(QFont::Bold);
    g->setPen(Qt::NoPen);
    if (accent) {
        QLinearGradient lg(pill.topLeft(), pill.topRight());
        lg.setColorAt(0, NanquimTheme::palette().accent);
        lg.setColorAt(1, NanquimTheme::palette().accentLight);
        g->setBrush(lg);
    } else {
        g->setBrush(nqAlpha(NanquimTheme::palette().bg, 215));
    }
    g->drawRoundedRect(pill, pill.height() / 2, pill.height() / 2);
    qreal tx = pill.left() + 10;
    if (dot.isValid()) {
        g->setBrush(dot);
        g->drawEllipse(QPointF(pill.left() + 11, pill.center().y()), 4, 4);
        tx = pill.left() + 20;
    }
    g->setFont(f);
    g->setPen(accent ? QColor(0x13, 0x23, 0x20) : NanquimTheme::palette().text);
    g->drawText(QRectF(tx, pill.top(), pill.right() - tx - 8, pill.height()), Qt::AlignVCenter | Qt::AlignLeft, text);
}

qreal pillWidth(const QString &text, bool withDot, const QFont &base)
{
    QFont f = base;
    f.setPixelSize(11);
    f.setWeight(QFont::Bold);
    return QFontMetrics(f).horizontalAdvance(text) + (withDot ? 28 : 18);
}

class PageTileDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    static const int TEXT_H = 50;
    // seis colunas na horizontal do Tab S10 Lite; nunca menos de três
    static QSize cellFor(int viewportWidth)
    {
        const int cols = qBound(3, viewportWidth / 196, 8);
        const int w = qMax(120, viewportWidth / cols);
        return QSize(w, qRound((w - 16) * 1.2) + 16 + TEXT_H);
    }
    static QRect tileRect(const QRect &cell)
    {
        return QRect(cell.left() + 8, cell.top() + 8, cell.width() - 16, cell.height() - 16 - TEXT_H);
    }
    // onde a página aparece no cartão
    static QRect paperRect(const QRect &cell, const QIcon &icon)
    {
        const QPixmap pm = trimmedThumb(icon);
        return fitPage(pm.isNull() ? QSize() : pm.size(), tileRect(cell).adjusted(12, 12, -12, -14), true);
    }
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override
    {
        const QListView *v = qobject_cast<const QListView*>(option.widget);
        return v ? v->gridSize() : QSize(196, 300);
    }
    void paint(QPainter *g, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        g->save();
        g->setRenderHint(QPainter::Antialiasing);
        const QRect tile = tileRect(option.rect);
        const bool cont = index.data(ROLE_CONTINUE).toBool();
        const bool selecting = option.widget && option.widget->property("nanquimSelectMode").toBool();
        const bool picked = selecting && index.data(ROLE_SELECTED).toBool();
        const QRectF card = QRectF(tile).adjusted(0.5, 0.5, -0.5, -0.5);
        g->setPen(picked ? QPen(NanquimTheme::palette().accentLight, 2) : cont ? QPen(C_ACCENT, 2) : QPen(NanquimTheme::palette().line, 1));
        g->setBrush(picked ? NanquimTheme::palette().accentTint : NanquimTheme::palette().surface);
        g->drawRoundedRect(card, 14, 14);
        const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
        const QRect paper = paperRect(option.rect, icon);
        g->drawPixmap(paper.topLeft() - QPoint(4, 0), cachedPaper(icon, paper.size() + QSize(8, 6), 4));

        const QVariant stage = index.data(ROLE_STAGE);
        qreal pillY = tile.top() + 10;
        if (cont) {
            const QString t = i18n("Continuar");
            paintPill(g, QRectF(tile.left() + 10, pillY, pillWidth(t, false, option.font), 24), t, QColor(), true, option.font);
            pillY += 28;
        }
        if (stage.isValid()) {
            const QString t = stageName(stage.toInt());
            paintPill(g, QRectF(tile.left() + 10, pillY, pillWidth(t, true, option.font), 24), t, stageColor(stage.toInt()), false, option.font);
        }
        if (selecting) {
            const QRectF box(tile.right() - 38, tile.top() + 10, 28, 28);
            g->setPen(QPen(picked ? NanquimTheme::palette().accentLight : NanquimTheme::palette().text, 2));
            g->setBrush(picked ? NanquimTheme::palette().accentLight : nqAlpha(NanquimTheme::palette().bg, 170));
            g->drawEllipse(box);
            if (picked) {
                g->setPen(QPen(QColor(0x13, 0x23, 0x20), 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                g->drawPolyline(QPolygonF() << box.center() + QPointF(-6, 0) << box.center() + QPointF(-1.5, 4.5)
                                            << box.center() + QPointF(6.5, -4.5));
            }
        }

        QString name = index.data(Qt::DisplayRole).toString();
        if (name.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) name.chop(4);
        QFont f = option.font;
        f.setPixelSize(14);
        f.setWeight(QFont::DemiBold);
        g->setFont(f);
        g->setPen(C_TEXT);
        const QRect nameRect(tile.left() + 2, tile.bottom() + 8, tile.width() - 4, 21);
        g->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(f).elidedText(name, Qt::ElideRight, nameRect.width()));
        const QString sub = recentSubtitle(index.data(Qt::ToolTipRole).toString());
        if (!sub.isEmpty()) {
            QFont sf = option.font;
            sf.setPixelSize(12);
            g->setFont(sf);
            g->setPen(NanquimTheme::palette().textMuted);
            const QRect subRect(nameRect.left(), nameRect.bottom() + 1, nameRect.width(), 18);
            g->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(sf).elidedText(sub, Qt::ElideRight, subRect.width()));
        }
        g->restore();
    }
};

// páginas em dupla, como o leitor vê o capítulo aberto (uma linha = duas páginas)
const int ROLE_SPREAD_PATHS = Qt::UserRole + 70;   // QStringList {esquerda, direita}; "" = lugar vazio
const int ROLE_SPREAD_NUMS = Qt::UserRole + 71;    // QVariantList {número esquerda, número direita}

class SpreadDelegate : public QStyledItemDelegate
{
public:
    explicit SpreadDelegate(QObject *parent, std::function<QIcon(const QString &)> icon, std::function<int(const QString &)> stage)
        : QStyledItemDelegate(parent), m_icon(std::move(icon)), m_stage(std::move(stage)) {}
    static QSize cellFor(int viewportWidth, qreal aspect)
    {
        const int cols = viewportWidth >= 900 ? 3 : 2;
        const int w = qMax(240, viewportWidth / cols);
        const int pageW = (w - 16 - 28) / 2;
        return QSize(w, qRound(pageW / qMax(0.3, aspect)) + 16 + 28 + 30);
    }
    // metade da dupla que o dedo tocou: 0 esquerda, 1 direita
    static int sideAt(const QRect &cell, const QPoint &p) { return p.x() < cell.center().x() ? 0 : 1; }
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override
    {
        const QListView *v = qobject_cast<const QListView*>(option.widget);
        return v ? v->gridSize() : QSize(300, 260);
    }
    void paint(QPainter *g, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        g->save();
        g->setRenderHint(QPainter::Antialiasing);
        const QRect cell = option.rect.adjusted(8, 8, -8, -8);
        const QRect card(cell.left(), cell.top(), cell.width(), cell.height() - 30);
        g->setPen(QPen(NanquimTheme::palette().line, 1));
        g->setBrush(NanquimTheme::palette().surface);
        g->drawRoundedRect(QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
        const QStringList paths = index.data(ROLE_SPREAD_PATHS).toStringList();
        const QVariantList nums = index.data(ROLE_SPREAD_NUMS).toList();
        const int pageW = (card.width() - 28) / 2;
        const int pageH = card.height() - 28;
        for (int side = 0; side < 2 && side < paths.size(); side++) {
            const QRect r(card.center().x() - (side == 0 ? pageW : 0) + (side == 0 ? -1 : 1), card.top() + 14, pageW, pageH);
            if (paths[side].isEmpty()) {
                g->setPen(QPen(NanquimTheme::palette().border3, 1.4, Qt::DashLine));
                g->setBrush(Qt::NoBrush);
                g->drawRoundedRect(QRectF(r).adjusted(4, 0, -4, -6), 3, 3);
                continue;
            }
            const QRect paper = fitPage(QSize(r.width() - 8, r.height() - 6), r.adjusted(4, 0, -4, -6));
            const QPixmap pm = cachedPaper(m_icon(paths[side]), paper.size() + QSize(8, 6), 3);
            g->drawPixmap(paper.topLeft() - QPoint(4, 0), pm);
            const int st = m_stage(paths[side]);
            if (st >= 0) {
                g->setPen(Qt::NoPen);
                g->setBrush(stageColor(st));
                g->drawRect(QRectF(paper.left(), paper.bottom() - 4, paper.width(), 5));
            }
            QFont nf = option.font;
            nf.setPixelSize(11);
            nf.setWeight(QFont::Bold);
            const QString num = QString::number(side < nums.size() ? nums[side].toInt() : 0);
            const QRectF pill(paper.left() + 6, paper.top() + 6, QFontMetrics(nf).horizontalAdvance(num) + 14, 22);
            g->setPen(Qt::NoPen);
            g->setBrush(nqAlpha(NanquimTheme::palette().bg, 230));
            g->drawRoundedRect(pill, 11, 11); // pílula
            g->setFont(nf);
            g->setPen(C_TEXT);
            g->drawText(pill, Qt::AlignCenter, num);
        }
        QFont f = option.font;
        f.setPixelSize(12);
        f.setWeight(QFont::DemiBold);
        g->setFont(f);
        g->setPen(NanquimTheme::palette().textMuted);
        g->drawText(QRect(cell.left(), card.bottom() + 4, cell.width(), 24), Qt::AlignCenter, index.data(Qt::DisplayRole).toString());
        g->restore();
    }
private:
    std::function<QIcon(const QString &)> m_icon;
    std::function<int(const QString &)> m_stage;
};

// botão "voltar" do Android (e Esc) fecha o capítulo aberto
class BackKeyFilter : public QObject
{
public:
    BackKeyFilter(QObject *parent, std::function<bool()> handler) : QObject(parent), m_handler(handler) {}
protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() != QEvent::KeyPress) return false;
        const int key = static_cast<QKeyEvent*>(e)->key();
        if (key != Qt::Key_Back && key != Qt::Key_Escape) return false;
        return m_handler();
    }
private:
    std::function<bool()> m_handler;
};

QPushButton *galleryButton(const QString &text, const char *svg, QWidget *parent)
{
    QPushButton *b = new QPushButton(text, parent);
    b->setProperty("class", QStringLiteral("nanquimGhost"));
    b->setFocusPolicy(Qt::NoFocus);
    if (svg) {
        b->setIcon(designIcon(svg, 18));
        b->setIconSize(QSize(18, 18));
    }
    return b;
}

// faz a troca entre tela inicial e capítulo com a animação das páginas
void runChapterTransition(QStackedWidget *stack, QWidget *homePage, QWidget *chapterPage,
                          QWidget *origin, QListView *grid, bool opening)
{
    auto collectCells = [chapterPage, grid]() {
        QList<QRect> cells;
        QAbstractItemModel *m = grid->model();
        const QRect vp = grid->viewport()->rect();
        for (int i = 0; m && i < qMin(m->rowCount(), 40); i++) {
            const QRect vr = grid->visualRect(m->index(i, 0));
            if (!vr.isValid() || !vr.intersects(vp)) continue;
            cells << QRect(grid->viewport()->mapTo(chapterPage, vr.topLeft()), vr.size());
        }
        return cells;
    };
    // as páginas saem do botão que abriu o capítulo (ou do meio da tela)
    QPointer<QWidget> originGuard(origin);
    auto coverRect = [homePage, originGuard]() {
        if (originGuard && originGuard->isVisible()) {
            const QPoint c = originGuard->mapTo(homePage, originGuard->rect().center());
            return QRect(c.x() - 30, c.y() - 42, 60, 84);
        }
        const QPoint c = homePage->rect().center();
        return QRect(c.x() - 50, c.y() - 70, 100, 140);
    };
    QPixmap homeShot, chapterShot;
    QList<QRect> cells;
    QRect gridArea;
    if (opening) {
        homeShot = lightShot(homePage->grab());
        stack->setCurrentWidget(chapterPage);
        if (chapterPage->layout()) chapterPage->layout()->activate();
        grid->doItemsLayout();
        chapterShot = lightShot(chapterPage->grab());
    } else {
        chapterShot = lightShot(chapterPage->grab());
    }
    cells = collectCells();
    gridArea = QRect(grid->viewport()->mapTo(chapterPage, QPoint(0, 0)), grid->viewport()->size());
    if (!opening) {
        stack->setCurrentWidget(homePage);
        if (homePage->layout()) homePage->layout()->activate();
        homeShot = lightShot(homePage->grab());
    }
    const QRect cover = coverRect();

    ChapterTransition *overlay = new ChapterTransition(stack, homeShot, chapterShot, cover, gridArea, cells);
    overlay->setProgress(opening ? 0.0 : 1.0);
    overlay->show();
    overlay->raise();
    QVariantAnimation *anim = new QVariantAnimation(overlay);
    nqTrackAnimation(anim, QStringLiteral("Capítulo abrindo/fechando"));
    anim->setDuration(opening ? NanquimTheme::Ui::MotionSlow : NanquimTheme::Ui::MotionMedium);
    anim->setEasingCurve(uiEaseOut());
    anim->setStartValue(opening ? 0.0 : 1.0);
    anim->setEndValue(opening ? 1.0 : 0.0);
    QObject::connect(anim, &QVariantAnimation::valueChanged, overlay, [overlay](const QVariant &v) { overlay->setProgress(v.toReal()); });
    QObject::connect(anim, &QVariantAnimation::finished, overlay, [overlay]() { overlay->deleteLater(); });
    anim->start();
}

// "Continuar de onde parou" (redesenho): a última página, grande, à esquerda
// da grade. Um toque volta para ela.
class ContinueCard : public QAbstractButton
{
public:
    explicit ContinueCard(QWidget *parent) : QAbstractButton(parent)
    {
        setFocusPolicy(Qt::NoFocus);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    }
    void setContent(const QString &label, const QString &title, const QString &sub, int stage, const QPixmap &page)
    {
        m_label = label;
        m_title = title;
        m_sub = sub;
        m_stage = stage;
        m_page = page;
        setAccessibleName(QStringLiteral("%1: %2").arg(label, title));
        setToolTip(stage >= 0 ? QStringLiteral("%1 · %2").arg(title, stageName(stage)) : title);
        update();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -24.5);
        g.setPen(QPen(nqAlpha(NanquimTheme::palette().text, 20), 1));
        g.setBrush(isDown() ? NanquimTheme::palette().elevated : NanquimTheme::palette().surface);
        g.drawRoundedRect(r, 14, 14);

        QFont small = font();
        small.setPixelSize(14);
        QFont big = font();
        big.setPixelSize(22);
        big.setWeight(QFont::DemiBold);
        const qreal pad = 28;
        g.setFont(small);
        g.setPen(C_MUTED);
        g.drawText(QRectF(r.left() + pad, r.top() + 22, r.width() - 2 * pad, 20), Qt::AlignLeft | Qt::AlignVCenter, m_label);

        // a página, em pé, do maior tamanho que couber
        const QRectF area(r.left() + pad, r.top() + 60, r.width() - 2 * pad, r.height() - 60 - 96);
        QSizeF paper = m_page.isNull() ? QSizeF(257, 364) : QSizeF(m_page.size()) / m_page.devicePixelRatio();
        paper.scale(area.size(), Qt::KeepAspectRatio);
        const QRectF pr(area.center().x() - paper.width() / 2, area.center().y() - paper.height() / 2,
                        paper.width(), paper.height());
        m_paperRect = pr.toRect();
        QPainterPath clip;
        clip.addRoundedRect(pr, 4, 4);
        g.fillPath(clip, QColor(0xf3, 0xee, 0xe3));
        if (!m_page.isNull()) {
            g.save();
            g.setClipPath(clip);
            g.drawPixmap(pr, m_page, QRectF(m_page.rect()));
            g.restore();
        }

        const QRectF titleRect(r.left() + pad, r.bottom() - 78, r.width() - 2 * pad, 28);
        const QRectF subRect(r.left() + pad, r.bottom() - 48, r.width() - 2 * pad, 20);
        QString stage;
        QColor stageCol;
        if (m_stage >= 0) {
            stage = stageName(m_stage);
            stageCol = stageColor(m_stage);
        }
        const qreal stageW = stage.isEmpty() ? 0 : QFontMetrics(small).horizontalAdvance(stage) + 12;
        g.setFont(big);
        g.setPen(C_TEXT);
        g.drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(big).elidedText(m_title, Qt::ElideRight, int(titleRect.width())));
        g.setFont(small);
        g.setPen(C_MUTED);
        g.drawText(subRect.adjusted(0, 0, -stageW, 0), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(small).elidedText(m_sub, Qt::ElideRight, int(subRect.width() - stageW)));
        if (!stage.isEmpty()) {
            g.setPen(stageCol);
            g.drawText(subRect, Qt::AlignRight | Qt::AlignVCenter, stage);
        }
    }
public:
    QRect paperRect() const { return m_paperRect; }
    QPixmap page() const { return m_page; }
private:
    QString m_label, m_title, m_sub;
    int m_stage = -1;
    QPixmap m_page;
    QRect m_paperRect;
};


// ---------------------------------------------------------------------------
// Volta à galeria animada: a página sai da área de desenho e encolhe até o
// cartão dela na grade (o caminho inverso da abertura). Sem cartão visível,
// só esmaece. Nunca segura toques por mais de ~0,3 s.
// ---------------------------------------------------------------------------
class GalleryReturnFly : public QWidget
{
public:
    GalleryReturnFly(QWidget *parent, const QPixmap &page, const QRectF &from)
        : QWidget(parent), m_page(page), m_from(from), m_to(from)
    {
        setObjectName(QStringLiteral("nanquimReturnFly"));
        setGeometry(parent->rect());
    }
    void flyTo(const QRectF &to) { run(to, false); }
    void fadeOut() { run(m_from, true); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        QColor fade = KisConfig(true).canvasBorderColor();
        fade.setAlpha(qRound(255 * (1.0 - m_p)));
        g.fillRect(rect(), fade);
        if (m_fadeOnly) g.setOpacity(1.0 - m_p);
        const QRectF now(m_from.left() + (m_to.left() - m_from.left()) * m_p,
                         m_from.top() + (m_to.top() - m_from.top()) * m_p,
                         m_from.width() + (m_to.width() - m_from.width()) * m_p,
                         m_from.height() + (m_to.height() - m_from.height()) * m_p);
        QPainterPath clip;
        clip.addRoundedRect(now, 4, 4);
        g.setClipPath(clip);
        g.fillPath(clip, QColor(0xf3, 0xee, 0xe3));
        g.drawPixmap(now, m_page, QRectF(m_page.rect()));
    }
    void mousePressEvent(QMouseEvent *e) override { e->accept(); }
private:
    void run(const QRectF &to, bool fadeOnly)
    {
        if (m_running) return;
        m_running = true;
        m_to = to;
        m_fadeOnly = fadeOnly;
        QVariantAnimation *a = new QVariantAnimation(this);
        nqTrackAnimation(a, QStringLiteral("Volta para a galeria"));
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        a->setDuration(fadeOnly ? NanquimTheme::Ui::MotionFast : NanquimTheme::Ui::MotionMedium);
        a->setEasingCurve(uiEaseOut());
        QObject::connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_p = v.toReal();
            update();
        });
        QObject::connect(a, &QVariantAnimation::finished, this, [this]() { deleteLater(); });
        a->start(QAbstractAnimation::DeleteWhenStopped);
        // segurança: some de qualquer jeito
        QTimer::singleShot(1200, this, [this]() { deleteLater(); });
    }
    QPixmap m_page;
    QRectF m_from;
    QRectF m_to;
    qreal m_p = 0.0;
    bool m_fadeOnly = false;
    bool m_running = false;
};

void showGalleryAnimated(KisMainWindow *mw)
{
    if (!mw) return;
    if (mw->findChild<QWidget*>(QStringLiteral("nanquimReturnFly"))) return;
    KisView *view = mw->activeView();
    QString path;
    QRectF from;
    if (view && view->isVisible() && view->image() && view->document()) {
        rememberCanvasArea(mw);
        path = view->document()->localFilePath();
        const QRect area(view->mapTo(mw, QPoint(0, 0)), view->size());
        from = fitPageInto(QSizeF(view->image()->width(), view->image()->height()), area);
    }
    mw->showWelcomeScreen(true);
    if (path.isEmpty() || from.isEmpty()) return;
    QListView *grid = mw->findChild<QListView*>(QStringLiteral("nanquimRecents"));
    if (!grid || !grid->model()) return;
    QModelIndex found;
    QAbstractItemModel *model = grid->model();
    for (int row = 0; row < model->rowCount() && !found.isValid(); ++row) {
        const QModelIndex idx = model->index(row, 0);
        if (idx.data(Qt::ToolTipRole).toString() == path) found = idx;
    }
    if (!found.isValid()) return;   // página fora da lista: troca simples, sem animação
    const QPixmap page = trimmedThumb(found.data(Qt::DecorationRole).value<QIcon>());
    if (page.isNull()) return;
    GalleryReturnFly *fly = new GalleryReturnFly(mw, page, from);
    fly->show();
    fly->raise();
    QPointer<GalleryReturnFly> flyGuard(fly);
    QPointer<QListView> gridGuard(grid);
    const QPersistentModelIndex target(found);
    // um respiro para a grade se arrumar na tela antes de medir o cartão
    QTimer::singleShot(30, fly, [flyGuard, gridGuard, target]() {
        if (!flyGuard) return;
        if (!gridGuard || !target.isValid() || !gridGuard->isVisible()) {
            flyGuard->fadeOut();
            return;
        }
        const QRect paper = PageTileDelegate::paperRect(gridGuard->visualRect(target), target.data(Qt::DecorationRole).value<QIcon>());
        if (paper.isEmpty() || !gridGuard->viewport()->rect().intersects(paper)) {
            flyGuard->fadeOut();
            return;
        }
        flyGuard->flyTo(QRectF(QRect(gridGuard->viewport()->mapTo(flyGuard->parentWidget(), paper.topLeft()),
                                     paper.size())));
    });
}

QWidget *buildGallery(KisMainWindow *mw)
{
    // papéis prontos da grade: espaço para umas três telas de páginas
    if (QPixmapCache::cacheLimit() < 64 * 1024) QPixmapCache::setCacheLimit(64 * 1024);

    QWidget *gallery = new QWidget();
    gallery->setObjectName(GALLERY_ID);
    gallery->setAttribute(Qt::WA_StyledBackground);
    gallery->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(GALLERY_STYLE)));
    QVBoxLayout *root = new QVBoxLayout(gallery);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    QStackedWidget *pages = new QStackedWidget(gallery);
    root->addWidget(pages);

    // ===================== tela inicial =====================
    // build 74: uma grade só, com todas as páginas (como a galeria do Procreate
    // e do ibis Paint). Os capítulos viram abas em cima da grade; a etapa e o
    // "Continuar" aparecem em cada página. Sem cartões fixos: não sobram
    // cartões vazios quando uma página sai da lista.
    QWidget *home = new QWidget(pages);
    home->setObjectName(QStringLiteral("nanquimHomePage"));
    home->setAttribute(Qt::WA_StyledBackground);
    QVBoxLayout *homeLayout = new QVBoxLayout(home);
    homeLayout->setContentsMargins(0, 0, 0, 0);
    homeLayout->setSpacing(0);

    QWidget *header = new QWidget(home);
    header->setObjectName(QStringLiteral("nanquimGalleryHeader"));
    header->setAttribute(Qt::WA_StyledBackground);
    header->setFixedHeight(72);
    QHBoxLayout *hl = new QHBoxLayout(header);
    hl->setContentsMargins(28, 0, 24, 0);
    hl->setSpacing(10);
    QLabel *logo = new QLabel(header);
    logo->setPixmap(renderSvg(QLatin1String(DROP_SVG), QSize(32, 32)));
    QLabel *brand = new QLabel(header);
    brand->setObjectName(QStringLiteral("nanquimBrand"));
    brand->setPixmap(brandWordmark(24, NanquimTheme::palette().text));
    hl->addWidget(logo);
    hl->addWidget(brand);
    hl->addSpacing(14);
    // seções da tela inicial: as páginas do usuário e a Comunidade (pincéis para baixar)
    QButtonGroup *sectionGroup = new QButtonGroup(header);
    sectionGroup->setExclusive(true);
    QPushButton *pagesTab = galleryButton(i18n("Páginas"), nullptr, header);
    pagesTab->setCheckable(true);
    pagesTab->setChecked(true);
    QPushButton *communityTab = galleryButton(i18n("Comunidade"), nullptr, header);
    communityTab->setCheckable(true);
    sectionGroup->addButton(pagesTab, 0);
    sectionGroup->addButton(communityTab, 1);
    hl->addWidget(pagesTab);
    hl->addWidget(communityTab);
    hl->addSpacing(10);
    QLineEdit *search = new QLineEdit(header);
    search->setObjectName(QStringLiteral("nanquimSearch"));
    search->setPlaceholderText(i18n("Buscar páginas"));
    search->setClearButtonEnabled(true);
    search->addAction(designIcon(Svg::SEARCH, 18), QLineEdit::LeadingPosition);
    search->setMinimumWidth(160);
    search->setMaximumWidth(420);
    hl->addWidget(search, 1);
    hl->addStretch(0);

    // Continuar: volta ao desenho aberto ou abre a página mais recente
    QPushButton *contGo = new QPushButton(header);
    contGo->setObjectName(QStringLiteral("nanquimHomeContinue"));
    contGo->setFocusPolicy(Qt::NoFocus);
    contGo->setIcon(QIcon(svgPixmap(QString::fromUtf8(Svg::NIB), NanquimTheme::palette().accentLight, 20)));
    contGo->setIconSize(QSize(20, 20));
    contGo->setMaximumWidth(320);
    hl->addWidget(contGo);
    QPushButton *open = galleryButton(i18n("Abrir"), Svg::FOLDER, header);
    QObject::connect(open, &QPushButton::clicked, mw, [mw]() {
        if (QAction *a = act(mw, "file_open")) a->trigger();
    });
    hl->addWidget(open);
    QPushButton *guide = galleryButton(QString(), Svg::BOOK, header);
    guide->setObjectName(QStringLiteral("nanquimIconButton"));
    guide->setToolTip(i18n("Guia"));
    QObject::connect(guide, &QPushButton::clicked, mw, [mw]() { showWelcome(mw, false); });
    hl->addWidget(guide);
    QPushButton *settingsButton = galleryButton(QString(), Svg::SETTINGS, header);
    settingsButton->setToolTip(i18n("Configurações"));
    settingsButton->setObjectName(QStringLiteral("nanquimIconButton"));
    QObject::connect(settingsButton, &QPushButton::clicked, mw, [mw]() { showSettings(mw); });
    hl->addWidget(settingsButton);
    QToolButton *more = makeMoreButton(mw, header);
    more->setProperty("class", QStringLiteral("nanquimGhost"));
    more->setObjectName(QStringLiteral("nanquimIconButton"));
    hl->addWidget(more);
    QPushButton *newPage = new QPushButton(i18n("Nova página"), header);
    newPage->setObjectName(QStringLiteral("nanquimPrimary"));
    newPage->setFocusPolicy(Qt::NoFocus);
    hl->addWidget(newPage);
    homeLayout->addWidget(header);

    QStackedWidget *homeSections = new QStackedWidget(home);
    QWidget *pagesSection = new QWidget(homeSections);
    QVBoxLayout *sectionLayout = new QVBoxLayout(pagesSection);
    sectionLayout->setContentsMargins(0, 0, 0, 0);
    sectionLayout->setSpacing(0);
    homeSections->addWidget(pagesSection);

    // --- abas: Tudo, capítulos, páginas soltas; filtros de etapa e Selecionar ---
    QWidget *tabsRow = new QWidget(home);
    QHBoxLayout *trl = new QHBoxLayout(tabsRow);
    trl->setContentsMargins(32, 12, 32, 6);
    trl->setSpacing(10);
    QScrollArea *tabsScroll = new QScrollArea(tabsRow);
    tabsScroll->setObjectName(QStringLiteral("nanquimHomeScroll"));
    tabsScroll->setFrameShape(QFrame::NoFrame);
    tabsScroll->viewport()->setAutoFillBackground(false);
    tabsScroll->setWidgetResizable(true);
    tabsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tabsScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tabsScroll->setFixedHeight(48);
    QWidget *tabsHost = new QWidget();
    tabsHost->setObjectName(QStringLiteral("nanquimHomeBody"));
    tabsHost->setAttribute(Qt::WA_StyledBackground);
    QHBoxLayout *tabsLayout = new QHBoxLayout(tabsHost);
    tabsLayout->setContentsMargins(0, 0, 0, 0);
    tabsLayout->setSpacing(8);
    tabsScroll->setWidget(tabsHost);
    trl->addWidget(tabsScroll, 1);
    QButtonGroup *tabGroup = new QButtonGroup(tabsRow);
    tabGroup->setExclusive(true);

    QList<QPushButton*> stageChips;
    const QStringList stageLabels = {i18n("Rascunhos"), i18n("Arte-final"), i18n("Prontas")};
    for (int i = 0; i < 3; i++) {
        QPushButton *chip = new QPushButton(stageLabels[i], tabsRow);
        QPixmap dot(12, 12);
        dot.fill(Qt::transparent);
        QPainter dp(&dot);
        dp.setRenderHint(QPainter::Antialiasing);
        dp.setPen(Qt::NoPen);
        dp.setBrush(stageColor(i));
        dp.drawEllipse(QRectF(1, 1, 10, 10));
        dp.end();
        chip->setIcon(QIcon(dot));
        chip->setIconSize(QSize(12, 12));
        chip->setProperty("class", QStringLiteral("nanquimChip"));
        chip->setCheckable(true);
        chip->setFocusPolicy(Qt::NoFocus);
        trl->addWidget(chip);
        stageChips << chip;
    }
    QPushButton *selectMode = galleryButton(i18n("Selecionar"), nullptr, tabsRow);
    selectMode->setCheckable(true);
    trl->addWidget(selectMode);
    sectionLayout->addWidget(tabsRow);

    // --- faixa do capítulo escolhido nas abas, ou das páginas selecionadas -------
    QWidget *chapterBar = new QWidget(home);
    QHBoxLayout *cbarl = new QHBoxLayout(chapterBar);
    cbarl->setContentsMargins(32, 2, 32, 4);
    cbarl->setSpacing(10);
    ChapterProgress *homeProgress = new ChapterProgress(chapterBar);
    cbarl->addWidget(homeProgress, 1);
    QPushButton *chapterAdd = galleryButton(i18n("+ Página no capítulo"), nullptr, chapterBar);
    QPushButton *chapterOpen = galleryButton(i18n("Abrir capítulo"), nullptr, chapterBar);
    cbarl->addWidget(chapterAdd);
    cbarl->addWidget(chapterOpen);
    chapterBar->hide();
    sectionLayout->addWidget(chapterBar);

    QWidget *selectBar = new QWidget(home);
    QHBoxLayout *sbarl = new QHBoxLayout(selectBar);
    sbarl->setContentsMargins(32, 2, 32, 4);
    sbarl->setSpacing(10);
    QLabel *selectInfo = new QLabel(selectBar);
    selectInfo->setObjectName(QStringLiteral("nanquimHint"));
    sbarl->addWidget(selectInfo, 1);
    QPushButton *selToChapter = galleryButton(i18n("Pôr no capítulo…"), nullptr, selectBar);
    QPushButton *selRemove = galleryButton(i18n("Tirar da lista"), nullptr, selectBar);
    QPushButton *selJoin = galleryButton(i18n("Juntar versões…"), nullptr, selectBar);
    selJoin->setToolTip(i18n("Marque o original e a cópia recuperada: viram um arquivo só, com o time-lapse dos dois"));
    sbarl->addWidget(selJoin);
    sbarl->addWidget(selToChapter);
    sbarl->addWidget(selRemove);
    selectBar->hide();
    sectionLayout->addWidget(selectBar);

    // --- grade ------------------------------------------------------------------
    QStackedWidget *gridStack = new QStackedWidget(home);
    RecentsFilter *proxy = new RecentsFilter(gallery);
    proxy->setSourceModel(&KisRecentDocumentsModelWrapper::instance()->model());
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    QObject::connect(search, &QLineEdit::textChanged, proxy, &QSortFilterProxyModel::setFilterFixedString);

    QListView *grid = new QListView(gridStack);
    grid->setObjectName(QStringLiteral("nanquimRecents"));
    grid->setItemDelegate(new PageTileDelegate(grid));
    grid->setViewMode(QListView::IconMode);
    grid->setResizeMode(QListView::Adjust);
    grid->setMovement(QListView::Static);
    grid->setUniformItemSizes(true);
    grid->setGridSize(PageTileDelegate::cellFor(1200));
    grid->setSelectionMode(QAbstractItemView::NoSelection);
    grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    grid->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);   // a largura não muda ao rolar
    grid->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    grid->setFocusPolicy(Qt::NoFocus);
    grid->setMouseTracking(false);
    grid->setModel(proxy);
    grid->setProperty("nanquimSmooth", true);   // ajustada aqui, não pelo filtro geral
    grid->setProperty("nanquimHoverCards", true);
    grid->setProperty("nanquimCardBottomPad", PageTileDelegate::TEXT_H + 8);
    tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(grid));
    QWidget *gridWrap = new QWidget(gridStack);
    QVBoxLayout *gwl = new QVBoxLayout(gridWrap);
    gwl->setContentsMargins(24, 0, 24, 0);
    gwl->setSpacing(0);
    gwl->addWidget(grid);
    auto fitGrid = [grid]() {
        const QSize cell = PageTileDelegate::cellFor(qMax(300, grid->viewport()->width() - 2));
        if (grid->gridSize() != cell) grid->setGridSize(cell);
    };
    grid->installEventFilter(new EventFn(grid, [fitGrid](QObject *, QEvent *e) {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Show) fitGrid();
        return false;
    }));

    QWidget *emptyPage = new QWidget(gridStack);
    QVBoxLayout *epl = new QVBoxLayout(emptyPage);
    epl->setContentsMargins(32, 24, 32, 24);
    epl->setSpacing(10);
    QLabel *empty = new QLabel(emptyPage);
    empty->setObjectName(QStringLiteral("nanquimEmpty"));
    empty->setAlignment(Qt::AlignCenter);
    empty->setWordWrap(true);
    epl->addWidget(empty, 1);
    QLabel *footer = new QLabel(i18n("O Nanquim é feito sobre o Krita, software livre da comunidade KDE."), emptyPage);
    footer->setObjectName(QStringLiteral("nanquimFooter"));
    footer->setAlignment(Qt::AlignCenter);
    epl->addWidget(footer);
    gridStack->addWidget(gridWrap);
    gridStack->addWidget(emptyPage);
    // à esquerda, a última página grande ("Continuar de onde parou"); a grade ao lado
    QWidget *homeBody = new QWidget(home);
    QHBoxLayout *hbl = new QHBoxLayout(homeBody);
    hbl->setContentsMargins(32, 8, 0, 0);
    hbl->setSpacing(8);
    ContinueCard *continueCard = new ContinueCard(homeBody);
    continueCard->setObjectName(QStringLiteral("nanquimContinueCard"));
    continueCard->setFixedWidth(380);
    continueCard->hide();
    hbl->addWidget(continueCard, 0);
    hbl->addWidget(gridStack, 1);
    sectionLayout->addWidget(homeBody, 1);
    homeLayout->addWidget(homeSections, 1);
    // a Comunidade só é montada no primeiro toque (não baixa nada ao abrir o app)
    QObject::connect(sectionGroup, &QButtonGroup::idClicked, home, [mw, homeSections, pagesSection, search](int id) {
        if (id == 1) {
            QWidget *community = homeSections->findChild<QWidget*>(QStringLiteral("nanquimCommunityPage"));
            if (!community) {
                community = buildCommunityPage(mw, homeSections);
                homeSections->addWidget(community);
            }
            homeSections->setCurrentWidget(community);
        } else {
            homeSections->setCurrentWidget(pagesSection);
        }
        search->setVisible(id == 0);
    });
    // em pé ou em tela estreita a grade precisa do espaço: o cartão sai
    homeBody->installEventFilter(new EventFn(homeBody, [homeBody, continueCard](QObject *, QEvent *e) {
        if (e->type() == QEvent::Resize) {
            continueCard->setVisible(continueCard->property("nanquimHas").toBool() && homeBody->width() >= 900);
        }
        return false;
    }));

    // ===================== capítulo aberto =====================
    QWidget *chapterPage = new QWidget(pages);
    chapterPage->setObjectName(QStringLiteral("nanquimChapterPage"));
    chapterPage->setAttribute(Qt::WA_StyledBackground);
    QVBoxLayout *cv = new QVBoxLayout(chapterPage);
    cv->setContentsMargins(0, 0, 0, 0);
    cv->setSpacing(0);
    QWidget *chHeader = new QWidget(chapterPage);
    chHeader->setObjectName(QStringLiteral("nanquimGalleryHeader"));
    chHeader->setAttribute(Qt::WA_StyledBackground);
    chHeader->setFixedHeight(100);
    QHBoxLayout *chl = new QHBoxLayout(chHeader);
    chl->setContentsMargins(20, 0, 24, 0);
    chl->setSpacing(10);
    QPushButton *chBack = galleryButton(QString(), Svg::BACK, chHeader);
    chBack->setObjectName(QStringLiteral("nanquimFlatIcon"));
    chBack->setToolTip(i18n("Voltar para a tela inicial"));
    chl->addWidget(chBack);
    QVBoxLayout *titles = new QVBoxLayout();
    titles->setSpacing(2);
    QLabel *kicker = new QLabel(i18n("CAPÍTULO"), chHeader);
    kicker->setObjectName(QStringLiteral("nanquimKicker"));
    QLabel *chTitle = new QLabel(chHeader);
    chTitle->setObjectName(QStringLiteral("nanquimChapterTitle"));
    QLabel *chInfo = new QLabel(chHeader);
    chInfo->setObjectName(QStringLiteral("nanquimChapterInfo"));
    titles->addWidget(kicker);
    titles->addWidget(chTitle);
    titles->addWidget(chInfo);
    chl->addLayout(titles, 1);
    // grade ou duplas (como o leitor vê)
    QButtonGroup *viewGroup = new QButtonGroup(chHeader);
    QPushButton *viewGrid = new QPushButton(i18n("Grade"), chHeader);
    QPushButton *viewSpreads = new QPushButton(i18n("Duplas"), chHeader);
    int viewId = 0;
    for (QPushButton *b : {viewGrid, viewSpreads}) {
        b->setProperty("class", QStringLiteral("nanquimChip"));
        b->setCheckable(true);
        b->setFocusPolicy(Qt::NoFocus);
        viewGroup->addButton(b, viewId++);
        chl->addWidget(b);
    }
    viewGrid->setChecked(true);
    chl->addSpacing(8);
    QPushButton *stageMode = galleryButton(i18n("Marcar etapas"), nullptr, chHeader);
    stageMode->setCheckable(true);
    QPushButton *orderMode = galleryButton(i18n("Organizar páginas"), nullptr, chHeader);
    orderMode->setCheckable(true);
    QPushButton *addPages = galleryButton(i18n("Adicionar páginas"), nullptr, chHeader);
    addPages->setCheckable(true);
    QPushButton *chapterRemove = galleryButton(i18n("Concluir"), nullptr, chHeader);
    chapterRemove->setCheckable(true);
    QPushButton *chMore = galleryButton(QString(), Svg::MORE, chHeader);
    chMore->setObjectName(QStringLiteral("nanquimIconButton"));
    chMore->setToolTip(i18n("Mais opções do capítulo"));
    QPushButton *chNewPage = new QPushButton(i18n("Nova página"), chHeader);
    chNewPage->setObjectName(QStringLiteral("nanquimPrimary"));
    chNewPage->setFocusPolicy(Qt::NoFocus);
    for (QWidget *w : {static_cast<QWidget*>(stageMode), static_cast<QWidget*>(orderMode), static_cast<QWidget*>(addPages),
                       static_cast<QWidget*>(chapterRemove), static_cast<QWidget*>(chMore), static_cast<QWidget*>(chNewPage)}) {
        chl->addWidget(w);
    }
    cv->addWidget(chHeader);

    QWidget *chBody = new QWidget(chapterPage);
    QVBoxLayout *cbl = new QVBoxLayout(chBody);
    cbl->setContentsMargins(32, 16, 32, 10);
    cbl->setSpacing(10);
    QHBoxLayout *progressRow = new QHBoxLayout();
    progressRow->setSpacing(12);
    ChapterProgress *progress = new ChapterProgress(chBody);
    progressRow->addWidget(progress, 1);
    QPushButton *mangaSwitch = new QPushButton(i18n("Leitura de mangá"), chBody);
    mangaSwitch->setProperty("class", QStringLiteral("nanquimChip"));
    mangaSwitch->setCheckable(true);
    mangaSwitch->setFocusPolicy(Qt::NoFocus);
    mangaSwitch->setToolTip(i18n("Duplas da direita para a esquerda, com a página 1 sozinha à esquerda"));
    progressRow->addWidget(mangaSwitch);
    cbl->addLayout(progressRow);
    QLabel *chHint = new QLabel(chBody);
    chHint->setObjectName(QStringLiteral("nanquimHint"));
    chHint->hide();
    cbl->addWidget(chHint);
    auto makeGrid = [](QWidget *parent) {
        QListView *v = new QListView(parent);
        v->setObjectName(QStringLiteral("nanquimRecents"));
        v->setItemDelegate(new RecentDelegate(v));
        v->setViewMode(QListView::IconMode);
        v->setResizeMode(QListView::Adjust);
        v->setMovement(QListView::Static);
        v->setUniformItemSizes(true);
        v->setGridSize(RecentDelegate::cell());
        v->setSelectionMode(QAbstractItemView::NoSelection);
        v->setEditTriggers(QAbstractItemView::NoEditTriggers);
        v->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        v->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        v->setFocusPolicy(Qt::NoFocus);
        v->setMouseTracking(false);
        KisKineticScroller::createPreconfiguredScroller(v);
        return v;
    };
    QStandardItemModel *pagesModel = new QStandardItemModel(gallery);
    QListView *pagesView = makeGrid(chBody);
    pagesView->setProperty("nanquimChapterView", true);
    pagesView->setProperty("nanquimHoverCards", true);
    pagesView->setProperty("nanquimCardBottomPad", 58);
    pagesView->setModel(pagesModel);

    // duplas: ícones e etapas lidos do modelo das páginas do capítulo
    QStandardItemModel *spreadsModel = new QStandardItemModel(gallery);
    auto iconOf = [pagesModel](const QString &path) {
        for (int i = 0; i < pagesModel->rowCount(); i++) {
            if (pagesModel->item(i)->data(Qt::ToolTipRole).toString() == path)
                return pagesModel->item(i)->data(Qt::DecorationRole).value<QIcon>();
        }
        return QIcon();
    };
    auto stageOf = [pagesModel](const QString &path) {
        for (int i = 0; i < pagesModel->rowCount(); i++) {
            if (pagesModel->item(i)->data(Qt::ToolTipRole).toString() == path)
                return pagesModel->item(i)->data(Qt::UserRole + 60).toInt();
        }
        return -1;
    };
    QListView *spreadsView = new QListView(chBody);
    spreadsView->setObjectName(QStringLiteral("nanquimRecents"));
    spreadsView->setItemDelegate(new SpreadDelegate(spreadsView, iconOf, stageOf));
    spreadsView->setViewMode(QListView::IconMode);
    spreadsView->setResizeMode(QListView::Adjust);
    spreadsView->setMovement(QListView::Static);
    spreadsView->setUniformItemSizes(true);
    spreadsView->setSelectionMode(QAbstractItemView::NoSelection);
    spreadsView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    spreadsView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    spreadsView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    spreadsView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    spreadsView->setFocusPolicy(Qt::NoFocus);
    spreadsView->setModel(spreadsModel);
    spreadsView->setProperty("nanquimSmooth", true);
    spreadsView->setProperty("nanquimHoverCards", true);
    spreadsView->setProperty("nanquimCardBottomPad", 38);
    tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(spreadsView));
    spreadsView->hide();

    QLabel *chEmpty = new QLabel(chBody);
    chEmpty->setObjectName(QStringLiteral("nanquimEmpty"));
    chEmpty->setAlignment(Qt::AlignCenter);
    chEmpty->setWordWrap(true);
    chEmpty->setText(i18n("<b style='color:#eeeae0; font-size:16px'>Capítulo vazio</b><br><br>"
                          "Toque em <b style='color:#6fbfad'>+ Nova página</b> ou em \"Adicionar páginas\" "
                          "para trazer desenhos que você já tem."));
    cbl->addWidget(pagesView, 1);
    cbl->addWidget(spreadsView, 1);
    cbl->addWidget(chEmpty, 1);
    cv->addWidget(chBody, 1);

    pages->addWidget(home);
    pages->addWidget(chapterPage);
    pages->setCurrentWidget(home);

    // --- estado ----------------------------------------------------------------
    struct GalleryState {
        QString chapter;        // capítulo aberto (tela do capítulo)
        QString homeChapter;    // aba da tela inicial: "" tudo, LOOSE_ID soltas
        bool addMode = false;
        bool animating = false;
        QSet<QString> selected;
    };
    auto state = std::make_shared<GalleryState>();
    QPointer<QWidget> galleryGuard(gallery);

    auto chapterAspect = [state]() {
        const PagePreset &f = CHAPTER_FORMATS[ChapterStore::instance()->format(state->chapter)];
        return f.height > 0 ? double(f.width) / f.height : 0.7;
    };
    auto fitSpreads = [spreadsView, chapterAspect]() {
        const QSize cell = SpreadDelegate::cellFor(qMax(300, spreadsView->viewport()->width() - 2), chapterAspect());
        if (spreadsView->gridSize() != cell) spreadsView->setGridSize(cell);
    };
    spreadsView->installEventFilter(new EventFn(spreadsView, [fitSpreads](QObject *, QEvent *e) {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Show) fitSpreads();
        return false;
    }));

    // --- dados do capítulo aberto -----------------------------------------------
    auto rebuildPages = [state, pagesModel]() {
        pagesModel->clear();
        const ChapterStore::Chapter c = ChapterStore::instance()->chapter(state->chapter);
        for (int i = 0; i < c.pages.size(); i++) {
            const QString path = c.pages[i];
            QStandardItem *item = new QStandardItem(displayNameFor(path));
            item->setData(path, Qt::ToolTipRole);
            item->setData(ChapterStore::instance()->status(state->chapter, path), Qt::UserRole + 60);
            const QIcon icon = KisRecentFileIconCache::instance()->getOrQueueFileIcon(urlForPath(path));
            if (!icon.isNull()) item->setData(icon, Qt::DecorationRole);
            pagesModel->appendRow(item);
        }
    };
    // páginas em dupla. Ocidental: a 1 sozinha à direita, depois 2|3, 4|5...
    // Mangá: a 1 sozinha à esquerda, depois 3|2, 5|4...
    auto rebuildSpreads = [state, spreadsModel]() {
        spreadsModel->clear();
        const ChapterStore::Chapter c = ChapterStore::instance()->chapter(state->chapter);
        if (c.pages.isEmpty()) return;
        const bool rtl = ChapterStore::instance()->rtl(state->chapter);
        auto add = [spreadsModel, rtl](const QString &label, int a, const QString &pa, int b, const QString &pb) {
            // a e pa: a página que vem antes na leitura
            QStandardItem *item = new QStandardItem(label);
            const QStringList paths = rtl ? QStringList{pb, pa} : QStringList{pa, pb};
            const QVariantList nums = rtl ? QVariantList{b, a} : QVariantList{a, b};
            item->setData(paths, ROLE_SPREAD_PATHS);
            item->setData(nums, ROLE_SPREAD_NUMS);
            spreadsModel->appendRow(item);
        };
        // a primeira página fica sozinha, no lado em que a leitura começa
        {
            QStandardItem *item = new QStandardItem(i18n("Pág. 1"));
            item->setData(rtl ? QStringList{c.pages[0], QString()} : QStringList{QString(), c.pages[0]}, ROLE_SPREAD_PATHS);
            item->setData(rtl ? QVariantList{1, 0} : QVariantList{0, 1}, ROLE_SPREAD_NUMS);
            spreadsModel->appendRow(item);
        }
        for (int i = 1; i < c.pages.size(); i += 2) {
            const bool pair = i + 1 < c.pages.size();
            add(pair ? i18n("Págs. %1 e %2", i + 1, i + 2) : i18n("Pág. %1", i + 1),
                i + 1, c.pages[i], i + 2, pair ? c.pages[i + 1] : QString());
        }
    };
    QObject::connect(KisRecentFileIconCache::instance(), &KisRecentFileIconCache::fileIconChanged, pagesModel,
                     [pagesModel, spreadsView](const QUrl &url, const QIcon &icon) {
        bool hit = false;
        for (int i = 0; i < pagesModel->rowCount(); i++) {
            QStandardItem *item = pagesModel->item(i);
            if (urlForPath(item->data(Qt::ToolTipRole).toString()) == url) {
                item->setData(icon, Qt::DecorationRole);
                hit = true;
            }
        }
        if (hit && spreadsView->isVisible()) spreadsView->viewport()->update();
    });

    // --- abas da tela inicial ----------------------------------------------------
    auto continuePath = std::make_shared<QString>();
    auto rebuildTabs = [state, tabsLayout, tabsHost, tabGroup]() {
        // apaga as abas antigas (botões e o "+ Capítulo")
        while (QLayoutItem *it = tabsLayout->takeAt(0)) {
            if (QWidget *w = it->widget()) {
                tabGroup->removeButton(qobject_cast<QAbstractButton*>(w));
                w->deleteLater();
            }
            delete it;
        }
        auto addTab = [tabsLayout, tabsHost, tabGroup, state](const QString &text, const QString &id) {
            QPushButton *chip = new QPushButton(text, tabsHost);
            chip->setProperty("class", QStringLiteral("nanquimChip"));
            chip->setProperty("nanquimChapterId", id);
            chip->setCheckable(true);
            chip->setFocusPolicy(Qt::NoFocus);
            chip->setChecked(id == state->homeChapter);
            tabGroup->addButton(chip);
            tabsLayout->addWidget(chip);
        };
        addTab(i18n("Tudo"), QString());
        bool found = state->homeChapter.isEmpty() || state->homeChapter == LOOSE_ID;
        Q_FOREACH (const ChapterStore::Chapter &c, ChapterStore::instance()->chapters()) {
            int ready = 0;
            Q_FOREACH (const QString &p, c.pages) if (ChapterStore::instance()->info(p).stage == 2) ready++;
            addTab(c.pages.isEmpty() ? c.name : QStringLiteral("%1  %2/%3").arg(c.name).arg(ready).arg(c.pages.size()), c.id);
            if (c.id == state->homeChapter) found = true;
        }
        addTab(i18n("Páginas soltas"), LOOSE_ID);
        QPushButton *newChapter = new QPushButton(i18n("+ Capítulo"), tabsHost);
        newChapter->setObjectName(QStringLiteral("nanquimLink"));
        newChapter->setFocusPolicy(Qt::NoFocus);
        newChapter->setProperty("nanquimNewChapter", true);
        tabsLayout->addWidget(newChapter);
        tabsLayout->addStretch(1);
        if (!found) {   // capítulo da aba foi apagado
            state->homeChapter.clear();
            if (QAbstractButton *first = tabGroup->buttons().value(0)) first->setChecked(true);
        }
        return newChapter;
    };

    auto refreshHome = [=]() {
        s_subtitleCache.clear();
        // Continuar: o desenho aberto ou, sem nenhum aberto, o mais recente
        QStandardItemModel &model = KisRecentDocumentsModelWrapper::instance()->model();
        QString path;
        QString name;
        KisView *view = mw->activeView();
        if (view && view->document()) {
            path = view->document()->localFilePath();
            name = path.isEmpty() ? i18n("página nova") : displayNameFor(path);
        }
        if (!view && model.rowCount() > 0) {
            path = model.index(0, 0).data(Qt::ToolTipRole).toString();
            name = displayNameFor(path);
        }
        if (name.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) name.chop(4);
        *continuePath = path;
        proxy->setContinuePath(path);
        // o cartão grande faz o papel do "Continuar" do cabeçalho
        contGo->setVisible(false);
        {
            const bool has = view || !path.isEmpty();
            continueCard->setProperty("nanquimHas", has);
            if (has) {
                QPixmap page;
                if (view && view->document()) {
                    page = view->document()->generatePreview(QSize(640, 900));
                } else {
                    for (int row = 0; row < model.rowCount(); ++row) {
                        const QModelIndex idx = model.index(row, 0);
                        if (idx.data(Qt::ToolTipRole).toString() == path) {
                            page = trimmedThumb(idx.data(Qt::DecorationRole).value<QIcon>());
                            break;
                        }
                    }
                }
                const ChapterStore::PageInfo info = ChapterStore::instance()->info(path);
                const QString sub = info.chapterId.isEmpty() ? i18n("Página solta")
                                                             : i18n("%1, página %2", info.chapterName, info.index + 1);
                continueCard->setContent(view ? i18n("Voltar ao desenho") : i18n("Continuar de onde parou"),
                                         name, sub, info.chapterId.isEmpty() ? -1 : info.stage, page);
            }
            continueCard->setVisible(has && homeBody->width() >= 900);
        }

        // grade ou tela vazia
        const int total = model.rowCount();
        const int rows = proxy->rowCount();
        if (rows > 0) {
            gridStack->setCurrentWidget(gridWrap);
        } else {
            gridStack->setCurrentWidget(emptyPage);
            footer->setVisible(total == 0);
            if (total == 0) {
                empty->setText(i18n("<b style='color:#eeeae0; font-size:16px'>Nenhuma página ainda</b><br><br>"
                                    "Toque em <b style='color:#6fbfad'>+ Nova página</b> para escolher o formato, "
                                    "ou em <b style='color:#6fbfad'>Abrir</b> para trazer um arquivo do tablet."));
            } else if (!search->text().isEmpty()) {
                empty->setText(i18n("Nenhuma página com \"%1\" no nome.", search->text().toHtmlEscaped()));
            } else if (proxy->stage() >= 0) {
                empty->setText(i18n("Nenhuma página nesta etapa. As etapas são marcadas dentro dos capítulos."));
            } else if (state->homeChapter == LOOSE_ID) {
                empty->setText(i18n("Todas as páginas recentes estão em capítulos."));
            } else {
                empty->setText(i18n("<b style='color:#eeeae0; font-size:16px'>Nenhuma página deste capítulo nos recentes</b><br><br>"
                                    "Toque em <b style='color:#6fbfad'>Abrir capítulo</b> para ver todas, "
                                    "ou em <b style='color:#6fbfad'>+ Página no capítulo</b>."));
            }
        }

        // faixa do capítulo da aba
        const bool selecting = selectMode->isChecked();
        const ChapterStore::Chapter hc = (state->homeChapter.isEmpty() || state->homeChapter == LOOSE_ID)
                ? ChapterStore::Chapter() : ChapterStore::instance()->chapter(state->homeChapter);
        chapterBar->setVisible(!selecting && !hc.id.isEmpty());
        if (!hc.id.isEmpty()) {
            int counts[3] = {0, 0, 0};
            Q_FOREACH (const QString &p, hc.pages) counts[ChapterStore::instance()->status(hc.id, p)]++;
            homeProgress->setCounts(counts[2], counts[1], counts[0]);
        }
        // faixa da seleção
        selectBar->setVisible(selecting);
        const int n = state->selected.size();
        selectInfo->setText(n == 0 ? i18n("Toque nas páginas para marcar")
                                   : (n == 1 ? i18n("1 página marcada") : i18n("%1 páginas marcadas", n)));
        selToChapter->setEnabled(n > 0);
        selRemove->setEnabled(n > 0);
        selJoin->setEnabled(n == 2);
        selectMode->setText(selecting ? i18n("Concluir") : i18n("Selecionar"));
        grid->setProperty("nanquimSelectMode", selecting);
        grid->viewport()->update();
    };
    QObject::connect(KisRecentFileIconCache::instance(), &KisRecentFileIconCache::fileIconChanged, grid,
                     [grid](const QUrl &, const QIcon &) { grid->viewport()->update(); });

    auto refreshing = std::make_shared<bool>(false);
    auto refreshChapter = [=]() {
        if (*refreshing) return;
        *refreshing = true;
        struct Unlock { std::shared_ptr<bool> f; ~Unlock() { *f = false; } } unlock{refreshing};
        const ChapterStore::Chapter c = ChapterStore::instance()->chapter(state->chapter);
        if (c.id.isEmpty()) {   // capítulo apagado
            state->chapter.clear();
            state->addMode = false;
            pages->setCurrentWidget(home);
            return;
        }
        s_pendingChapter = c.id;
        rebuildPages();
        rebuildSpreads();
        int counts[3] = {0, 0, 0};
        Q_FOREACH (const QString &p, c.pages) counts[ChapterStore::instance()->status(c.id, p)]++;
        chTitle->setText(c.name);
        chInfo->setText(c.pages.size() == 1 ? i18n("1 página · %1", i18n(CHAPTER_FORMATS[ChapterStore::instance()->format(c.id)].name))
                                            : i18n("%1 páginas · %2 prontas · %3", c.pages.size(), counts[2],
                                                   i18n(CHAPTER_FORMATS[ChapterStore::instance()->format(c.id)].name)));
        progress->setCounts(counts[2], counts[1], counts[0]);
        progress->setVisible(!c.pages.isEmpty() && !state->addMode);

        const bool marking = stageMode->isChecked();
        const bool ordering = orderMode->isChecked();
        const bool removing = chapterRemove->isChecked();
        const bool adding = state->addMode;
        const bool busy = marking || ordering || removing || adding;
        // webtoon é uma tira só: não tem dupla
        const bool canSpread = chapterAspect() > 0.3;
        const bool spreads = canSpread && viewSpreads->isChecked() && !busy;
        viewGrid->setVisible(canSpread && !busy);
        viewSpreads->setVisible(canSpread && !busy);
        stageMode->setVisible(!spreads && (!busy || marking));
        orderMode->setVisible(!spreads && (!busy || ordering));
        addPages->setVisible(!spreads && (!busy || adding));
        chapterRemove->setVisible(removing);
        chMore->setVisible(!busy);
        chNewPage->setVisible(!busy);
        stageMode->setText(marking ? i18n("Concluir") : i18n("Marcar etapas"));
        orderMode->setText(ordering ? i18n("Concluir") : i18n("Organizar páginas"));
        addPages->setText(adding ? i18n("Concluir") : i18n("Adicionar páginas"));
        addPages->setChecked(adding);
        {
            QSignalBlocker block(mangaSwitch);
            mangaSwitch->setChecked(ChapterStore::instance()->rtl(c.id));
        }
        mangaSwitch->setVisible(spreads);

        pagesView->setModel(adding ? static_cast<QAbstractItemModel*>(proxy) : static_cast<QAbstractItemModel*>(pagesModel));
        pagesView->setProperty("nanquimChapterView", !adding);
        pagesView->setProperty("nanquimAddMode", adding);
        pagesView->setProperty("nanquimOrderMode", ordering);
        pagesView->setProperty("nanquimRemoveMode", removing);
        pagesView->viewport()->update();
        chHint->setVisible(busy);
        chHint->setText(marking ? i18n("Toque numa página para passar de rascunho para arte-final e para pronta")
                        : ordering ? i18n("Toque na seta da esquerda ou da direita para mudar a página de lugar")
                        : adding ? i18n("Toque nos desenhos para pôr neste capítulo")
                        : i18n("Toque nas páginas que quer tirar do capítulo (os arquivos não são apagados)"));
        const int rows = pagesView->model()->rowCount();
        chEmpty->setVisible(rows == 0);
        pagesView->setVisible(rows > 0 && !spreads);
        spreadsView->setVisible(rows > 0 && spreads);
        if (spreads) fitSpreads();
    };

    auto resetChapterModes = [state, stageMode, orderMode, chapterRemove]() {
        state->addMode = false;
        for (QPushButton *b : {stageMode, orderMode, chapterRemove}) {
            QSignalBlocker block(b);
            b->setChecked(false);
        }
    };

    // "Adicionar páginas" mostra todas as páginas recentes, sem os filtros da aba;
    // ao terminar, a tela inicial volta com a aba e a etapa que estavam escolhidas
    auto homeFilters = [state, proxy, stageChips](bool restore) {
        int stage = -1;
        for (int i = 0; i < stageChips.size(); i++) if (stageChips[i]->isChecked()) stage = i;
        proxy->setStage(restore ? stage : -1);
        proxy->setChapter(restore ? state->homeChapter : QString());
    };

    auto openChapter = [=](const QString &id, QWidget *origin) {
        if (state->animating) return;
        state->chapter = id;
        resetChapterModes();
        refreshChapter();
        state->animating = true;
        runChapterTransition(pages, home, chapterPage, origin, spreadsView->isHidden() ? pagesView : spreadsView, true);
        QTimer::singleShot(450, gallery, [state]() { state->animating = false; });
    };
    auto closeChapter = [=]() {
        if (state->animating || pages->currentWidget() != chapterPage) return;
        if (state->addMode) homeFilters(true);
        resetChapterModes();
        refreshChapter();
        refreshHome();
        state->animating = true;
        runChapterTransition(pages, home, chapterPage, chapterOpen, spreadsView->isHidden() ? pagesView : spreadsView, false);
        state->chapter.clear();
        s_pendingChapter.clear();
        QTimer::singleShot(370, gallery, [state]() { state->animating = false; });
    };

    // abas: a lista é refeita quando os capítulos mudam
    std::shared_ptr<std::function<void()>> wireTabs = std::make_shared<std::function<void()>>();
    *wireTabs = [=]() {
        QPushButton *newChapter = rebuildTabs();
        QObject::connect(newChapter, &QPushButton::clicked, mw, [mw, state, proxy, galleryGuard, wireTabs, refreshHome]() {
            showChapterSheet(mw, QString(), [state, proxy, galleryGuard, wireTabs, refreshHome](const QString &newId) {
                if (!galleryGuard || newId.isEmpty()) return;
                // espera a lista de capítulos se refazer e abre a aba nova
                QTimer::singleShot(30, galleryGuard, [state, proxy, wireTabs, refreshHome, newId]() {
                    state->homeChapter = newId;
                    proxy->setChapter(newId);
                    (*wireTabs)();
                    refreshHome();
                });
            });
        });
    };
    QObject::connect(tabGroup, QOverload<QAbstractButton*>::of(&QButtonGroup::buttonClicked), mw,
                     [state, proxy, refreshHome, grid](QAbstractButton *b) {
        const QString id = b->property("nanquimChapterId").toString();
        if (id == state->homeChapter) return;
        state->homeChapter = id;
        proxy->setChapter(id);
        grid->scrollToTop();
        refreshHome();
    });
    for (int i = 0; i < stageChips.size(); i++) {
        QPushButton *chip = stageChips[i];
        QObject::connect(chip, &QPushButton::clicked, mw, [stageChips, i, proxy, refreshHome](bool on) {
            for (int j = 0; j < stageChips.size(); j++) {
                if (j != i) { QSignalBlocker block(stageChips[j]); stageChips[j]->setChecked(false); }
            }
            proxy->setStage(on ? i : -1);
            refreshHome();
        });
    }
    QObject::connect(chapterOpen, &QPushButton::clicked, mw, [state, openChapter, chapterOpen]() {
        if (!state->homeChapter.isEmpty() && state->homeChapter != LOOSE_ID) openChapter(state->homeChapter, chapterOpen);
    });
    QObject::connect(chapterAdd, &QPushButton::clicked, mw, [state]() {
        if (state->homeChapter.isEmpty() || state->homeChapter == LOOSE_ID) return;
        s_pendingChapter = state->homeChapter;
        createPage(CHAPTER_FORMATS[ChapterStore::instance()->format(state->homeChapter)]);
    });
    QObject::connect(newPage, &QPushButton::clicked, mw, [mw, state]() {
        // a janela de formatos já vem com o capítulo da aba escolhido
        s_pendingChapter = (state->homeChapter == LOOSE_ID) ? QString() : state->homeChapter;
        showNewPage(mw);
    });

    // seleção
    QObject::connect(selectMode, &QPushButton::toggled, mw, [state, proxy, refreshHome](bool) {
        state->selected.clear();
        proxy->setSelection(state->selected);
        refreshHome();
    });
    QObject::connect(selRemove, &QPushButton::clicked, mw, [mw, state, selectMode]() {
        const int n = state->selected.size();
        Q_FOREACH (const QString &p, state->selected) mw->removeRecentFile(p);   // os arquivos continuam no tablet
        selectMode->setChecked(false);
        showToast(mw, n == 1 ? i18n("1 página saiu da lista; o arquivo continua no tablet")
                             : i18n("%1 páginas saíram da lista; os arquivos continuam no tablet", n));
    });
    QObject::connect(selJoin, &QPushButton::clicked, mw, [mw, state, selectMode]() {
        showJoinVersionsSheet(mw, state->selected.values(), [selectMode]() { selectMode->setChecked(false); });
    });
    QMenu *toChapterMenu = new QMenu(selToChapter);
    QObject::connect(selToChapter, &QPushButton::clicked, mw, [mw, state, selectMode, selToChapter, toChapterMenu, galleryGuard]() {
        toChapterMenu->clear();
        const QStringList paths = state->selected.values();
        auto putIn = [mw, paths, selectMode](const QString &id) {
            int added = 0;
            Q_FOREACH (const QString &p, paths) if (ChapterStore::instance()->addPage(id, p)) added++;
            selectMode->setChecked(false);
            showToast(mw, added == 1 ? i18n("1 página foi para %1", ChapterStore::instance()->chapter(id).name)
                                     : i18n("%1 páginas foram para %2", added, ChapterStore::instance()->chapter(id).name));
        };
        Q_FOREACH (const ChapterStore::Chapter &c, ChapterStore::instance()->chapters()) {
            const QString id = c.id;
            QObject::connect(toChapterMenu->addAction(c.name), &QAction::triggered, mw, [putIn, id]() { putIn(id); });
        }
        toChapterMenu->addSeparator();
        QObject::connect(toChapterMenu->addAction(i18n("Novo capítulo…")), &QAction::triggered, mw, [mw, putIn, galleryGuard]() {
            showChapterSheet(mw, QString(), [putIn, galleryGuard](const QString &newId) {
                if (!galleryGuard || newId.isEmpty()) return;
                QTimer::singleShot(30, galleryGuard, [putIn, newId]() { putIn(newId); });
            });
        });
        toChapterMenu->popup(selToChapter->mapToGlobal(QPoint(selToChapter->width() - toChapterMenu->sizeHint().width(),
                                                              selToChapter->height() + 6)));
    });

    QObject::connect(grid, &QListView::clicked, mw, [mw, grid, state, proxy, selectMode, refreshHome](const QModelIndex &index) {
        const QString path = index.data(Qt::ToolTipRole).toString();
        if (path.isEmpty()) return;
        if (selectMode->isChecked()) {
            if (state->selected.contains(path)) state->selected.remove(path);
            else state->selected.insert(path);
            proxy->setSelection(state->selected);
            refreshHome();
            return;
        }
        // a página aberta agora: só volta para ela
        if (KisView *view = mw->activeView()) {
            if (view->document() && view->document()->localFilePath() == path) {
                mw->showWelcomeScreen(false);
                return;
            }
        }
        s_pendingChapter.clear();
        {
            const QIcon deco = index.data(Qt::DecorationRole).value<QIcon>();
            const QRect paperArea = PageTileDelegate::paperRect(grid->visualRect(index), deco);
            QPixmap shot = trimmedThumb(deco);
            if (shot.isNull()) shot = cachedPaper(deco, paperArea.size(), 4);
            setOpenOrigin(grid->viewport(), paperArea, shot);
        }
        openPageWithFeedback(mw, path);
    });
    auto continueNow = [mw, continuePath, continueCard]() {
        if (mw->activeView()) {   // desenho aberto: só volta para ele
            mw->showWelcomeScreen(false);
            return;
        }
        if (continuePath->isEmpty()) return;
        s_pendingChapter.clear();
        setOpenOrigin(continueCard, continueCard->paperRect(), continueCard->page());
        openPageWithFeedback(mw, *continuePath);
    };
    QObject::connect(contGo, &QPushButton::clicked, mw, continueNow);
    QObject::connect(continueCard, &QAbstractButton::clicked, mw, continueNow);

    // voltar do Android: sai da seleção, limpa a busca, volta para a aba Tudo
    qApp->installEventFilter(new BackKeyFilter(gallery, [galleryGuard, pages, home, selectMode, search, state, proxy, tabGroup, refreshHome]() {
        if (!galleryGuard || !galleryGuard->isVisible() || pages->currentWidget() != home) return false;
        if (QApplication::activeModalWidget()) return false;
        if (selectMode->isChecked()) { selectMode->setChecked(false); return true; }
        if (!search->text().isEmpty()) { search->clear(); return true; }
        if (!state->homeChapter.isEmpty()) {
            state->homeChapter.clear();
            proxy->setChapter(QString());
            if (QAbstractButton *first = tabGroup->buttons().value(0)) first->setChecked(true);
            refreshHome();
            return true;
        }
        return false;
    }));

    // --- ações do capítulo aberto ------------------------------------------------
    QObject::connect(chBack, &QPushButton::clicked, mw, [closeChapter]() { closeChapter(); });
    qApp->installEventFilter(new BackKeyFilter(gallery, [galleryGuard, pages, chapterPage, closeChapter]() {
        if (!galleryGuard || !galleryGuard->isVisible() || pages->currentWidget() != chapterPage) return false;
        if (QApplication::activeModalWidget()) return false;
        closeChapter();
        return true;
    }));
    QObject::connect(viewGroup, QOverload<QAbstractButton*>::of(&QButtonGroup::buttonClicked), mw,
                     [refreshChapter](QAbstractButton *) { refreshChapter(); });
    QObject::connect(mangaSwitch, &QPushButton::toggled, mw, [state](bool on) {
        if (!state->chapter.isEmpty()) ChapterStore::instance()->setRtl(state->chapter, on);
    });
    QObject::connect(stageMode, &QPushButton::toggled, mw, [refreshChapter](bool) { refreshChapter(); });
    QObject::connect(orderMode, &QPushButton::toggled, mw, [refreshChapter](bool) { refreshChapter(); });
    QObject::connect(chapterRemove, &QPushButton::toggled, mw, [refreshChapter](bool) { refreshChapter(); });
    QObject::connect(addPages, &QPushButton::clicked, mw, [state, refreshChapter, homeFilters]() {
        state->addMode = !state->addMode;
        homeFilters(!state->addMode);
        refreshChapter();
    });
    QObject::connect(chNewPage, &QPushButton::clicked, mw, [state]() {
        if (state->chapter.isEmpty()) return;
        s_pendingChapter = state->chapter;
        createPage(CHAPTER_FORMATS[ChapterStore::instance()->format(state->chapter)]);
    });

    QMenu *chMenu = new QMenu(chMore);
    chMenu->setStyleSheet(toChapterMenu->styleSheet());
    QAction *renameAction = chMenu->addAction(i18n("Renomear e formato…"));
    QAction *otherFormat = chMenu->addAction(i18n("Nova página em outro formato…"));
    chMenu->addSeparator();
    QAction *takeOut = chMenu->addAction(i18n("Tirar páginas do capítulo"));
    QAction *deleteAction = chMenu->addAction(i18n("Excluir capítulo"));
    QObject::connect(chMore, &QPushButton::clicked, mw, [chMore, chMenu]() {
        chMenu->popup(chMore->mapToGlobal(QPoint(chMore->width() - chMenu->sizeHint().width(), chMore->height() + 6)));
    });
    QObject::connect(renameAction, &QAction::triggered, mw, [mw, state]() {
        if (!state->chapter.isEmpty()) showChapterSheet(mw, state->chapter, [](const QString &) {});
    });
    QObject::connect(otherFormat, &QAction::triggered, mw, [mw, state]() {
        s_pendingChapter = state->chapter;
        showNewPage(mw);
    });
    QObject::connect(takeOut, &QAction::triggered, mw, [chapterRemove, viewGrid, refreshChapter]() {
        viewGrid->setChecked(true);
        chapterRemove->setChecked(true);
        refreshChapter();
    });
    QObject::connect(deleteAction, &QAction::triggered, mw, [mw, state, closeChapter]() {
        const ChapterStore::Chapter c = ChapterStore::instance()->chapter(state->chapter);
        if (QMessageBox::question(mw, i18n("Excluir capítulo"),
                                  i18n("Excluir o capítulo \"%1\"? Os desenhos continuam salvos no tablet e nos recentes.", c.name))
                == QMessageBox::Yes) {
            closeChapter();
            ChapterStore::instance()->remove(c.id);
        }
    });

    // lembra onde o dedo tocou, para saber qual seta (ou qual lado da dupla) foi tocado
    class PressSpy : public QObject {
    public:
        using QObject::QObject;
        bool eventFilter(QObject *obj, QEvent *e) override {
            if (e->type() == QEvent::MouseButtonRelease || e->type() == QEvent::MouseButtonPress) {
                obj->setProperty("nanquimLastPos", static_cast<QMouseEvent*>(e)->pos());
            }
            return false;
        }
    };
    pagesView->viewport()->installEventFilter(new PressSpy(pagesView));
    spreadsView->viewport()->installEventFilter(new PressSpy(spreadsView));

    QObject::connect(pagesView, &QListView::clicked, mw, [mw, state, stageMode, orderMode, chapterRemove, pagesView](const QModelIndex &index) {
        const QString path = index.data(Qt::ToolTipRole).toString();
        if (path.isEmpty() || state->chapter.isEmpty()) return;
        if (state->addMode) {
            ChapterStore::instance()->addPage(state->chapter, path);
            return;
        }
        if (stageMode->isChecked()) {
            const int s = ChapterStore::instance()->status(state->chapter, path);
            ChapterStore::instance()->setStatus(state->chapter, path, (s + 1) % 3);
            return;
        }
        if (orderMode->isChecked()) {
            const QPoint p = pagesView->viewport()->property("nanquimLastPos").toPoint();
            const QRect r = pagesView->visualRect(index);
            if (p.x() < r.center().x() - r.width() / 6) ChapterStore::instance()->movePage(state->chapter, path, -1);
            else if (p.x() > r.center().x() + r.width() / 6) ChapterStore::instance()->movePage(state->chapter, path, +1);
            return;
        }
        if (chapterRemove->isChecked()) {
            ChapterStore::instance()->removePage(state->chapter, path);
            return;
        }
        s_pendingChapter = state->chapter;
        setOpenOrigin(pagesView->viewport(), RecentDelegate::paperBox(pagesView->visualRect(index)),
                      trimmedThumb(index.data(Qt::DecorationRole).value<QIcon>()));
        openPageWithFeedback(mw, path);
    });
    QObject::connect(spreadsView, &QListView::clicked, mw, [mw, state, spreadsView](const QModelIndex &index) {
        const QStringList paths = index.data(ROLE_SPREAD_PATHS).toStringList();
        const QPoint p = spreadsView->viewport()->property("nanquimLastPos").toPoint();
        const int side = SpreadDelegate::sideAt(spreadsView->visualRect(index), p);
        const QString path = paths.value(side);
        if (path.isEmpty() || state->chapter.isEmpty()) return;
        s_pendingChapter = state->chapter;
        openPageWithFeedback(mw, path);
    });

    // --- avisos de mudança -------------------------------------------------------
    ChapterStore::instance()->listeners << [refreshHome, refreshChapter, pages, chapterPage, proxy, galleryGuard, wireTabs]() {
        if (!galleryGuard) return;
        QTimer::singleShot(0, galleryGuard, [refreshHome, refreshChapter, pages, chapterPage, proxy, wireTabs]() {
            (*wireTabs)();
            proxy->refilter();   // capítulo e etapa das páginas mudam
            refreshHome();
            if (pages->currentWidget() == chapterPage) refreshChapter();
        });
    };
    // várias mudanças seguidas (as miniaturas chegam uma a uma) viram uma só
    // atualização da galeria, em vez de remontar tudo a cada miniatura
    auto refreshPending = std::make_shared<bool>(false);
    auto later = [refreshHome, refreshChapter, pages, chapterPage, state, galleryGuard, refreshPending]() {
        if (!galleryGuard || *refreshPending) return;
        *refreshPending = true;
        QTimer::singleShot(120, galleryGuard, [refreshHome, refreshChapter, pages, chapterPage, state, refreshPending]() {
            *refreshPending = false;
            refreshHome();
            if (pages->currentWidget() == chapterPage && state->addMode) refreshChapter();
        });
    };
    QObject::connect(proxy, &QAbstractItemModel::rowsInserted, gallery, later);
    QObject::connect(proxy, &QAbstractItemModel::rowsRemoved, gallery, later);
    QObject::connect(proxy, &QAbstractItemModel::modelReset, gallery, later);
    QObject::connect(proxy, &QAbstractItemModel::layoutChanged, gallery, later);
    QObject::connect(proxy, &QAbstractItemModel::dataChanged, gallery,
                     [later](const QModelIndex &, const QModelIndex &, const QVector<int> &roles) {
        if (roles.isEmpty() || roles.contains(Qt::DecorationRole)) later();
    });
    QObject::connect(KisPart::instance(), &KisPart::sigViewAdded, gallery, [later](KisView *) { later(); });
    QObject::connect(KisPart::instance(), &KisPart::sigViewRemoved, gallery, [later](KisView *) { later(); });
    (*wireTabs)();
    refreshHome();
    return gallery;
}

// troca a tela inicial do Krita pela galeria, no mesmo lugar da pilha
void installGallery(KisMainWindow *mw)
{
    QStackedWidget *stack = qobject_cast<QStackedWidget*>(mw->centralWidget());
    if (!stack || stack->count() < 2) {
        KisUsageLogger::log(QStringLiteral("[Nanquim] pilha de telas não encontrada; tela inicial do Krita mantida"));
        return;
    }
    const bool wasCurrent = stack->currentIndex() == 0;
    QWidget *old = stack->widget(0);
    QWidget *gallery = buildGallery(mw);
    stack->removeWidget(old);
    old->hide();
    stack->insertWidget(0, gallery);
    if (wasCurrent) {
        stack->setCurrentIndex(0);
    }
}
