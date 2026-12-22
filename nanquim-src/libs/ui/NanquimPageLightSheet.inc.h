// ---------------------------------------------------------------------------
// Aliviar página: mede quanto cada camada ocupa na memória e tira o que não aparece,
// sem mudar a imagem final. Aprovado no protótipo de 22/12.
//
//  - corta o que passa da folha;
//  - guarda em cinza as camadas que já são cinza (metade da memória);
//  - tira a cópia achatada escondida;
//  - solta os blocos vazios que sobram de coisas apagadas.
//
// Segurança: o arquivo salvo é copiado antes, tudo entra no Desfazer e a imagem final
// é comparada com a de antes. A memória só cai de fato quando o Desfazer é limpo, e
// isso fica para o usuário decidir depois de ver o resultado.
// As contas estão em NanquimPageLight.h (testes/aliviar.cpp).
// ---------------------------------------------------------------------------
struct LightItem {
    KisNodeSP node;
    QString name;
    int pixelSize = 4;
    qint64 inside = 0;    // pixels guardados dentro da folha
    qint64 outside = 0;   // e fora dela
    bool canCrop = false;
    bool canGray = false;
    bool hiddenCopy = false;   // escondida e sem ninguém que dependa dela
    bool flattened = false;
    qint64 now() const { return (inside + outside) * pixelSize; }
};

struct LightOptions {
    bool crop = true;
    bool gray = true;
    bool copy = true;
};

qint64 lightAfter(const LightItem &it, const LightOptions &op)
{
    if (it.flattened && op.copy) return 0;
    const qint64 px = it.inside + (it.canCrop && op.crop ? 0 : it.outside);
    return px * (it.canGray && op.gray ? it.pixelSize / 2 : it.pixelSize);
}

// barra de uma camada: o que ocupa hoje (cinza) e o que vai ocupar (claro)
class LightBar : public QWidget
{
public:
    LightBar(const QString &name, qint64 now, qint64 after, qint64 max, QWidget *parent)
        : QWidget(parent), m_name(name), m_now(now), m_after(after), m_max(qMax<qint64>(1, max))
    {
        m_shown = double(after) / m_max;
        setFixedHeight(36);
    }
    void setAfter(qint64 after)
    {
        if (after == m_after) return;
        m_after = after;
        const double from = m_shown, to = double(after) / m_max;
        QVariantAnimation *a = new QVariantAnimation(this);
        a->setDuration(reducedMotionEnabled() ? 0 : NanquimTheme::Ui::MotionMedium);
        a->setEasingCurve(uiEaseOut());
        a->setStartValue(from);
        a->setEndValue(to);
        QObject::connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_shown = v.toDouble(); update(); });
        a->start(QAbstractAnimation::DeleteWhenStopped);
        update();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        const NanquimTheme::Palette &tp = NanquimTheme::palette();
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        QFont f = font();
        f.setPixelSize(NanquimTheme::Ui::FontSmall);
        g.setFont(f);
        const QString size = m_after < m_now
            ? i18n("%1 para %2", NanquimPageLight::megabytes(m_now), m_after > 0 ? NanquimPageLight::megabytes(m_after) : QStringLiteral("0"))
            : NanquimPageLight::megabytes(m_now);
        const int sw = g.fontMetrics().horizontalAdvance(size);
        g.setPen(tp.textMuted);
        g.drawText(QRect(width() - sw, 0, sw, 20), Qt::AlignRight | Qt::AlignVCenter, size);
        g.setPen(tp.text);
        const QRect nameRect(0, 0, width() - sw - 12, 20);
        g.drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, g.fontMetrics().elidedText(m_name, Qt::ElideRight, nameRect.width()));
        auto bar = [&](double part, const QColor &c) {
            g.setPen(Qt::NoPen);
            g.setBrush(c);
            g.drawRoundedRect(QRectF(0, 23, qMax(part > 0 ? 6.0 : 0.0, part * width()), 6), 3, 3);
        };
        bar(1.0, tp.elevated);
        bar(double(m_now) / m_max, tp.border3);
        bar(m_shown, tp.accent);
    }
private:
    QString m_name;
    qint64 m_now, m_after, m_max;
    double m_shown = 0.0;
};

class PageLightFlow : public QObject
{
public:
    PageLightFlow(KisMainWindow *mw, KisView *view, QDialog *d, QWidget *body, QPushButton *side, QPushButton *main)
        : QObject(d), m_mw(mw), m_doc(view->document()), m_image(view->image()), m_dialog(d), m_body(body), m_side(side), m_main(main)
    {
        m_slot = new QVBoxLayout(m_body);
        m_slot->setContentsMargins(0, 0, 0, 0);
        QObject::connect(m_main, &QPushButton::clicked, this, [this]() { if (m_onMain) m_onMain(); });
        QObject::connect(m_side, &QPushButton::clicked, this, [this]() { if (m_onSide) m_onSide(); });
    }

