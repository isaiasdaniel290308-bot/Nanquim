/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Onomatopeias: letras afiadas com contorno, halo e perspectiva, numa camada vetorial. Girar e
// aumentar não perde a nitidez, e dá para corrigir a palavra e o estilo depois: os ajustes vão no
// nome do grupo de formas, que o .kra guarda, e a posição, o giro e o tamanho são os que estiverem
// na página. No Krita comum é um desenho vetorial como outro qualquer.
// ---------------------------------------------------------------------------
QString sfxFontFamily(int fontIdx)
{
    static bool s_loaded = false;
    static QString s_fams[3];
    if (!s_loaded) {
        s_loaded = true;
        const char *files[3] = {
            "Anton-Regular.ttf",
            "Bangers-Regular.ttf",
            "PermanentMarker-Regular.ttf",
        };
        for (int i = 0; i < 3; ++i) {
            const QString fn = QLatin1String(files[i]);
            s_fams[i] = NanquimTheme::registerFontFile(NanquimTheme::bundledFont(fn));
        }
    }
    const int idx = qBound(0, fontIdx, 2);
    if (!s_fams[idx].isEmpty()) return s_fams[idx];
    for (int i = 0; i < 3; ++i) {
        if (!s_fams[i].isEmpty()) return s_fams[i];
    }
    return NanquimTheme::uiFontFamily();
}

struct Sfx {
    QString word = QStringLiteral("ZASH!");
    int font = 0, style = 0, skew = -18, perspective = 32, stroke = 9;
    int size = 48;   // % da largura da página ou da seleção
    bool inverted = false, halo = true;
    qreal box = 0.0; // largura em pixels com que foi feita
};

const QString SFX_NAME = QStringLiteral("nq-sfx-");

