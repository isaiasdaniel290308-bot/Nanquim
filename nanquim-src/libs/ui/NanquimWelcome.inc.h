/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Pincéis do Nanquim: uma etiqueta com pincéis leves (motor nativo do Krita),
// escolhidos para rascunho, arte-final e retícula. Criada uma vez; os pincéis
// MyPaint, mais pesados, continuam disponíveis em "Tudo".
// ---------------------------------------------------------------------------
void setupNanquimBrushes(KisMainWindow *mw)
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    if (cfg.readEntry("brushSetV1", false)) return;

    const QStringList files = {
        QStringLiteral("c)_Pencil-2.kpp"),            // rascunho
        QStringLiteral("c)_Pencil-1_Hard.kpp"),
        QStringLiteral("c)_Pencil-4_Soft.kpp"),
        QStringLiteral("c)_Pencil-6_Quick_Shade.kpp"),
        QStringLiteral("d)_Ink-1_Precision.kpp"),     // arte-final
        QStringLiteral("d)_Ink-2_Fineliner.kpp"),
        QStringLiteral("d)_Ink-3_Gpen.kpp"),
        QStringLiteral("d)_Ink-4_Pen_Rough.kpp"),
        QStringLiteral("d)_Ink-7_Brush_Rough.kpp"),
        QStringLiteral("e)_Marker_Details.kpp"),      // preto chapado e cinzas
        QStringLiteral("b)_Basic-5_Size_default.kpp"),
        QStringLiteral("b)_Airbrush_Soft.kpp"),
        QStringLiteral("y)_Screentone_Pressure.kpp"), // retícula
        QStringLiteral("y)_Screentones_Regular.kpp"),
        QStringLiteral("a)_Eraser_Circle.kpp"),       // borrachas
        QStringLiteral("a)_Eraser_Small.kpp"),
        QStringLiteral("a)_Eraser_Soft.kpp"),
    };
    KisPaintOpPresetResourceServer *server = KisResourceServerProvider::instance()->paintOpPresetServer();
    QVector<KoResourceSP> resources;
    KisPaintOpPresetSP pencil;
    Q_FOREACH (const QString &file, files) {
        KisPaintOpPresetSP preset = server->resource(QString(), file, QString());
        if (preset) {
            resources << preset;
            if (!pencil) pencil = preset;
        }
    }
    if (resources.isEmpty()) {
        KisUsageLogger::log(QStringLiteral("[Nanquim] pincéis padrão não encontrados; etiqueta não criada"));
        return;
    }
    KisTagModel tags(ResourceType::PaintOpPresets);
    KisTagSP tag = tags.addTag(QStringLiteral("Nanquim"), true, resources);
    if (tag) {
        // a janela de pincéis abre nessa etiqueta; "Tudo" continua a um toque
        KSharedConfig::openConfig()->group("SelectedTags").writeEntry(ResourceType::PaintOpPresets, tag->url());
        if (pencil && mw->viewManager() && mw->viewManager()->canvasResourceProvider()) {
            mw->viewManager()->canvasResourceProvider()->setPaintOpPreset(pencil);
        }
        cfg.writeEntry("brushSetV1", true);
        KisUsageLogger::log(QStringLiteral("[Nanquim] etiqueta de pincéis criada com %1 pincéis").arg(resources.size()));
    }
}

// Favoritos começam com a coluna do protótipo (Caneta G, Maru, Nanquim...), uma vez.
// Depois, quem manda é a estrela da janela de pincéis.
void seedNanquimFavorites(KisMainWindow *mw)
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    if (cfg.readEntry("favoritesSeedV1", false)) return;
    KisTagSP tag = favoritesTag();
    if (!tag) return;
    QVector<int> ids;
    Q_FOREACH (const BrushItem &b, nanquimBrushItems(QString(), true)) {
        if (b.id >= 0) ids << b.id;
    }
    if (ids.isEmpty()) return;   // pacote padrão ainda não carregou: tenta na próxima abertura
    QVector<int> old;
    Q_FOREACH (const KisPaintOpPresetSP &p, favoritePresets()) old << p->resourceId();
    KisTagResourceModel model(ResourceType::PaintOpPresets);
    if (!old.isEmpty()) model.untagResources(tag, old);
    model.tagResources(tag, ids);
    cfg.writeEntry("favoritesSeedV1", true);
    notifyFavoritesChanged(mw);
    KisUsageLogger::log(QStringLiteral("[Nanquim] favoritos iniciais: %1 pincéis").arg(ids.size()));
}