    void start() { measureAll([this]() { showPlan(); }); }

private:
    // ---- tela
    QVBoxLayout *newContent()
    {
        if (m_content) {
            m_slot->removeWidget(m_content);
            m_content->hide();
            m_content->deleteLater();
        }
        m_refresh.clear();
        m_content = new QWidget(m_body);
        m_slot->addWidget(m_content);
        QVBoxLayout *l = new QVBoxLayout(m_content);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(NanquimTheme::Ui::Space3);
        return l;
    }
    void finishContent()
    {
        m_content->show();
        QPointer<QDialog> d(m_dialog);
        QPointer<KisMainWindow> mw(m_mw);
        QTimer::singleShot(0, m_dialog, [d, mw]() { if (d) NanquimWindowFit::resizeToContent(d, mw); });
    }
    void buttons(const QString &main, std::function<void()> onMain, const QString &side, std::function<void()> onSide, bool enabled = true)
    {
        m_main->setText(main);
        m_main->setVisible(!main.isEmpty());
        m_main->setEnabled(enabled);
        m_onMain = std::move(onMain);
        m_side->setText(side);
        m_side->setVisible(!side.isEmpty());
        m_onSide = std::move(onSide);
    }
    void showWorking(const QString &text, int percent)
    {
        if (!m_progress) {
            QVBoxLayout *l = newContent();
            m_status = nqLabel(text, "nqBody", m_content, true);
            m_progress = new QProgressBar(m_content);
            m_progress->setRange(0, 100);
            m_progress->setTextVisible(false);
            m_progress->setFixedHeight(8);
            const NanquimTheme::Palette &tp = NanquimTheme::palette();
            m_progress->setStyleSheet(QStringLiteral("QProgressBar { background: %1; border: none; border-radius: 4px; }"
                                                     "QProgressBar::chunk { background: %2; border-radius: 4px; }")
                                          .arg(tp.line.name(), tp.accent.name()));
            l->addWidget(m_status);
            l->addWidget(m_progress);
            buttons(QString(), {}, QString(), {});
            finishContent();
        }
        m_status->setText(text);
        m_progress->setValue(percent);
    }
    void message(const QString &title, const QString &text)
    {
        m_progress = nullptr;
        m_dialog->setEnabled(true);
        QVBoxLayout *l = newContent();
        l->addWidget(nqLabel(title, "nqItem", m_content, true));
        l->addWidget(nqLabel(text, "nqBody", m_content, true));
        finishContent();
    }
    QWidget *numbers(const QString &a, qint64 va, const QString &b, qint64 vb)
    {
        QWidget *w = new QWidget(m_content);
        QHBoxLayout *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(NanquimTheme::Ui::Space6);
        const QVector<QPair<QString, qint64>> cols = {{a, va}, {b, vb}};
        for (const auto &c : cols) {
            QVBoxLayout *v = new QVBoxLayout();
            v->setSpacing(2);
            v->addWidget(nqLabel(c.first, "nqSmall", w));
            QLabel *n = new QLabel(NanquimPageLight::megabytes(c.second), w);
            n->setStyleSheet(QStringLiteral("font-size: %1px; font-weight: %2; background: transparent;")
                                 .arg(NanquimTheme::Ui::FontTitle).arg(NanquimTheme::Ui::WeightBold));
            m_lastNumber = n;
            v->addWidget(n);
            h->addLayout(v);
        }
        h->addStretch(1);
        return w;
    }
    // o número corre até o valor novo, junto com as barras
    void countTo(QLabel *n, qint64 from)
    {
        auto shown = std::make_shared<double>(double(from));
        QPointer<QLabel> label(n);
        m_refresh << [this, label, shown]() {
            if (!label) return;
            QVariantAnimation *a = new QVariantAnimation(label);
            a->setDuration(reducedMotionEnabled() ? 0 : NanquimTheme::Ui::MotionMedium);
            a->setEasingCurve(uiEaseOut());
            a->setStartValue(*shown);
            a->setEndValue(double(total(m_op)));
            QObject::connect(a, &QVariantAnimation::valueChanged, label, [label, shown](const QVariant &v) {
                *shown = v.toDouble();
                if (label) label->setText(NanquimPageLight::megabytes(qint64(*shown)));
            });
            a->start(QAbstractAnimation::DeleteWhenStopped);
        };
    }
    QWidget *option(const QString &title, std::function<QString()> sub, bool *value)
    {
        QWidget *w = new QWidget(m_content);
        QHBoxLayout *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(12);
        QVBoxLayout *v = new QVBoxLayout();
        v->setSpacing(0);
        v->addWidget(nqLabel(title, "nqItem", w, true));
        QLabel *info = nqLabel(sub(), "nqSmall", w, true);
        v->addWidget(info);
        m_refresh << [info, sub]() { info->setText(sub()); };
        h->addLayout(v, 1);
        NqSwitch *sw = new NqSwitch(w);
        sw->setChecked(*value);
        sw->setAccessibleName(title);
        h->addWidget(sw, 0, Qt::AlignVCenter);
        QObject::connect(sw, &QAbstractButton::toggled, this, [this, value](bool on) {
            *value = on;
            const QVector<std::function<void()>> all = m_refresh;
            for (const auto &f : all) f();
        });
        return w;
    }

