/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Pairar da S Pen (refeito na build 60.5). Antes o destaque só valia em algumas
// barras, aparecia sem transição (re-polish do estilo a cada troca) e podia
// ficar preso: no Android o Qt nem sempre entrega TabletLeaveProximity quando a
// caneta se afasta. Agora:
//  - um "halo" leve desenhado por cima do botão aparece e some com fade;
//  - o ícone cresce 12% com animação (e afunda 12% no toque);
//  - vale para qualquer botão do Nanquim, inclusive pop-ups e a tela inicial;
//  - sem evento de pairar por 800 ms, o destaque some sozinho.
// ---------------------------------------------------------------------------
static bool isCoralHoverTarget(const QWidget *w)
{
    if (!w) return false;
    const QString name = w->objectName();
    if (name == QLatin1String("nanquimFocusEraser") || name == QLatin1String("nanquimSpringEraser")) return true;
    const QString tip = w->toolTip();
    return tip.contains(QLatin1String("Borracha"), Qt::CaseInsensitive)
           || tip.contains(QLatin1String("Excluir"), Qt::CaseInsensitive)
           || tip.contains(QLatin1String("Remover"), Qt::CaseInsensitive);
}

class HoverHalo : public QWidget
{
public:
    explicit HoverHalo(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        m_anim = new QVariantAnimation(this);
        nqTrackAnimation(m_anim, QStringLiteral("Halo da caneta"));
        m_anim->setEasingCurve(uiEaseOut());
        QObject::connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_level = v.toReal();
            update();
        });
        QObject::connect(m_anim, &QVariantAnimation::finished, this, [this]() { if (m_level <= 0.0) hide(); });

        m_slide = new QVariantAnimation(this);
        nqTrackAnimation(m_slide, QStringLiteral("Halo da caneta deslizando"));
        m_slide->setDuration(NanquimTheme::Ui::MotionFast);
        m_slide->setStartValue(0.0);
        m_slide->setEndValue(1.0);
        m_slide->setEasingCurve(uiEaseOut());
        QObject::connect(m_slide, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            const qreal t = v.toReal();
            const int x = qRound(m_fromRect.x() + (m_toRect.x() - m_fromRect.x()) * t);
            const int y = qRound(m_fromRect.y() + (m_toRect.y() - m_fromRect.y()) * t);
            const int w = qRound(m_fromRect.width() + (m_toRect.width() - m_fromRect.width()) * t);
            const int h = qRound(m_fromRect.height() + (m_toRect.height() - m_fromRect.height()) * t);
            setGeometry(x, y, qMax(4, w), qMax(4, h));
            update();
        });
        hide();
    }
    static QRect targetRectInParent(QWidget *target, QWidget *parent, qreal *radiusOut = nullptr)
    {
        QRect r(target->mapTo(parent, QPoint(0, 0)), target->size());
        qreal rad = qMin<qreal>(13.0, r.height() / 2.0);
        if (target->objectName() == QLatin1String("nanquimContinueCard")) {
            r.adjust(0, 0, 0, -24);
            rad = 24.0;
        }
        if (radiusOut) *radiusOut = rad;
        return r;
    }
    void showOnRect(const QRect &r, qreal radius, bool coral)
    {
        if (!parentWidget() || r.isEmpty()) return;
        m_radius = radius;
        m_coral = coral;
        const bool wasVisible = isVisible() && m_level > 0.15;
        if (wasVisible && geometry().isValid() && geometry() != r) {
            // deslize magnético entre botões ou cartões vizinhos sem piscar
            m_fromRect = geometry();
            m_toRect = r;
            m_slide->stop();
            m_slide->start();
        } else {
            m_slide->stop();
            m_fromRect = r;
            m_toRect = r;
            setGeometry(r);
        }
        show();
        raise();
        fadeTo(1.0, 115);
    }
    void showOn(QWidget *target)
    {
        if (!target || !parentWidget()) return;
        qreal rad = 13.0;
        const QRect r = targetRectInParent(target, parentWidget(), &rad);
        showOnRect(r, rad, isCoralHoverTarget(target));
    }
    void followRect(const QRect &r)
    {
        if (!isVisible() || !parentWidget() || r.isEmpty()) return;
        if (m_slide->state() == QAbstractAnimation::Running) return;
        if (r != geometry()) {
            m_toRect = r;
            setGeometry(r);
        }
    }
    void follow(QWidget *target)
    {
        if (!isVisible() || !target || !parentWidget()) return;
        followRect(targetRectInParent(target, parentWidget()));
    }
    void fadeOut() { if (isVisible()) fadeTo(0.0, 140); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QRectF box = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
        // superfície lisa sem degradê entre matizes (CORES.md): verdete claro ou coral
        const QColor accent = m_coral ? Cor::CORAL : NanquimTheme::palette().accentLight;
        g.setBrush(QColor(accent.red(), accent.green(), accent.blue(), qRound(36 * m_level)));
        g.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(), qRound(165 * m_level)), 1.2));
        g.drawRoundedRect(box, m_radius, m_radius);
    }
