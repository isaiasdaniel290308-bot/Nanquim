/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Aviso discreto no topo central (estilo Procreate): nunca cobre o desenho
// ---------------------------------------------------------------------------
void showToast(KisMainWindow *mw, const QString &text)
{
    if (!mw) return;
    QFrame *old = mw->findChild<QFrame*>(QStringLiteral("nanquimToast"));
    if (old) old->deleteLater();
    QFrame *toast = new QFrame(mw);
    toast->setObjectName(QStringLiteral("nanquimToast"));
    toast->setAttribute(Qt::WA_TransparentForMouseEvents);
    toast->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QFrame#nanquimToast { background: rgba(46,45,41,0.92);"
        "  border: 1px solid #524f48; border-radius: 14px; }"
        "QFrame#nanquimToastDot { background: #6fbfad; border-radius: 3px; }"
        "QLabel { color: #eeeae0; font-size: 14px; font-weight: 600; background: transparent; }")));
    QHBoxLayout *l = new QHBoxLayout(toast);
    l->setContentsMargins(12, 6, 14, 6);
    l->setSpacing(8);
    QFrame *dot = new QFrame(toast);
    dot->setObjectName(QStringLiteral("nanquimToastDot"));
    dot->setFixedSize(6, 6);
    l->addWidget(dot, 0, Qt::AlignVCenter);
    l->addWidget(new QLabel(text, toast));
    toast->adjustSize();

    int topY = 14;
    if (QScreen *screen = mw->screen()) {
        const int winTop = mw->mapToGlobal(QPoint(0, 0)).y();
        topY = qMax(topY, screen->availableGeometry().top() - winTop + 10);
    }
    if (QToolBar *top = mw->findChild<QToolBar*>(TOP_ID)) {
        if (top->isVisible()) {
            topY = qMax(topY, top->mapTo(mw, QPoint(0, top->height())).y() + 8);
        }
    }
    const int x = (mw->width() - toast->width()) / 2;
    const int yEnd = topY;
    const int yStart = yEnd - 18;
    const bool reduced = reducedMotionEnabled();
    toast->move(x, reduced ? yEnd : yStart);
    toast->show();
    toast->raise();
    if (!reduced) {
        QPropertyAnimation *in = new QPropertyAnimation(toast, "pos", toast);
        nqTrackAnimation(in, QStringLiteral("Aviso entrando"));
        in->setDuration(NanquimTheme::Ui::MotionFast);
        in->setStartValue(QPoint(x, yStart));
        in->setEndValue(QPoint(x, yEnd));
        in->setEasingCurve(uiEaseOut());
        in->start(QAbstractAnimation::DeleteWhenStopped);
    }
    QPointer<QFrame> guard(toast);
    QTimer::singleShot(1700, toast, [guard, x, yEnd, yStart, reduced]() {
        if (!guard) return;
        if (reduced) {
            guard->deleteLater();
            return;
        }
        QPropertyAnimation *out = new QPropertyAnimation(guard, "pos", guard);
        nqTrackAnimation(out, QStringLiteral("Aviso saindo"));
        out->setDuration(NanquimTheme::Ui::MotionFast);
        out->setStartValue(QPoint(x, yEnd));
        out->setEndValue(QPoint(x, yStart - 6));
        out->setEasingCurve(uiEaseOut());
        QObject::connect(out, &QPropertyAnimation::finished, guard, [guard]() { if (guard) guard->deleteLater(); });
        out->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

// ---------------------------------------------------------------------------
// Pílula de salvamento: no canto da página, do lado oposto à barra. Gira na cor
// do tema enquanto salva, marca verde ao terminar e fica coral se falhar, com
// o motivo. Some sozinha. Substitui o aviso "Página salva".
// ---------------------------------------------------------------------------
class SavePill : public QWidget
{
public:
    enum State { Busy, Ok, Failed };

    explicit SavePill(KisMainWindow *mw)
        : QWidget(mw), m_mw(mw)
    {
        setObjectName(QStringLiteral("nanquimSavePill"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        m_spin.setInterval(16);
        QObject::connect(&m_spin, &QTimer::timeout, this, [this]() {
            m_angle = (m_angle + 9) % 360;
            update();
        });
        m_hide.setSingleShot(true);
        QObject::connect(&m_hide, &QTimer::timeout, this, [this]() { slideOut(); });
        m_pop.setStartValue(0.0);
        m_pop.setEndValue(1.0);
        m_pop.setDuration(NanquimTheme::Ui::MotionMedium);
        m_pop.setEasingCurve(uiEaseOut());
        QObject::connect(&m_pop, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_popValue = v.toReal();
            update();
        });
        hide();
    }

    void showState(State st, const QString &title, const QString &sub)
    {
        const bool wasHidden = !isVisible() || m_leaving;
        m_state = st;
        m_title = title;
        m_sub = sub;
        m_leaving = false;
        if (m_slide) m_slide->stop();
        resizeToText();
        place();
        if (st == Busy) {
            m_spin.start();
            m_hide.start(15000);   // segurança: o Krita pode não salvar (nada mudou)
        } else {
            m_spin.stop();
            if (reducedMotionEnabled()) {
                m_popValue = 1.0;
            } else {
                m_popValue = 0.0;
                m_pop.stop();
                m_pop.start();
            }
            m_hide.start(st == Ok ? 2000 : 5000);
        }
        if (wasHidden) slideIn();
        show();
        raise();
        update();
    }

    void place()
    {
        if (!m_mw) return;
        QWidget *central = m_mw->centralWidget();
        if (!central) return;
        const QRect area(central->mapTo(m_mw, QPoint(0, 0)), central->size());
        const int x = railOnRight() ? area.left() + 20 : area.right() - 20 - width() + 1;
        m_rest = QPoint(x, area.bottom() - 20 - height() + 1);
        if (!m_slide || m_slide->state() != QAbstractAnimation::Running) move(m_rest);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        const NanquimTheme::Palette &pal = NanquimTheme::palette();
        const QColor tint = m_state == Busy ? pal.accentLight : m_state == Ok ? Cor::VERDE : Cor::CORAL;
        QLinearGradient bg(r.topLeft(), r.bottomLeft());
        bg.setColorAt(0.0, pal.surface2);
        bg.setColorAt(0.45, pal.elevated);
        bg.setColorAt(1.0, pal.surface);
        QColor border = m_state == Busy ? pal.border3 : tint.darker(220);
        g.setPen(QPen(border, 1));
        g.setBrush(bg);
        g.drawRoundedRect(r, r.height() / 2, r.height() / 2);

        const QRectF dot(8, (height() - 36) / 2.0, 36, 36);
        QColor wash(tint);
        wash.setAlpha(40);
        g.setPen(Qt::NoPen);
        g.setBrush(wash);
        g.drawEllipse(dot);
        const QPointF c = dot.center();
        if (m_state == Busy) {
            g.setPen(QPen(tint, 2.6, Qt::SolidLine, Qt::RoundCap));
            g.setBrush(Qt::NoBrush);
            g.drawArc(QRectF(c.x() - 9, c.y() - 9, 18, 18), -m_angle * 16, 270 * 16);
        } else if (m_state == Ok) {
            const qreal s = 0.9 + 0.1 * m_popValue;
            g.save();
            g.translate(c);
            g.scale(s, s);
            g.setPen(QPen(tint, 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g.setBrush(Qt::NoBrush);
            g.drawPolyline(QPolygonF() << QPointF(-7, 0.5) << QPointF(-2, 5.5) << QPointF(7.5, -5));
            g.restore();
        } else {
            g.setPen(QPen(tint, 2.8, Qt::SolidLine, Qt::RoundCap));
            g.drawLine(QPointF(c.x(), c.y() - 7), QPointF(c.x(), c.y() + 2));
            g.drawPoint(QPointF(c.x(), c.y() + 7));
        }

        const int tx = int(dot.right()) + 12;
        g.setPen(NanquimTheme::palette().text);
        g.setFont(titleFont());
        g.drawText(QRect(tx, 8, width() - tx - 18, height() / 2 - 6), Qt::AlignLeft | Qt::AlignBottom, m_title);
        g.setPen(NanquimTheme::palette().textMuted);
        g.setFont(subFont());
        g.drawText(QRect(tx, height() / 2, width() - tx - 18, height() / 2 - 8), Qt::AlignLeft | Qt::AlignTop,
                   QFontMetrics(subFont()).elidedText(m_sub, Qt::ElideRight, width() - tx - 18));
    }

private:
    QFont titleFont() const
    {
        QFont f = font();
        f.setPixelSize(14);
        f.setWeight(QFont::Bold);
        return f;
    }
    QFont subFont() const
    {
        QFont f = font();
        f.setPixelSize(12);
        return f;
    }
    void resizeToText()
    {
        const int text = qMax(QFontMetrics(titleFont()).horizontalAdvance(m_title),
                              qMin(260, QFontMetrics(subFont()).horizontalAdvance(m_sub)));
        resize(8 + 36 + 12 + text + 20, 52);
    }
    void slideIn()
    {
        if (reducedMotionEnabled()) {
            move(m_rest);
            return;
        }
        if (!m_slide) {
            m_slide = new QPropertyAnimation(this, "pos", this);
            nqTrackAnimation(m_slide, QStringLiteral("Selo de salvamento"));
        }
        m_slide->stop();
        m_slide->setDuration(NanquimTheme::Ui::MotionFast);
        m_slide->setStartValue(m_rest + QPoint(0, 26));
        m_slide->setEndValue(m_rest);
        m_slide->setEasingCurve(uiEaseOut());
        move(m_rest + QPoint(0, 26));
        m_slide->start();
    }
    void slideOut()
    {
        m_spin.stop();
        if (!isVisible()) return;
        if (reducedMotionEnabled()) {
            hide();
            m_leaving = false;
            return;
        }
        m_leaving = true;
        if (!m_slide) {
            m_slide = new QPropertyAnimation(this, "pos", this);
            nqTrackAnimation(m_slide, QStringLiteral("Selo de salvamento"));
        }
        m_slide->stop();
        m_slide->setDuration(NanquimTheme::Ui::MotionFast);
        m_slide->setStartValue(pos());
        m_slide->setEndValue(pos() + QPoint(0, 32));
        m_slide->setEasingCurve(uiEaseOut());
        QPointer<SavePill> guard(this);
        QObject::disconnect(m_slide, &QPropertyAnimation::finished, nullptr, nullptr);
        QObject::connect(m_slide, &QPropertyAnimation::finished, this, [guard]() {
            if (guard && guard->m_leaving) {
                guard->hide();
                guard->m_leaving = false;
            }
        });
        m_slide->start();
    }

    QPointer<KisMainWindow> m_mw;
    State m_state = Ok;
    QString m_title, m_sub;
    QTimer m_spin, m_hide;
    QVariantAnimation m_pop;
    QPointer<QPropertyAnimation> m_slide;
    QPoint m_rest;
    qreal m_popValue = 1.0;
    int m_angle = 0;
    bool m_leaving = false;
};

void showSaveState(KisMainWindow *mw, int state, const QString &title, const QString &sub)
{
    if (!mw || s_classic) return;
    // Quando a barra do topo está visível, ela já mostra o estado de salvamento;
    // a pílula fica reservada ao Modo Foco e a avisos de erro (state == 2).
    if (state != 2) {
        if (QToolBar *top = mw->findChild<QToolBar*>(TOP_ID)) {
            if (top->isVisible() && !canvasOnlyActive(mw)) return;
        }
    }
    SavePill *pill = mw->findChild<SavePill*>(QStringLiteral("nanquimSavePill"));
    if (!pill) pill = new SavePill(mw);
    pill->showState(SavePill::State(state), title, sub);
}

// perguntas do Krita (salvar, fechar...) com a cara do Nanquim. No Android o
// Qt entregava essas perguntas para o próprio sistema desenhar (a caixa cinza
// com "YES/NO"); o Nanquim pede ao Qt que as desenhe, e aqui elas ganham o estilo.
const char *MESSAGE_STYLE =
    "QMessageBox, QInputDialog { background: #2e2d29; border: 1px solid #4a4842; border-radius: 14px; }"
    "QMessageBox QLabel, QInputDialog QLabel { color: #eeeae0; font-size: 14px; background: transparent; }"
    "QMessageBox QLabel#qt_msgbox_label { font-size: 16px; font-weight: 600; min-width: 320px; }"
    "QMessageBox QLabel#qt_msgbox_informativelabel { color: #a8a398; font-size: 14px; }"
    "QMessageBox QPushButton, QInputDialog QPushButton { min-height: 44px; min-width: 104px; padding: 0 18px; border-radius: 10px;"
    "  border: 1px solid #4a4842; background: #34332e; color: #eeeae0; font-size: 14px; font-weight: 600; }"
    "QMessageBox QPushButton:pressed, QInputDialog QPushButton:pressed { background: #4a4842; border-color: #3e8e7e; }"
    "QMessageBox QPushButton:default, QInputDialog QPushButton:default { border: none; color: #ffffff; font-weight: 700;"
    "  background: #2f7568; }"
    "QMessageBox QPushButton#nqDanger { color: #ff6b8b; background: transparent; border: 1px solid #4a2933; }"
    "QMessageBox QCheckBox { color: #cfcabf; font-size: 14px; }"
    "QMessageBox QTextEdit { background: #2e2d29; color: #cfcabf; border: 1px solid #4a4842; border-radius: 10px; }"
    "QInputDialog QLineEdit, QInputDialog QComboBox, QInputDialog QSpinBox, QInputDialog QDoubleSpinBox {"
    "  min-height: 44px; padding: 0 12px; border-radius: 10px; border: 1.5px solid #3e8e7e; background: #24231f;"
    "  color: #eeeae0; font-size: 14px; }"
    "QInputDialog QListView { background: #2e2d29; color: #eeeae0; border: 1px solid #4a4842; border-radius: 10px; font-size: 14px; }"
    "QInputDialog QListView::item { min-height: 44px; padding: 0 12px; }"
    "QInputDialog QListView::item:selected { background: #2a3d38; color: #ffffff; }";

// botões em português e o ícone do Nanquim no lugar do ícone do sistema
void dressMessageBox(QMessageBox *mb)
{
    struct Name { QMessageBox::StandardButton button; const char *text; };
    const Name names[] = {
        {QMessageBox::Ok, "OK"}, {QMessageBox::Save, "Salvar"}, {QMessageBox::SaveAll, "Salvar tudo"},
        {QMessageBox::Open, "Abrir"}, {QMessageBox::Yes, "Sim"}, {QMessageBox::YesToAll, "Sim para todos"},
        {QMessageBox::No, "Não"}, {QMessageBox::NoToAll, "Não para todos"}, {QMessageBox::Abort, "Interromper"},
        {QMessageBox::Retry, "Tentar de novo"}, {QMessageBox::Ignore, "Ignorar"}, {QMessageBox::Close, "Fechar"},
        {QMessageBox::Cancel, "Cancelar"}, {QMessageBox::Discard, "Não salvar"}, {QMessageBox::Help, "Ajuda"},
        {QMessageBox::Apply, "Aplicar"}, {QMessageBox::Reset, "Redefinir"}, {QMessageBox::RestoreDefaults, "Restaurar padrões"},
    };
    for (const Name &n : names) {
        if (QAbstractButton *b = mb->button(n.button)) b->setText(i18n(n.text));
    }
    auto danger = [](QAbstractButton *b) {
        if (!b) return;
        b->setObjectName(QStringLiteral("nqDanger"));
        b->style()->unpolish(b);
        b->style()->polish(b);
    };
    // "O documento foi modificado. Deseja gravá-lo?": Salvar / Não salvar / Cancelar
    const QString text = mb->text() + mb->informativeText();
    if (mb->button(QMessageBox::Yes) && mb->button(QMessageBox::No)
            && (text.contains(QLatin1String("modific"), Qt::CaseInsensitive) || text.contains(QLatin1String("grav"), Qt::CaseInsensitive))) {
        mb->button(QMessageBox::Yes)->setText(i18n("Salvar"));
        mb->button(QMessageBox::No)->setText(i18n("Não salvar"));
        danger(mb->button(QMessageBox::No));
    }
    danger(mb->button(QMessageBox::Discard));

    const char *path = nullptr;
    QColor color = C_ACCENT;
    switch (mb->icon()) {
    case QMessageBox::Warning:
        path = "<path d='M12 3.5l9.2 16.2H2.8z'/><path d='M12 10v4.6'/><circle cx='12' cy='17.3' r='.7' fill='currentColor'/>";
        color = QColor(0xf5, 0xb7, 0x4f);
        break;
    case QMessageBox::Critical:
        path = "<circle cx='12' cy='12' r='9'/><path d='M9 9l6 6M15 9l-6 6'/>";
        color = QColor(0xff, 0x85, 0x85);
        break;
    case QMessageBox::Question:
        path = "<circle cx='12' cy='12' r='9'/><path d='M9.6 9.4a2.5 2.5 0 1 1 3.5 2.3c-.7.4-1.1 1-1.1 1.8v.4'/><circle cx='12' cy='17' r='.7' fill='currentColor'/>";
        break;
    case QMessageBox::Information:
        path = "<circle cx='12' cy='12' r='9'/><path d='M12 11v6'/><circle cx='12' cy='7.8' r='.7' fill='currentColor'/>";
        break;
    default:
        break;
    }
    if (path) mb->setIconPixmap(svgPixmap(QString::fromUtf8(path), color, 40));

    // no Android a caixa aparecia com faixa branca e o texto cortado à direita
    QPalette pal = mb->palette();
    pal.setColor(QPalette::Window, NanquimTheme::palette().surface);
    pal.setColor(QPalette::Base, NanquimTheme::palette().surface);
    pal.setColor(QPalette::WindowText, NanquimTheme::palette().text);
    mb->setPalette(pal);
    mb->setAutoFillBackground(true);
    for (const char *name : {"qt_msgbox_label", "qt_msgbox_informativelabel"}) {
        if (QLabel *l = mb->findChild<QLabel*>(QLatin1String(name))) {
            l->setWordWrap(true);
            l->setMaximumWidth(520);
        }
    }
    mb->adjustSize();
}

// A caixa nativa do Krita sai quebrada no Android (faixa branca, texto cortado à direita).
// Ela some da tela e uma folha do Nanquim, com o mesmo texto e os mesmos botões, toma o
// lugar; o botão escolhido é repassado para a caixa original, que fecha com a resposta certa.
void replaceMessageBox(QPointer<QMessageBox> mb, QPointer<KisMainWindow> mw)
{
    if (!mb || !mw || mb->property("nanquimReplacing").toBool()) return;
    mb->setProperty("nanquimReplacing", true);
    KisUsageLogger::log(QStringLiteral("[Nanquim] caixa do Krita trocada por folha: %1").arg(mb->text().left(160)));

    auto prepare = [](QString t) {
        if (Qt::mightBeRichText(t)) return t;
        // o pacote instalado agora aparece na aba Importados
        t.replace(QStringLiteral("estão em \"Tudo\", na janela de pincéis"),
                  QStringLiteral("estão em Pincéis → Importados"));
        // nomes de arquivo longos podem quebrar linha (U+200B explícito)
        const QString zwsp = QString(QChar(0x200B));
        t.replace(QLatin1Char('_'), QStringLiteral("_") + zwsp);
        t.replace(QLatin1Char('/'), QStringLiteral("/") + zwsp);
        return t;
    };

    QDialog *d = makeSheet(mw, 540);
    d->setMaximumHeight(qMax(240, mw->height() - 48));
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(16);

    QHBoxLayout *top = new QHBoxLayout();
    top->setSpacing(14);
    const bool hasIcon = !mb->iconPixmap().isNull();
    if (hasIcon) {
        QLabel *icon = new QLabel(d);
        icon->setPixmap(mb->iconPixmap());
        top->addWidget(icon, 0, Qt::AlignTop);
    }

    // Texto direto na folha, no fundo escuro dela. A versão com área de rolagem
    // deixava o fundo da rolagem bege (cor de papel do tema) e o texto claro sumia;
    // ao abrir uma página, a folha ficava presa atrás do véu "Abrindo…".
    QVBoxLayout *texts = new QVBoxLayout();
    texts->setSpacing(6);
    QLabel *main = nqLabel(prepare(mb->text()), "nqItem", d, true);
    main->setTextFormat(mb->textFormat());
    main->setMinimumWidth(0);
    main->setTextInteractionFlags(Qt::NoTextInteraction);
    texts->addWidget(main);
    if (!mb->informativeText().isEmpty()) {
        QLabel *info = nqLabel(prepare(mb->informativeText()), "nqSmall", d, true);
        info->setMinimumWidth(0);
        texts->addWidget(info);
    }
    top->addLayout(texts, 1);
    root->addLayout(top);

    auto chosen = std::make_shared<QPointer<QAbstractButton>>();
    QHBoxLayout *row = new QHBoxLayout();
    row->setSpacing(10);
    row->addStretch(1);
    const QList<QAbstractButton*> buttons = mb->buttons();
    QAbstractButton *def = mb->defaultButton();
    for (QAbstractButton *src : buttons) {
        const bool isDanger = (src->objectName() == QLatin1String("nqDanger"));
        const bool primary = !isDanger && ((src == def) || buttons.size() == 1);
        QPushButton *b = nqButton(src->text().remove(QLatin1Char('&')), d, primary ? "nqPrimary" : nullptr);
        if (isDanger) b->setStyleSheet(QStringLiteral("color: #ff6b8b; border-color: #4a2933;"));
        QPointer<QAbstractButton> srcGuard(src);
        QObject::connect(b, &QPushButton::clicked, d, [d, chosen, srcGuard]() {
            *chosen = srcGuard;
            d->accept();
        });
        row->addWidget(b);
    }
    root->addLayout(row);
    d->exec();

    if (!mb) return;
    mb->setProperty("nanquimReplacing", false);
    mb->setProperty("nanquimDressed", false);
    QAbstractButton *target = chosen->data();
    if (!target) target = mb->escapeButton();
    const QList<QAbstractButton*> currentButtons = mb->buttons();
    if (!target && currentButtons.size() == 1) target = currentButtons.first();
    if (target) target->click();
    else mb->reject();
}

// Estilo completo para janelas e diálogos do próprio Krita (recuperação de
// salvamento automático, propriedades, redimensionar, filtros, etc.): mesma
// paleta, mesma fonte e botões confortáveis para o dedo, sem a moldura branca
// do Android nem os sublinhados de atalho do desktop.
const char *KRITA_DIALOG_STYLE =
    "QDialog { background: #2e2d29; border: 1px solid #5a574f; border-radius: 14px; color: #eeeae0; }"
    "QDialog QWidget { color: #eeeae0; }"
    "QDialog QLabel { color: #eeeae0; font-size: 14px; background: transparent; }"
    "QDialog QPushButton { min-height: 44px; min-width: 96px; padding: 0 18px; border-radius: 10px;"
    "  border: 1px solid #4a4842; background: #34332e; color: #eeeae0; font-size: 14px; font-weight: 600; }"
    "QDialog QPushButton:pressed { background: #3a3934; border-color: #3e8e7e; }"
    "QDialog QPushButton:disabled { color: #7a766d; }"
    "QDialog QPushButton#nqPrimary, QDialog QPushButton:default { border: none; color: #ffffff; font-weight: 700; background: #2f7568; }"
    "QDialog QRadioButton, QDialog QCheckBox { color: #eeeae0; font-size: 14px; spacing: 10px; padding: 6px 4px; }"
    "QDialog QRadioButton::indicator { width: 20px; height: 20px; border-radius: 10px; border: 2px solid #7a766d; background: #24231f; }"
    "QDialog QRadioButton::indicator:checked { background: #2f7568; border-color: #6fbfad; image: nq-ponto; }"
    "QDialog QCheckBox::indicator { width: 20px; height: 20px; border-radius: 6px; border: 2px solid #7a766d; background: #24231f; }"
    "QDialog QCheckBox::indicator:checked { background: #2f7568; border-color: #6fbfad; image: nq-visto; }"
    "QDialog QLineEdit, QDialog QSpinBox, QDialog QDoubleSpinBox, QDialog QComboBox, QDialog QPlainTextEdit, QDialog QTextEdit {"
    "  min-height: 44px; padding: 4px 8px; border-radius: 10px; border: 1px solid #524f48; background: #24231f; color: #eeeae0; font-size: 14px; }"
    "QDialog QLineEdit:focus, QDialog QSpinBox:focus, QDialog QDoubleSpinBox:focus { border: 2px solid #3e8e7e; }"
    "QDialog QComboBox::drop-down { border: none; width: 28px; }"
    "QDialog QComboBox::down-arrow { image: nq-desce; width: 12px; height: 12px; }"
    "QDialog QSpinBox, QDialog QDoubleSpinBox { padding: 4px 0 4px 8px; }"
    "QDialog QAbstractSpinBox::up-button { subcontrol-origin: border; subcontrol-position: top right; width: 18px; height: 22px; border: none; background: transparent; }"
    "QDialog QAbstractSpinBox::down-button { subcontrol-origin: border; subcontrol-position: bottom right; width: 18px; height: 22px; border: none; background: transparent; }"
    "QDialog QAbstractSpinBox::up-arrow { image: nq-sobe; width: 10px; height: 10px; }"
    "QDialog QAbstractSpinBox::down-arrow { image: nq-desce; width: 10px; height: 10px; }"
    "QDialog QAbstractItemView { background: #24231f; alternate-background-color: #2e2d29; border: 1px solid #4a4842; border-radius: 10px; color: #eeeae0; outline: 0; }"
    "QDialog QAbstractItemView::item { padding: 8px 10px; border-radius: 6px; color: #eeeae0; }"
    "QDialog QGroupBox { border: 1px solid #4a4842; border-radius: 10px; margin-top: 18px; padding: 10px 8px 8px; }"
    "QDialog QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #a8a398; font-weight: 600; }"
    "QDialog QTabBar::tab { background: transparent; color: #a8a398; padding: 8px 14px; border: none; font-weight: 600; }"
    "QDialog QTabBar::tab:selected { color: #eeeae0; border-bottom: 2px solid #3e8e7e; }";

// Reescreve textos engessados ou em português de Portugal das janelas do Krita
// para a voz direta do Nanquim.
QString rewriteKritaDialogText(QString s)
{
    if (s.isEmpty()) return s;
    s.replace(QStringLiteral("Um salvamento automático para este arquivo existe. Como desejas proceder?"),
              QStringLiteral("Existe uma cópia automática mais recente deste arquivo. Como você quer continuar?"));
    s.replace(QStringLiteral("Como desejas proceder?"),
              QStringLiteral("Como você quer continuar?"));
    s.replace(QStringLiteral("Aviso: se você descartar o salvamento automático agora, ele será removido."),
              QStringLiteral("Se descartar agora, essa cópia será apagada."));
    s.replace(QStringLiteral("Abrir o arquivo do salvamento automático"),
              QStringLiteral("Abrir salvamento automático (mais recente)"));
    s.replace(QStringLiteral("Descartar o salvamento automático, abrir o arquivo principal"),
              QStringLiteral("Descartar cópia e abrir arquivo salvo"));
    s.replace(QStringLiteral("Desejas "), QStringLiteral("Você quer "));
    s.replace(QStringLiteral("desejas "), QStringLiteral("você quer "));
    return s;
}

void dressKritaDialog(QDialog *dlg, KisMainWindow *mw)
{
    if (!dlg) return;
#if NANQUIM_HAS_KACCEL
    KAcceleratorManager::setNoAccel(dlg);
#endif
    const NanquimTheme::Palette &tp = NanquimTheme::palette();
    const QString selItemRule = QStringLiteral(
        " QDialog QAbstractItemView { selection-background-color: %1; selection-color: %2; color: %2; }"
        " QDialog QAbstractItemView::item:selected { background: %1; color: %2; border-left: 3px solid %3; }")
        .arg(tp.accentTint.name(), tp.text.name(), NanquimTheme::layerSelectBarColor().name());

    if (dlg->styleSheet().isEmpty() || dlg->property("nanquimDialogStyled").toBool()) {
        dlg->setProperty("nanquimDialogStyled", true);
        dlg->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(KRITA_DIALOG_STYLE)) + selItemRule);
    }

    QPalette pal = dlg->palette();
    pal.setColor(QPalette::Window, tp.surface);
    pal.setColor(QPalette::Base, tp.bg);
    pal.setColor(QPalette::AlternateBase, tp.elevated);
    pal.setColor(QPalette::Button, tp.elevated);
    pal.setColor(QPalette::WindowText, tp.text);
    pal.setColor(QPalette::Text, tp.text);
    pal.setColor(QPalette::ButtonText, tp.text);
    pal.setColor(QPalette::Highlight, NanquimTheme::layerSliderColor());
    pal.setColor(QPalette::HighlightedText, tp.text);
    dlg->setPalette(pal);
    dlg->setAutoFillBackground(true);
    dlg->setFont(NanquimTheme::uiFont());

    // limpa textos PT-PT e tira sublinhados de atalho (&) dos botões no tablet
    for (QLabel *lbl : dlg->findChildren<QLabel*>()) {
        if (!lbl || lbl->text().isEmpty()) continue;
        const QString cleaned = rewriteKritaDialogText(lbl->text());
        if (cleaned != lbl->text()) lbl->setText(cleaned);
    }
    for (QAbstractButton *btn : dlg->findChildren<QAbstractButton*>()) {
        if (!btn) continue;
        QString txt = rewriteKritaDialogText(btn->text());
        txt.remove(QLatin1Char('&'));
        if (txt != btn->text()) btn->setText(txt);
    }
    // garante que nenhum acelerador (&) volte depois do Show (KDE/KXmlGui)
    QPointer<QDialog> dlgGuard(dlg);
    QTimer::singleShot(0, dlg, [dlgGuard]() {
        if (!dlgGuard) return;
#if NANQUIM_HAS_KACCEL
        KAcceleratorManager::setNoAccel(dlgGuard);
#endif
        for (QAbstractButton *btn : dlgGuard->findChildren<QAbstractButton*>()) {
            if (!btn) continue;
            if (btn->text().contains(QLatin1Char('&'))) {
                btn->setText(btn->text().remove(QLatin1Char('&')));
            }
        }
    });
    for (QDialogButtonBox *box : dlg->findChildren<QDialogButtonBox*>()) {
        if (!box) continue;
        for (QAbstractButton *btn : box->buttons()) {
            const QDialogButtonBox::ButtonRole role = box->buttonRole(btn);
            if (role == QDialogButtonBox::AcceptRole || role == QDialogButtonBox::YesRole) {
                btn->setObjectName(QStringLiteral("nqPrimary"));
                btn->style()->unpolish(btn);
                btn->style()->polish(btn);
            }
        }
    }

    // respiro interno e centralização segura dentro da janela do tablet
    if (QLayout *lay = dlg->layout()) {
        const QMargins m = lay->contentsMargins();
        if (m.left() < 16 || m.top() < 16) lay->setContentsMargins(20, 18, 20, 18);
    }
    if (mw) {
        if (OpeningVeil *veil = dynamic_cast<OpeningVeil*>(mw->findChild<QWidget*>(QStringLiteral("nanquimOpeningVeil")))) {
            veil->fadeAndClose();
        }
        const int maxW = qMax(320, mw->width() - 48);
        const int maxH = qMax(240, mw->height() - 48);
        dlg->setMaximumSize(maxW, maxH);
        dlg->adjustSize();
        const QRect g = mw->geometry();
        const int x = g.x() + qMax(16, (g.width() - dlg->width()) / 2);
        const int y = g.y() + qMax(16, (g.height() - dlg->height()) / 2);
        dlg->move(x, y);
    }
}

class MessageStyler : public QObject
{
public:
    using QObject::QObject;
    /// menus e dicas já nascem com o estilo do aplicativo e o canto limpo
    static void dressMenu(QWidget *w)
    {
        if (w->testAttribute(Qt::WA_WState_Created) || w->property("nanquimRound").toBool()) return;
        w->setProperty("nanquimRound", true);
        // no Windows a sombra é quadrada, e só janela sem moldura pode ter canto transparente
        w->setWindowFlags(w->windowFlags() | Qt::NoDropShadowWindowHint | Qt::FramelessWindowHint);
        RoundWindow::on(w, true);
        if (!w->inherits("QMenu")) return;
        w->setProperty("nanquimMenuGen", NanquimTheme::state().generation);
        w->setStyleSheet(NanquimTheme::unifiedMenuStyle());
        w->setFont(NanquimTheme::uiFont());
    }
protected:
    bool eventFilter(QObject *obj, QEvent *e) override
    {
        if (e->type() != QEvent::Polish && e->type() != QEvent::Show && e->type() != QEvent::StyleChange) return false;
        QWidget *w = qobject_cast<QWidget*>(obj);
        if (!w) return false;
        // Dica fosca, sem a borda branca dura. O estilo vai só na dica: posto no aplicativo
        // inteiro, o Qt repassava por todas as janelas a cada troca de tema e fechava o
        // Nanquim quando uma delas se refazia no meio (kritacrash.log de 19/12). O Qt apaga
        // o estilo da dica ao mudar de botão, por isso o StyleChange.
        if (e->type() != QEvent::Polish && w->inherits("QTipLabel")) {
            const QString qss = NanquimTheme::tooltipStyle();
            if (w->styleSheet() != qss) {
                w->setStyleSheet(qss);
                w->resize(w->sizeHint());
            }
            return false;
        }
        if (e->type() == QEvent::StyleChange) return false;
        if (e->type() == QEvent::Polish && (w->inherits("QMenu") || w->inherits("QTipLabel"))) {
            dressMenu(w);
            return false;
        }
        // o Show pega as barras que nasceram antes deste filtro (painel de pincéis)
        if (w->inherits("QScrollBar")) {
            if (w->styleSheet().isEmpty()) {
                w->setProperty("nanquimScrollBar", true);
                w->setStyleSheet(NanquimTheme::scrollBarStyle());
            }
            return false;
        }
        // Esconde o banner cru do Krita com caminho /storage/emulated/0/... durante autosave
        // (a barra do topo do Nanquim já mostra "Salvando, pode continuar desenhando").
        if (e->type() == QEvent::Show && !isClassicMode() && w->inherits("KisFloatingMessage")) {
            KisMainWindow *mw = qobject_cast<KisMainWindow*>(parent());
            KisView *v = mw ? mw->activeView() : nullptr;
            KisDocument *doc = v ? v->document() : nullptr;
            if (doc && (doc->isAutosaving() || doc->isSaving())) {
                QPointer<QWidget> wg(w);
                QTimer::singleShot(0, w, [wg]() { if (wg) wg->hide(); });
                return false;
            }
        }
        if (!w->isWindow()) return false;
        // folhas próprias do Nanquim e seletores nativos não entram aqui
        if (w->objectName() == QLatin1String("nanquimSheet")) return false;
        if (w->inherits("QFileDialog") || w->inherits("QColorDialog") || w->inherits("QFontDialog")) return false;

        const bool box = w->inherits("QMessageBox");
        const bool input = w->inherits("QInputDialog");
        QDialog *genericDlg = (!box && !input) ? qobject_cast<QDialog*>(w) : nullptr;
        if (!box && !input && !genericDlg) return false;

        if (e->type() == QEvent::Polish) {
            if (w->property("nanquimStyled").toBool()) return false;
            w->setProperty("nanquimStyled", true);
#if NANQUIM_HAS_KACCEL
            KAcceleratorManager::setNoAccel(w);
#endif
            // Canto redondo de verdade. Aqui a janela já foi criada, tarde para o fundo transparente:
            // ela é recortada. No Android, que não recorta, as perguntas pintam sobre fundo transparente.
#ifdef Q_OS_ANDROID
            if (!genericDlg) RoundWindow::on(w);
#else
            if (!genericDlg || w->styleSheet().isEmpty()) cutSheetCorners(static_cast<QDialog*>(w));
#endif
            // sem a moldura branca do sistema em volta (mesmo se o Krita já criou o winId antes do Polish)
            if (!w->isVisible() && !(w->windowFlags() & Qt::FramelessWindowHint)) {
                w->setWindowFlags((w->windowFlags() | Qt::FramelessWindowHint) & ~Qt::WindowTitleHint);
            }
            w->setAttribute(Qt::WA_StyledBackground);
            w->setFont(NanquimTheme::uiFont());
            if (genericDlg) {
                if (w->styleSheet().isEmpty()) {
                    w->setProperty("nanquimDialogStyled", true);
                    w->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(KRITA_DIALOG_STYLE)));
                }
            } else if (w->styleSheet().isEmpty()) {
                w->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(MESSAGE_STYLE)));
            }
            return false;
        }
        if (w->property("nanquimDressed").toBool()) return false;
        w->setProperty("nanquimDressed", true);
        if (box) {
            QMessageBox *mb = static_cast<QMessageBox*>(w);
            dressMessageBox(mb);
            KisUsageLogger::log(QStringLiteral("[Nanquim] QMessageBox exibida: %1").arg(mb->text().left(160)));
            KisMainWindow *mw = qobject_cast<KisMainWindow*>(parent());
            // caixas com caixa de seleção ou detalhes ficam nativas (são raras)
            // durante a abertura de uma página fica a caixa nativa: a troca nunca pode travar a abertura
            QWidget *veilWidget = mw ? mw->findChild<QWidget*>(QStringLiteral("nanquimOpeningVeil")) : nullptr;
            const bool opening = veilWidget != nullptr;
            // o véu da abertura sai da frente para a caixa aparecer; a abertura continua depois da resposta
            if (OpeningVeil *veil = dynamic_cast<OpeningVeil*>(veilWidget)) veil->fadeAndClose();
            if (mw && !opening && !mb->checkBox() && mb->detailedText().isEmpty() && !mb->buttons().isEmpty()
                    && !mb->property("nanquimReplacing").toBool()) {
                mb->setWindowOpacity(0.0);
                mb->resize(1, 1);
                mb->move(-20000, -20000);
                QPointer<QMessageBox> mbGuard(mb);
                QPointer<KisMainWindow> mwGuard(mw);
                QTimer::singleShot(0, mb, [mbGuard, mwGuard]() { replaceMessageBox(mbGuard, mwGuard); });
            }
        } else if (QInputDialog *in = qobject_cast<QInputDialog*>(w)) {
            const QString cancel = in->cancelButtonText().remove(QLatin1Char('&'));
            if (cancel.compare(QLatin1String("Cancel"), Qt::CaseInsensitive) == 0) in->setCancelButtonText(i18n("Cancelar"));
            Q_FOREACH (QAbstractButton *b, in->findChildren<QAbstractButton*>()) b->setIcon(QIcon());
            if (in->labelText() == QLatin1String("Save As:")) in->setLabelText(i18n("Salvar como:"));
        } else if (genericDlg) {
            KisMainWindow *mw = qobject_cast<KisMainWindow*>(parent());
            dressKritaDialog(genericDlg, mw);
        }
        return false;
    }
};