QString sfxToName(const Sfx &s)
{
    const QJsonObject o{{QStringLiteral("t"), s.word}, {QStringLiteral("f"), s.font}, {QStringLiteral("e"), s.style},
                        {QStringLiteral("i"), s.skew}, {QStringLiteral("p"), s.perspective}, {QStringLiteral("c"), s.stroke},
                        {QStringLiteral("s"), s.size}, {QStringLiteral("n"), s.inverted}, {QStringLiteral("h"), s.halo},
                        {QStringLiteral("w"), s.box}};
    return SFX_NAME + QString::fromLatin1(QJsonDocument(o).toJson(QJsonDocument::Compact)
                                          .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

bool sfxFromName(const QString &name, Sfx *out)
{
    if (!name.startsWith(SFX_NAME)) return false;
    const QJsonObject o = QJsonDocument::fromJson(QByteArray::fromBase64(name.mid(SFX_NAME.size()).toLatin1(),
                                                                         QByteArray::Base64UrlEncoding)).object();
    if (!o.contains(QStringLiteral("t"))) return false;
    if (!out) return true;
    out->word = o.value(QStringLiteral("t")).toString();
    out->font = qBound(0, o.value(QStringLiteral("f")).toInt(), 2);
    out->style = qBound(0, o.value(QStringLiteral("e")).toInt(), 3);
    out->skew = qBound(-35, o.value(QStringLiteral("i")).toInt(), 15);
    out->perspective = qBound(-50, o.value(QStringLiteral("p")).toInt(), 60);
    out->stroke = qBound(3, o.value(QStringLiteral("c")).toInt(9), 18);
    out->size = qBound(20, o.value(QStringLiteral("s")).toInt(48), 85);
    out->inverted = o.value(QStringLiteral("n")).toBool();
    out->halo = o.value(QStringLiteral("h")).toBool(true);
    out->box = o.value(QStringLiteral("w")).toDouble();
    return true;
}

// uma peça do desenho, de trás para a frente
struct SfxPart {
    QPainterPath path;
    QColor color;
};

qreal turnOf(const QPointF &a, const QPointF &b) { return a.x() * b.y() - a.y() * b.x(); }

qreal signedArea(const QPolygonF &p)
{
    qreal sum = 0.0;
    for (int i = 0; i < p.size(); ++i) sum += turnOf(p[i], p[(i + 1) % p.size()]);
    return sum * 0.5;
}

// A letra engordada só para fora, com canto vivo. O traço comum cresce para os dois lados, e numa
// letra fina a quina de dentro atravessava e saía como uma ponta solta do outro lado.
void growLetter(QPainterPath &out, const QPainterPath &letter, qreal by)
{
    const qreal fine = 4.0; // curvas em pedacinhos que aguentam aumentar depois
    QPainterPath whole = letter;
    whole.setFillRule(Qt::WindingFill);
    whole = whole.simplified(); // há fontes com a letra feita de barras encavaladas
    QList<QPolygonF> outlines = whole.toSubpathPolygons(QTransform::fromScale(fine, fine));
    for (QPolygonF &p : outlines) {
        for (QPointF &v : p) v /= fine;
        QPolygonF clean;
        for (const QPointF &v : qAsConst(p)) {
            if (clean.isEmpty() || QLineF(clean.last(), v).length() > 1e-3) clean << v;
        }
        while (clean.size() > 1 && QLineF(clean.last(), clean.first()).length() <= 1e-3) clean.removeLast();
        p = clean;
    }
    const auto add = [&out](QPolygonF piece) { // todas no mesmo sentido: sobrepostas, somam
        if (signedArea(piece) < 0) std::reverse(piece.begin(), piece.end());
        out.addPolygon(piece);
        out.closeSubpath();
    };
    for (int c = 0; c < outlines.size(); ++c) {
        QPolygonF p = outlines[c];
        const int n = p.size();
        if (n < 3) continue;
        int around = 0;
        for (int o = 0; o < outlines.size(); ++o) {
            if (o != c && outlines[o].containsPoint(p.first(), Qt::OddEvenFill)) ++around;
        }
        const bool hole = around % 2;
        if ((signedArea(p) < 0) != hole) std::reverse(p.begin(), p.end()); // o lado de fora fica sempre à direita
        out.addPolygon(p);
        out.closeSubpath();
        QVector<QPointF> away(n);
        for (int i = 0; i < n; ++i) {
            const QLineF edge(p[i], p[(i + 1) % n]);
            away[i] = QPointF(edge.dy(), -edge.dx()) / edge.length() * by;
        }
        // a quina entre a aresta anterior e a i, do lado de fora
        const auto corner = [&](int i) {
            const QPointF a = away[(i + n - 1) % n], b = away[i], sum = a + b;
            const qreal len = std::hypot(sum.x(), sum.y());
            const QPointF tip = len > 0 ? p[i] + sum * (2.0 * by * by / (len * len)) : p[i] + a;
            if (len > 2.0 * by * 0.98) return QPolygonF() << tip;                  // quase reta
            if (len < 2.0 * by * 0.25) return QPolygonF() << p[i] + a << p[i] + b; // fina demais: corta a ponta
            return QPolygonF() << p[i] + a << tip << p[i] + b;
        };
        const auto opens = [&](int i) { return turnOf(away[(i + n - 1) % n], away[i]) > 0; };
        QPolygonF inner, outer; // uma tira por trecho sem quina para dentro
        for (int i = 0; i < n; ++i) {
            if (inner.isEmpty()) {
                inner << p[i];
                outer << p[i] + away[i];
            }
            const int next = (i + 1) % n;
            inner << p[next];
            if (next != 0 && opens(next)) {
                outer << corner(next);
                continue;
            }
            outer << p[next] + away[i];
            std::reverse(outer.begin(), outer.end());
            add(inner << outer);
            inner.clear();
            outer.clear();
        }
        if (opens(0)) add(QPolygonF() << p[0] << p[0] + away[n - 1] << corner(0) << p[0] + away[0]);
    }
}

// centradas na origem, dentro de uma caixa de W x H
QVector<SfxPart> sfxParts(const Sfx &s, qreal W, qreal H)
{
    QVector<SfxPart> parts;
    const QString text = s.word.trimmed().isEmpty() ? Sfx().word : s.word.trimmed().toUpper();
    const QColor dark(Qt::black), light(Qt::white);
    const QColor fill = s.inverted ? dark : light, outline = s.inverted ? light : dark;
    const QString family = sfxFontFamily(s.font);
    const int n = text.size();
    const qreal unit = W / 900.0;
    const qreal basePx = qBound(34.0 * unit, (W * 0.72) / qMax(3.2, n * 0.72), H * 0.44);
    const qreal line = qMax(1.5, s.stroke * unit);
    const qreal slant = std::tan(qDegreesToRadians(qreal(s.skew)));
    const auto wobble = [&](int i) { // -1 a 1, sempre igual para a mesma letra no mesmo lugar
        const qreal v = std::sin(i * 12.9898 + text.at(i).unicode() * 78.233) * 43758.5453;
        return (v - std::floor(v)) * 2.0 - 1.0;
    };

    QVector<QPainterPath> glyphs;
    QRectF all;
    qreal pen = 0.0;
    for (int i = 0; i < n; ++i) {
        const qreal t = n > 1 ? qreal(i) / (n - 1) - 0.5 : 0.0;
        const qreal grow = qBound(0.55, 1.0 + t * s.perspective / 100.0 * 1.15, 1.85);
        QFont f(family);
        f.setPixelSize(200); // a forma da letra não depende do tamanho: a mesma em qualquer página
        f.setBold(true);
        f.setItalic(s.style == 2);
        QPainterPath glyph;
        glyph.addText(0.0, 0.0, f, text.mid(i, 1));
        glyph = QTransform::fromScale(basePx * grow / 200.0, basePx * grow / 200.0).map(glyph);
        const QRectF box = glyph.boundingRect();
        const qreal advance = qMax(box.width(), basePx * grow * 0.34) * (s.style == 2 ? 0.90 : 0.96);
        const qreal j = wobble(i);
        QTransform tr;
        tr.translate(pen + advance * 0.5,
                     ((s.style == 1 ? 14.0 : s.style == 3 ? 12.0 : 7.0) * j
                      - std::cos(t * M_PI) * 16.0 + t * (s.style == 0 ? -22.0 : -8.0)) * unit);
        tr.rotate((s.style == 3 ? 8.0 : 3.5) * j + (s.style == 0 ? -3.0 : 0.0));
        tr.shear(slant, 0.0);
        tr.scale(1.0, s.style == 0 ? 1.18 : 1.0);
        tr.translate(-box.center().x(), -box.center().y());
        glyphs << tr.map(glyph);
        all |= glyphs.last().boundingRect();
        pen += advance;
    }
    if (all.isEmpty()) return parts;
    const qreal pad = line * (s.halo ? 2.6 : 1.5) + 12.0 * unit;
    const qreal fit = qMin(1.0, qMin((W - 2.0 * pad) / all.width(), (H - 2.0 * pad) / all.height()));
    const QTransform place = QTransform::fromTranslate(-all.center().x(), -all.center().y()) * QTransform::fromScale(fit, fit);
    QPainterPath letters, thick, halo;
    for (const QPainterPath &g : qAsConst(glyphs)) {
        const QPainterPath letter = place.map(g);
        letters.addPath(letter);
        growLetter(thick, letter, line * 0.925 * fit);
        if (s.halo) growLetter(halo, letter, (line * 1.25 + 1.5 * unit) * fit);
    }
    for (QPainterPath *path : {&letters, &thick, &halo}) path->setFillRule(Qt::WindingFill); // sobrepostas, não abrem buraco

    if (s.halo) parts << SfxPart{halo, fill};
    if (s.style == 1) parts << SfxPart{letters.translated(7.0 * unit * fit, 8.0 * unit * fit), outline}; // sombra dura
    parts << SfxPart{thick, outline};
    parts << SfxPart{letters, fill};
    return parts;
}

QSizeF sfxBox(qreal width) { return QSizeF(width, width * 0.48); }

void paintSfx(QPainter &g, const Sfx &s, const QRectF &area)
{
    g.save();
    g.setRenderHint(QPainter::Antialiasing, true);
    g.translate(area.center());
    for (const SfxPart &p : sfxParts(s, area.width(), area.height())) g.fillPath(p.path, p.color);
    g.restore();
}

// o grupo de formas, já com os ajustes no nome; as formas do Krita são em pontos
KoShape *sfxShape(const Sfx &s, qreal pixelsPerPoint)
{
    KoShapeGroup *group = new KoShapeGroup();
    group->setName(sfxToName(s));
    const QSizeF box = sfxBox(s.box);
    const QTransform toPoints = QTransform::fromScale(1.0 / pixelsPerPoint, 1.0 / pixelsPerPoint);
    int z = 0;
    for (const SfxPart &p : sfxParts(s, box.width(), box.height())) {
        KoPathShape *shape = KoPathShape::createShapeFromPainterPath(toPoints.map(p.path));
        shape->setFillRule(Qt::WindingFill);
        shape->setStroke(KoShapeStrokeModelSP());
        shape->setBackground(QSharedPointer<KoShapeBackground>(new KoColorBackground(p.color)));
        shape->setZIndex(z++);
        group->addShape(shape);
    }
    return group;
}

// a onomatopeia desta camada vetorial, se ela for uma
KoShape *sfxIn(KisNodeSP node, Sfx *out = nullptr)
{
    KisShapeLayer *layer = node ? dynamic_cast<KisShapeLayer*>(node.data()) : nullptr;
    if (!layer) return nullptr;
    const QList<KoShape*> shapes = layer->shapes();
    for (KoShape *s : shapes) {
        if (sfxFromName(s->name(), out)) return s;
    }
    return nullptr;
}

// a camada vetorial termina de se desenhar em segundo plano: transformar antes disso cancelava a caixa
void startTransform(QPointer<KisMainWindow> mw, KisImageWSP image, int tries)
{
    QTimer::singleShot(120, mw.data(), [mw, image, tries]() {
        KisImageSP img = image.isValid() ? image.toStrongRef() : KisImageSP();
        if (!mw || !img) return;
        if (!img->isIdle() && tries > 0) {
            startTransform(mw, image, tries - 1);
        } else if (QAction *transform = act(mw, "KisToolTransform")) {
            transform->trigger();
        }
    });
}

LiveLayerKind sfxKind()
{
    return LiveLayerKind{
        i18n("Corrigir onomatopeia"), i18n("Trocar a palavra, a fonte e o estilo sem perder o lugar na página"),
        [](KisMainWindow *, KisNodeSP node) { return sfxIn(node) != nullptr; },
        [](KisMainWindow *mw, KisNodeSP node) { showOnomatopoeiaSheet(mw, node); },
        [](KisMainWindow *) {}};
}

// editing: a camada da onomatopeia que vai ser corrigida; vazia, cria uma
void showOnomatopoeiaSheet(KisMainWindow *mw, KisNodeSP editing)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    if (!view || !view->image() || !vm) return;

    Sfx start;
    if (!sfxIn(editing, &start)) editing = KisNodeSP();

    QDialog *d = makeSheet(mw, 780);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 18, 24, 18);
    root->setSpacing(12);
    root->addLayout(sheetHeader(d, i18n("Quadrinhos"), editing ? i18n("Corrigir onomatopeia") : i18n("Onomatopeias (SFX)")));

    // Entrada de texto + presets em inglês
    QHBoxLayout *inputRow = new QHBoxLayout();
    inputRow->setSpacing(8);
    QLineEdit *wordEdit = new QLineEdit(start.word, d);
    wordEdit->setPlaceholderText(i18n("Ex.: ZASH!, KABOOM, SLASH!"));
    wordEdit->setMaxLength(20);
    inputRow->addWidget(wordEdit, 1);
    root->addLayout(inputRow);

    QHBoxLayout *presetRow = new QHBoxLayout();
    presetRow->setSpacing(6);
    const QStringList presets = {
        QStringLiteral("ZASH!"), QStringLiteral("ZBLAAOOOM"), QStringLiteral("ZWAAASH"),
        QStringLiteral("KABOOM"), QStringLiteral("SLASH!"), QStringLiteral("CRACK!"),
        QStringLiteral("THWAK!"), QStringLiteral("TAP")
    };
    QList<QPushButton*> presetBtns;
    for (const QString &w : presets) {
        QPushButton *b = nqButton(w, d);
        b->setProperty("class", QStringLiteral("nqChip"));
        b->setMinimumHeight(34);
        presetRow->addWidget(b);
        presetBtns << b;
    }
    root->addLayout(presetRow);

    // Corpo: prévia à esquerda + controles à direita
    QHBoxLayout *body = new QHBoxLayout();
    body->setSpacing(16);

    QVBoxLayout *leftCol = new QVBoxLayout();
    leftCol->setSpacing(8);
    QLabel *preview = new QLabel(d);
    preview->setFixedSize(310, 178);
    preview->setAlignment(Qt::AlignCenter);
    preview->setStyleSheet(QStringLiteral("border: 1px solid %1; border-radius: 10px; background: #cfd2d8;")
                           .arg(NanquimTheme::palette().border2.name()));
    leftCol->addWidget(preview);

    QCheckBox *haloCheck = new QCheckBox(i18n("Halo externo (destaca sobre retícula)"), d);
    haloCheck->setChecked(true);
    leftCol->addWidget(haloCheck);

    QCheckBox *transformCheck = new QCheckBox(i18n("Já abrir Transformar para posicionar"), d);
    transformCheck->setChecked(true);
    transformCheck->setVisible(!editing); // ela já está no lugar
    leftCol->addWidget(transformCheck);
    leftCol->addStretch(1);
    body->addLayout(leftCol);

    QVBoxLayout *controls = new QVBoxLayout();
    controls->setSpacing(8);

    controls->addWidget(nqLabel(i18n("Fonte afiada"), "nqSmall", d));
    QButtonGroup *fontGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, fontGroup, {i18n("Lâmina"), i18n("Explosão"), i18n("Marcador")}, 0));

    controls->addWidget(nqLabel(i18n("Estilo"), "nqSmall", d));
    QButtonGroup *styleGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, styleGroup, {i18n("Corte"), i18n("Impacto"), i18n("Inclinada"), i18n("Quebrada")}, 0));

    controls->addWidget(nqLabel(i18n("Cores"), "nqSmall", d));
    QButtonGroup *colorGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, colorGroup, {i18n("Branco / Preto"), i18n("Preto / Branco")}, 0));

    auto addSlider = [&](const QString &title, int minV, int maxV, int defV, const QString &suffix, QLabel **outVal) -> QSlider* {
        QHBoxLayout *hdr = new QHBoxLayout();
        hdr->addWidget(nqLabel(title, "nqSmall", d));
        hdr->addStretch(1);
        QLabel *val = nqLabel(QStringLiteral("%1%2").arg(defV).arg(suffix), "nqSmall", d);
        hdr->addWidget(val);
        controls->addLayout(hdr);
        QSlider *sl = new QSlider(Qt::Horizontal, d);
        sl->setRange(minV, maxV);
        sl->setValue(defV);
        controls->addWidget(sl);
        *outVal = val;
        return sl;
    };

    QLabel *sizeVal = nullptr, *skewVal = nullptr, *perspVal = nullptr, *strokeVal = nullptr;
    QSlider *sizeSl   = addSlider(i18n("Tamanho na página"), 20, 85, 48, QStringLiteral("%"), &sizeVal);
    QSlider *skewSl   = addSlider(i18n("Inclinação"), -35, 15, -18, QStringLiteral("°"), &skewVal);
    QSlider *perspSl  = addSlider(i18n("Perspectiva"), -50, 60, 32, QStringLiteral("%"), &perspVal);
    QSlider *strokeSl = addSlider(i18n("Contorno"), 3, 18, 9, QStringLiteral(" px"), &strokeVal);

    body->addLayout(controls, 1);
    root->addLayout(body);
    root->addWidget(nqDivider(d));

    QHBoxLayout *foot = new QHBoxLayout();
    foot->setSpacing(10);
    foot->addStretch(1);
    QPushButton *cancelBtn = nqButton(i18n("Cancelar"), d, "nqGhost");
    QPushButton *applyBtn  = nqButton(editing ? i18n("Atualizar") : i18n("Inserir onomatopeia"), d, "nqPrimary");
    QObject::connect(cancelBtn, &QPushButton::clicked, d, &QDialog::reject);
    foot->addWidget(cancelBtn);
    foot->addWidget(applyBtn);
    root->addLayout(foot);

    const auto current = [=]() {
        Sfx s;
        s.word = wordEdit->text().trimmed().isEmpty() ? s.word : wordEdit->text().trimmed().toUpper();
        s.font = fontGroup->checkedId();
        s.style = styleGroup->checkedId();
        s.skew = skewSl->value();
        s.perspective = perspSl->value();
        s.stroke = strokeSl->value();
        s.size = sizeSl->value();
        s.inverted = colorGroup->checkedId() == 1;
        s.halo = haloCheck->isChecked();
        return s;
    };

    auto refreshPreview = [=]() {
        sizeVal->setText(QStringLiteral("%1%").arg(sizeSl->value()));
        skewVal->setText(QStringLiteral("%1°").arg(skewSl->value()));
        perspVal->setText(QStringLiteral("%1%2%").arg(perspSl->value() >= 0 ? QStringLiteral("+") : QString()).arg(perspSl->value()));
        strokeVal->setText(QStringLiteral("%1 px").arg(strokeSl->value()));

        QImage bg(preview->size(), QImage::Format_ARGB32_Premultiplied);
        bg.fill(QColor(0xd2, 0xd5, 0xdb));
        QPainter gp(&bg);
        gp.setPen(Qt::NoPen);
        gp.setBrush(QColor(0x16, 0x16, 0x1a, 58));
        for (int y = 3; y < bg.height(); y += 7) {
            for (int x = ((y / 7) % 2 ? 6 : 3); x < bg.width(); x += 7) {
                gp.drawEllipse(QPointF(x, y), 1.3, 1.3);
            }
        }
        paintSfx(gp, current(), QRectF(bg.rect()));
        gp.end();
        preview->setPixmap(QPixmap::fromImage(bg));
    };

    for (QPushButton *b : presetBtns) {
        QObject::connect(b, &QPushButton::clicked, d, [wordEdit, b, fontGroup, styleGroup, refreshPreview]() {
            const QString w = b->text();
            wordEdit->setText(w);
            if (w.contains(QLatin1String("BOOM")) || w.contains(QLatin1String("BLAA"))) {
                if (QAbstractButton *fb = fontGroup->button(1)) fb->setChecked(true);
                if (QAbstractButton *sb = styleGroup->button(1)) sb->setChecked(true);
            } else if (w.contains(QLatin1String("CRACK")) || w.contains(QLatin1String("THWAK"))) {
                if (QAbstractButton *fb = fontGroup->button(2)) fb->setChecked(true);
                if (QAbstractButton *sb = styleGroup->button(3)) sb->setChecked(true);
            } else {
                if (QAbstractButton *fb = fontGroup->button(0)) fb->setChecked(true);
                if (QAbstractButton *sb = styleGroup->button(0)) sb->setChecked(true);
            }
            refreshPreview();
        });
    }
    QObject::connect(wordEdit, &QLineEdit::textChanged, d, [refreshPreview](const QString &) { refreshPreview(); });
    QObject::connect(fontGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(styleGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(colorGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(haloCheck, &QCheckBox::toggled, d, [refreshPreview](bool) { refreshPreview(); });
    for (QSlider *sl : {sizeSl, skewSl, perspSl, strokeSl}) {
        QObject::connect(sl, &QSlider::valueChanged, d, [refreshPreview](int) { refreshPreview(); });
    }
    refreshPreview();

    QPointer<KisMainWindow> mwGuard(mw);
    QObject::connect(applyBtn, &QPushButton::clicked, d, [=]() {
        Sfx s = current();
        const bool openTransform = transformCheck->isChecked();
        d->accept();

        if (!mwGuard) return;
        KisView *v = mwGuard->activeView();
        KisViewManager *m = mwGuard->viewManager();
        if (!v || !v->image() || !m) return;
        KisImageSP imgSp = v->image();
        const QRect bounds = imgSp->bounds();
        KisSelectionSP sel = m->selection();
        const qreal perPoint = imgSp->xRes();
        KisNodeCommandsAdapter adapter(m);

        if (editing) {
            KisShapeLayer *layer = dynamic_cast<KisShapeLayer*>(KisLayerUtils::findNodeByUuid(imgSp->root(), editing->uuid()).data());
            Sfx old;
            KoShape *before = sfxIn(KisNodeSP(layer), &old);
            KisCanvas2 *canvas = m->canvasBase();
            if (!before || !canvas) return;
            s.box = old.box * s.size / qMax(1, old.size);
            KoShape *fresh = sfxShape(s, perPoint);
            fresh->setTransformation(before->absoluteTransformation()); // mesmo lugar, giro e tamanho
            adapter.beginMacro(kundo2_i18n("Corrigir onomatopeia"));
            KUndo2Command *cmd = new KUndo2Command();
            canvas->shapeController()->addShapesDirect({fresh}, layer, cmd);
            canvas->shapeController()->removeShapes({before}, cmd);
            adapter.addExtraCommand(cmd);
            if (layer->KisBaseNode::name() == i18n("SFX · %1", old.word)) {
                adapter.addExtraCommand(new KisNodeRenameCommand(layer, layer->KisBaseNode::name(), i18n("SFX · %1", s.word)));
            }
            adapter.endMacro();
            return;
        }

        const QRect anchor = (sel && !sel->selectedRect().isEmpty()) ? sel->selectedRect().intersected(bounds) : bounds;
        s.box = qBound(240.0, anchor.width() * s.size / 100.0, qreal(bounds.width()));
        KoShape *shape = sfxShape(s, perPoint);
        shape->setTransformation(QTransform::fromTranslate(anchor.center().x() / perPoint, anchor.center().y() / imgSp->yRes()));
        KisShapeLayerSP layer = new KisShapeLayer(v->document()->shapeController(), imgSp, i18n("SFX · %1", s.word), OPACITY_OPAQUE_U8);
        layer->addShape(shape);
        const LayerPlace place(m, imgSp);
        adapter.addNode(layer, place.parent, place.above);

        if (openTransform) startTransform(mwGuard, KisImageWSP(imgSp), 60);
        showToast(mwGuard, i18n("Onomatopeia %1 inserida", s.word));
    });
    if (editing) {
        for (const auto &p : {qMakePair(fontGroup, start.font), qMakePair(styleGroup, start.style), qMakePair(colorGroup, int(start.inverted))}) {
            if (QAbstractButton *b = p.first->button(p.second)) b->setChecked(true);
        }
        sizeSl->setValue(start.size);
        skewSl->setValue(start.skew);
        perspSl->setValue(start.perspective);
        strokeSl->setValue(start.stroke);
        haloCheck->setChecked(start.halo);
        refreshPreview();
    } else {
        remember(d, QStringLiteral("sfx.fonte"), fontGroup);
        remember(d, QStringLiteral("sfx.estilo"), styleGroup);
        remember(d, QStringLiteral("sfx.cores"), colorGroup);
        remember(d, QStringLiteral("sfx.tamanho"), sizeSl);
        remember(d, QStringLiteral("sfx.inclinacao"), skewSl);
        remember(d, QStringLiteral("sfx.perspectiva"), perspSl);
        remember(d, QStringLiteral("sfx.contorno"), strokeSl);
        remember(d, QStringLiteral("sfx.halo"), haloCheck);
        remember(d, QStringLiteral("sfx.transformar"), transformCheck);
    }
    d->open();
}