private:
    void fadeTo(qreal to, int ms)
    {
        m_anim->stop();
        m_anim->setStartValue(m_level);
        m_anim->setEndValue(to);
        m_anim->setDuration(ms);
        m_anim->start();
    }
    QVariantAnimation *m_anim = nullptr;
    QVariantAnimation *m_slide = nullptr;
    QRect m_fromRect;
    QRect m_toRect;
    qreal m_level = 0.0;
    qreal m_radius = 12.0;
    bool m_coral = false;
};

// pílula flutuante animada ao pairar a S Pen (substitui o QToolTip estático)
class HoverPill : public QWidget
{
public:
    explicit HoverPill(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        m_anim = new QVariantAnimation(this);
        nqTrackAnimation(m_anim, QStringLiteral("Rótulo ao passar a caneta"));
        QObject::connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_t = v.toReal();
            const int dx = qRound((1.0 - m_t) * m_slideX);
            const int dy = qRound((1.0 - m_t) * m_slideY);
            move(m_targetPos + QPoint(dx, dy));
            update();
        });
        QObject::connect(m_anim, &QVariantAnimation::finished, this, [this]() {
            if (m_t <= 0.0) hide();
        });
        hide();
    }
    void showAtRect(const QRect &r, const QString &text, const QColor &dotColor, bool onLeftRail, bool onRightRail, bool instant = false)
    {
        if (!parentWidget() || r.isEmpty() || text.isEmpty()) return;
        m_text = text;
        m_dot = dotColor.isValid() ? dotColor : NanquimTheme::palette().accentLight;
        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(QFont::DemiBold);
        setFont(f);
        const int w = qMin(parentWidget()->width() - 24, QFontMetrics(f).horizontalAdvance(m_text) + 28);
        const int h = 28;
        resize(w, h);

        const QRect bounds = parentWidget()->rect().adjusted(8, 8, -8, -8);
        int x = r.center().x() - w / 2;
        int y = r.bottom() + 8;
        m_slideX = 0;
        m_slideY = -6;
        if (onLeftRail) {
            x = r.right() + 10;
            y = r.center().y() - h / 2;
            m_slideX = -8;
            m_slideY = 0;
        } else if (onRightRail) {
            x = r.left() - 10 - w;
            y = r.center().y() - h / 2;
            m_slideX = 8;
            m_slideY = 0;
        } else if (y + h > bounds.bottom()) {
            y = r.top() - 8 - h;
            m_slideY = 6;
        }
        x = qBound(bounds.left(), x, qMax(bounds.left(), bounds.right() - w + 1));
        y = qBound(bounds.top(), y, qMax(bounds.top(), bounds.bottom() - h + 1));
        m_targetPos = QPoint(x, y);

        m_anim->stop();
        if (instant || reducedMotionEnabled()) {
            m_t = 1.0;
            move(m_targetPos);
            show();
            raise();
            update();
            return;
        }
        m_t = 0.0;
        move(m_targetPos + QPoint(m_slideX, m_slideY));
        show();
        raise();
        m_anim->setDuration(NanquimTheme::Ui::MotionFast);
        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        m_anim->setEasingCurve(uiEaseOut());
        m_anim->start();
    }
    void showFor(QWidget *target, const QString &text, bool onLeftRail, bool onRightRail, bool instant = false)
    {
        if (!target || !parentWidget() || text.isEmpty()) return;
        const QRect r = HoverHalo::targetRectInParent(target, parentWidget());
        const QColor dot = isCoralHoverTarget(target) ? Cor::CORAL : NanquimTheme::palette().accentLight;
        showAtRect(r, text, dot, onLeftRail, onRightRail, instant);
    }
    void fadeOut()
    {
        if (!isVisible()) return;
        m_anim->stop();
        m_anim->setDuration(NanquimTheme::Ui::MotionFast);
        m_anim->setStartValue(m_t);
        m_anim->setEndValue(0.0);
        m_anim->setEasingCurve(uiEaseOut());
        m_anim->start();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setOpacity(qBound(0.0, m_t, 1.0));
        const QRectF box = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
        const NanquimTheme::Palette &pal = NanquimTheme::palette();
        QColor bg(pal.surface);
        bg.setAlpha(245);
        QColor bd(pal.border3);
        bd.setAlpha(235);
        g.setBrush(bg);
        g.setPen(QPen(bd, 1.0));
        g.drawRoundedRect(box, 14.0, 14.0);

        g.setPen(Qt::NoPen);
        g.setBrush(m_dot);
        g.drawEllipse(QPointF(box.left() + 10.0, box.center().y()), 3.0, 3.0);

        g.setPen(NanquimTheme::palette().text);
        g.setFont(font());
        const QRectF tr = box.adjusted(18.0, 0.0, -8.0, 0.0);
        g.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft,
                   QFontMetrics(font()).elidedText(m_text, Qt::ElideRight, qRound(tr.width())));
    }