// ---------------------------------------------------------------------------
// Aviso de memória: páginas muito grandes fazem o Android fechar o app
// ---------------------------------------------------------------------------
qint64 estimateImageBytes(KisImageSP image)
{
    if (!image) return 0;
    const qint64 pixels = qint64(image->width()) * image->height();
    const int pixelSize = image->colorSpace() ? int(image->colorSpace()->pixelSize()) : 4;
    int layers = 1;   // a projeção
    std::function<void(KisNodeSP)> walk = [&](KisNodeSP node) {
        for (KisNodeSP child = node->firstChild(); child; child = child->nextSibling()) {
            if (child->paintDevice() && child->inherits("KisPaintLayer")) layers++;
            walk(child);
        }
    };
    walk(image->root());
    return pixels * pixelSize * layers;
}

void showMemoryWarning(KisMainWindow *mw, KisView *view)
{
    if (!mw || !view || !view->image() || !view->document()) return;
    static QSet<QString> warned;
    const QString key = view->document()->path().isEmpty() ? view->document()->caption() : view->document()->path();
    if (warned.contains(key)) return;
    const qint64 bytes = estimateImageBytes(view->image());
    const qint64 limit = qint64(1200) * 1024 * 1024;
    if (bytes < limit) return;
    warned.insert(key);

    QDialog *d = makeSheet(mw, 560);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(26, 22, 26, 22);
    root->setSpacing(14);
    root->addLayout(sheetHeader(d, i18n("Cuidado com a memória"),
                                i18n("Esta página usa cerca de %1 GB", QString::number(bytes / (1024.0 * 1024 * 1024), 'f', 1))));
    root->addWidget(nqLabel(i18n("O tablet pode fechar o Nanquim ao transformar ou liquidificar uma página deste tamanho. "
                                 "Aliviar a página tira o que pesa sem mudar o desenho. Juntar camadas prontas ou reduzir para 600 dpi também ajuda."),
                            "nqBody", d, true));
    QProgressBar *bar = new QProgressBar(d);
    bar->setRange(0, 100);
    bar->setValue(qBound(10, int(100.0 * bytes / (2.0 * limit)), 100));
    bar->setTextVisible(false);
    bar->setFixedHeight(10);
    bar->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("QProgressBar { background: #4a4842; border: none; border-radius: 5px; }"
                                      "QProgressBar::chunk { background: #e6b45a; border-radius: 5px; }")));
    root->addWidget(bar);
    QHBoxLayout *actions = new QHBoxLayout();
    actions->setSpacing(8);
    QPushButton *reduce = nqButton(i18n("Reduzir a página…"), d);
    QPushButton *light = nqButton(i18n("Aliviar página"), d, "nqPrimary");
    QPushButton *ok = nqButton(i18n("Agora não"), d);
    actions->addWidget(reduce);
    actions->addStretch(1);
    actions->addWidget(ok);
    actions->addWidget(light);
    root->addLayout(actions);
    QObject::connect(ok, &QPushButton::clicked, d, &QDialog::accept);
    QObject::connect(light, &QPushButton::clicked, d, [mw, d]() {
        d->accept();
        showPageLightSheet(mw);
    });
    QObject::connect(reduce, &QPushButton::clicked, d, [mw, d]() {
        d->accept();
        if (QAction *a = act(mw, "imagesize")) a->trigger();
    });
    d->open();
}

