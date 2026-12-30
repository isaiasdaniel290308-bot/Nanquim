/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Requadros e balões, numa janela só
// ---------------------------------------------------------------------------
QString xmlEscape(const QString &s)
{
    QString out = s;
    out.replace(QLatin1Char('&'), QLatin1String("&amp;"));
    out.replace(QLatin1Char('<'), QLatin1String("&lt;"));
    out.replace(QLatin1Char('>'), QLatin1String("&gt;"));
    out.replace(QLatin1Char('"'), QLatin1String("&quot;"));
    return out;
}

// 0 fala, 1 pensamento, 2 grito, 3 narração, 4 sussurro, 5 rádio/TV
void insertBalloonWithText(KisMainWindow *mw, int kind, const QString &text, int sizeIndex,
                           int fontIndex = 0, bool textOutline = false)
{
    KisView *view = mw->activeView();
    if (!view || !view->image()) return;
    KisImageSP image = view->image();
    const qreal W = image->width() / image->xRes();
    const qreal H = image->height() / image->yRes();
    const qreal fontSize = W * (sizeIndex == 0 ? 0.016 : sizeIndex == 2 ? 0.028 : 0.021);
    const QStringList lines = text.trimmed().isEmpty() ? QStringList() : text.trimmed().split(QLatin1Char('\n'));
    int longest = 0;
    for (const QString &l : lines) longest = qMax(longest, l.size());
    qreal bw = qMax(W * 0.2, longest * fontSize * 0.62 + fontSize * 3.2);
    bw = qMin(bw, W * 0.7);
    const qreal lineH = fontSize * 1.25;
    qreal bh = qMax(bw * 0.5, lines.size() * lineH + fontSize * 2.6);
    if (kind == 3) bh = qMax(lines.size() * lineH + fontSize * 1.6, bw * 0.3) / 0.6;   // a caixa usa 60% da altura
    const QRectF r(W / 2 - bw / 2, H / 2 - bh / 2, bw, bh);
    const qreal unit = qMax(2.0, image->width() * 0.0011) / image->xRes();

    QString shape;
    if (kind == 4) {
        shape = balloonPath(0, r, unit);
        shape.replace(QLatin1String("stroke-linejoin=\"round\""),
                      QStringLiteral("stroke-linejoin=\"round\" stroke-dasharray=\"%1 %2\"").arg(unit * 4).arg(unit * 3));
    } else if (kind == 5) {
        const qreal x = r.x(), y = r.y() + r.height() * 0.1, w = r.width(), h = r.height() * 0.7;
        const qreal t = w * 0.12;
        const QString d = QStringLiteral("M %1 %2 L %3 %2 L %3 %4 L %5 %4 L %6 %7 L %8 %4 L %1 %4 Z")
                .arg(x).arg(y).arg(x + w).arg(y + h).arg(x + w * 0.42 + t).arg(x + w * 0.3).arg(y + h + t * 1.6).arg(x + w * 0.42);
        shape = QStringLiteral("<path d=\"%1\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%2\" stroke-linejoin=\"miter\"/>")
                .arg(d).arg(unit);
    } else {
        shape = balloonPath(kind, r, unit);
    }

    QString textSvg;
    if (!lines.isEmpty()) {
        const qreal cx = r.center().x();
        const qreal cy = kind == 5 ? r.y() + r.height() * 0.45 : r.center().y();
        const qreal y0 = cy - (lines.size() - 1) * lineH / 2 + fontSize * 0.35;
        QString family = QStringLiteral("Montserrat, sans-serif");
        if (fontIndex == 1) family = QStringLiteral("Bangers, Montserrat, sans-serif");
        else if (fontIndex == 2) family = QStringLiteral("Anton, Montserrat, sans-serif");
        else if (fontIndex == 3) family = QStringLiteral("Permanent Marker, Montserrat, sans-serif");
        const QString strokeAttrs = textOutline
                ? QStringLiteral(" stroke=\"#ffffff\" stroke-width=\"%1\" paint-order=\"stroke\" stroke-linejoin=\"round\"")
                    .arg(fontSize * 0.18)
                : QString();
        textSvg = QStringLiteral("<text text-anchor=\"middle\" font-family=\"%1\" font-weight=\"700\" "
                                 "font-size=\"%2\" fill=\"#000000\"%3>")
                    .arg(family).arg(fontSize).arg(strokeAttrs);
        for (int i = 0; i < lines.size(); i++) {
            textSvg += QStringLiteral("<tspan x=\"%1\" y=\"%2\">%3</tspan>").arg(cx).arg(y0 + i * lineH).arg(xmlEscape(lines[i]));
        }
        textSvg += QLatin1String("</text>");
    }
    if (!addVectorShapes(mw, i18n("Balões"), shape + textSvg, true)) {
        QMessageBox::warning(mw, QStringLiteral("Nanquim"), i18n("Não consegui criar o balão."));
        return;
    }
    if (QAction *select = act(mw, "InteractionTool")) select->trigger();
}

QPixmap balloonKindIcon(int kind, bool chosen)
{
    static const char *icons[] = {
        "<ellipse cx='12' cy='10' rx='9' ry='6'/><path d='M8.5 15.2L6 20l5.5-4'/>",
        "<path d='M6 12a4 4 0 0 1 2.5-6 4.5 4.5 0 0 1 7.5-.5 4 4 0 0 1 5 4 3.5 3.5 0 0 1-2.5 5.5 4 4 0 0 1-6 .5 4 4 0 0 1-6.5-3.5z'/><circle cx='6' cy='18.5' r='1.3'/><circle cx='3.5' cy='21' r='.8'/>",
        "<path d='M2.5 11l4-2-1.5-4.5 5 2 2-4 2 4 5-2-1.5 4.5 4 2-4 2 1.5 4.5-5-1.5-2 4.5-2-4.5-5 1.5 1.5-4.5z'/>",
        "<rect x='3' y='7' width='18' height='10'/>",
        "<ellipse cx='12' cy='10' rx='9' ry='6' stroke-dasharray='2.4 2'/><path d='M8.5 15.2L6 20l5.5-4' stroke-dasharray='2 2'/>",
        "<path d='M3 5h18v11h-8l-3 4-1-4H3z'/>",
    };
    return svgPixmap(QLatin1String(icons[qBound(0, kind, 5)]), chosen && NanquimTheme::inkActive() ? QColor(0x15, 0x17, 0x1a) : C_TEXT, 30);
}
