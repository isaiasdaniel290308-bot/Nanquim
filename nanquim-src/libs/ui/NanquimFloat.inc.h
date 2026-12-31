/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Janelinha flutuante das camadas vivas (modelo 3D, retícula, linhas, contorno): fica por cima da
// página, filha da janela principal, com título para arrastar, recolher e fechar. E o botão que
// aparece embaixo da página quando a camada escolhida tem uma janelinha para abrir.
// ---------------------------------------------------------------------------
class NanquimFloat;
QVector<NanquimFloat*> s_floats;

class NanquimFloat : public QFrame
{
public:
    NanquimFloat(KisMainWindow *mw, const QString &id, const QString &closeTip)
        : QFrame(mw)
        , m_mw(mw)
    {
        setObjectName(id);
        setAttribute(Qt::WA_StyledBackground, true);
        setFocusPolicy(Qt::NoFocus);
        QVBoxLayout *root = new QVBoxLayout(this);
        root->setContentsMargins(10, 6, 10, 12);
        root->setSpacing(8);
        QHBoxLayout *head = new QHBoxLayout();
        head->setSpacing(4);
        m_title = new QLabel(this);
        m_title->setObjectName(QStringLiteral("nqLiveTitle"));
        m_title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        head->addWidget(m_title, 1);
        const auto mini = [&](const QString &text, const QString &tip) {
            QToolButton *b = new QToolButton(this);
            b->setText(text);
            b->setToolTip(tip);
            b->setFocusPolicy(Qt::NoFocus);
            head->addWidget(b);
            return b;
        };
        m_fold = mini(QStringLiteral("—"), i18n("Recolher ou abrir a janela"));
        QToolButton *close = mini(QStringLiteral("×"), closeTip);
        root->addLayout(head);
        m_body = new QWidget(this);
        m_lay = new QVBoxLayout(m_body);
        m_lay->setContentsMargins(0, 0, 0, 0);
        m_lay->setSpacing(8);
        root->addWidget(m_body, 1);
        QObject::connect(m_fold, &QToolButton::clicked, this, [this]() { fold(!m_folded); });
        QObject::connect(close, &QToolButton::clicked, this, [this]() { closeMe(); });
        restyle();
        s_floats.append(this);
    }
    ~NanquimFloat() override { s_floats.removeOne(this); }

    bool folded() const { return m_folded; }
    QRect room() const { return m_mw->rect().adjusted(10, 60, -10, -10); }

    void keepInside()
    {
        const QRect room = this->room();
        move(qBound(room.left(), x(), qMax(room.left(), room.right() - width() + 1)),
             qBound(room.top(), y(), qMax(room.top(), room.bottom() - height() + 1)));
    }

    void restyle()
    {
        const QString me = QStringLiteral("QFrame#") + objectName();
        setStyleSheet(NanquimTheme::recolorStyle(me + QStringLiteral(
            " { background: #2e2d29; border: 1px solid #524f48; border-radius: 14px; }"
            "QLabel { color: #eeeae0; background: transparent; font-size: 12px; }"
            "QLabel#nqLiveTitle { font-size: 14px; font-weight: 700; }"
            "QToolButton { background: transparent; border: none; border-radius: 10px; color: #eeeae0;"
            "  min-width: 36px; max-width: 36px; min-height: 36px; max-height: 36px; font-size: 16px; font-weight: 700; }"
            "QToolButton:pressed { background: #4a4842; }"
            "QPushButton { background: #34332e; border: 1px solid #4a4842; border-radius: 10px; color: #eeeae0;"
            "  min-height: 36px; max-height: 36px; padding: 0 10px; font-size: 12px; font-weight: 600; }"
            "QPushButton:checked { background: #2f7568; border-color: #6fbfad; color: #ffffff; }"
            "QPushButton:pressed { background: #4a4842; }"
            "QSlider { min-height: 30px; background: transparent; }"
            "QSlider::groove:horizontal { height: 6px; border-radius: 3px; background: #4a4842; }"
            "QSlider::sub-page:horizontal { height: 6px; border-radius: 3px; background: #6fbfad; }"
            "QSlider::handle:horizontal { width: 20px; height: 20px; margin: -7px 0; border-radius: 10px; background: #eeeae0; }"))
            + NanquimTheme::panelTextureRule(me));
    }

protected:
    virtual void closeMe() = 0;
    virtual void resized() {}

    // no canto da página, sem cobrir os painéis do lado
    void placeFirst(const QSize &size)
    {
        m_open = size;
        resize(size);
        const QWidget *page = m_mw->centralWidget();
        const int right = page ? page->mapTo(m_mw, QPoint(page->width(), 0)).x() : m_mw->width();
        move(right - size.width() - (s_classic ? 24 : 90), 104);
    }