    // ---- medida
    qint64 finalBytes() const
    {
        return qint64(m_image->width()) * m_image->height() * m_image->colorSpace()->pixelSize();
    }
    qint64 total(const LightOptions &op) const
    {
        qint64 t = finalBytes() + m_masks;
        for (const LightItem &it : m_items) t += lightAfter(it, op);
        return t;
    }

    // converte uma rampa de cinza e volta: só oferece o cinza se o perfil da página devolver igual
    bool grayRoundTrips()
    {
        const KoColorSpace *cs = m_image->colorSpace();
        m_gray = nullptr;
        if (cs->colorModelId() != RGBAColorModelID) return false;
        const bool u8 = cs->colorDepthId() == Integer8BitsColorDepthID;
        const bool u16 = cs->colorDepthId() == Integer16BitsColorDepthID;
        if (!u8 && !u16) return false;
        const KoColorSpace *gs = KoColorSpaceRegistry::instance()->colorSpace(GrayAColorModelID.id(), cs->colorDepthId().id(), QString());
        if (!gs || int(gs->pixelSize()) * 2 != int(cs->pixelSize())) return false;
        QByteArray src(256 * cs->pixelSize(), 0), mid(256 * gs->pixelSize(), 0), back(256 * cs->pixelSize(), 0);
        for (int i = 0; i < 256; ++i) {
            for (int c = 0; c < 4; ++c) {
                const int v = c == 3 ? 255 : i;
                if (u8) reinterpret_cast<quint8 *>(src.data())[i * 4 + c] = quint8(v);
                else reinterpret_cast<quint16 *>(src.data())[i * 4 + c] = quint16(v * 257);
            }
        }
        const auto intent = KoColorConversionTransformation::internalRenderingIntent();
        const auto flags = KoColorConversionTransformation::internalConversionFlags();
        cs->convertPixelsTo(reinterpret_cast<const quint8 *>(src.constData()), reinterpret_cast<quint8 *>(mid.data()), gs, 256, intent, flags);
        gs->convertPixelsTo(reinterpret_cast<const quint8 *>(mid.constData()), reinterpret_cast<quint8 *>(back.data()), cs, 256, intent, flags);
        for (int i = 0; i < 256 * 4; ++i) {
            const int a = u8 ? reinterpret_cast<const quint8 *>(src.constData())[i] : reinterpret_cast<const quint16 *>(src.constData())[i] / 257;
            const int b = u8 ? reinterpret_cast<const quint8 *>(back.constData())[i] : reinterpret_cast<const quint16 *>(back.constData())[i] / 257;
            if (qAbs(a - b) > 1) return false;
        }
        m_gray = gs;
        return true;
    }

    void measureAll(std::function<void()> done)
    {
        m_items.clear();
        m_masks = 0;
        showWorking(i18n("Medindo as camadas"), 0);
        QPointer<PageLightFlow> self(this);
        whenIdle([self, done]() {
            if (!self) return;
            self->collect();
            self->m_final = NanquimPageLight::Signature();
            for (const LightItem &it : self->m_items) {
                if (it.hiddenCopy && !self->m_final.isValid()) self->m_final = self->picture();
            }
            self->scanNext(0, done);
        });
    }

