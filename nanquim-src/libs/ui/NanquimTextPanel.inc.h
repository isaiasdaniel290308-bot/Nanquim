/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Painel de Texto: abre sozinho com a ferramenta Texto e mostra fonte, tamanho, espaços e
// alinhamento do que está selecionado. Os campos e a lista de fontes estão no
// NanquimTextPanel.h; aqui fica a conversa com o texto do Krita.
//
// O Krita guarda dois conjuntos no provedor de recursos: o do texto inteiro e o das letras
// selecionadas. O KisTextPropertiesManager leva para o texto o que mudar neles, e já cuida
// do Desfazer. Sem texto selecionado, o conjunto do texto inteiro é o do próximo texto.
// ---------------------------------------------------------------------------
const QString TEXT_TOOL_ID = QStringLiteral("SvgTextTool");
QPointer<NanquimText::TextPanel> s_textPanel;
QPointer<NanquimText::FontPicker> s_fontPicker;
QPointer<NanquimOverlay> s_textOverlay;
bool s_textPanelClosed = false;   // fechado no ×: só volta quando a ferramenta for escolhida de novo
QString s_newFont;                // fonte acabada de adicionar, esperando o Krita reler as fontes

KisCanvasResourceProvider *textProvider(KisMainWindow *mw)
{
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    return vm ? vm->canvasResourceProvider() : nullptr;
}

bool textShapeSelected(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisCanvas2 *canvas = view ? view->canvasBase() : nullptr;
    if (!canvas || !canvas->selectedShapesProxy() || !canvas->selectedShapesProxy()->selection()) return false;
    const QList<KoShape*> shapes = canvas->selectedShapesProxy()->selection()->selectedEditableShapes();
    for (KoShape *s : shapes) {
        if (dynamic_cast<KoSvgTextShape*>(s)) return true;
    }
    return false;
}

NanquimText::Scope textScope(KisMainWindow *mw)
{
    KisCanvasResourceProvider *rp = textProvider(mw);
    if (!rp || !textShapeSelected(mw)) return NanquimText::NextText;
    const KoSvgTextPropertyData letters = rp->characterTextPropertyData();
    return letters.enabled && letters.spanSelection ? NanquimText::SelectedLetters : NanquimText::WholeText;
}

QVector<NanquimText::FaceOption> textFaces(const QString &family)
{
    QVector<NanquimText::FaceOption> out;
    const auto found = KoFontRegistry::instance()->representationByFamilyName(family);
    if (!found) return out;
    QSet<QString> seen;
    for (const KoSvgText::FontFamilyStyleInfo &st : found->styles) {
        NanquimText::FaceOption f;
        if (!st.localizedLabels.isEmpty()) {
            f.label = st.localizedLabels.value(QLocale(), st.localizedLabels.value(QLocale(QLocale::English), st.localizedLabels.constBegin().value()));
        }
        f.weight = qRound(st.instanceCoords.value(QStringLiteral("wght"), 400));
        f.stretch = qRound(st.instanceCoords.value(QStringLiteral("wdth"), 100));
        const bool slanted = st.isItalic || st.isOblique || !qFuzzyIsNull(st.instanceCoords.value(QStringLiteral("ital"), 0))
            || !qFuzzyIsNull(st.instanceCoords.value(QStringLiteral("slnt"), 0));
        f.slant = !slanted ? QFont::StyleNormal : (st.isOblique && !st.isItalic ? QFont::StyleOblique : QFont::StyleItalic);
        if (f.label.isEmpty() || seen.contains(f.label)) continue;
        seen.insert(f.label);
        out << f;
    }
    std::sort(out.begin(), out.end(), [](const NanquimText::FaceOption &a, const NanquimText::FaceOption &b) {
        if (a.stretch != b.stretch) return a.stretch > b.stretch;
        if (a.weight != b.weight) return a.weight < b.weight;
        return a.slant < b.slant;
    });
    return out;
}