    // abrindo: não cai em cima de outra janelinha aberta (o modelo 3D e a retícula dele, por exemplo)
    void settle()
    {
        keepInside();
        if (isVisible()) return;
        for (const NanquimFloat *other : qAsConst(s_floats)) {
            if (other == this || other->m_mw != m_mw || !other->isVisible() || !other->geometry().intersects(geometry())) continue;
            const int left = other->x() - width() - 10;
            const int below = other->geometry().bottom() + 11;
            if (left >= room().left()) move(left, other->y());
            else if (below + height() <= room().bottom()) move(x(), below);
        }
    }

    void fold(bool on)
    {
        m_folded = on;
        m_body->setVisible(!on);
        m_fold->setText(on ? QStringLiteral("+") : QStringLiteral("—"));
        resize(on ? QSize(220, 50) : m_open);
        keepInside();
        update();
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_grab = e->globalPos();
        m_sizing = m_resizable && !m_folded && e->pos().x() > width() - 28 && e->pos().y() > height() - 28;
        m_moving = !m_sizing && (m_folded || e->pos().y() < 48);
        m_from = m_sizing ? QPoint(width(), height()) : pos();
        e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QPoint d = e->globalPos() - m_grab;
        if (m_sizing) {
            m_open = QSize(qBound(260, m_from.x() + d.x(), 760), qBound(280, m_from.y() + d.y(), 860));
            resize(m_open);
            resized();
        } else if (m_moving) {
            move(m_from + d);
        }
        keepInside();
        e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        m_sizing = m_moving = false;
        e->accept();
    }
    void paintEvent(QPaintEvent *e) override
    {
        QFrame::paintEvent(e);
        if (m_folded || !m_resizable) return;
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        g.setPen(QPen(QColor(0xa8, 0xa3, 0x98, 150), 1.5, Qt::SolidLine, Qt::RoundCap));
        g.drawLine(width() - 16, height() - 7, width() - 7, height() - 16);
        g.drawLine(width() - 11, height() - 7, width() - 7, height() - 11);
    }

    KisMainWindow *m_mw;
    QLabel *m_title = nullptr;
    QWidget *m_body = nullptr;
    QVBoxLayout *m_lay = nullptr;
    QSize m_open = QSize(320, 460);
    bool m_resizable = false;
    bool m_folded = false;

private:
    QToolButton *m_fold = nullptr;
    QPoint m_grab, m_from;
    bool m_moving = false, m_sizing = false;
};

// acrescentar uma camada sem trocar a que a pessoa está usando
const KisImageLayerAddCommand::Flags QUIET_ADD = KisImageLayerAddCommand::Flags(KisImageLayerAddCommand::DoRedoUpdates)
    | KisImageLayerAddCommand::DoUndoUpdates | KisImageLayerAddCommand::DontActivateOnAddition;

// ---- o botão embaixo da página: um para cada tipo de camada viva
const QString LIVE_CHIP_ID = QStringLiteral("nanquimLiveChip");

struct LiveLayerKind {
    QString label;
    QString tip;
    std::function<bool(KisMainWindow *, KisNodeSP)> wants; // a camada é deste tipo e a janelinha dela não está aberta
    std::function<void(KisMainWindow *, KisNodeSP)> open;
    std::function<void(KisMainWindow *)> sync;             // mostra ou esconde a janelinha aberta
};
QVector<LiveLayerKind> s_liveKinds;

// a página está na tela (e não a galeria)
bool drawingOnScreen(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    return view && view->image() && (s_classic || mw->property("nanquimOnCanvas").toBool());
}

void syncLiveLayers(KisMainWindow *mw)
{
    if (!mw) return;
    for (const LiveLayerKind &k : qAsConst(s_liveKinds)) k.sync(mw);
    QFrame *chip = mw->findChild<QFrame*>(LIVE_CHIP_ID);
    QWidget *central = mw->centralWidget();
    if (!chip || !central) return;
    KisNodeSP active = drawingOnScreen(mw) && mw->viewManager() ? mw->viewManager()->activeNode() : KisNodeSP();
    const QList<QToolButton*> buttons = chip->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    bool any = false;
    for (int i = 0; i < buttons.size() && i < s_liveKinds.size(); ++i) {
        const bool on = active && s_liveKinds[i].wants(mw, active);
        buttons[i]->setVisible(on);
        any = any || on;
    }
    chip->setVisible(any);
    if (!any) return;
    chip->adjustSize();
    const QRect area(central->mapTo(mw, QPoint(0, 0)), central->size());
    chip->move(area.center().x() - chip->width() / 2, area.bottom() - chip->height() - 84); // acima da barra da ferramenta
    chip->raise();
}

