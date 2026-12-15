/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Galeria (design "Main"): substitui a tela inicial do Krita
// ---------------------------------------------------------------------------
const QString GALLERY_ID = QStringLiteral("nanquimGallery");

QPixmap renderSvg(const QString &svg, const QSize &logical)
{
    const qreal dpr = qApp->devicePixelRatio();
    QByteArray data = svg.toUtf8();
    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "svg");
    reader.setScaledSize(logical * dpr);
    QImage image = reader.read();
    if (image.isNull()) {
        return QPixmap();
    }
    image.setDevicePixelRatio(dpr);
    return QPixmap::fromImage(image);
}

// Marca NANQUIM: Chillax Bold (o CI baixa; se falhar, Montserrat Bold), engrossada
// com um contorno de 0,045 em e letras um pouco mais juntas, como no design.
QPixmap brandWordmark(int pixelSize, const QColor &color)
{
    static QString s_family;
    if (s_family.isEmpty()) {
        const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/splash/fonts/brand-bold.otf"));
        const QStringList families = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList();
        s_family = families.isEmpty() ? QStringLiteral("Montserrat") : families.first();
    }
    QFont f(s_family);
    f.setPixelSize(pixelSize);
    f.setWeight(QFont::Bold);
    f.setLetterSpacing(QFont::PercentageSpacing, 98.5);
    const QString text = QStringLiteral("NANQUIM");
    QPainterPath path;
    path.addText(0, 0, f, text);
    const qreal stroke = 0.045 * pixelSize;
    const QRectF box = path.boundingRect().adjusted(-stroke, -stroke, stroke, stroke);
    const qreal dpr = qApp->devicePixelRatio();
    QPixmap pm((box.size() * dpr).toSize() + QSize(2, 2));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::Antialiasing);
    g.translate(-box.topLeft() + QPointF(0.5, 0.5));
    g.setPen(QPen(color, stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    g.setBrush(color);
    g.drawPath(path);
    g.end();
    return pm;
}

const char *DROP_SVG =
    "<svg xmlns='http://www.w3.org/2000/svg' width='64' height='64' viewBox='0 0 64 64'>"
    "<defs><linearGradient id='g' x1='0' y1='0' x2='1' y2='1'>"
    "<stop offset='0' stop-color='#2f7568'/><stop offset='1' stop-color='#6fbfad'/></linearGradient></defs>"
    "<path d='M22 5h20c4 8 11 16 11 25 0 12-13 22-21 30-8-8-21-18-21-30 0-9 7-17 11-25z' fill='url(#g)'/>"
    "<path d='M32 36v22' stroke='#24231f' stroke-width='3.4' stroke-linecap='round'/>"
    "<circle cx='32' cy='28' r='4.6' fill='#24231f'/></svg>";

const char *GALLERY_STYLE =
    "QWidget#nanquimGallery, QWidget#nanquimHomePage, QWidget#nanquimChapterPage { background: #24231f; }"
    "QWidget#nanquimGallery QLabel { color: #eeeae0; }"
    "QWidget#nanquimGalleryHeader { background: #24231f; border-bottom: 1px solid #34332e; }"
    "QLabel#nanquimBrand { font-size: 22px; font-weight: 800; }"
    "QLabel#nanquimSection { color: #a8a398; font-size: 13px; font-weight: 600; }"
    "QLabel#nanquimFooter { color: #7a766d; font-size: 12px; }"
    "QLabel#nanquimHint { color: #a8a398; font-size: 13px; }"
    "QLabel#nanquimEmpty { color: #a8a398; font-size: 14px; border: 2px dashed #4a4842; border-radius: 16px; }"
    "QLabel#nanquimKicker { color: #6fbfad; font-size: 12px; font-weight: 600; }"
    "QLabel#nanquimChapterTitle { font-size: 26px; font-weight: 800; }"
    "QLabel#nanquimChapterInfo { color: #a8a398; font-size: 13px; }"
    "QLineEdit#nanquimSearch { min-height: 44px; padding: 0 12px; border-radius: 12px; background: #2e2d29;"
    "  border: 1px solid #7a766d; color: #eeeae0; font-size: 14px; }"
    "QLineEdit#nanquimSearch:focus { border: 2px solid #3e8e7e; }"
    "QPushButton.nanquimGhost, QToolButton.nanquimGhost { min-height: 44px; padding: 0 16px; border-radius: 12px;"
    "  border: 1px solid #4a4842; background: #34332e; color: #eeeae0; font-size: 14px; font-weight: 600; }"
    "QToolButton.nanquimGhost::menu-indicator { image: none; width: 0px; }"
    "QPushButton.nanquimGhost:pressed, QToolButton.nanquimGhost:pressed { background: #4a4842; }"
    "QPushButton.nanquimGhost:checked { background: rgba(62, 142, 126, 40); border-color: #3e8e7e; color: #cde9e1; }"
    "QPushButton#nanquimIconButton, QToolButton#nanquimIconButton { min-width: 44px; max-width: 44px; padding: 0; }"
    "QPushButton#nanquimFlatIcon { border: none; background: transparent; min-width: 44px; max-width: 44px; padding: 0; }"
    "QPushButton#nanquimBackToDrawing { min-height: 44px; padding: 0 16px; border-radius: 12px;"
    "  border: 1px solid rgba(62, 142, 126, 115); background: rgba(62, 142, 126, 30); color: #6fbfad;"
    "  font-size: 14px; font-weight: 600; }"
    "QPushButton#nanquimBackToDrawing:pressed { background: rgba(62, 142, 126, 60); }"
    "QPushButton#nanquimPrimary { min-height: 44px; padding: 0 20px; border-radius: 12px; border: none; color: #ffffff;"
    "  font-size: 14px; font-weight: 700; background: #2f7568; }"
    "QPushButton.nanquimChip { min-height: 40px; padding: 0 16px; border-radius: 20px; border: 1px solid #4a4842;"
    "  background: #34332e; color: #cfcabf; font-size: 13px; font-weight: 600; }"
    "QPushButton.nanquimChip:checked { background: rgba(62, 142, 126, 40); color: #cde9e1; border-color: rgba(62, 142, 126, 128); }"
    "QListView#nanquimRecents { background: transparent; border: none; }"
    "QLabel#nanquimH2 { font-size: 18px; font-weight: 700; }"
    "QFrame#nanquimContinue { background: #2e2d29; border: 1px solid #524f48; border-radius: 16px; }"
    "QLabel#nanquimContinueTitle { font-size: 28px; font-weight: 700; }"
    "QLabel#nanquimContinueSub { color: #a8a398; font-size: 15px; }"
    "QLabel#nanquimContinueInfo { color: #a8a398; font-size: 14px; }"
    "QPushButton#nanquimContinueGo { min-height: 56px; border-radius: 12px; border: none; color: #ffffff;"
    "  font-size: 17px; font-weight: 700; background: #2f7568; }"
    "QPushButton#nanquimContinueGo:pressed { background: #2f7568; }"
    "QPushButton#nanquimContinueChapter { min-height: 48px; border-radius: 12px; border: 1px solid #5a574f;"
    "  background: transparent; color: #eeeae0; font-size: 15px; font-weight: 600; }"
    "QPushButton#nanquimContinueChapter:pressed { background: #4a4842; }"
    "QPushButton#nanquimLink { min-height: 44px; padding: 0 8px; border: none; background: transparent; color: #6fbfad;"
    "  font-size: 15px; font-weight: 600; }"
    "QPushButton#nanquimLink:pressed { color: #8fd3c3; }"
    "QWidget#nanquimNewStrip { background: #2e2d29; border-top: 1px solid #524f48; }"
    "QScrollArea#nanquimHomeScroll { background: transparent; border: none; }"
    "QPushButton#nanquimHomeContinue { min-height: 44px; padding: 0 16px; border-radius: 12px; text-align: left;"
    "  border: 1px solid rgba(111, 191, 173, 110); color: #eeeae0; font-size: 14px; font-weight: 600;"
    "  background: #34332e; }"
    "QPushButton#nanquimHomeContinue:pressed { background: #2a3d38; }"
    "QWidget#nanquimHomeBody { background: #24231f; }";

// miniatura de papel com sombra e o nome embaixo
QString chapterOf(const QString &path);
QString chapterNameOf(const QString &path);

// as miniaturas dos recentes são quadradas, com faixas escuras dos lados;
// aqui as faixas são cortadas para a página preencher o cartão inteiro
QPixmap trimmedThumb(const QIcon &icon)
{
    if (icon.isNull()) return QPixmap();
    static QHash<qint64, QPixmap> cache;
    const qint64 key = icon.cacheKey();
    auto it = cache.constFind(key);
    if (it != cache.constEnd()) return it.value();
    const QPixmap pm = icon.pixmap(QSize(512, 512));
    if (pm.isNull()) return QPixmap();
    const QImage img = pm.toImage().convertToFormat(QImage::Format_ARGB32);
    const int w = img.width();
    const int h = img.height();
    const QColor text = qApp->palette().color(QPalette::Text);
    const QColor window = qApp->palette().color(QPalette::Window);
    const QColor blended = QColor::fromRgbF(text.redF() * 0.1 + window.redF() * 0.9,
                                            text.greenF() * 0.1 + window.greenF() * 0.9,
                                            text.blueF() * 0.1 + window.blueF() * 0.9);
    auto same = [](QRgb a, QRgb b) {
        return qAbs(qRed(a) - qRed(b)) < 5 && qAbs(qGreen(a) - qGreen(b)) < 5
                && qAbs(qBlue(a) - qBlue(b)) < 5 && qAbs(qAlpha(a) - qAlpha(b)) < 5;
    };
    auto isBar = [&](QRgb c) {
        return same(c, blended.rgb()) || (qAlpha(c) == 255 && QColor(c).lightness() < 80);
    };
    QRect keep(0, 0, w, h);
    const QRgb side = img.pixel(0, h / 2);
    if (isBar(side) && same(side, img.pixel(w - 1, h / 2))) {
        auto uniformCol = [&](int x) { for (int y = 0; y < h; y += 3) if (!same(img.pixel(x, y), side)) return false; return true; };
        int l = 0, r = w - 1;
        while (l < w / 2 && uniformCol(l)) l++;
        while (r > w / 2 && uniformCol(r)) r--;
        keep.setLeft(l);
        keep.setRight(r);
    }
    const QRgb top = img.pixel(w / 2, 0);
    if (isBar(top) && same(top, img.pixel(w / 2, h - 1))) {
        auto uniformRow = [&](int y) { for (int x = 0; x < w; x += 3) if (!same(img.pixel(x, y), top)) return false; return true; };
        int t = 0, b = h - 1;
        while (t < h / 2 && uniformRow(t)) t++;
        while (b > h / 2 && uniformRow(b)) b--;
        keep.setTop(t);
        keep.setBottom(b);
    }
    QPixmap out = (keep.width() > w / 8 && keep.height() > h / 8) ? QPixmap::fromImage(img.copy(keep)) : pm;
    if (cache.size() > 300) cache.clear();
    cache.insert(key, out);
    return out;
}

// onde a página cabe dentro de 'box', centralizada e encostada embaixo
QRect fitPage(const QSize &content, const QRect &box)
{
    QSize sz = content.isEmpty() ? QSize(707, 1000) : content;
    sz.scale(box.size(), Qt::KeepAspectRatio);
    sz = sz.expandedTo(QSize(8, 8));
    return QRect(box.left() + (box.width() - sz.width()) / 2, box.bottom() - sz.height() + 1, sz.width(), sz.height());
}

// papel com sombra e a miniatura por cima
QRect paintPage(QPainter *g, const QRect &box, const QIcon &icon, int radius)
{
    const QPixmap pm = trimmedThumb(icon);
    const QRect paper = fitPage(pm.isNull() ? QSize() : pm.size(), box);
    g->setPen(Qt::NoPen);
    for (int i = 5; i >= 1; --i) {
        g->setBrush(QColor(0, 0, 0, 12 + 6 * (5 - i)));
        g->drawRoundedRect(paper.adjusted(-i / 2, i, i / 2, i + 1), radius + i, radius + i);
    }
    g->setBrush(QColor(0xfa, 0xfa, 0xf7));
    g->drawRoundedRect(paper, radius, radius);
    if (!pm.isNull()) {
        QPainterPath clip;
        clip.addRoundedRect(paper, radius, radius);
        g->save();
        g->setClipPath(clip);
        g->drawPixmap(paper, pm);
        g->restore();
    }
    return paper;
}

QString relativeWhen(const QDateTime &t)
{
    if (!t.isValid()) return QString();
    const qint64 s = t.secsTo(QDateTime::currentDateTime());
    if (s < 60) return i18n("agora");
    if (s < 3600) return i18n("há %1 min", s / 60);
    if (s < 86400) return i18n("há %1 h", s / 3600);
    const qint64 days = s / 86400;
    if (days == 1) return i18n("ontem");
    if (days < 7) return i18n("há %1 dias", days);
    if (days < 14) return i18n("há 1 semana");
    if (days < 31) return i18n("há %1 semanas", days / 7);
    return QLocale().toString(t.date(), QLocale::ShortFormat);
}

// "há 2 h · Capítulo 2", guardado para não ler o disco a cada desenho da tela
QHash<QString, QString> s_subtitleCache;
QString recentSubtitle(const QString &path)
{
    auto it = s_subtitleCache.constFind(path);
    if (it != s_subtitleCache.constEnd()) return it.value();
    QString s = relativeWhen(QFileInfo(path).lastModified());
    const QString chapter = chapterNameOf(path);
    if (!chapter.isEmpty()) s = s.isEmpty() ? chapter : s + QStringLiteral(" · ") + chapter;
    s_subtitleCache.insert(path, s);
    return s;
}

QPixmap cachedPaper(const QIcon &icon, const QSize &area, int radius);

class RecentDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    static QSize cell() { return QSize(176, 292); }
    static QRect paperBox(const QRect &cellRect)
    {
        const QRect r = cellRect.adjusted(10, 6, -10, -6);
        return QRect(r.left(), r.top(), r.width(), r.height() - 52);
    }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return cell(); }

    void paint(QPainter *g, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        g->save();
        g->setRenderHint(QPainter::Antialiasing);
        g->setRenderHint(QPainter::SmoothPixmapTransform);
        const QRect r = option.rect.adjusted(10, 6, -10, -6);
        const QRect box = paperBox(option.rect);
        // papel desenhado uma vez e guardado (rolar não reescala as miniaturas)
        const QIcon thumb = index.data(Qt::DecorationRole).value<QIcon>();
        const QPixmap trimmed = trimmedThumb(thumb);
        const QRect paper = fitPage(trimmed.isNull() ? QSize() : trimmed.size(), box);
        g->drawPixmap(box.topLeft() - QPoint(4, 0), cachedPaper(thumb, box.size() + QSize(8, 6), 8));

        if (option.state & QStyle::State_Selected) {
            g->setPen(QPen(C_ACCENT, 2));
            g->setBrush(Qt::NoBrush);
            g->drawRoundedRect(paper, 8, 8);
        }
        const bool chapterView = option.widget && option.widget->property("nanquimChapterView").toBool();
        if (option.widget && option.widget->property("nanquimAddMode").toBool()) {
            const QRectF badge(paper.right() - 34, paper.top() + 8, 26, 26);
            g->setPen(Qt::NoPen);
            g->setBrush(C_ACCENT);
            g->drawEllipse(badge);
            g->setPen(QPen(Qt::white, 2.4, Qt::SolidLine, Qt::RoundCap));
            g->drawLine(badge.center() + QPointF(-6, 0), badge.center() + QPointF(6, 0));
            g->drawLine(badge.center() + QPointF(0, -6), badge.center() + QPointF(0, 6));
        }
        if (option.widget && option.widget->property("nanquimOrderMode").toBool()) {
            // organizar: setas nas laterais e o número da página no meio
            const qreal cy = paper.center().y();
            const QRectF left(paper.left() + 8, cy - 18, 36, 36);
            const QRectF right(paper.right() - 44, cy - 18, 36, 36);
            g->setPen(Qt::NoPen);
            g->setBrush(nqAlpha(NanquimTheme::palette().bg, 220));
            g->drawEllipse(left);
            g->drawEllipse(right);
            g->setPen(QPen(C_ACCENT, 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g->drawPolyline(QPolygonF() << left.center() + QPointF(4, -7) << left.center() + QPointF(-4, 0) << left.center() + QPointF(4, 7));
            g->drawPolyline(QPolygonF() << right.center() + QPointF(-4, -7) << right.center() + QPointF(4, 0) << right.center() + QPointF(-4, 7));
        }
        if (chapterView) {
            // número da página no canto, como no protótipo
            QFont nf = option.font;
            nf.setPixelSize(11);
            nf.setWeight(QFont::Bold);
            const QString num = QString::number(index.row() + 1).rightJustified(2, QLatin1Char('0'));
            const QRectF pill(paper.left() + 6, paper.top() + 6, QFontMetrics(nf).horizontalAdvance(num) + 14, 22);
            g->setPen(Qt::NoPen);
            g->setBrush(nqAlpha(NanquimTheme::palette().bg, 230));
            g->drawRoundedRect(pill, 11, 11);
            g->setFont(nf);
            g->setPen(C_TEXT);
            g->drawText(pill, Qt::AlignCenter, num);
        }
        const QVariant stage = index.data(Qt::UserRole + 60);
        if (stage.isValid() && chapterView) {
            const int s = stage.toInt();
            const QColor dot = s == 2 ? QColor(0x5e, 0xc9, 0x8c) : s == 1 ? NanquimTheme::palette().accentLight : QColor(0xe6, 0xb4, 0x5a);
            const QString label = s == 2 ? i18n("Pronta") : s == 1 ? i18n("Arte-final") : i18n("Rascunho");
            QFont sf = option.font;
            sf.setPixelSize(11);
            sf.setWeight(QFont::DemiBold);
            const int pw = QFontMetrics(sf).horizontalAdvance(label) + 28;
            const QRectF pill(paper.left() + 8, paper.bottom() - 30, pw, 22);
            g->setPen(QPen(QColor(dot.red(), dot.green(), dot.blue(), 110), 1));
            g->setBrush(nqAlpha(NanquimTheme::palette().surface, 232));
            g->drawRoundedRect(pill, 11, 11);
            g->setPen(Qt::NoPen);
            g->setBrush(dot);
            g->drawEllipse(QPointF(pill.left() + 11, pill.center().y()), 4, 4);
            g->setFont(sf);
            g->setPen(NanquimTheme::palette().text);
            g->drawText(pill.adjusted(20, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, label);
        }
        if (option.widget && option.widget->property("nanquimRemoveMode").toBool()) {
            const QRectF badge(paper.right() - 34, paper.top() + 8, 26, 26);
            g->setPen(Qt::NoPen);
            g->setBrush(QColor(0xef, 0x62, 0x62));
            g->drawEllipse(badge);
            g->setPen(QPen(Qt::white, 2.4, Qt::SolidLine, Qt::RoundCap));
            g->drawLine(badge.center() + QPointF(-5, -5), badge.center() + QPointF(5, 5));
            g->drawLine(badge.center() + QPointF(5, -5), badge.center() + QPointF(-5, 5));
        }

        QString name = index.data(Qt::DisplayRole).toString();
        if (name.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) name.chop(4);
        QFont f = option.font;
        f.setPixelSize(13);
        f.setWeight(QFont::DemiBold);
        g->setFont(f);
        g->setPen(C_TEXT);
        const QRect nameRect(r.left(), box.bottom() + 10, r.width(), 20);
        g->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(f).elidedText(name, Qt::ElideRight, nameRect.width()));
        if (!chapterView) {
            const QString sub = recentSubtitle(index.data(Qt::ToolTipRole).toString());
            if (!sub.isEmpty()) {
                f.setPixelSize(11);
                f.setWeight(QFont::Normal);
                g->setFont(f);
                g->setPen(NanquimTheme::palette().textMuted);
                const QRect subRect(r.left(), nameRect.bottom() + 2, r.width(), 16);
                g->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter,
                            QFontMetrics(f).elidedText(sub, Qt::ElideRight, subRect.width()));
            }
        }
        g->restore();
    }
};