NanquimText::PanelState readTextState(KisMainWindow *mw)
{
    using P = KoSvgTextProperties;
    using namespace KoSvgText;
    NanquimText::PanelState st;
    KisCanvasResourceProvider *rp = textProvider(mw);
    if (!rp) return st;
    st.scope = textScope(mw);
    const KoSvgTextPropertyData whole = rp->textPropertyData();
    const KoSvgTextPropertyData letters = rp->characterTextPropertyData();
    auto dataFor = [&](P::PropertyId id) -> const KoSvgTextPropertyData & {
        return st.scope == NanquimText::SelectedLetters && !P::propertyIsBlockOnly(id) ? letters : whole;
    };
    auto get = [&](P::PropertyId id) {
        const KoSvgTextPropertyData &d = dataFor(id);
        return d.commonProperties.property(id, d.inheritedProperties.propertyOrDefault(id));
    };
    auto mixed = [&](P::PropertyId id, NanquimText::Field f) {
        if (dataFor(id).tristate.contains(id)) st.mixed.insert(f);
    };
    NanquimText::TextStyle &s = st.style;

    const QString family = get(P::FontFamiliesId).toStringList().value(0, QStringLiteral("sans-serif"));
    s.family = KoFontRegistry::instance()->wwsNameByFamilyName(family).value_or(family);
    mixed(P::FontFamiliesId, NanquimText::Family);
    s.weight = get(P::FontWeightId).toInt();
    mixed(P::FontWeightId, NanquimText::Weight);
    s.stretch = get(P::FontStretchId).toInt();
    mixed(P::FontStretchId, NanquimText::Stretch);
    s.slant = int(get(P::FontStyleId).value<CssFontStyleData>().style);
    mixed(P::FontStyleId, NanquimText::Slant);

    const CssLengthPercentage size = get(P::FontSizeId).value<CssLengthPercentage>();
    const CssLengthPercentage around = whole.commonProperties.propertyOrDefault(P::FontSizeId).value<CssLengthPercentage>();
    s.size = size.unit == CssLengthPercentage::Absolute ? size.value : size.value * (around.unit == CssLengthPercentage::Absolute ? around.value : 12.0);
    if (s.size <= 0.0) s.size = 12.0;
    mixed(P::FontSizeId, NanquimText::Size);

    // valor em pt, venha ele em pt, em proporção da letra ou em %
    auto points = [&s](const CssLengthPercentage &l) { return l.unit == CssLengthPercentage::Absolute ? l.value : l.value * s.size; };
    const LineHeightInfo lh = get(P::LineHeightId).value<LineHeightInfo>();
    s.leadingAuto = lh.isNormal;
    s.leading = lh.isNormal ? s.size * 1.2 : lh.isNumber ? lh.value * s.size : points(lh.length);
    mixed(P::LineHeightId, NanquimText::Leading);
    const AutoLengthPercentage ls = get(P::LetterSpacingId).value<AutoLengthPercentage>();
    s.tracking = ls.isAuto ? 0.0 : points(ls.length) / s.size * 1000.0;
    mixed(P::LetterSpacingId, NanquimText::Tracking);
    s.baseline = get(P::BaselineShiftModeId).toInt() == int(ShiftLengthPercentage) ? points(get(P::BaselineShiftValueId).value<CssLengthPercentage>()) : 0.0;
    mixed(P::BaselineShiftValueId, NanquimText::Baseline);

    s.caps = get(P::TextTransformId).value<TextTransformInfo>().capitals & TextTransformUppercase;
    mixed(P::TextTransformId, NanquimText::Caps);
    s.smallCaps = get(P::FontVariantCapsId).toInt() == int(CapsSmall);
    mixed(P::FontVariantCapsId, NanquimText::SmallCaps);
    const TextDecorations deco = get(P::TextDecorationLineId).value<TextDecorations>();
    s.underline = deco.testFlag(DecorationUnderline);
    s.strike = deco.testFlag(DecorationLineThrough);
    mixed(P::TextDecorationLineId, NanquimText::Underline);
    mixed(P::TextDecorationLineId, NanquimText::Strike);

    // texto solto usa a âncora; caixa de texto usa o alinhamento. O painel grava os dois.
    const int align = get(P::TextAlignAllId).toInt();
    const int anchor = whole.commonProperties.propertyOrDefault(P::TextAnchorId).toInt();
    s.align = align == int(AlignJustify) ? NanquimText::AlignJustify
              : align == int(AlignCenter) || anchor == int(AnchorMiddle) ? NanquimText::AlignCenter
              : align == int(AlignRight) || align == int(AlignEnd) || anchor == int(AnchorEnd) ? NanquimText::AlignRight
                                                                                                 : NanquimText::AlignLeft;
    mixed(P::TextAlignAllId, NanquimText::Align);

    st.current = rp->fgColor().toQColor();
    st.color = st.current;
    if (st.scope != NanquimText::NextText) {
        const QSharedPointer<KoColorBackground> fill = get(P::FillId).value<BackgroundProperty>().property.dynamicCast<KoColorBackground>();
        st.color = fill ? fill->color() : QColor(Qt::black);
    }
    st.faces = textFaces(s.family);
    return st;
}