// a janela mudou de tamanho, um painel abriu, uma camada nasceu ou sumiu (até pelo desfazer): o botão e
// as janelinhas vão junto
class NanquimLiveFollower : public QObject
{
public:
    explicit NanquimLiveFollower(KisMainWindow *mw) : QObject(mw)
    {
        m_wait.setSingleShot(true);
        QPointer<KisMainWindow> guard(mw);
        connect(&m_wait, &QTimer::timeout, this, [guard]() { updateLineBars(guard, false); }); // leva syncLiveLayers junto
        mw->installEventFilter(this);
        if (mw->centralWidget()) mw->centralWidget()->installEventFilter(this);
    }
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Move) m_wait.start(0);
        return false;
    }
    void watch(KisImageSP image)
    {
        if (m_image.data() == image.data()) return;
        if (m_image) m_image->disconnect(this);
        m_image = image.data();
        if (!image) return;
        // o aviso sai antes de a camada sumir, e de outra linha: espera ela sumir mesmo
        const auto soon = [this]() { m_wait.start(80); };
        connect(m_image, &KisImage::sigNodeAddedAsync, this, soon, Qt::QueuedConnection);
        connect(m_image, &KisImage::sigRemoveNodeAsync, this, soon, Qt::QueuedConnection);
    }
private:
    QTimer m_wait;
    QPointer<KisImage> m_image;
};

void buildLiveLayers(KisMainWindow *mw, const QVector<LiveLayerKind> &kinds)
{
    s_liveKinds = kinds;
    QFrame *chip = newContextBar(mw, LIVE_CHIP_ID);
    QPointer<KisMainWindow> guard(mw);
    for (int i = 0; i < kinds.size(); ++i) {
        QToolButton *b = contextBarButton(chip, kinds[i].label, kinds[i].tip);
        QObject::connect(b, &QToolButton::clicked, chip, [guard, i]() {
            if (guard && guard->viewManager() && guard->viewManager()->activeNode()) {
                s_liveKinds[i].open(guard, guard->viewManager()->activeNode());
            }
        });
    }
    NanquimLiveFollower *follower = new NanquimLiveFollower(mw);
    auto watched = std::make_shared<QPointer<KisNodeManager>>();
    const auto attach = [guard, chip, watched, follower]() {
        KisView *view = guard ? guard->activeView() : nullptr;
        if (guard) follower->watch(view ? KisImageSP(view->image()) : KisImageSP());
        KisNodeManager *nm = guard && guard->viewManager() ? guard->viewManager()->nodeManager() : nullptr;
        if (nm && watched->data() != nm) {
            *watched = nm;
            QObject::connect(nm, &KisNodeManager::sigNodeActivated, chip, [guard](KisNodeSP) {
                QTimer::singleShot(0, guard.data(), [guard]() { syncLiveLayers(guard); });
            });
        }
        syncLiveLayers(guard);
    };
    QObject::connect(mw, &KisMainWindow::activeViewChanged, chip, attach);
    QTimer::singleShot(0, chip, attach);
}

// ---- lembrar os últimos ajustes de uma janela. Chame no fim, com as ligações já feitas: a
// escolha guardada entra como um toque, então prévia e rótulos acompanham. Só grava ao aplicar.
KConfigGroup rememberedSettings() { return KSharedConfig::openConfig()->group(QStringLiteral("Nanquim Ajustes")); }

void rememberSetting(const QString &key, const QVariant &value)
{
    rememberedSettings().writeEntry(key, value);
    static bool pending = false; // no tablet o app pode ser fechado sem aviso: grava logo, uma vez só
    if (pending) return;
    pending = true;
    QTimer::singleShot(0, qApp, []() { pending = false; KSharedConfig::openConfig()->sync(); });
}

void remember(QDialog *d, const QString &key, QButtonGroup *group)
{
    const int id = rememberedSettings().readEntry(key, group->checkedId());
    QAbstractButton *b = group->button(id);
    if (b && !b->isChecked()) b->click();
    QObject::connect(d, &QDialog::accepted, group, [group, key]() { rememberSetting(key, group->checkedId()); });
}
void remember(QDialog *d, const QString &key, QSlider *slider)
{
    slider->setValue(rememberedSettings().readEntry(key, slider->value()));
    QObject::connect(d, &QDialog::accepted, slider, [slider, key]() { rememberSetting(key, slider->value()); });
}
void remember(QDialog *d, const QString &key, QCheckBox *box)
{
    box->setChecked(rememberedSettings().readEntry(key, box->isChecked()));
    QObject::connect(d, &QDialog::accepted, box, [box, key]() { rememberSetting(key, box->isChecked()); });
}