void showMemoryManagerSheet(KisMainWindow *mw)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    if (!view || !view->image() || !view->document()) {
        showToast(mw, i18n("Abra uma página para ver o uso de memória"));
        return;
    }
    KisImageSP image = view->image();
    KisDocument *doc = view->document();
    const KisMemoryStatisticsServer::Statistics st =
        KisMemoryStatisticsServer::instance()->fetchMemoryStatistics(image);
    const int undoSteps = doc->undoStack() ? doc->undoStack()->count() : 0;

    auto fmtBytes = [](qint64 b) -> QString {
        if (b < 0) b = 0;
        const double mb = b / (1024.0 * 1024.0);
        if (mb >= 1024.0) return QStringLiteral("%1 GiB").arg(mb / 1024.0, 0, 'f', 2);
        return QStringLiteral("%1 MiB").arg(qRound(mb));
    };

    const qint64 hardLimit = st.tilesHardLimit > 0 ? st.tilesHardLimit : qint64(1800) * 1024 * 1024;
    const int pct = qBound(4, int(100.0 * st.realMemorySize / qMax<qint64>(1, hardLimit)), 100);
    const NanquimTheme::Palette &tp = NanquimTheme::palette();
    const QColor barColor = (pct >= 85) ? tp.danger : (pct >= 65 ? tp.warning : tp.accent);

    QDialog *d = makeSheet(mw, 560);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(26, 22, 26, 22);
    root->setSpacing(14);
    root->addLayout(sheetHeader(d, i18n("Memória (RAM) e Swap"),
                                i18n("%1 × %2 px · %3 em RAM agora",
                                     image->width(), image->height(), fmtBytes(st.realMemorySize))));

    QProgressBar *bar = new QProgressBar(d);
    bar->setRange(0, 100);
    bar->setValue(pct);
    bar->setTextVisible(false);
    bar->setFixedHeight(10);
    bar->setStyleSheet(QStringLiteral(
        "QProgressBar { background: %1; border: none; border-radius: 5px; }"
        "QProgressBar::chunk { background: %2; border-radius: 5px; }")
        .arg(tp.line.name(), barColor.name()));
    root->addWidget(bar);

    const QString statsText = i18n(
        "RAM em uso: %1 (teto antes do swap: %2)\n"
        "No disco (swap do Krita): %3\n"
        "Histórico de Desfazer: %4 (%5 passos)\n"
        "Imagem e camadas: %6",
        fmtBytes(st.realMemorySize),
        fmtBytes(hardLimit),
        fmtBytes(st.swapSize),
        fmtBytes(st.historicalMemorySize),
        undoSteps,
        fmtBytes(st.imageSize));
    QLabel *statsLbl = nqLabel(statsText, "nqBody", d, true);
    root->addWidget(statsLbl);

    root->addWidget(nqLabel(
        i18n("Limpar o histórico de Desfazer libera RAM na hora sem alterar seu desenho. "
             "Faça isso antes de usar Transformar ou Liquidificar em páginas grandes."),
        "nqSmall", d, true));

    {
        QPushButton *light = nqButton(i18n("Aliviar página…"), d, "nqPrimary");
        QPointer<KisMainWindow> mwL(mw);
        QObject::connect(light, &QPushButton::clicked, d, [mwL, d]() {
            d->accept();
            if (mwL) showPageLightSheet(mwL);
        });
        root->addWidget(light);
        root->addWidget(nqLabel(i18n("Mostra o peso de cada camada e tira o que não aparece, sem mudar a imagem final."), "nqSmall", d, true));
    }

    // teto de RAM do Krita antes de usar o disco como memória: mais alto = menos troca com o
    // disco (mais rápido), porém mais perto do limite em que o Android fecha o aplicativo.
    // Percentuais sobre a RAM total do aparelho (em um tablet de 6 GB: ~1,8 / 2,3 / 2,7 GiB).
    {
        root->addWidget(nqLabel(
            i18n("Teto de RAM antes de usar o disco. Mais alto deixa a página pesada mais rápida, "
                 "mas aumenta o risco de o Android fechar o app. Vale ao reabrir o Nanquim."),
            "nqSmall", d, true));
        const qreal curHard = KisImageConfig(true).memoryHardLimitPercent();
        struct Level { qreal hard; const char *label; };
        const Level levels[3] = { {32.0, "Seguro"}, {40.0, "Médio"}, {48.0, "Alto"} };
        QHBoxLayout *lv = new QHBoxLayout();
        lv->setSpacing(8);
        QPointer<KisMainWindow> mwG(mw);
        for (const Level &L : levels) {
            const bool on = qAbs(curHard - L.hard) < 1.0;
            QPushButton *b = nqButton(i18n(L.label), d, on ? "nqPrimary" : nullptr);
            const qreal hard = L.hard;
            QObject::connect(b, &QPushButton::clicked, d, [mwG, d, hard]() {
                KisImageConfig icfg(false);
                icfg.setMemoryHardLimitPercent(hard);
                icfg.setMemorySoftLimitPercent(hard * 0.78);
                KSharedConfig::openConfig()->sync();
                d->accept();
                if (mwG) showToast(mwG, i18n("Teto de RAM ajustado: feche e abra o Nanquim para valer"));
            });
            lv->addWidget(b);
        }
        lv->addStretch(1);
        root->addLayout(lv);
    }

    QHBoxLayout *actions = new QHBoxLayout();
    actions->setSpacing(8);
    QPushButton *clearUndo = nqButton(i18n("Limpar Desfazer (%1)", fmtBytes(st.historicalMemorySize)), d);
    clearUndo->setEnabled(undoSteps > 0 || st.historicalMemorySize > 0);
    QPushButton *saveNow = nqButton(i18n("Salvar agora"), d);
    QPushButton *closeBtn = nqButton(i18n("Fechar"), d);
    actions->addWidget(clearUndo);
    actions->addWidget(saveNow);
    actions->addStretch(1);
    actions->addWidget(closeBtn);
    root->addLayout(actions);

    QPointer<KisMainWindow> mwGuard(mw);
    QPointer<KisDocument> docGuard(doc);
    QObject::connect(clearUndo, &QPushButton::clicked, d, [mwGuard, docGuard, d]() {
        if (docGuard) {
            docGuard->clearUndoHistory();
        }
        d->accept();
        if (mwGuard) {
            showToast(mwGuard, i18n("Histórico de Desfazer limpo — memória liberada"));
        }
    });
    QObject::connect(saveNow, &QPushButton::clicked, d, [mwGuard, d]() {
        d->accept();
        if (mwGuard) {
            if (QAction *a = act(mwGuard, "file_save")) a->trigger();
        }
    });
    QObject::connect(closeBtn, &QPushButton::clicked, d, &QDialog::accept);
    d->open();
}