// Grava no texto só os campos que mudaram
void applyTextEdit(KisMainWindow *mw, const NanquimText::TextStyle &s, const QSet<int> &fields, const QColor &color = QColor())
{
    using P = KoSvgTextProperties;
    using namespace KoSvgText;
    KisCanvasResourceProvider *rp = textProvider(mw);
    if (!rp) return;
    const bool lettersOnly = textScope(mw) == NanquimText::SelectedLetters;
    KoSvgTextPropertyData whole = rp->textPropertyData();
    KoSvgTextPropertyData letters = rp->characterTextPropertyData();
    bool wholeChanged = false, lettersChanged = false;
    auto target = [&](P::PropertyId id) -> KoSvgTextPropertyData & {
        const bool l = lettersOnly && !P::propertyIsBlockOnly(id) && id != P::TextAnchorId;
        (l ? lettersChanged : wholeChanged) = true;
        return l ? letters : whole;
    };
    auto set = [&](P::PropertyId id, const QVariant &v) {
        KoSvgTextPropertyData &d = target(id);
        d.commonProperties.setProperty(id, v);
        d.tristate.remove(id);
    };
    auto clear = [&](P::PropertyId id) {
        KoSvgTextPropertyData &d = target(id);
        d.commonProperties.removeProperty(id);
        d.tristate.remove(id);
    };

    if (fields.contains(NanquimText::Family)) {
        // as fontes de reserva (para letras que a principal não tem) continuam as mesmas
        QStringList list = (lettersOnly ? letters : whole).commonProperties.property(P::FontFamiliesId).toStringList();
        if (list.isEmpty()) list << s.family;
        else list[0] = s.family;
        set(P::FontFamiliesId, list);
    }
    if (fields.contains(NanquimText::Weight)) set(P::FontWeightId, s.weight);
    if (fields.contains(NanquimText::Stretch)) set(P::FontStretchId, s.stretch);
    if (fields.contains(NanquimText::Slant)) set(P::FontStyleId, QVariant::fromValue(CssFontStyleData(QFont::Style(s.slant))));
    if (fields.contains(NanquimText::Size)) set(P::FontSizeId, QVariant::fromValue(CssLengthPercentage(s.size)));
    if (fields.contains(NanquimText::Leading)) {
        LineHeightInfo lh;
        lh.isNormal = s.leadingAuto;
        if (!s.leadingAuto) lh.length = CssLengthPercentage(s.leading);
        set(P::LineHeightId, QVariant::fromValue(lh));
    }
    if (fields.contains(NanquimText::Tracking)) {
        set(P::LetterSpacingId, QVariant::fromValue(qFuzzyIsNull(s.tracking) ? AutoLengthPercentage()
                                                                              : AutoLengthPercentage(s.tracking / 1000.0, CssLengthPercentage::Em)));
    }
    if (fields.contains(NanquimText::Baseline)) {
        if (qFuzzyIsNull(s.baseline)) {
            clear(P::BaselineShiftModeId);
            clear(P::BaselineShiftValueId);
        } else {
            set(P::BaselineShiftModeId, int(ShiftLengthPercentage));
            set(P::BaselineShiftValueId, QVariant::fromValue(CssLengthPercentage(s.baseline)));
        }
    }
    if (fields.contains(NanquimText::Caps)) {
        TextTransformInfo t;
        t.capitals = s.caps ? TextTransformUppercase : TextTransformNone;
        set(P::TextTransformId, QVariant::fromValue(t));
    }
    if (fields.contains(NanquimText::SmallCaps)) set(P::FontVariantCapsId, QVariant::fromValue(s.smallCaps ? CapsSmall : CapsNormal));
    if (fields.contains(NanquimText::Underline) || fields.contains(NanquimText::Strike)) {
        TextDecorations deco;
        deco.setFlag(DecorationUnderline, s.underline);
        deco.setFlag(DecorationLineThrough, s.strike);
        set(P::TextDecorationLineId, QVariant::fromValue(deco));
    }
    if (fields.contains(NanquimText::Align)) {
        const TextAlign a = s.align == NanquimText::AlignCenter ? AlignCenter : s.align == NanquimText::AlignRight ? AlignEnd
                            : s.align == NanquimText::AlignJustify ? AlignJustify : AlignStart;
        const TextAnchor n = s.align == NanquimText::AlignCenter ? AnchorMiddle : s.align == NanquimText::AlignRight ? AnchorEnd : AnchorStart;
        set(P::TextAlignAllId, int(a));
        set(P::TextAnchorId, int(n));
    }
    if (color.isValid()) {
        set(P::FillId, QVariant::fromValue(BackgroundProperty(QSharedPointer<KoShapeBackground>(new KoColorBackground(color)))));
    }

    if (wholeChanged) rp->setTextPropertyData(whole);
    if (lettersChanged) rp->setCharacterPropertyData(letters);

    // o próximo texto, nesta ou noutra vez que o app abrir, começa com o último estilo usado
    if (!lettersOnly && !fields.isEmpty()) {
        KSharedConfig::openConfig()->group("Nanquim").writeEntry(
            "textLastStyle", QString::fromUtf8(QJsonDocument(NanquimText::toJson(s)).toJson(QJsonDocument::Compact)));
    }
}