    void collect()
    {
        // camada usada por um clone não pode perder o que está fora: o clone pode mostrar
        QSet<KisNode *> cloned;
        KisLayerUtils::recursiveApplyNodes(m_image->root(), [&cloned](KisNodeSP n) {
            if (KisCloneLayer *c = qobject_cast<KisCloneLayer *>(n.data())) {
                if (c->copyFrom()) cloned.insert(c->copyFrom().data());
            }
        });
        const bool grayOk = grayRoundTrips();
        QVector<LightItem> items;
        qint64 masks = 0;
        const QRect page = m_image->bounds();
        const KoColorSpace *imageCs = m_image->colorSpace();
        KisLayerUtils::recursiveApplyNodes(m_image->root(), [&](KisNodeSP n) {
            KisPaintDeviceSP dev = n->paintDevice();
            KisPaintLayer *layer = qobject_cast<KisPaintLayer *>(n.data());
            if (!dev || qobject_cast<KisGroupLayer *>(n.data())) return;
            const NanquimPageLight::Area a = NanquimPageLight::measure(dev->region().rects(), page, QPoint(dev->x(), dev->y()));
            if (!layer) {
                masks += (a.inside + a.outside) * dev->pixelSize();
                return;
            }
            LightItem it;
            it.node = n;
            it.name = n->name();
            it.pixelSize = dev->pixelSize();
            it.inside = a.inside;
            it.outside = a.outside;
            // efeito, transformação ou animação podem puxar para dentro o que está fora da folha
            const bool plain = !n->isAnimated() && !cloned.contains(n.data());
            bool free = plain && !layer->layerStyle();
            bool plainMasks = true;
            for (KisNodeSP p = n; p; p = p->parent()) {
                if (p != n) {
                    if (KisLayer *pl = qobject_cast<KisLayer *>(p.data())) free = free && !pl->layerStyle();
                }
                for (KisNodeSP c = p->firstChild(); c; c = c->nextSibling()) {
                    if (c->inherits("KisTransformMask")) free = false;
                    if (p == n && !c->inherits("KisTransparencyMask") && !c->inherits("KisSelectionMask")) plainMasks = false;
                }
            }
            it.canCrop = free && it.outside > 0;
            it.hiddenCopy = plain && !n->visible(true) && !n->userLocked();
            it.canGray = grayOk && free && plainMasks && *n->colorSpace() == *imageCs && layer->channelFlags().isEmpty();
            items << it;
        });
        m_items = items;
        m_masks = masks;
    }

    template <typename Channel>
    void scan(LightItem &it)
    {
        KisPaintDeviceSP dev = it.node->paintDevice();
        const QRect page = m_image->bounds();
        NanquimPageLight::PixelScan<Channel> in, out;
        NanquimPageLight::Signature look;
        if (it.hiddenCopy) look = NanquimPageLight::Signature(page.size());
        auto read = [&](const QRect &rc, NanquimPageLight::PixelScan<Channel> &s) {
            if (rc.isEmpty()) return;
            KisSequentialConstIterator px(dev, rc);
            int n = px.nConseqPixels();
            while (px.nextPixels(n)) {
                n = px.nConseqPixels();
                s.add(px.rawDataConst(), n);
                if (look.isValid()) look.template add<Channel>(px.rawDataConst(), n, px.x() - page.x(), px.y() - page.y());
            }
        };
        const QVector<QRect> rects = dev->region().rects();
        for (const QRect &rc : rects) {
            read(rc & page, in);
            for (const QRect &o : QRegion(rc) - QRegion(page)) read(o, out);
        }
        it.canGray = it.canGray && in.isGray() && out.isGray();
        it.flattened = it.hiddenCopy && NanquimPageLight::looksFlattened(true, in.opaque(), page.size(), look.difference(m_final));
    }

    void scanNext(int i, std::function<void()> done)
    {
        if (i >= m_items.size()) {
            m_progress = nullptr;
            m_final = NanquimPageLight::Signature();
            if (done) done();
            return;
        }
        LightItem &it = m_items[i];
        showWorking(i18n("Medindo %1 de %2: %3", i + 1, m_items.size(), it.name), 100 * i / m_items.size());
        QPointer<PageLightFlow> self(this);
        QTimer::singleShot(0, this, [self, i, done]() {
            if (!self || i >= self->m_items.size()) return;
            LightItem &it = self->m_items[i];
            const KoColorSpace *cs = it.node->paintDevice() ? it.node->paintDevice()->colorSpace() : nullptr;
            const bool rgba = cs && cs->colorModelId() == RGBAColorModelID;
            // só lê pixel onde a resposta muda alguma coisa
            const bool needed = it.canGray || it.hiddenCopy;
            if (rgba && needed && cs->colorDepthId() == Integer8BitsColorDepthID) self->scan<quint8>(it);
            else if (rgba && needed && cs->colorDepthId() == Integer16BitsColorDepthID) self->scan<quint16>(it);
            else it.canGray = false;
            self->scanNext(i + 1, done);
        });
    }