private:
    QVariantAnimation *m_anim = nullptr;
    QString m_text;
    QColor m_dot = NanquimTheme::palette().accentLight;
    QPoint m_targetPos;
    qreal m_t = 0.0;
    int m_slideX = 0;
    int m_slideY = 0;
};

// anima o tamanho do ícone de um botão sem mexer no tamanho do botão
void animateIconScale(QToolButton *b, qreal factor, int ms, const QEasingCurve &curve)
{
    if (!b || b->icon().isNull()) return;
    if (!b->property("nanquimIconBase").isValid()) {
        if (qFuzzyCompare(factor, 1.0)) return;
        b->setProperty("nanquimIconBase", b->iconSize());
        b->setProperty("nanquimIconScale", 1.0);
        if (b->minimumSize() != b->maximumSize()) {
            b->setProperty("nanquimHoverMin", b->minimumSize());
            b->setProperty("nanquimHoverMax", b->maximumSize());
            b->setFixedSize(b->size());
            b->setProperty("nanquimHoverFixed", true);
        }
    }
    QVariantAnimation *a = b->findChild<QVariantAnimation*>(QStringLiteral("nanquimIconAnim"), Qt::FindDirectChildrenOnly);
    if (!a) {
        a = new QVariantAnimation(b);
        nqTrackAnimation(a, QStringLiteral("Ícone crescendo ao tocar"));
        a->setObjectName(QStringLiteral("nanquimIconAnim"));
        QPointer<QToolButton> guard(b);
        QObject::connect(a, &QVariantAnimation::valueChanged, b, [guard](const QVariant &v) {
            if (!guard) return;
            const QSize base = guard->property("nanquimIconBase").toSize();
            if (!base.isValid()) return;
            const qreal f = v.toReal();
            guard->setProperty("nanquimIconScale", f);
            guard->setIconSize(QSize(qRound(base.width() * f), qRound(base.height() * f)));
        });
        QObject::connect(a, &QVariantAnimation::finished, b, [guard]() {
            if (!guard || !qFuzzyCompare(guard->property("nanquimIconScale").toReal(), 1.0)) return;
            const QSize base = guard->property("nanquimIconBase").toSize();
            if (base.isValid()) guard->setIconSize(base);
            if (guard->property("nanquimHoverFixed").toBool()) {
                guard->setMinimumSize(guard->property("nanquimHoverMin").toSize());
                guard->setMaximumSize(guard->property("nanquimHoverMax").toSize());
                guard->setProperty("nanquimHoverFixed", false);
            }
            guard->setProperty("nanquimIconBase", QVariant());
        });
    }
    a->stop();
    a->setStartValue(b->property("nanquimIconScale").toReal());
    a->setEndValue(factor);
    a->setDuration(ms);
    a->setEasingCurve(curve);
    a->start();
}