QString textFontsFolder()
{
    return KoResourcePaths::saveLocation("data", QStringLiteral("/fonts/"), true);
}

// As fontes de quadrinho do Nanquim entram na pasta de fontes do Krita uma vez, para a
// ferramenta Texto enxergá-las. Precisa rodar antes de o Krita montar a lista de fontes.
void shareComicFonts()
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    if (cfg.readEntry("textComicFontsV1", false)) return;
    const QDir folder(textFontsFolder());
    int copied = 0;
    for (const char *name : {"Anton-Regular.ttf", "Bangers-Regular.ttf", "PermanentMarker-Regular.ttf"}) {
        const QString file = QLatin1String(name);
        const QString dest = folder.filePath(file);
        if (QFile::exists(dest)) {
            ++copied;
            continue;
        }
        const QStringList places = {QStringLiteral("assets:/fonts/"),
                                    QCoreApplication::applicationDirPath() + QStringLiteral("/../share/nanquim/fonts/"),
                                    QCoreApplication::applicationDirPath() + QStringLiteral("/fonts/")};
        for (const QString &place : places) {
            const QString from = place + file;
            if (QFile::exists(from) && QFile::copy(from, dest)) {
                QFile::setPermissions(dest, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser | QFile::WriteUser);
                ++copied;
                break;
            }
        }
    }
    if (copied == 3) cfg.writeEntry("textComicFontsV1", true);
}

void fillFontPicker()
{
    if (!s_fontPicker) return;
    // o Qt não conhece as fontes da pasta do Krita: sem isto o nome delas sairia na fonte comum
    static QSet<QString> s_known;
    const QFileInfoList files = QDir(textFontsFolder()).entryInfoList({QStringLiteral("*.ttf"), QStringLiteral("*.otf")}, QDir::Files);
    for (const QFileInfo &f : files) {
        if (s_known.contains(f.filePath())) continue;
        s_known.insert(f.filePath());
        NanquimTheme::registerFontFile(f.filePath());
    }
    QVector<NanquimText::FontEntry> fonts;
    const QList<KoFontFamilyWWSRepresentation> all = KoFontRegistry::instance()->collectRepresentations();
    for (const KoFontFamilyWWSRepresentation &r : all) {
        if (r.fontFamilyName.isEmpty()) continue;
        fonts << NanquimText::FontEntry{r.fontFamilyName, r.localizedFontFamilyNames.value(QLocale(), r.fontFamilyName)};
    }
    s_fontPicker->model->setFonts(fonts);
}