    // ---- plano
    void showPlan()
    {
        m_progress = nullptr;
        QVBoxLayout *l = newContent();
        const qint64 now = total(LightOptions{false, false, false});
        l->addWidget(numbers(i18n("Agora"), now, i18n("Depois de aliviar"), total(m_op)));
        countTo(m_lastNumber, total(m_op));

        auto saving = [this](bool LightOptions::*which) {
            LightOptions a = m_op, b = m_op;
            a.*which = false;
            b.*which = true;
            return NanquimPageLight::megabytes(total(a) - total(b));
        };
        bool crop = false, gray = false;
        QStringList copies;
        for (const LightItem &it : m_items) {
            crop = crop || it.canCrop;
            gray = gray || it.canGray;
            if (it.flattened) copies << it.name;
        }
        if (crop) l->addWidget(option(i18n("Cortar o que passa da folha"),
                                      [saving]() { return i18n("Economiza %1. O que está fora não volta se você mover a camada depois.", saving(&LightOptions::crop)); }, &m_op.crop));
        if (gray) l->addWidget(option(i18n("Guardar em cinza o que já é cinza"),
                                      [saving]() { return i18n("Economiza %1. Nessas camadas só dará para pintar em cinza.", saving(&LightOptions::gray)); }, &m_op.gray));
        if (!copies.isEmpty()) {
            const QString names = copies.join(QStringLiteral(", "));
            l->addWidget(option(i18n("Tirar a cópia achatada escondida"),
                                [saving, names]() { return i18n("Economiza %1. É a camada \"%2\", igual à imagem final. Ela continua na cópia de segurança.", saving(&LightOptions::copy), names); }, &m_op.copy));
        }
        if (!crop && !gray && copies.isEmpty()) l->addWidget(nqLabel(i18n("Esta página já está enxuta: não achei nada para tirar sem mudar o desenho."), "nqBody", m_content, true));

        l->addWidget(nqDivider(m_content));
        l->addWidget(nqLabel(i18n("Camadas mais pesadas"), "nqSection", m_content));
        QVector<LightItem> sorted = m_items;
        std::sort(sorted.begin(), sorted.end(), [](const LightItem &a, const LightItem &b) { return a.now() > b.now(); });
        const int shown = qMin(8, int(sorted.size()));
        for (int i = 0; i < shown; ++i) {
            const LightItem it = sorted[i];
            LightBar *b = new LightBar(it.name, it.now(), lightAfter(it, m_op), sorted.first().now(), m_content);
            m_refresh << [this, b, it]() { b->setAfter(lightAfter(it, m_op)); };
            l->addWidget(b);
        }
        QString foot = i18n("A conta inclui %1 da imagem final, que o programa sempre mantém. O Desfazer fica de fora.", NanquimPageLight::megabytes(finalBytes()));
        if (sorted.size() > shown) foot = i18n("E mais %1 camadas menores. ", sorted.size() - shown) + foot;
        l->addWidget(nqLabel(foot, "nqSmall", m_content, true));

        const bool dirty = m_doc && m_doc->isModified();
        const bool named = m_doc && !m_doc->path().isEmpty();
        const bool useful = crop || gray || !copies.isEmpty();
        if (useful && !named) l->addWidget(nqLabel(i18n("Salve a página uma vez para liberar o botão: eu guardo uma cópia do arquivo antes de mexer."), "nqSmall", m_content, true));
        QPointer<QDialog> d(m_dialog);
        buttons(useful ? (dirty && named ? i18n("Salvar e aliviar") : i18n("Aliviar página")) : i18n("Fechar"),
                useful ? std::function<void()>([this]() { saveThenApply(); }) : std::function<void()>([d]() { if (d) d->accept(); }),
                useful ? i18n("Agora não") : QString(), [d]() { if (d) d->reject(); }, !useful || named);
        if (useful && named) {
            // com tudo desligado não há o que fazer
            m_refresh << [this, now]() { m_main->setEnabled(total(m_op) < now); };
            m_refresh.last()();
        }
        finishContent();
    }