// onda luminosa curta (mantida para uso pontual, com cor do tema)
class TouchRipple : public QWidget
{
public:
    explicit TouchRipple(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        m_anim = new QVariantAnimation(this);
        nqTrackAnimation(m_anim, QStringLiteral("Onda do toque"));
        m_anim->setDuration(NanquimTheme::Ui::MotionFast);
        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        m_anim->setEasingCurve(uiEaseOut());
        QObject::connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_t = v.toReal();
            update();
        });
        QObject::connect(m_anim, &QVariantAnimation::finished, this, &QWidget::hide);
        hide();
    }
    void burstOn(QWidget *target)
    {
        if (!target || !parentWidget()) return;
        const QRect r(target->mapTo(parentWidget(), QPoint(0, 0)), target->size());
        setGeometry(r.adjusted(-6, -6, 6, 6));
        m_coral = isCoralHoverTarget(target);
        m_t = 0.0;
        show();
        raise();
        m_anim->stop();
        m_anim->start();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QPointF c(width() * 0.5, height() * 0.5);
        const qreal maxR = qMin(width(), height()) * 0.48;
        const qreal rad = maxR * (0.45 + 0.55 * m_t);
        const int alpha = qRound((1.0 - m_t) * 140.0);
        QColor col = m_coral ? QColor(0xff, 0x6b, 0x8b) : NanquimTheme::palette().accentLight;
        col.setAlpha(alpha);
        g.setBrush(Qt::NoBrush);
        g.setPen(QPen(col, 2.0 * (1.0 - m_t * 0.4)));
        g.drawEllipse(c, rad, rad);
    }
private:
    QVariantAnimation *m_anim = nullptr;
    qreal m_t = 0.0;
    bool m_coral = false;
};

class PenHover : public QObject
{
public:
    explicit PenHover(KisMainWindow *mw) : QObject(mw), m_mw(mw)
    {
        m_tip.setSingleShot(true);
        m_tip.setInterval(260);
        m_tipCool.setSingleShot(true);
        m_tipCool.setInterval(550);
        QObject::connect(&m_tipCool, &QTimer::timeout, this, [this]() { m_tipWarm = false; });
        QObject::connect(&m_tip, &QTimer::timeout, this, [this]() {
            const bool instant = m_tipWarm;
            m_tipWarm = true;
            m_tipCool.stop();
            if (m_button && !m_button->toolTip().isEmpty()) {
                QWidget *win = m_button->window();
                if (!win) return;
                if (!m_pill || m_pill->parentWidget() != win) {
                    if (m_pill) m_pill->deleteLater();
                    m_pill = new HoverPill(win);
                }
                bool onRail = false;
                if (m_mw) {
                    for (const char *id : {"nanquimTools", "nanquimFocusBar", "nanquimStudioRail"}) {
                        QWidget *w = m_mw->findChild<QWidget*>(QLatin1String(id));
                        if (w && w->isAncestorOf(m_button)) {
                            onRail = true;
                            break;
                        }
                    }
                }
                const bool onLeftRail = onRail && !railOnRight();
                const bool onRightRail = onRail && railOnRight();
                m_pill->showFor(m_button, m_button->toolTip(), onLeftRail, onRightRail, instant);
                return;
            }
            if (m_cardList && m_cardRow >= 0 && m_cardList->model()) {
                const QModelIndex idx = m_cardList->model()->index(m_cardRow, 0);
                if (!idx.isValid()) return;
                QWidget *win = m_cardList->window();
                if (!win) return;
                const QRect cardRect = cardRectInWindow(m_cardList, idx, win);
                if (cardRect.isEmpty()) return;
                QString name = idx.data(Qt::DisplayRole).toString();
                if (name.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) name.chop(4);
                if (name.isEmpty()) return;
                const QVariant st = idx.data(Qt::UserRole + 60);
                QColor dot = NanquimTheme::palette().accentLight;
                QString text = name;
                if (st.isValid()) {
                    const int s = st.toInt();
                    dot = s == 2 ? Cor::VERDE : s == 1 ? NanquimTheme::palette().accentLight : Cor::AMBAR;
                    const QString stLabel = s == 2 ? i18n("Pronta") : s == 1 ? i18n("Arte-final") : i18n("Rascunho");
                    text = QStringLiteral("%1 · %2").arg(name, stLabel);
                }
                if (!m_pill || m_pill->parentWidget() != win) {
                    if (m_pill) m_pill->deleteLater();
                    m_pill = new HoverPill(win);
                }
                m_pill->showAtRect(cardRect, text, dot, false, false, instant);
            }
        });
        // caneta afastada sem aviso do sistema: some sozinho
        m_idle.setSingleShot(true);
        m_idle.setInterval(800);
        QObject::connect(&m_idle, &QTimer::timeout, this, [this]() { clear(); });
    }
protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        const QEvent::Type t = e->type();
        // toque sutil (0.94 -> 1.0 em 120ms ease-out, sem bounce e sem ripple diário)
        if (t == QEvent::TabletPress || t == QEvent::MouseButtonPress || t == QEvent::TouchBegin) {
            clear();
            if (!reducedMotionEnabled()) {
                if (QToolButton *b = buttonAt(pressPos(e))) {
                    if (iconGrows(b) && b != m_pressed) {
                        m_pressed = b;
                        animateIconScale(b, 0.94, NanquimTheme::Ui::MotionPress, uiEaseOut());
                    }
                }
            }
            return false;
        }
        if (t == QEvent::TabletRelease || t == QEvent::MouseButtonRelease || t == QEvent::TouchEnd
                || t == QEvent::TouchCancel) {
            if (m_pressed) animateIconScale(m_pressed, 1.0, NanquimTheme::Ui::MotionFast, uiEaseOut());
            m_pressed = nullptr;
            return false;
        }
        if (t == QEvent::TabletLeaveProximity || t == QEvent::ApplicationStateChange
                || t == QEvent::ApplicationDeactivate) {
            clear();
            return false;
        }
        QPoint global;
        if (t == QEvent::TabletMove) {
            QTabletEvent *te = static_cast<QTabletEvent*>(e);
            if (te->buttons() != Qt::NoButton || te->pressure() > 0) return false;
            global = te->globalPos();
        } else if (t == QEvent::MouseMove) {
            QMouseEvent *me = static_cast<QMouseEvent*>(e);
            if (me->buttons() != Qt::NoButton) return false;
            global = me->globalPos();
        } else {
            return false;
        }
        if (global == m_last) return false;
        m_last = global;
        if (m_hoverThrottle.isValid() && m_hoverThrottle.elapsed() < 16) return false;
        m_hoverThrottle.restart();
        m_idle.start();
        track(global);
        return false;
    }