// ---------------------------------------------------------------------------
// Sobre e créditos
// ---------------------------------------------------------------------------
void showAbout(KisMainWindow *mw)
{
    QDialog *d = makeSheet(mw, 940, 580);
    QHBoxLayout *root = new QHBoxLayout(d);
    root->setContentsMargins(1, 1, 1, 1);
    root->setSpacing(0);

    // arte do Krita (a mesma da abertura), cortada para a coluna
    const int artW = qMin(400, d->width() / 2 - 40);
    const int artH = d->height() - 2;
    QLabel *art = new QLabel(d);
    art->setFixedSize(artW, artH);
    QPixmap src(QStringLiteral(":/splash/hd.jpg"));
    if (src.isNull()) src.load(QStringLiteral(":/splash/0.png")); // no computador a abertura vem neste nome
    QPixmap canvas(artW, artH);
    canvas.fill(Qt::transparent);
    {
        QPainter g(&canvas);
        QPainterPath shape; // acompanha os dois cantos da esquerda da janela
        shape.addRoundedRect(QRectF(0, 0, artW + 20, artH), 13, 13);
        g.setClipPath(shape);
        g.fillRect(canvas.rect(), NanquimTheme::palette().bg);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        g.setRenderHint(QPainter::Antialiasing);
        if (!src.isNull()) {
            const QPixmap scaled = src.scaledToHeight(artH, Qt::SmoothTransformation);
            const int sx = qMax(0, (scaled.width() - artW) / 2 - scaled.width() / 8);
            g.drawPixmap(0, 0, scaled, sx, 0, artW, artH);
        }
        QLinearGradient fade(0, artH * 0.45, 0, artH);
        fade.setColorAt(0, nqAlpha(NanquimTheme::palette().bg, 0));
        fade.setColorAt(1, nqAlpha(NanquimTheme::palette().bg, 235));
        g.fillRect(QRect(0, 0, artW, artH), fade);
        g.drawPixmap(28, artH - 116, renderSvg(QLatin1String(DROP_SVG), QSize(56, 56)));
        g.drawPixmap(96, artH - 113, brandWordmark(32, NanquimTheme::palette().text)); // a mesma marca da galeria
        QFont f = NanquimTheme::uiFont();
        f.setPixelSize(12);
        f.setWeight(QFont::Normal);
        g.setFont(f);
        g.setPen(NanquimTheme::palette().textMuted);
        g.drawText(QRect(96, artH - 76, artW - 110, 22), Qt::AlignLeft | Qt::AlignVCenter, i18n("Desenho e quadrinhos no tablet"));
        f.setPixelSize(11);
        g.setFont(f);
        g.setPen(QColor(0x8a, 0x85, 0x7b));
        g.drawText(QRect(28, artH - 40, artW - 40, 20), Qt::AlignLeft | Qt::AlignVCenter, i18n("Arte: Tyson Tan · CC BY-SA"));
    }
    art->setPixmap(canvas);
    root->addWidget(art, 0, Qt::AlignTop);

    QWidget *right = new QWidget(d);
    QVBoxLayout *rl = new QVBoxLayout(right);
    rl->setContentsMargins(34, 28, 28, 24);
    rl->setSpacing(14);
    rl->addLayout(sheetHeader(d, i18n("Sobre e créditos"), QString()));
    rl->addWidget(nqLabel(i18n("O Nanquim existe porque o Krita existe. Cada traço passa pelo motor de pintura que a "
                               "comunidade do Krita constrói há mais de vinte anos; aqui só mudamos a casca, para quem "
                               "desenha quadrinhos no tablet."), "nqBody", right, true));
    struct Credit { const char *badge; const char *name; const char *info; const char *license; };
    const Credit credits[] = {
        {"K", "Krita", "Motor de pintura, pincéis e formato .kra · comunidade KDE", "GNU GPL"},
        {"TT", "Tyson Tan", "Arte da abertura e a mascote Kiki", "CC BY-SA"},
        {"MS", "u/Mandoart-Studios", "Inspiração do Modo Foco (redesign do Krita no r/krita; arte de fundo original por Sad_Tea)", "Design"},
        {"JS", "u/JuhoSprite", "Inspiração do Modo Normal, retícula e personalização de cores/painéis (r/krita)", "Design"},
        {"A", "Atkinson Hyperlegible Next", "Fonte da interface e da marca · Braille Institute", "SIL OFL"},
        {"M", "Montserrat", "Textos dos balões · Julieta Ulanovsky", "SIL OFL"},
        {"N", "Nanquim", "Interface de tablet, capítulos, balões e time-lapse", "GNU GPL"},
    };
    QScrollArea *scroll = new QScrollArea(right);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored); // rola só a lista; a altura dela não pede uma janela maior
    scroll->setMinimumHeight(120);
    KisKineticScroller::createPreconfiguredScroller(scroll);
    QWidget *listHost = new QWidget(scroll);
    listHost->setAutoFillBackground(false);
    QVBoxLayout *ll = new QVBoxLayout(listHost);
    ll->setContentsMargins(0, 0, 8, 0);
    ll->setSpacing(6);
    const NanquimTheme::Palette &tp = NanquimTheme::palette();
    const QString badgeStyle = QStringLiteral("background: %1; border-radius: 10px; color: %2; font-size: 14px; font-weight: 700;")
                               .arg(tp.elevated.name(), tp.accentLight.name());
    for (const Credit &c : credits) {
        QWidget *row = new QWidget(listHost);
        row->setMinimumHeight(54);
        QHBoxLayout *l = new QHBoxLayout(row);
        l->setContentsMargins(0, 4, 0, 4);
        l->setSpacing(14);
        QLabel *badge = new QLabel(QString::fromUtf8(c.badge), row);
        badge->setFixedSize(42, 42);
        badge->setAlignment(Qt::AlignCenter);
        badge->setStyleSheet(badgeStyle);
        QVBoxLayout *t = new QVBoxLayout();
        t->setSpacing(2);
        t->addWidget(nqLabel(QString::fromUtf8(c.name), "nqItem", row));
        t->addWidget(nqLabel(i18n(c.info), "nqSmall", row, true));
        l->addWidget(badge);
        l->addLayout(t, 1);
        l->addWidget(nqLabel(QString::fromUtf8(c.license), "nqSmall", row));
        ll->addWidget(row);
        ll->addWidget(nqDivider(listHost));
    }
    ll->addStretch(1);
    scroll->setWidget(listHost);
    rl->addWidget(scroll, 1);
    QHBoxLayout *actions = new QHBoxLayout();
    actions->setSpacing(8);
    QPushButton *support = nqButton(i18n("Apoiar o Krita"), right, "nqPrimary");
    QPushButton *code = nqButton(i18n("Código do Nanquim"), right);
    QPushButton *krita = nqButton(i18n("Sobre o Krita"), right, "nqGhost");
    actions->addWidget(support);
    actions->addWidget(code);
    actions->addWidget(krita);
    actions->addStretch(1);
    rl->addLayout(actions);
    root->addWidget(right, 1);

    QObject::connect(support, &QPushButton::clicked, d, []() {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://krita.org/en/donations/")));
    });
    QObject::connect(code, &QPushButton::clicked, d, []() {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/isaiasdaniel290308-bot/Nanquim")));
    });
    QObject::connect(krita, &QPushButton::clicked, d, [mw, d]() {
        d->accept();
        if (QAction *a = act(mw, "help_about_app")) a->trigger();
    });
    d->open();
}