    // ---- aplicar
    void saveThenApply()
    {
        if (!m_doc || !m_mw) return;
        // daqui até o resultado a folha não fecha: parar no meio deixaria a página sem comparação
        m_dialog->setEnabled(false);
        if (!m_doc->isModified()) {
            backup();
            return;
        }
        showWorking(i18n("Salvando a página"), 5);
        if (QAction *a = act(m_mw, "file_save")) a->trigger();
        m_clock.start();
        waitSaved();
    }
    void waitSaved()
    {
        QPointer<PageLightFlow> self(this);
        QTimer::singleShot(200, this, [self]() {
            if (!self || !self->m_doc) return;
            if (self->m_doc->isModified() || self->m_doc->isSaving()) {
                // salvar cancelado: nada gravando e nenhuma outra janela aberta
                const bool gaveUp = !self->m_doc->isSaving() && self->m_clock.elapsed() > 5000
                    && QApplication::activeModalWidget() == self->m_dialog;
                if (!gaveUp && self->m_clock.elapsed() < 300000) {
                    self->waitSaved();
                    return;
                }
                self->message(i18n("A página não foi salva"), i18n("Nada foi mudado. Salve a página e tente de novo."));
                self->closeButton();
                return;
            }
            self->backup();
        });
    }
    void closeButton()
    {
        QPointer<QDialog> d(m_dialog);
        buttons(i18n("Fechar"), [d]() { if (d) d->accept(); }, QString(), {});
    }
    void backup()
    {
        showWorking(i18n("Guardando uma cópia do arquivo"), 12);
        const QString from = m_doc->path();
        // arquivo aberto pelo seletor do Android não tem pasta ao lado: a cópia fica na do aplicativo
        const bool picked = from.startsWith(QLatin1String("content:"));
        QStringList places;
        if (!picked) places << NanquimPageLight::backupPathFor(from);
        QString name = picked ? QUrl::fromPercentEncoding(from.toUtf8()) : QFileInfo(from).fileName();
        name = name.mid(name.lastIndexOf(QLatin1Char('/')) + 1);
        name = name.mid(name.lastIndexOf(QLatin1Char(':')) + 1);
        if (QFileInfo(name).suffix().isEmpty()) {
            QString ext = KisMimeDatabase::suffixesForMimeType(QString::fromLatin1(m_doc->mimeType())).value(0);
            ext.remove(QStringLiteral("*."));
            name += QLatin1Char('.') + (ext.isEmpty() ? QStringLiteral("kra") : ext);
        }
        const QString own = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        places << NanquimPageLight::backupPathFor(i18n("Antes de aliviar - %1", name), own);
        m_ownPlace = places.last();
        QFutureWatcher<QString> *w = new QFutureWatcher<QString>(this);
        QPointer<PageLightFlow> self(this);
        QObject::connect(w, &QFutureWatcher<QString>::finished, this, [self, w]() {
            const QString made = w->result();
            w->deleteLater();
            if (!self) return;
            self->m_backup = made;
            if (made.isEmpty()) {
                self->message(i18n("Não consegui guardar a cópia"), i18n("Nada foi mudado. Veja se há espaço livre no aparelho e se a pasta da página permite gravar."));
                self->closeButton();
                return;
            }
            // a pasta do aplicativo não se abre por fora: a cópia precisa aparecer nos recentes
            if (made == self->m_ownPlace) KisRecentFilesManager::instance()->add(QUrl::fromLocalFile(made));
            self->takeBefore();
        });
        w->setFuture(QtConcurrent::run([from, places]() -> QString {
            const qint64 size = QFileInfo(from).size();
            for (const QString &to : places) {
                if (!QDir().mkpath(QFileInfo(to).absolutePath())) continue;
                if (QFile::copy(from, to) && QFileInfo(to).size() > 0 && (size <= 0 || QFileInfo(to).size() == size)) return to;
                QFile::remove(to);
            }
            return QString();
        }));
    }

    NanquimPageLight::Signature picture()
    {
        KisPaintDeviceSP dev = m_image->projection();
        const KoColorSpace *cs = dev ? dev->colorSpace() : nullptr;
        const bool u8 = cs && cs->colorDepthId() == Integer8BitsColorDepthID;
        const bool u16 = cs && cs->colorDepthId() == Integer16BitsColorDepthID;
        if (!cs || cs->colorModelId() != RGBAColorModelID || (!u8 && !u16)) return NanquimPageLight::Signature();
        const QRect page = m_image->bounds();
        NanquimPageLight::Signature s(page.size());
        KisSequentialConstIterator px(dev, page);
        int n = px.nConseqPixels();
        while (px.nextPixels(n)) {
            n = px.nConseqPixels();
            // nextPixels() deixa a posição no começo do trecho
            if (u8) s.add<quint8>(px.rawDataConst(), n, px.x() - page.x(), px.y() - page.y());
            else s.add<quint16>(px.rawDataConst(), n, px.x() - page.x(), px.y() - page.y());
        }
        return s;
    }

    static qint64 realRam() { return KisMemoryStatisticsServer::instance()->fetchMemoryStatistics(KisImageSP()).realMemorySize; }