// formato da faixa "Nova página" no rodapé

// ---------------------------------------------------------------------------
// Cartões da tela inicial: "Nova página" em gradiente e formatos com o papel
// desenhado na proporção (também usados na janela de Nova página)
// ---------------------------------------------------------------------------
class PaperTile : public QAbstractButton
{
public:
    PaperTile(const QString &name, const QString &detail, qreal ratio, bool centered, QWidget *parent)
        : QAbstractButton(parent), m_name(name), m_detail(detail), m_ratio(ratio), m_centered(centered)
    {
        setFocusPolicy(Qt::NoFocus);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(150);
        setMinimumWidth(130);
    }
    QSize sizeHint() const override { return QSize(m_centered ? 170 : 180, 150); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        const bool on = isChecked();
        const bool down = isDown();
        g.setPen(QPen(on || down ? C_ACCENT : NanquimTheme::palette().line, on ? 2 : 1));
        g.setBrush(on ? NanquimTheme::palette().accentTint : down ? NanquimTheme::palette().elevated : NanquimTheme::palette().elevated);
        g.drawRoundedRect(r, 15, 15);

        QFont nf = font();
        nf.setPixelSize(m_centered ? 14 : 15);
        nf.setWeight(QFont::Bold);
        QFont df = font();
        df.setPixelSize(12);
        const qreal maxW = m_centered ? 96 : 64;
        QRectF box;
        if (m_centered) box = QRectF(r.left() + 12, r.top() + 14, r.width() - 24, r.height() - 14 - 62);
        else box = QRectF(r.left() + 16, r.top() + 16, r.width() - 32, 56);
        qreal pw, ph;
        if (m_ratio >= 1.0) { pw = qMin(maxW, box.width()); ph = pw / m_ratio; }
        else { ph = box.height(); pw = qMax(10.0, ph * m_ratio); }
        const QRectF paper(m_centered ? box.center().x() - pw / 2 : box.left(),
                           m_centered ? box.center().y() - ph / 2 : box.bottom() - ph, pw, ph);
        g.setPen(Qt::NoPen);
        g.setBrush(QColor(0, 0, 0, 90));
        g.drawRoundedRect(paper.translated(0, 3), 3, 3);
        g.setBrush(QColor(0xfa, 0xfa, 0xf7));
        g.drawRoundedRect(paper, 3, 3);

        const Qt::Alignment al = m_centered ? Qt::AlignHCenter : Qt::AlignLeft;
        const QRectF nameRect(r.left() + 14, r.bottom() - 52, r.width() - 28, 22);
        const QRectF detRect(r.left() + 14, r.bottom() - 30, r.width() - 28, 18);
        g.setFont(nf);
        g.setPen(C_TEXT);
        g.drawText(nameRect, al | Qt::AlignVCenter, QFontMetrics(nf).elidedText(m_name, Qt::ElideRight, int(nameRect.width())));
        g.setFont(df);
        g.setPen(NanquimTheme::palette().textMuted);
        g.drawText(detRect, al | Qt::AlignVCenter, QFontMetrics(df).elidedText(m_detail, Qt::ElideRight, int(detRect.width())));
    }
private:
    QString m_name, m_detail;
    qreal m_ratio;
    bool m_centered;
};