void placeTextPanel(KisMainWindow *mw)
{
    if (!mw || !s_textPanel) return;
    QWidget *central = mw->centralWidget();
    if (!central) return;
    const QRect usable = NanquimWindowFit::usableInside(mw, 8);
    const QRect area = QRect(central->mapTo(mw, QPoint(0, 0)), central->size()).intersected(usable);
    int right = area.right() - 8;
    // painel de camadas ou cor aberto na direita: o de texto fica ao lado dele
    if (QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID)) {
        const QRect h(host->mapTo(mw, QPoint(0, 0)), host->size());
        if (host->isVisible() && h.center().x() > area.center().x()) right = h.left() - 8;
    }
    const int w = NanquimText::TextPanel::WIDTH, top = area.top() + 8, room = qMax(200, area.bottom() - top - 8);
    const int x = qMax(area.left() + 8, right - w + 1);
    s_textPanel->setGeometry(x, top, w, qMin(room, s_textPanel->fullHeight()));
    if (s_fontPicker) {
        // ao lado do painel; sem espaço, por cima dele
        const int px = x - 8 - w >= area.left() + 8 ? x - 8 - w : x;
        s_fontPicker->setGeometry(px, top, w, qMin(room, 580));
        if (s_fontPicker->isVisible()) s_fontPicker->raise();
    }
}

void refreshTextPanel(KisMainWindow *mw)
{
    if (!mw || !s_textPanel || !s_textPanel->isVisible()) return;
    const NanquimText::PanelState st = readTextState(mw);
    s_textPanel->setState(st);
    if (s_fontPicker) s_fontPicker->setCurrent(st.mixed.contains(NanquimText::Family) ? QString() : st.style.family);
}

void updateTextPanel(KisMainWindow *mw, bool animate)
{
    if (!mw || !s_textPanel) return;
    const QString tool = KoToolManager::instance()->activeToolId();
    if (tool != TEXT_TOOL_ID) s_textPanelClosed = false;
    const bool want = tool == TEXT_TOOL_ID && !s_textPanelClosed && !s_focusMode && !canvasOnlyActive(mw) && mw->activeView()
        && (s_classic || mw->property("nanquimOnCanvas").toBool());
    if (want == s_textPanel->isVisible()) {
        if (want) placeTextPanel(mw);
        return;
    }
    if (!want) {
        const QRect geom = s_textPanel->geometry();
        const QPixmap shot = animate ? lightShot(s_textPanel->grab()) : QPixmap();
        if (s_fontPicker) s_fontPicker->hide();
        s_textPanel->hide();
        if (animate && !shot.isNull()) animateOut(s_textOverlay, mw, geom, shot, +1);
        return;
    }
    s_textPanel->show();
    refreshTextPanel(mw);
    placeTextPanel(mw);
    s_textPanel->raise();
    if (animate) animateIn(s_textOverlay, mw, s_textPanel, +1, NanquimTheme::palette().surface);
}

void refreshTextTheme()
{
    if (s_textPanel) {
        s_textPanel->refreshTheme();
        s_textPanel->setPresets(s_textPanel->presets());
    }
    if (s_fontPicker) s_fontPicker->refreshTheme();
}

// As fontes do sistema ou da pasta do Krita mudaram com o app aberto
void fontsChanged(KisMainWindow *mw)
{
    fillFontPicker();
    if (!s_newFont.isEmpty() && KoFontRegistry::instance()->representationByFamilyName(s_newFont)) {
        if (s_fontPicker) s_fontPicker->search->setText(s_newFont);
        showToast(mw, i18n("Fonte adicionada: %1", s_newFont));
        s_newFont.clear();
    }
    refreshTextPanel(mw);
}