private:
    static QPoint pressPos(QEvent *e)
    {
        switch (e->type()) {
        case QEvent::TabletPress: return static_cast<QTabletEvent*>(e)->globalPos();
        case QEvent::MouseButtonPress: return static_cast<QMouseEvent*>(e)->globalPos();
        case QEvent::TouchBegin: {
            const auto pts = static_cast<QTouchEvent*>(e)->touchPoints();
            return pts.isEmpty() ? QPoint(-1, -1) : pts.first().screenPos().toPoint();
        }
        default: return QPoint(-1, -1);
        }
    }

    // o widget pertence ao Nanquim (janela principal ou pop-up aberto a partir dela)
    bool ours(QWidget *w) const
    {
        for (QWidget *p = w; p; p = p->parentWidget()) {
            if (p == m_mw) return true;
        }
        return false;
    }

    static QRect cardRectInWindow(QListView *list, const QModelIndex &idx, QWidget *win)
    {
        if (!list || !idx.isValid() || !win) return QRect();
        QWidget *vp = list->viewport();
        if (!vp) return QRect();
        const QRect vr = list->visualRect(idx);
        if (!vr.isValid()) return QRect();
        const int bottomPad = list->property("nanquimCardBottomPad").toInt();
        const QRect local = vr.adjusted(8, 8, -8, -(bottomPad > 0 ? bottomPad : 58));
        const QRect visible = local.intersected(vp->rect());
        if (visible.width() < 24 || visible.height() < 24) return QRect();
        return QRect(vp->mapTo(win, visible.topLeft()), visible.size());
    }

    QAbstractButton *hoverTarget(const QPoint &global) const
    {
        if (!m_mw) return nullptr;
        QWidget *w = qApp->widgetAt(global);
        if (!w || !ours(w)) return nullptr;
        for (QWidget *p = w; p && p != m_mw; p = p->parentWidget()) {
            if (QAbstractButton *b = qobject_cast<QAbstractButton*>(p)) {
                const bool isContinue = b->objectName() == QLatin1String("nanquimContinueCard");
                if (!b->isEnabled() || (!isContinue && (b->width() > 420 || b->height() > 260))) return nullptr;
                return b;
            }
            if (p->isWindow()) break;
        }
        return nullptr;
    }

    QToolButton *buttonAt(const QPoint &global) const
    {
        return qobject_cast<QToolButton*>(hoverTarget(global));
    }

    static bool iconGrows(QToolButton *b)
    {
        if (!b || b->icon().isNull()) return false;
        const QString n = b->objectName();
        return n != QLatin1String("nanquimSwatch") && !(b->parentWidget()
                && b->parentWidget()->objectName() == QLatin1String("nanquimQuickColors"));
    }

    void track(const QPoint &global)
    {
        if (!m_mw) return;
        // Caminho rapido: se a S Pen esta no miolo da folha de desenho e nao ha
        // pop-ups abertos, evita chamar qApp->widgetAt() a 240 Hz.
        if (m_mw->property("nanquimOnCanvas").toBool()) {
            if (QWidget *central = m_mw->centralWidget()) {
                if (central->isVisible() && m_mw->activeView()) {
                    const QRect safeCanvas = QRect(central->mapToGlobal(QPoint(0, 0)), central->size())
                                                 .adjusted(96, 64, -96, -96);
                    if (!m_subView) m_subView = m_mw->findChild<QWidget*>(QStringLiteral("nanquimSubView"), Qt::FindDirectChildrenOnly);
                    if (!m_actionRuler) m_actionRuler = m_mw->findChild<QWidget*>(QStringLiteral("nanquimActionRuler"), Qt::FindDirectChildrenOnly);
                    const bool overFloating = (m_subView && m_subView->isVisible() && QRect(m_subView->mapToGlobal(QPoint(0, 0)), m_subView->size()).contains(global))
                        || (m_actionRuler && m_actionRuler->isVisible() && QRect(m_actionRuler->mapToGlobal(QPoint(0, 0)), m_actionRuler->size()).contains(global));
                    if (safeCanvas.contains(global) && !overFloating && !s_popupAnchor && !m_button && !m_list && !m_cardList) {
                        return;
                    }
                }
            }
        }
        QAbstractButton *b = hoverTarget(global);
        if (b != m_button) setButton(b);
        else if (m_halo && b) m_halo->follow(b);   // pop-ups que ainda estão animando

        // linha da lista de pincéis ou cartão de desenho na galeria/capítulo
        QListView *rowList = nullptr;
        QListView *cardList = nullptr;
        if (!b) {
            QWidget *w = qApp->widgetAt(global);
            for (QWidget *p = w; p && ours(p) && p != m_mw; p = p->parentWidget()) {
                if (QListView *lv = qobject_cast<QListView*>(p)) {
                    if (lv->property("nanquimHoverRows").toBool()) rowList = lv;
                    else if (lv->property("nanquimHoverCards").toBool()) cardList = lv;
                    break;
                }
            }
        }
        int row = -1;
        if (rowList) row = rowList->indexAt(rowList->viewport()->mapFromGlobal(global)).row();
        if (rowList != m_list || row != m_row) {
            if (m_list && m_list != rowList) {
                m_list->setProperty("nanquimHoverRow", -1);
                m_list->viewport()->update();
            }
            m_list = rowList;
            m_row = row;
            if (m_list) {
                m_list->setProperty("nanquimHoverRow", row);
                m_list->viewport()->update();
            }
        }

        int cardRow = -1;
        if (cardList) {
            const QModelIndex idx = cardList->indexAt(cardList->viewport()->mapFromGlobal(global));
            if (idx.isValid()) cardRow = idx.row();
        }
        if (cardList != m_cardList || cardRow != m_cardRow) {
            setCard(cardList, cardRow);
        } else if (m_cardList && m_cardRow >= 0 && m_halo && m_cardList->model()) {
            const QModelIndex idx = m_cardList->model()->index(m_cardRow, 0);
            const QRect r = cardRectInWindow(m_cardList, idx, m_cardList->window());
            if (!r.isEmpty()) m_halo->followRect(r);
        }
    }

    void setCard(QListView *list, int row)
    {
        if (m_button) {
            m_cardList = nullptr;
            m_cardRow = -1;
            return;
        }
        m_tip.stop();
        if (m_pill) m_pill->fadeOut();
        m_cardList = (list && row >= 0) ? list : nullptr;
        m_cardRow = m_cardList ? row : -1;
        if (!m_cardList || !m_cardList->model()) {
            if (m_halo) m_halo->fadeOut();
            return;
        }
        const QModelIndex idx = m_cardList->model()->index(m_cardRow, 0);
        QWidget *win = m_cardList->window();
        const QRect r = cardRectInWindow(m_cardList, idx, win);
        if (r.isEmpty() || !win) {
            m_cardList = nullptr;
            m_cardRow = -1;
            if (m_halo) m_halo->fadeOut();
            return;
        }
        if (!m_halo || m_halo->parentWidget() != win) {
            if (m_halo) m_halo->deleteLater();
            m_halo = new HoverHalo(win);
        }
        m_halo->showOnRect(r, 14.0, false);
        m_tip.start();
    }

    void setButton(QAbstractButton *b)
    {
        m_tip.stop();
        QToolTip::hideText();
        if (m_pill) m_pill->fadeOut();
        if (b) {
            m_cardList = nullptr;
            m_cardRow = -1;
        }
        m_button = b;
        if (!b) {
            if (m_halo && !m_cardList) m_halo->fadeOut();
            if (m_tipWarm) m_tipCool.start();
            return;
        }
        m_tipCool.stop();
        QWidget *win = b->window();
        if (!m_halo || m_halo->parentWidget() != win) {
            if (m_halo) m_halo->deleteLater();
            m_halo = new HoverHalo(win);
        }
        m_halo->showOn(b);
        m_tip.start(m_tipWarm ? 0 : 260);
    }

    void clear()
    {
        m_last = QPoint();
        m_idle.stop();
        if (m_button) setButton(nullptr);
        m_cardList = nullptr;
        m_cardRow = -1;
        m_tip.stop();
        QToolTip::hideText();
        if (m_pill) m_pill->fadeOut();
        if (m_halo) m_halo->fadeOut();
        if (m_list) {
            m_list->setProperty("nanquimHoverRow", -1);
            m_list->viewport()->update();
            m_list = nullptr;
            m_row = -1;
        }
    }

    QPointer<KisMainWindow> m_mw;
    QPointer<QAbstractButton> m_button;
    QPointer<QToolButton> m_pressed;
    QPointer<HoverHalo> m_halo;
    QPointer<HoverPill> m_pill;
    QPointer<TouchRipple> m_ripple;
    QPointer<QListView> m_list;
    int m_row = -1;
    QPointer<QListView> m_cardList;
    int m_cardRow = -1;
    QPoint m_last;
    QTimer m_tip;
    QTimer m_tipCool;
    QTimer m_idle;
    QElapsedTimer m_hoverThrottle;
    QPointer<QWidget> m_subView;
    QPointer<QWidget> m_actionRuler;
    bool m_tipWarm = false;
};