// ---------------------------------------------------------------------------
// Boas-vindas (primeira abertura) e guia rápido
// ---------------------------------------------------------------------------
const char *WELCOME_STYLE =
    "QDialog#nanquimWelcome { background: #2e2d29; border: 1px solid #4a4842; border-radius: 14px; }"
    "QDialog#nanquimWelcome QLabel { color: #eeeae0; background: transparent; }"
    "QLabel#nanquimWelcomeTitle { font-size: 24px; font-weight: 700; }"
    "QLabel#nanquimWelcomeBody { font-size: 14px; color: #cfcabf; }"
    "QLabel#nanquimWelcomeSmall { font-size: 12px; color: #a8a398; }"
    "QLabel#nanquimGuideTitle { font-size: 16px; font-weight: 600; }"
    "QLabel#nanquimGuideText { font-size: 14px; color: #a8a398; }"
    "QPushButton#nanquimPrimary { min-height: 44px; padding: 0 22px; border: none; border-radius: 10px;"
    "  color: #ffffff; font-size: 14px; font-weight: 600;"
    "  background: #2f7568; }"
    "QPushButton#nanquimSecondary { min-height: 44px; padding: 0 18px; border-radius: 10px;"
    "  border: 1px solid #4a4842; background: #34332e; color: #eeeae0; font-size: 14px; }";

QWidget *guideRow(QWidget *parent, const char *svg, const QString &title, const QString &text)
{
    QWidget *row = new QWidget(parent);
    QHBoxLayout *l = new QHBoxLayout(row);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(14);
    QLabel *icon = new QLabel(row);
    icon->setPixmap(svgPixmap(QString::fromUtf8(svg), C_ACCENT, 26));
    icon->setFixedSize(44, 44);
    icon->setAlignment(Qt::AlignCenter);
    icon->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("background: #2a3d38; border-radius: 10px;")));
    QVBoxLayout *t = new QVBoxLayout();
    t->setSpacing(2);
    QLabel *a = new QLabel(title, row);
    a->setObjectName(QStringLiteral("nanquimGuideTitle"));
    QLabel *b = new QLabel(text, row);
    b->setObjectName(QStringLiteral("nanquimGuideText"));
    b->setWordWrap(true);
    t->addWidget(a);
    t->addWidget(b);
    l->addWidget(icon, 0, Qt::AlignTop);
    l->addLayout(t, 1);
    return row;
}

// Canto redondo de verdade nas janelas: fora dele aparece o que está atrás, não um quadradinho
// escuro. O fundo fica transparente, então a janela limpa o seu pedaço (no Android a memória da
// janela não vem zerada) e, se não for menu nem dica, pinta também o próprio estilo.
class RoundWindow : public QObject
{
public:
    static void on(QWidget *w, bool paintsItself = false)
    {
        w->setAttribute(Qt::WA_TranslucentBackground);
        w->installEventFilter(new RoundWindow(w, paintsItself));
    }
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Paint) {
            QWidget *w = static_cast<QWidget*>(o);
            QPainter p(w);
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.fillRect(static_cast<QPaintEvent*>(e)->rect(), Qt::transparent);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            if (!m_paintsItself) {
                QStyleOption opt;
                opt.initFrom(w);
                w->style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, w);
            }
        }
        return false;
    }
private:
    RoundWindow(QWidget *w, bool paintsItself) : QObject(w), m_paintsItself(paintsItself) {}
    const bool m_paintsItself;
};