// guia em português simples de camadas, máscaras e ajustes (aberto pelo "Mais" das Camadas)
void showLayersGuideSheet(KisMainWindow *mw)
{
    if (!mw) return;
    QDialog *d = makeSheet(mw, 640, 720);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(26, 22, 26, 22);
    root->setSpacing(12);
    root->addLayout(sheetHeader(d, i18n("Camadas e máscaras"),
                                i18n("O que cada botão faz, em poucas palavras")));

    struct Item { const char *title; const char *body; };
    const Item items[] = {
        {"Camada de traço",
         "Guarda cada linha que você desenha, com qualquer pincel que não misture tinta. Com a borracha na mão, "
         "escolha embaixo da página: Até o cruzamento apaga a sobra da linha até onde ela encontra outra, e Traço "
         "inteiro apaga a linha toda. Corrigir linha puxa, empurra (como o Liquidificar, mas sem borrar), engrossa, afina, suaviza e liga as linhas, e em Escolher "
         "dá para mover, girar, aumentar e trocar a cor ou o pincel. Ao mudar de tamanho, com Transformar ou na "
         "imagem inteira, as linhas são pintadas de novo e não borram. Botão: + Traço. Pinte a cor em outra camada."},
        {"Máscara de camada",
         "Esconde partes de uma camada sem apagar nada. Na máscara, pinte de preto onde quer esconder e de "
         "branco onde quer mostrar. Errou? Pinte ao contrário e a parte volta. Botão: Máscara → Máscara de camada."},
        {"Máscara de degradê",
         "É uma máscara de camada com um degradê, para a camada sumir aos poucos. Botão: Máscara → Máscara de "
         "degradê. A ferramenta Degradê abre sozinha: arraste no quadro, e o branco revela e o preto esconde."},
        {"Máscara de corte",
         "A camada só aparece onde há tinta nas camadas de baixo, no mesmo grupo. Serve para pintar cor e sombra "
         "dentro de uma forma sem sair do contorno. Coloque a base e as camadas recortadas juntas num grupo. "
         "O botão Máscara de corte liga e desliga na camada ativa."},
        {"Máscara de colorização",
         "Pinta as cores chapadas dentro do contorno com poucos riscos. Passos: 1) deixe o contorno limpo e "
         "fechado numa camada; 2) com essa camada selecionada, toque em Máscara → Máscara de colorização; "
         "3) escolha uma cor e faça um risco curto dentro de cada área (pele, cabelo, roupa), usando uma cor "
         "por área; 4) nas Opções da ferramenta (menu …), toque em Atualizar e espere; 5) se a cor vazar para "
         "fora, há uma falha no contorno: feche a linha e atualize de novo. Quando gostar, abra o menu da "
         "máscara e converta em camada de pintura para guardar o resultado. Em páginas gigantes isso pesa: "
         "faça um quadro por vez."},
        {"Máscara de filtro",
         "Aplica um filtro (desfoque, ajuste de cor) só onde você pinta de branco na máscara."},
        {"Ajustes e Mapa de degradê",
         "Uma camada de ajuste muda a cor de tudo que está abaixo dela sem tocar no desenho, e você pode "
         "desligá-la quando quiser. O Mapa de degradê troca os tons de cinza por um degradê de cores, das "
         "sombras às luzes. Para valer só numa camada, ponha as duas num grupo ou use a Máscara de corte."},
        {"Preenchimento",
         "Cria uma camada de cor sólida, degradê ou padrão que você pode editar depois."},
        {"Travar alfa",
         "Trava a transparência: o pincel só pinta onde a camada já tem tinta."},
        {"Peso na memória",
         "Cada camada do tamanho da página usa RAM. Junte as que já estão prontas e evite deixar várias "
         "camadas de retícula da página inteira abertas ao mesmo tempo."},
    };

    QScrollArea *scroll = new QScrollArea(d);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    KisKineticScroller::createPreconfiguredScroller(scroll);
    QWidget *host = new QWidget(scroll);
    host->setAutoFillBackground(false);
    QVBoxLayout *hl = new QVBoxLayout(host);
    hl->setContentsMargins(0, 0, 8, 0);
    hl->setSpacing(14);
    for (const Item &it : items) {
        hl->addWidget(nqLabel(QStringLiteral("<b>%1</b>").arg(i18n(it.title)), "nqBody", host, true));
        hl->addWidget(nqLabel(i18n(it.body), "nqSmall", host, true));
    }
    hl->addStretch(1);
    scroll->setWidget(host);
    root->addWidget(scroll, 1);

    QPushButton *closeBtn = nqButton(i18n("Fechar"), d, "nqPrimary");
    QObject::connect(closeBtn, &QPushButton::clicked, d, &QDialog::accept);
    QHBoxLayout *foot = new QHBoxLayout();
    foot->addStretch(1);
    foot->addWidget(closeBtn);
    root->addLayout(foot);
    d->open();
}