// ---------------------------------------------------------------------------
// Rolagem suave em todo o aplicativo (build 60.5). O Krita já liga a rolagem
// cinética em parte das listas, mas com valores que deixam o movimento duro:
// a velocidade do arraste não é suavizada (o "peteleco" sai irregular), o
// toque espera até ~0,5 s para chegar ao botão e a freada é curta. Aqui toda
// área rolável do app ganha o mesmo ajuste ao aparecer. Ficam de fora a página
// de desenho e campos de texto editáveis; listas com arrastar-e-soltar só são
// ajustadas se o próprio Krita já tiver ligado a rolagem nelas.
// ---------------------------------------------------------------------------
void tuneSmoothScroller(QScroller *scroller)
{
    if (!scroller) return;
    QScrollerProperties p = scroller->scrollerProperties();
    // build 74: o arraste acompanha mais o dedo, o peteleco vai mais longe e
    // freia antes, e o "elástico" no fim da lista é curto (antes a rolagem
    // parecia lenta e ficava balançando no fim)
    p.setScrollMetric(QScrollerProperties::DragVelocitySmoothingFactor, 0.55);
    p.setScrollMetric(QScrollerProperties::MousePressEventDelay, 0.12);
    p.setScrollMetric(QScrollerProperties::DecelerationFactor, 0.18);
    p.setScrollMetric(QScrollerProperties::ScrollingCurve, QEasingCurve(QEasingCurve::OutCubic));
    p.setScrollMetric(QScrollerProperties::MaximumVelocity, 1.6);
    p.setScrollMetric(QScrollerProperties::FrameRate, QScrollerProperties::Fps60);
    p.setScrollMetric(QScrollerProperties::OvershootDragResistanceFactor, 0.3);
    p.setScrollMetric(QScrollerProperties::OvershootDragDistanceFactor, 0.08);
    p.setScrollMetric(QScrollerProperties::OvershootScrollDistanceFactor, 0.04);
    p.setScrollMetric(QScrollerProperties::OvershootScrollTime, 0.2);
    p.setScrollMetric(QScrollerProperties::SnapTime, 0.2);
    scroller->setScrollerProperties(p);
}