void showWelcome(KisMainWindow *mw, bool startAtGuide)
{
    QDialog *dlg = new QDialog(mw);
    dlg->setObjectName(QStringLiteral("nanquimWelcome"));
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    RoundWindow::on(dlg);
    dlg->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(WELCOME_STYLE)));
    dlg->setModal(true);
    dlg->setFixedWidth(qMin(680, mw->width() - 80));

    QVBoxLayout *root = new QVBoxLayout(dlg);
    root->setContentsMargins(32, 28, 32, 24);
    root->setSpacing(16);
    QStackedWidget *pages = new QStackedWidget(dlg);
    root->addWidget(pages);

    // --- página 1: a mensagem ------------------------------------------------
    QWidget *p1 = new QWidget(pages);
    QVBoxLayout *l1 = new QVBoxLayout(p1);
    l1->setContentsMargins(0, 0, 0, 0);
    l1->setSpacing(14);
    QHBoxLayout *brand = new QHBoxLayout();
    QLabel *logo = new QLabel(p1);
    logo->setPixmap(renderSvg(QLatin1String(DROP_SVG), QSize(44, 44)));
    QLabel *title = new QLabel(i18n("Bem-vindo ao Nanquim"), p1);
    title->setObjectName(QStringLiteral("nanquimWelcomeTitle"));
    brand->addWidget(logo);
    brand->addSpacing(8);
    brand->addWidget(title, 1);
    l1->addLayout(brand);
    QLabel *body = new QLabel(i18n(
        "O Nanquim nasceu de um carinho antigo pelo Krita. Foi nele que eu aprendi que um programa "
        "de desenho pode ser livre, feito por uma comunidade inteira e, ainda assim, estar à altura "
        "de qualquer trabalho profissional.\n\n"
        "Este aplicativo é a minha forma de agradecer: o mesmo motor de pincéis do Krita, com uma "
        "interface pensada para quem desenha quadrinhos no tablet. Nada aqui existiria sem as pessoas "
        "que constroem o Krita há mais de vinte anos, nem sem a arte do Tyson Tan, que dá rosto ao projeto.\n\n"
        "Se o Nanquim for útil para você, conheça e apoie o Krita em krita.org."), p1);
    body->setObjectName(QStringLiteral("nanquimWelcomeBody"));
    body->setWordWrap(true);
    l1->addWidget(body);
    QLabel *credit = new QLabel(i18n("Nanquim é um projeto independente, não é o Krita oficial. "
                                     "Código livre sob a GNU GPL. Arte da abertura: Tyson Tan (CC BY-SA)."), p1);
    credit->setObjectName(QStringLiteral("nanquimWelcomeSmall"));
    credit->setWordWrap(true);
    l1->addWidget(credit);
    QHBoxLayout *b1 = new QHBoxLayout();
    b1->addStretch(1);
    QPushButton *next = new QPushButton(i18n("Ver o guia rápido"), p1);
    next->setObjectName(QStringLiteral("nanquimPrimary"));
    b1->addWidget(next);
    l1->addLayout(b1);
    pages->addWidget(p1);

    // --- página 2: guia rápido -----------------------------------------------
    QWidget *p2 = new QWidget(pages);
    QVBoxLayout *l2 = new QVBoxLayout(p2);
    l2->setContentsMargins(0, 0, 0, 0);
    l2->setSpacing(12);
    QLabel *gt = new QLabel(i18n("Guia rápido"), p2);
    gt->setObjectName(QStringLiteral("nanquimWelcomeTitle"));
    l2->addWidget(gt);
    l2->addWidget(guideRow(p2, Svg::GALLERY, i18n("Galeria"),
        i18n("Crie uma página pelos modelos (mangá, comic, tirinha) ou toque num desenho recente. "
             "O botão de quatro quadrados volta para cá sem fechar o desenho.")));
    l2->addWidget(guideRow(p2, Svg::PEN, i18n("Ferramentas à esquerda"),
        i18n("Pincel, borracha, balde, seleção, transformar e texto. O botão de pontinhos abre todas as "
             "ferramentas. Embaixo ficam o tamanho e a opacidade do pincel.")));
    l2->addWidget(guideRow(p2, Svg::LAYERS, i18n("Painéis no topo"),
        i18n("Pincéis (a miniatura), cor, camadas, opções, réguas e referência abrem com um toque e "
             "fecham com outro. O menu completo do Krita fica nos três pontinhos.")));
    l2->addWidget(guideRow(p2, Svg::MOVE, i18n("Gestos"),
        i18n("Dois dedos para mover, dar zoom e girar a página. A caneta desenha; o dedo navega.")));
    l2->addWidget(guideRow(p2, Svg::INSERT_IMAGE, i18n("Imagens e pincéis"),
        i18n("Insira uma imagem como camada pelo botão com \"+\". Arquivos .kpp e .bundle abrem direto "
             "no Nanquim pelo \"Abrir com\" do tablet.")));
    l2->addWidget(guideRow(p2, Svg::TIMELAPSE, i18n("Time-lapse"),
        i18n("O Nanquim grava o processo sozinho, sem as pausas. Assista e salve o vídeo em Time-lapse, no menu.")));
    QHBoxLayout *b2 = new QHBoxLayout();
    QPushButton *backBtn = new QPushButton(i18n("Voltar"), p2);
    backBtn->setObjectName(QStringLiteral("nanquimSecondary"));
    QPushButton *done = new QPushButton(i18n("Começar a desenhar"), p2);
    done->setObjectName(QStringLiteral("nanquimPrimary"));
    b2->addWidget(backBtn);
    b2->addStretch(1);
    b2->addWidget(done);
    l2->addLayout(b2);
    pages->addWidget(p2);

    QObject::connect(next, &QPushButton::clicked, pages, [pages]() { pages->setCurrentIndex(1); });
    QObject::connect(backBtn, &QPushButton::clicked, pages, [pages]() { pages->setCurrentIndex(0); });
    QObject::connect(done, &QPushButton::clicked, dlg, &QDialog::accept);
    QObject::connect(dlg, &QDialog::finished, mw, [](int) {
        KSharedConfig::openConfig()->group("Nanquim").writeEntry("welcomeShownV1", true);
    });
    pages->setCurrentIndex(startAtGuide ? 1 : 0);
    dlg->open();
}