    void takeBefore()
    {
        showWorking(i18n("Fotografando a imagem final"), 25);
        QPointer<PageLightFlow> self(this);
        whenIdle([self]() {
            if (!self || !self->m_doc) return;
            self->m_ramBefore = realRam();
            self->m_before = self->picture();
            // o que havia para desfazer está na cópia; soltar agora abre espaço para a troca
            self->m_doc->clearUndoHistory();
            self->m_undoBase = self->m_doc->undoStack()->index();
            self->m_planned = self->total(LightOptions{false, false, false});
            // blocos vazios saem agora, com o Desfazer limpo: depois de um passo novo, soltar
            // blocos estragaria a volta (aviso em KisImage::purgeUnusedData)
            self->showWorking(i18n("Soltando blocos vazios"), 32);
            self->m_image->purgeUnusedData(false);
            self->whenIdle([self]() { if (self) self->applyCrop(); });
        });
    }

    KisNodeList nodesFor(bool (*pick)(const LightItem &, const LightOptions &)) const
    {
        KisNodeList l;
        for (const LightItem &it : m_items) {
            if (it.flattened && m_op.copy) continue;
            if (pick(it, m_op)) l << it.node;
        }
        return l;
    }

    void applyCrop()
    {
        const KisNodeList nodes = nodesFor([](const LightItem &it, const LightOptions &op) { return it.canCrop && op.crop; });
        if (!nodes.isEmpty()) {
            showWorking(i18n("Cortando o que passa da folha"), 40);
            KisProcessingApplicator ap(m_image, nodes, KisProcessingApplicator::NONE, KisImageSignalVector(), kundo2_i18n("Aliviar: cortar fora da folha"));
            ap.applyVisitor(new KisCropProcessingVisitor(m_image->bounds(), true, false), KisStrokeJobData::CONCURRENT);
            ap.end();
        }
        QPointer<PageLightFlow> self(this);
        whenIdle([self]() { if (self) self->applyGray(); });
    }
    void applyGray()
    {
        const KisNodeList nodes = nodesFor([](const LightItem &it, const LightOptions &op) { return it.canGray && op.gray; });
        if (!nodes.isEmpty() && m_gray) {
            showWorking(i18n("Guardando em cinza"), 58);
            KisProcessingApplicator ap(m_image, nodes, KisProcessingApplicator::NONE, KisImageSignalVector(), kundo2_i18n("Aliviar: camadas em cinza"));
            ap.applyVisitor(new KisConvertColorSpaceProcessingVisitor(m_image->colorSpace(), m_gray,
                                                                      KoColorConversionTransformation::internalRenderingIntent(),
                                                                      KoColorConversionTransformation::internalConversionFlags()),
                            KisStrokeJobData::CONCURRENT);
            ap.end();
        }
        QPointer<PageLightFlow> self(this);
        whenIdle([self]() { if (self) self->applyCopy(); });
    }
    void applyCopy()
    {
        if (m_op.copy && m_mw && m_mw->viewManager()) {
            for (const LightItem &it : m_items) {
                if (!it.flattened || !it.node->parent()) continue;
                KisNodeCommandsAdapter adapter(m_mw->viewManager());
                adapter.removeNode(it.node);
            }
        }
        QPointer<PageLightFlow> self(this);
        whenIdle([self]() { if (self) self->takeAfter(); });
    }
    void takeAfter()
    {
        showWorking(i18n("Comparando com a imagem de antes"), 88);
        QPointer<PageLightFlow> self(this);
        QTimer::singleShot(30, this, [self]() {
            if (!self) return;
            const double diff = self->m_before.difference(self->picture()).worst;
            self->m_before = NanquimPageLight::Signature();
            KisUsageLogger::log(QStringLiteral("[Nanquim] Aliviar página: maior diferença média %1").arg(diff));
            self->collect();
            self->showResult(diff);
        });
    }