class SmoothScroll : public QObject
{
public:
    explicit SmoothScroll(QObject *parent) : QObject(parent) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::Show) return false;
        QAbstractScrollArea *area = qobject_cast<QAbstractScrollArea*>(o);
        if (!area || area->property("nanquimSmooth").isValid()) return false;
        area->setProperty("nanquimSmooth", true);
        const QString cls = QString::fromLatin1(area->metaObject()->className());
        if (cls.contains(QLatin1String("Canvas"))) return false;   // a página de desenho rola do jeito dela
        if (QTextEdit *t = qobject_cast<QTextEdit*>(area)) { if (!t->isReadOnly()) return false; }
        if (QPlainTextEdit *t = qobject_cast<QPlainTextEdit*>(area)) { if (!t->isReadOnly()) return false; }
        QAbstractItemView *view = qobject_cast<QAbstractItemView*>(area);
        const bool had = QScroller::hasScroller(area->viewport()) || QScroller::hasScroller(area);
        if (!had && view && view->dragEnabled()) return false;   // não roubar o arrastar-e-soltar
        if (view) {
            view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
            view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        }
        // barra e rodinha também andam em passos menores
        area->verticalScrollBar()->setSingleStep(qMax(1, qMin(area->verticalScrollBar()->singleStep(), 24)));
        QScroller *scroller = had ? QScroller::scroller(QScroller::hasScroller(area->viewport()) ? static_cast<QObject*>(area->viewport()) : area)
                                  : KisKineticScroller::createPreconfiguredScroller(area);
        tuneSmoothScroller(scroller);
        return false;
    }
};