class NewPageTile : public QAbstractButton
{
public:
    explicit NewPageTile(QWidget *parent) : QAbstractButton(parent)
    {
        setFocusPolicy(Qt::NoFocus);
        setFixedSize(236, 150);
        setToolTip(i18n("Nova página"));
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        QLinearGradient grad(r.topLeft(), r.bottomRight());
        grad.setColorAt(0, isDown() ? NanquimTheme::palette().accentDark : C_ACCENT);
        grad.setColorAt(1, isDown() ? NanquimTheme::mixColor(NanquimTheme::palette().accent, NanquimTheme::palette().accentLight, 0.5) : NanquimTheme::palette().accentLight);
        g.setPen(Qt::NoPen);
        g.setBrush(grad);
        g.drawRoundedRect(r, 16, 16);
        const QPointF c(r.left() + 18 + 26, r.top() + 18 + 26);
        g.setBrush(QColor(255, 255, 255, 235));
        g.drawEllipse(c, 26, 26);
        g.setPen(QPen(NanquimTheme::palette().accentDark, 3, Qt::SolidLine, Qt::RoundCap));
        g.drawLine(c + QPointF(-10, 0), c + QPointF(10, 0));
        g.drawLine(c + QPointF(0, -10), c + QPointF(0, 10));
        QFont f = font();
        f.setPixelSize(19);
        f.setWeight(QFont::ExtraBold);
        g.setFont(f);
        g.setPen(QColor(0x13, 0x23, 0x20));
        g.drawText(QRectF(r.left() + 18, r.bottom() - 58, r.width() - 36, 26), Qt::AlignLeft | Qt::AlignVCenter, i18n("Nova página"));
        f.setPixelSize(12);
        f.setWeight(QFont::DemiBold);
        g.setFont(f);
        g.setPen(QColor(0x13, 0x23, 0x20, 200));
        g.drawText(QRectF(r.left() + 18, r.bottom() - 32, r.width() - 36, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   i18n("Escolher formato e tamanho"));
    }
};

// barra de progresso do capítulo, com a legenda ao lado
class ChapterProgress : public QWidget
{
public:
    explicit ChapterProgress(QWidget *parent) : QWidget(parent) { setFixedHeight(26); }
    void setCounts(int ready, int ink, int draft) { m_ready = ready; m_ink = ink; m_draft = draft; update(); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        QFont f = font();
        f.setPixelSize(12);
        g.setFont(f);
        const QFontMetrics fm(f);
        struct Item { QColor c; QString t; };
        const QList<Item> items = {{QColor(0x5e, 0xc9, 0x8c), i18n("%1 prontas", m_ready)},
                                   {NanquimTheme::palette().accentLight, i18n("%1 arte-final", m_ink)},
                                   {QColor(0xe6, 0xb4, 0x5a), i18n("%1 rascunho", m_draft)}};
        int legendW = 0;
        for (const Item &it : items) legendW += 18 + fm.horizontalAdvance(it.t) + 16;
        const QRectF bar(0, height() / 2 - 4, qMax(80, width() - legendW - 8), 8);
        g.setPen(Qt::NoPen);
        g.setBrush(NanquimTheme::palette().elevated);
        g.drawRoundedRect(bar, 4, 4);
        const int total = m_ready + m_ink + m_draft;
        if (total > 0) {
            g.save();
            QPainterPath clip;
            clip.addRoundedRect(bar, 4, 4);
            g.setClipPath(clip);
            const qreal rw = bar.width() * m_ready / total;
            const qreal iw = bar.width() * m_ink / total;
            QLinearGradient grad(bar.topLeft(), bar.topRight());
            grad.setColorAt(0, NanquimTheme::palette().accent);
            grad.setColorAt(1, QColor(0x5e, 0xc9, 0x8c));
            g.setBrush(grad);
            g.drawRect(QRectF(bar.left(), bar.top(), rw, bar.height()));
            g.setBrush(NanquimTheme::palette().accentLight);
            g.drawRect(QRectF(bar.left() + rw, bar.top(), iw, bar.height()));
            g.restore();
        }
        qreal x = bar.right() + 16;
        for (const Item &it : items) {
            g.setPen(Qt::NoPen);
            g.setBrush(it.c);
            g.drawEllipse(QPointF(x + 5, height() / 2.0), 5, 5);
            g.setPen(QColor(0xcf, 0xca, 0xbf));
            g.drawText(QRectF(x + 16, 0, fm.horizontalAdvance(it.t) + 4, height()), Qt::AlignVCenter | Qt::AlignLeft, it.t);
            x += 18 + fm.horizontalAdvance(it.t) + 16;
        }
    }
private:
    int m_ready = 0, m_ink = 0, m_draft = 0;
};

// ---------------------------------------------------------------------------
// Transição da tela inicial para o capítulo: o resto da tela escurece e as
// páginas saem da capa até os lugares da grade (e o caminho inverso ao voltar)
// ---------------------------------------------------------------------------
class ChapterTransition : public QWidget
{
public:
    ChapterTransition(QWidget *host, const QPixmap &home, const QPixmap &chapter, const QRect &cover,
                      const QRect &grid, const QList<QRect> &cells)
        : QWidget(host), m_home(home), m_chapter(chapter), m_cover(cover), m_grid(grid), m_cells(cells)
    {
        setAttribute(Qt::WA_OpaquePaintEvent);
        setGeometry(host->rect());
    }
    void setProgress(qreal t) { m_t = t; update(); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        g.fillRect(rect(), NanquimTheme::palette().bg);
        g.drawPixmap(0, 0, m_home);
        const qreal veil = qBound(0.0, m_t * 1.5, 1.0);
        g.setOpacity(veil);
        g.setClipRegion(QRegion(rect()) - QRegion(m_grid));
        g.drawPixmap(0, 0, m_chapter);
        g.setClipping(false);
        g.fillRect(m_grid, NanquimTheme::palette().bg);
        const qreal dpr = m_chapter.devicePixelRatio();
        const QEasingCurve ease(QEasingCurve::OutCubic);
        for (int i = m_cells.size() - 1; i >= 0; --i) {
            const qreal delay = qMin(i, 10) * 0.03;
            const qreal local = qBound(0.0, (m_t - delay) / 0.7, 1.0);
            if (local <= 0.0) continue;
            const qreal e = ease.valueForProgress(local);
            const QRectF from(m_cover);
            const QRectF to(m_cells[i]);
            const QRectF cur(from.left() + (to.left() - from.left()) * e, from.top() + (to.top() - from.top()) * e,
                             from.width() + (to.width() - from.width()) * e, from.height() + (to.height() - from.height()) * e);
            g.setOpacity(qMin(1.0, local * 3));
            g.drawPixmap(cur, m_chapter, QRectF(to.left() * dpr, to.top() * dpr, to.width() * dpr, to.height() * dpr));
        }
    }
private:
    QPixmap m_home, m_chapter;
    QRect m_cover, m_grid;
    QList<QRect> m_cells;
    qreal m_t = 0;
};


struct PagePreset {
    const char *name;
    const char *detail;
    int width;
    int height;
    int dpi;
};