    void showResult(double diff)
    {
        m_progress = nullptr;
        m_dialog->setEnabled(true);
        QVBoxLayout *l = newContent();
        l->addWidget(numbers(i18n("Antes"), m_planned, i18n("Agora"), total(LightOptions{false, false, false})));
        QFrame *card = new QFrame(m_content);
        card->setObjectName(QStringLiteral("nqPanel"));
        QVBoxLayout *c = new QVBoxLayout(card);
        c->setContentsMargins(16, 12, 16, 12);
        c->setSpacing(4);
        const bool changed = diff >= 1.0;
        QString title, text;
        if (diff < 0.0) {
            title = i18n("Olhe a página antes de continuar");
            text = i18n("Não consigo comparar a imagem final neste tipo de página (só em RGB de 8 ou 16 bits).");
        } else if (changed) {
            title = i18n("A imagem final mudou um pouco");
            text = i18n("Em algum ponto a diferença chega a %1 de 255 níveis. Se você notar, desfaça.", QString::number(diff, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')));
        } else {
            title = i18n("A imagem final é a mesma");
            text = diff == 0.0 ? i18n("Comparei a folha inteira, bloco por bloco: nenhuma diferença.")
                               : i18n("Comparei a folha inteira, bloco por bloco: a diferença média ficou abaixo de 1 em 255 níveis.");
        }
        c->addWidget(nqLabel(title, "nqItem", card, true));
        c->addWidget(nqLabel(text, "nqBody", card, true));
        l->addWidget(card);
        const QString where = m_backup == m_ownPlace
            ? i18n("A cópia de antes está nos Recentes: \"%1\".", QFileInfo(m_backup).fileName())
            : i18n("A cópia de antes está na pasta \"%1\", ao lado da página.", QFileInfo(m_backup).absoluteDir().dirName());
        l->addWidget(nqLabel(i18n("Falta um passo: o Desfazer ainda guarda a versão pesada. Ao liberar a memória, ele é limpo e não dá mais para voltar por aqui.")
                                 + QLatin1Char(' ') + where,
                             "nqBody", m_content, true));
        auto release = [this]() {
            if (m_doc) m_doc->clearUndoHistory();
            QPointer<KisMainWindow> mw(m_mw);
            const qint64 before = m_ramBefore;
            // a memória é devolvida logo depois da limpeza
            if (mw) QTimer::singleShot(900, mw, [mw, before]() {
                if (mw) showToast(mw, i18n("Memória em uso: %1 para %2", NanquimPageLight::megabytes(before), NanquimPageLight::megabytes(realRam())));
            });
            m_dialog->accept();
        };
        auto undo = [this]() { undoAll(); };
        if (changed) buttons(i18n("Desfazer tudo"), undo, i18n("Manter e liberar memória"), release);
        else buttons(i18n("Liberar memória"), release, i18n("Desfazer tudo"), undo);
        finishContent();
    }

    void undoAll()
    {
        if (!m_doc) return;
        showWorking(i18n("Voltando a página como estava"), 50);
        m_doc->undoStack()->setIndex(m_undoBase);
        QPointer<PageLightFlow> self(this);
        whenIdle([self]() {
            if (!self) return;
            QPointer<KisMainWindow> mw(self->m_mw);
            self->m_dialog->accept();
            if (mw) showToast(mw, i18n("Página de volta como estava"));
        });
    }

    // espera o Krita terminar o que está fazendo, sem travar a tela
    void whenIdle(std::function<void()> f)
    {
        QPointer<PageLightFlow> self(this);
        QTimer::singleShot(40, this, [self, f]() {
            if (!self || !self->m_image) return;
            if (!self->m_image->tryBarrierLock(true)) {
                self->whenIdle(f);
                return;
            }
            self->m_image->unlock();
            f();
        });
    }

    QPointer<KisMainWindow> m_mw;
    QPointer<KisDocument> m_doc;
    KisImageSP m_image;
    QDialog *m_dialog;
    QWidget *m_body;
    QWidget *m_content = nullptr;
    QVBoxLayout *m_slot = nullptr;
    QPushButton *m_side;
    QPushButton *m_main;
    QLabel *m_status = nullptr;
    QProgressBar *m_progress = nullptr;
    std::function<void()> m_onMain, m_onSide;
    QVector<std::function<void()>> m_refresh;   // o que muda na tela quando uma opção muda
    QLabel *m_lastNumber = nullptr;
    QVector<LightItem> m_items;
    LightOptions m_op;
    qint64 m_masks = 0;
    qint64 m_planned = 0;
    qint64 m_ramBefore = 0;
    int m_undoBase = 0;
    const KoColorSpace *m_gray = nullptr;
    NanquimPageLight::Signature m_before, m_final;
    QString m_backup, m_ownPlace;
    QElapsedTimer m_clock;
};

void showPageLightSheet(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    if (!view || !view->image() || !view->document()) {
        if (mw) showToast(mw, i18n("Abra uma página para aliviar"));
        return;
    }
    QDialog *d = makeSheet(mw, 580);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(NanquimTheme::Ui::Space4);
    root->addLayout(sheetHeader(d, i18n("Memória"), i18n("Aliviar página")));
    QWidget *body = new QWidget(d);
    root->addWidget(body, 1);
    QHBoxLayout *row = new QHBoxLayout();
    row->setSpacing(8);
    QPushButton *side = nqButton(QString(), d);
    QPushButton *main = nqButton(QString(), d, "nqPrimary");
    row->addWidget(side);
    row->addStretch(1);
    row->addWidget(main);
    root->addLayout(row);
    PageLightFlow *flow = new PageLightFlow(mw, view, d, body, side, main);
    d->open();
    flow->start();
}