void installPanelBehavior(KisMainWindow *mw)
{
    qApp->installEventFilter(new PanelCloser(mw));
    qApp->installEventFilter(new SmoothScroll(mw));
    qApp->installEventFilter(new PenHover(mw));
    qApp->installEventFilter(new NanquimSlider::SliderTouchFilter(mw));
    mw->installEventFilter(new PanelHostWatcher(mw));
}

KoCanvasResourceProvider *resources(KisMainWindow *mw)
{
    KisViewManager *vm = mw->viewManager();
    return vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->resourceManager() : nullptr;
}

// tamanho do pincel: escala logarítmica, 1 a 1000 px num trilho de 0 a 1000
int sizeToSlider(qreal px) { return qBound(0, qRound(std::log(qMax(1.0, px)) / std::log(1000.0) * 1000.0), 1000); }
qreal sliderToSize(int v) { return qMax(1.0, std::round(std::pow(1000.0, v / 1000.0))); }

// Tamanho e opacidade do pincel vindos de um slider: aplicados no máximo a cada 40 ms,
// sempre com o último valor. Cada mudança de tamanho faz o Krita refazer o pincel e o
// contorno dele; com um pincel MyPaint numa página grande isso é caro, e mandar um valor
// por pixel arrastado empilhava centenas de mudanças: o app travava por segundos (e, no
// meio do travamento, toques acumulados chegaram a ligar o "só a página").
struct BrushResourceThrottle {
    QPointer<KisMainWindow> mw;
    QMap<int, qreal> pending;
    QTimer *timer = nullptr;
    QElapsedTimer since;
};

BrushResourceThrottle &brushResourceThrottle()
{
    // criado na primeira vez que um slider é usado (depois do QApplication) e nunca apagado
    static BrushResourceThrottle *t = nullptr;
    if (!t) t = new BrushResourceThrottle;
    return *t;
}

void flushBrushResources()
{
    BrushResourceThrottle &t = brushResourceThrottle();
    const QMap<int, qreal> values = t.pending;
    t.pending.clear();
    t.since.restart();
    if (!t.mw) return;
    KoCanvasResourceProvider *r = resources(t.mw);
    if (!r) return;
    for (auto it = values.cbegin(); it != values.cend(); ++it) r->setResource(it.key(), it.value());
}

void setBrushResourceThrottled(KisMainWindow *mw, int key, qreal value)
{
    BrushResourceThrottle &t = brushResourceThrottle();
    if (t.mw != mw) {
        if (t.mw && !t.pending.isEmpty()) flushBrushResources(); // outra janela: não perde o que estava pendente
        t.mw = mw;
    }
    t.pending[key] = value;
    const int gap = 40;
    if (!t.since.isValid() || t.since.elapsed() >= gap) {
        if (t.timer) t.timer->stop();
        flushBrushResources();
        return;
    }
    if (!t.timer) {
        t.timer = new QTimer;
        t.timer->setSingleShot(true);
        QObject::connect(t.timer, &QTimer::timeout, []() { flushBrushResources(); });
    }
    if (!t.timer->isActive()) t.timer->start(qMax(1, gap - int(t.since.elapsed())));
}