void addTextFont(KisMainWindow *mw)
{
    KoFileDialog dlg(mw, KoFileDialog::OpenFile, QStringLiteral("NanquimTextFont"));
    dlg.setCaption(i18n("Escolher fonte (.ttf ou .otf)"));
#ifndef Q_OS_ANDROID
    dlg.setNameFilter(i18n("Fontes (*.ttf *.otf)"));
#endif
    const QString chosen = dlg.filename();
    if (chosen.isEmpty()) return;
    // no Android o seletor devolve um endereço, não um nome de arquivo
    QString name = QFileInfo(QUrl::fromPercentEncoding(chosen.toUtf8())).fileName();
    name = name.mid(name.lastIndexOf(QLatin1Char(':')) + 1);
    QFile in(chosen);
    const QByteArray data = in.open(QIODevice::ReadOnly) ? in.readAll() : QByteArray();
    const QByteArray magic = data.left(4);
    const bool otf = magic == "OTTO";
    if (!otf && magic != QByteArray("\0\1\0\0", 4) && magic != "true" && magic != "ttcf") {
        showToast(mw, i18n("Este arquivo não é uma fonte .ttf ou .otf"));
        return;
    }
    if (!name.endsWith(QLatin1String(".ttf"), Qt::CaseInsensitive) && !name.endsWith(QLatin1String(".otf"), Qt::CaseInsensitive)) {
        name += otf ? QStringLiteral(".otf") : QStringLiteral(".ttf");
    }
    const QString dest = QDir(textFontsFolder()).filePath(name);
    QSaveFile out(dest);
    if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) {
        showToast(mw, i18n("Não consegui guardar a fonte. Veja se há espaço livre."));
        return;
    }
    s_newFont = NanquimTheme::registerFontFile(dest);
    // O Krita vigia a pasta e relê as fontes sozinho; o patch 0009 faz a pasta entrar nessa
    // releitura. Se o aviso do sistema não vier (acontece em alguns aparelhos), pede aqui.
    QPointer<KisMainWindow> guard(mw);
    QTimer::singleShot(2500, mw, [guard]() {
        if (!guard || s_newFont.isEmpty()) return;
        QMetaObject::invokeMethod(KoFontRegistry::instance(), "updateConfig");
        fontsChanged(guard);
        s_newFont.clear();
    });
}

void buildTextPanel(KisMainWindow *mw)
{
    KisCanvasResourceProvider *rp = textProvider(mw);
    if (!rp || s_textPanel) return;
    shareComicFonts();
    QPointer<KisMainWindow> guard(mw);
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");

    s_textPanel = new NanquimText::TextPanel(mw);
    s_textPanel->hide();
    KisKineticScroller::createPreconfiguredScroller(s_textPanel->scroll);
    {
        QVector<NanquimText::TextStyle> presets;
        const QJsonArray saved = QJsonDocument::fromJson(cfg.readEntry("textPresets", QString()).toUtf8()).array();
        for (const QJsonValue &v : saved) presets << NanquimText::fromJson(v.toObject());
        s_textPanel->setPresets(presets);
    }
    auto backToPage = [guard]() {
        KisView *view = guard ? guard->activeView() : nullptr;
        if (view && view->canvasBase() && !qobject_cast<QLineEdit*>(QApplication::focusWidget())) view->canvasBase()->canvasWidget()->setFocus();
    };
    s_textPanel->onEdit = [guard, backToPage](const NanquimText::TextStyle &s, const QSet<int> &fields) {
        applyTextEdit(guard, s, fields);
        backToPage();
    };
    s_textPanel->onUseCurrentColor = [guard, backToPage]() {
        if (KisCanvasResourceProvider *p = textProvider(guard)) {
            applyTextEdit(guard, s_textPanel->state().style, {}, p->fgColor().toQColor());
            backToPage();
        }
    };
    s_textPanel->onClose = [guard]() {
        s_textPanelClosed = true;
        updateTextPanel(guard, true);
    };
    s_textPanel->onPresetsChanged = [guard]() {
        QJsonArray list;
        for (const NanquimText::TextStyle &s : s_textPanel->presets()) list << NanquimText::toJson(s);
        KSharedConfig::openConfig()->group("Nanquim").writeEntry("textPresets", QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)));
        KSharedConfig::openConfig()->sync();
        QTimer::singleShot(0, guard, [guard]() { placeTextPanel(guard); });
    };
    s_textPanel->onOpenFonts = [guard, backToPage]() {
        if (!guard) return;
        if (!s_fontPicker) {
            KConfigGroup c = KSharedConfig::openConfig()->group("Nanquim");
            s_fontPicker = new NanquimText::FontPicker(guard);
            s_fontPicker->hide();
            KisKineticScroller::createPreconfiguredScroller(s_fontPicker->list);
            s_fontPicker->model->setFavorites(c.readEntry("textFontFavorites", QStringList()));
            s_fontPicker->model->setRecent(c.readEntry("textFontRecent", QStringList()));
            fillFontPicker();
            s_fontPicker->onPick = [guard, backToPage](const QString &family) {
                if (!s_textPanel) return;
                NanquimText::TextStyle s = s_textPanel->state().style;
                s.family = family;
                applyTextEdit(guard, s, {NanquimText::Family});
                refreshTextPanel(guard);
                backToPage();
            };
            s_fontPicker->onListsChanged = []() {
                KConfigGroup g = KSharedConfig::openConfig()->group("Nanquim");
                g.writeEntry("textFontFavorites", s_fontPicker->model->favorites());
                g.writeEntry("textFontRecent", s_fontPicker->model->recent());
            };
            s_fontPicker->onAddFont = [guard]() { addTextFont(guard); };
            s_fontPicker->onClosed = backToPage;
        } else if (s_fontPicker->isVisible()) {
            s_fontPicker->closePicker();
            return;
        }
        s_fontPicker->show();
        refreshTextPanel(guard);
        placeTextPanel(guard);
        s_fontPicker->raise();
        s_fontPicker->openAtCurrent();
        static QPointer<NanquimOverlay> s_overlay;
        animateIn(s_overlay, guard, s_fontPicker, +1, NanquimTheme::palette().surface);
    };

    // o último estilo usado vale para o próximo texto
    const QByteArray last = cfg.readEntry("textLastStyle", QString()).toUtf8();
    if (!last.isEmpty()) applyTextEdit(mw, NanquimText::fromJson(QJsonDocument::fromJson(last).object()), NanquimText::presetFields());

    QTimer *refresh = new QTimer(s_textPanel);
    refresh->setSingleShot(true);
    refresh->setInterval(15);   // selecionar texto avisa várias vezes seguidas
    QObject::connect(refresh, &QTimer::timeout, mw, [guard]() { refreshTextPanel(guard); });
    auto later = [refresh]() { if (!refresh->isActive()) refresh->start(); };
    QObject::connect(rp, &KisCanvasResourceProvider::sigTextPropertiesChanged, refresh, later);
    QObject::connect(rp, &KisCanvasResourceProvider::sigCharacterPropertiesChanged, refresh, later);
    QObject::connect(rp, &KisCanvasResourceProvider::sigFGColorChanged, refresh, later);
    QObject::connect(KoToolManager::instance(), &KoToolManager::changedTool, s_textPanel, [guard]() { updateTextPanel(guard, true); });
    QObject::connect(mw, &KisMainWindow::activeViewChanged, s_textPanel, [guard]() {
        QTimer::singleShot(0, guard, [guard]() { updateTextPanel(guard, false); });
    });
    // o painel acompanha a janela, os painéis da lateral e a tela cheia
    auto follow = [guard]() {
        QTimer::singleShot(0, guard, [guard]() { updateTextPanel(guard, false); });
    };
    EventFn *watch = new EventFn(s_textPanel, [follow](QObject *, QEvent *e) {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Move || e->type() == QEvent::Show || e->type() == QEvent::Hide) follow();
        return false;
    });
    if (mw->centralWidget()) mw->centralWidget()->installEventFilter(watch);
    if (QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID)) host->installEventFilter(watch);
    if (QAction *canvasOnly = act(mw, "view_show_canvas_only")) QObject::connect(canvasOnly, &QAction::toggled, s_textPanel, follow);
    QObject::connect(KisResourceLocator::instance(), &KisResourceLocator::storageResynchronized, s_textPanel, [guard]() {
        if (s_fontPicker || !s_newFont.isEmpty()) QTimer::singleShot(0, guard, [guard]() { fontsChanged(guard); });
    });

    // tocar de novo no T traz de volta o painel fechado no ×
    if (QAction *a = act(mw, "SvgTextTool")) {
        QObject::connect(a, &QAction::triggered, s_textPanel, [guard]() {
            s_textPanelClosed = false;
            QTimer::singleShot(0, guard, [guard]() { updateTextPanel(guard, true); });
        });
    }
}
