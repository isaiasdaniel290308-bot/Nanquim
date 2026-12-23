/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_TEXT_PANEL_H
#define NANQUIM_TEXT_PANEL_H

#include <QAbstractListModel>
#include <QAction>
#include <QApplication>
#include <QFontDatabase>
#include <QFrame>
#include <QGridLayout>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>
#include <functional>
#include "NanquimTheme.h"

/**
 * Painel de Texto: Caractere e Parágrafo num lugar só, na ordem do Photoshop.
 *
 * Aqui só tem Qt: os valores, os campos, a lista de fontes e o painel. Quem conversa com o
 * texto do Krita é o NanquimTextPanel.inc.h. Teste: testes/texto.cpp.
 */
namespace NanquimText
{

enum Field { Family, Weight, Stretch, Slant, Size, Leading, Tracking, Baseline, Caps, SmallCaps, Underline, Strike, Align, FieldCount };
enum Scope { NextText, WholeText, SelectedLetters };
enum Alignment { AlignLeft, AlignCenter, AlignRight, AlignJustify };

struct TextStyle {
    QString family;
    int weight = 400;
    int stretch = 100;
    int slant = 0;            // QFont::Style: 0 normal, 1 itálico, 2 oblíquo
    double size = 12.0;       // pt
    bool leadingAuto = true;
    double leading = 14.4;    // pt, vale quando leadingAuto é falso
    double tracking = 0.0;    // milésimos do tamanho da letra, como no Photoshop
    double baseline = 0.0;    // pt, positivo sobe
    bool caps = false;
    bool smallCaps = false;
    bool underline = false;
    bool strike = false;
    int align = AlignLeft;
};

// Uma opção de estilo que a própria fonte traz (Regular, Negrito, Condensada...)
struct FaceOption {
    QString label;
    int weight = 400;
    int stretch = 100;
    int slant = 0;
};

struct PanelState {
    TextStyle style;
    QSet<int> mixed;               // campos com valores diferentes na seleção
    Scope scope = NextText;
    QVector<FaceOption> faces;     // estilos da família atual
    QColor color = Qt::black;      // cor do texto
    QColor current = Qt::black;    // cor do pincel
};

// ---------------------------------------------------------------- números

inline QString formatNumber(double v)
{
    QString s = QString::number(std::round(v * 100.0) / 100.0, 'f', 2);
    while (s.endsWith(QLatin1Char('0'))) s.chop(1);
    if (s.endsWith(QLatin1Char('.'))) s.chop(1);
    if (s == QLatin1String("-0")) s = QStringLiteral("0");
    return s.replace(QLatin1Char('.'), QLatin1Char(','));
}

// aceita "9,5", "9.5", "9,5 pt" e contas simples "9+2"; devolve falso se não for número
inline bool parseNumber(const QString &text, double *out)
{
    QString s = text;
    s.replace(QLatin1Char(','), QLatin1Char('.')).remove(QLatin1Char(' '));
    for (const char *unit : {"pt", "%", "px"}) {
        if (s.endsWith(QLatin1String(unit), Qt::CaseInsensitive)) s.chop(int(qstrlen(unit)));
    }
    bool ok = false;
    const double plain = s.toDouble(&ok);
    if (ok) {
        *out = plain;
        return true;
    }
    for (const QChar op : {QLatin1Char('+'), QLatin1Char('*'), QLatin1Char('/'), QLatin1Char('-')}) {
        const int i = s.indexOf(op, 1);
        if (i < 0) continue;
        bool a = false, b = false;
        const double l = s.left(i).toDouble(&a), r = s.mid(i + 1).toDouble(&b);
        if (!a || !b || (op == QLatin1Char('/') && r == 0.0)) return false;
        *out = op == QLatin1Char('+') ? l + r : op == QLatin1Char('-') ? l - r : op == QLatin1Char('*') ? l * r : l / r;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- estilos salvos

inline QJsonObject toJson(const TextStyle &s)
{
    return QJsonObject{{QStringLiteral("familia"), s.family}, {QStringLiteral("peso"), s.weight}, {QStringLiteral("largura"), s.stretch},
                       {QStringLiteral("inclinacao"), s.slant}, {QStringLiteral("tamanho"), s.size},
                       {QStringLiteral("entrelinha"), s.leadingAuto ? QJsonValue() : QJsonValue(s.leading)},
                       {QStringLiteral("entreletras"), s.tracking}, {QStringLiteral("maiusculas"), s.caps},
                       {QStringLiteral("versaletes"), s.smallCaps}, {QStringLiteral("sublinhado"), s.underline},
                       {QStringLiteral("riscado"), s.strike}, {QStringLiteral("alinhamento"), s.align}};
}

inline TextStyle fromJson(const QJsonObject &o)
{
    TextStyle s;
    s.family = o.value(QStringLiteral("familia")).toString();
    s.weight = qBound(1, o.value(QStringLiteral("peso")).toInt(400), 1000);
    s.stretch = qBound(50, o.value(QStringLiteral("largura")).toInt(100), 200);
    s.slant = qBound(0, o.value(QStringLiteral("inclinacao")).toInt(0), 2);
    s.size = qBound(0.5, o.value(QStringLiteral("tamanho")).toDouble(12.0), 2000.0);
    s.leadingAuto = !o.value(QStringLiteral("entrelinha")).isDouble();
    if (!s.leadingAuto) s.leading = qBound(0.1, o.value(QStringLiteral("entrelinha")).toDouble(), 5000.0);
    s.tracking = qBound(-1000.0, o.value(QStringLiteral("entreletras")).toDouble(0.0), 10000.0);
    s.caps = o.value(QStringLiteral("maiusculas")).toBool();
    s.smallCaps = o.value(QStringLiteral("versaletes")).toBool();
    s.underline = o.value(QStringLiteral("sublinhado")).toBool();
    s.strike = o.value(QStringLiteral("riscado")).toBool();
    s.align = qBound(0, o.value(QStringLiteral("alinhamento")).toInt(0), 3);
    return s;
}

inline QString presetName(const TextStyle &s)
{
    return QStringLiteral("%1 %2").arg(s.family, formatNumber(s.size));
}

inline QSet<int> presetFields()
{
    // a linha de base é de letras soltas, não de um estilo
    return {Family, Weight, Stretch, Slant, Size, Leading, Tracking, Caps, SmallCaps, Underline, Strike, Align};
}

// ---------------------------------------------------------------- campo numérico

/**
 * Número que se ajusta de três jeitos, como no Photoshop: arrastar o dedo ou a caneta para os
 * lados em cima dele, tocar para digitar, ou usar a roda do mouse.
 */
class ScrubField : public QWidget
{
public:
    std::function<void(double)> onChange;
    std::function<void()> onAuto;      // só em campos com "Auto"

    ScrubField(const QString &label, const QString &unit, double min, double max, double step, QWidget *parent = nullptr)
        : QWidget(parent), m_label(label), m_unit(unit), m_min(min), m_max(max), m_step(step)
    {
        setFixedHeight(NanquimTheme::Ui::HeightLarge);
        setCursor(Qt::SizeHorCursor);
        setAccessibleName(label);
        m_later.setSingleShot(true);
        m_later.setInterval(30);
        QObject::connect(&m_later, &QTimer::timeout, this, [this]() { if (onChange) onChange(m_value); });
    }

    void setAutoText(const QString &t) { m_autoText = t; }
    void setOffText(const QString &t) { m_offText = t; }   // no lugar do número quando não se aplica
    void setValue(double v, bool automatic, bool mixed)
    {
        if (m_dragging || m_later.isActive()) return;   // o valor do dedo manda enquanto ele arrasta
        m_value = v;
        m_auto = automatic;
        m_mixed = mixed;
        update();
    }
    double value() const { return m_value; }
    bool isAuto() const { return m_auto; }
    QString shownText() const
    {
        if (!isEnabled() && !m_offText.isEmpty()) return m_offText;
        if (m_mixed) return QStringLiteral("vários");
        if (m_auto) return m_autoText;
        return m_unit.isEmpty() ? formatNumber(m_value) : formatNumber(m_value) + QLatin1Char(' ') + m_unit;
    }

    void startEditing()
    {
        if (m_edit) return;
        m_edit = new QLineEdit(m_mixed || m_auto ? QString() : formatNumber(m_value), this);
        m_edit->setGeometry(rect().adjusted(1, 18, -1, -1));
        const NanquimTheme::Palette &p = NanquimTheme::palette();
        m_edit->setStyleSheet(QStringLiteral("QLineEdit { background: %1; color: %2; border: none; border-radius: %3px; padding: 0 10px; font-size: %4px; font-weight: %5; }")
                                  .arg(p.elevated.name(), p.text.name()).arg(NanquimTheme::Ui::RadiusControl)
                                  .arg(NanquimTheme::Ui::FontSection).arg(NanquimTheme::Ui::WeightMedium));
        m_edit->show();
        m_edit->setFocus();
        m_edit->selectAll();
        QObject::connect(m_edit, &QLineEdit::editingFinished, this, [this]() { finishEditing(); });
    }
    void finishEditing()
    {
        if (!m_edit) return;
        QLineEdit *e = m_edit;
        m_edit = nullptr;
        const QString text = e->text().trimmed();
        e->hide();
        e->deleteLater();
        double v = 0.0;
        if (onAuto && (text.isEmpty() ? m_auto : text.compare(m_autoText, Qt::CaseInsensitive) == 0)) {
            if (!m_auto) onAuto();
        } else if (parseNumber(text, &v)) {
            commit(v, true);
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const NanquimTheme::Palette &p = NanquimTheme::palette();
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setPen(QPen(m_dragging ? p.accent : p.border2, 1));
        g.setBrush(m_dragging ? p.surface2 : p.elevated);
        g.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), NanquimTheme::Ui::RadiusControl, NanquimTheme::Ui::RadiusControl);
        QFont f = font();
        f.setPixelSize(NanquimTheme::Ui::FontCaption);
        g.setFont(f);
        g.setPen(p.textMuted);
        g.drawText(QRect(11, 6, width() - 16, 15), Qt::AlignLeft | Qt::AlignVCenter, m_label);
        if (m_edit) return;
        f.setPixelSize(NanquimTheme::Ui::FontSection);
        f.setWeight(QFont::DemiBold);
        g.setFont(f);
        g.setPen(m_mixed || m_auto || !isEnabled() ? p.textMuted : p.text);
        g.drawText(QRect(11, 21, width() - 16, 24), Qt::AlignLeft | Qt::AlignVCenter, shownText());
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_pressX = e->x();
        m_start = m_value;
        m_moved = false;
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!(e->buttons() & Qt::LeftButton)) return;
        const int dx = e->x() - m_pressX;
        if (!m_moved && qAbs(dx) < 6) return;
        if (!m_moved) {
            m_moved = m_dragging = true;
            m_pressX = e->x();   // começa do zero: sem salto ao passar da folga
            return;
        }
        // 4 px por passo; longe do campo o ajuste fica fino
        const double fine = qAbs(e->y() - height() / 2) > 90 ? 0.2 : 1.0;
        commit(m_start + std::round(dx / 4.0) * m_step * fine, false);
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        const bool wasDrag = m_moved;
        m_moved = m_dragging = false;
        if (wasDrag) {
            if (m_later.isActive()) {
                m_later.stop();
                if (onChange) onChange(m_value);
            }
            update();
        } else if (rect().contains(e->pos())) {
            startEditing();
        }
    }
    void wheelEvent(QWheelEvent *e) override
    {
        const int d = e->angleDelta().y();
        if (d) commit(m_value + (d > 0 ? m_step : -m_step), false);
        e->accept();
    }

private:
    void commit(double v, bool now)
    {
        v = qBound(m_min, v, m_max);
        if (!m_mixed && !m_auto && qFuzzyCompare(v + 1.0, m_value + 1.0)) return;
        m_value = v;
        m_auto = m_mixed = false;
        if (now) {
            m_later.stop();
            if (onChange) onChange(m_value);
        } else if (!m_later.isActive()) {
            m_later.start();
        }
        update();
    }

    QString m_label, m_unit, m_autoText = QStringLiteral("Auto"), m_offText;
    double m_min, m_max, m_step;
    double m_value = 0.0, m_start = 0.0;
    bool m_auto = false, m_mixed = false, m_dragging = false, m_moved = false;
    int m_pressX = 0;
    QLineEdit *m_edit = nullptr;
    QTimer m_later;
};

// ---------------------------------------------------------------- lista de fontes

struct FontEntry {
    QString family;    // nome que vai para o texto
    QString shown;     // nome na tela
};

inline QString searchKey(const QString &s)
{
    QString out;
    const QString d = s.normalized(QString::NormalizationForm_D).toLower();
    for (const QChar c : d) {
        if (c.isLetterOrNumber()) out += c;
        else if (c.isSpace() || c == QLatin1Char('-') || c == QLatin1Char('_')) out += QLatin1Char(' ');
    }
    return out;
}

// todas as palavras da busca precisam aparecer no nome, em qualquer ordem
inline bool matches(const QString &name, const QString &query)
{
    const QString key = searchKey(name);
    const QStringList words = searchKey(query).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &w : words) {
        if (!key.contains(w)) return false;
    }
    return true;
}

class FontModel : public QAbstractListModel
{
public:
    enum Filter { All, Favorites, Recent };
    enum { FamilyRole = Qt::UserRole + 1, FavoriteRole };
    static constexpr int MAX_RECENT = 12;

    using QAbstractListModel::QAbstractListModel;

    void setFonts(QVector<FontEntry> fonts)
    {
        std::sort(fonts.begin(), fonts.end(), [](const FontEntry &a, const FontEntry &b) { return a.shown.localeAwareCompare(b.shown) < 0; });
        m_all = fonts;
        rebuild();
    }
    void setFavorites(const QStringList &l) { m_favorites = l; rebuild(); }
    void setRecent(const QStringList &l) { m_recent = l.mid(0, MAX_RECENT); rebuild(); }
    QStringList favorites() const { return m_favorites; }
    QStringList recent() const { return m_recent; }
    void setFilter(Filter f) { m_filter = f; rebuild(); }
    void setQuery(const QString &q) { m_query = q; rebuild(); }
    void toggleFavorite(const QString &family)
    {
        if (!m_favorites.removeOne(family)) m_favorites << family;
        if (m_filter == Favorites) rebuild();
        else if (!m_shown.isEmpty()) Q_EMIT dataChanged(index(0), index(m_shown.size() - 1));
    }
    void used(const QString &family)
    {
        m_recent.removeAll(family);
        m_recent.prepend(family);
        m_recent = m_recent.mid(0, MAX_RECENT);
    }
    int rowOf(const QString &family) const
    {
        for (int i = 0; i < m_shown.size(); ++i) {
            if (m_shown[i].family.compare(family, Qt::CaseInsensitive) == 0) return i;
        }
        return -1;
    }
    int rowCount(const QModelIndex &parent = QModelIndex()) const override { return parent.isValid() ? 0 : m_shown.size(); }
    QVariant data(const QModelIndex &i, int role) const override
    {
        if (!i.isValid() || i.row() >= m_shown.size()) return QVariant();
        const FontEntry &e = m_shown[i.row()];
        if (role == Qt::DisplayRole || role == Qt::AccessibleTextRole) return e.shown;
        if (role == FamilyRole) return e.family;
        if (role == FavoriteRole) return m_favorites.contains(e.family);
        return QVariant();
    }

private:
    void rebuild()
    {
        beginResetModel();
        m_shown.clear();
        if (m_filter == Recent) {
            for (const QString &r : m_recent) {
                for (const FontEntry &e : m_all) {
                    if (e.family == r && matches(e.shown, m_query)) m_shown << e;
                }
            }
        } else {
            for (const FontEntry &e : m_all) {
                if (m_filter == Favorites && !m_favorites.contains(e.family)) continue;
                if (matches(e.shown, m_query)) m_shown << e;
            }
        }
        endResetModel();
    }
    QVector<FontEntry> m_all, m_shown;
    QStringList m_favorites, m_recent;
    QString m_query;
    Filter m_filter = All;
};

// A fonte com que o nome é escrito: a própria, se o Qt a conhece e ela tem letras latinas
// (Wingdings e parecidas escreveriam o nome em desenhos).
inline QFont previewFont(const QString &family, int px, const QFont &fallback)
{
    static QHash<QString, bool> s_ok;
    auto it = s_ok.constFind(family);
    if (it == s_ok.constEnd()) {
        const QFontDatabase db;
        const bool ok = db.families(QFontDatabase::Latin).contains(family) && !db.writingSystems(family).contains(QFontDatabase::Symbol);
        s_ok.insert(family, ok);
        it = s_ok.constFind(family);
    }
    QFont f = it.value() ? QFont(family) : fallback;
    f.setPixelSize(px);
    if (!it.value()) f.setWeight(QFont::Normal);
    return f;
}

class FontDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QString current;
    static constexpr int STAR = 44;

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return QSize(200, NanquimTheme::Ui::HeightDefault); }
    void paint(QPainter *g, const QStyleOptionViewItem &o, const QModelIndex &i) const override
    {
        const NanquimTheme::Palette &p = NanquimTheme::palette();
        g->save();
        g->setRenderHint(QPainter::Antialiasing);
        const QString family = i.data(FontModel::FamilyRole).toString();
        const bool on = family.compare(current, Qt::CaseInsensitive) == 0;
        const QRectF r = QRectF(o.rect).adjusted(0.5, 1.5, -0.5, -1.5);
        if (on || (o.state & QStyle::State_MouseOver)) {
            g->setPen(on ? QPen(p.accent, 1.2) : QPen(Qt::NoPen));
            g->setBrush(on ? p.accentTint2 : p.elevated);
            g->drawRoundedRect(r, NanquimTheme::Ui::RadiusControl, NanquimTheme::Ui::RadiusControl);
        }
        const QRect text = o.rect.adjusted(12, 0, -STAR - 4, 0);
        const QFont f = previewFont(family, 18, o.font);
        g->setFont(f);
        g->setPen(p.text);
        g->setClipRect(text);
        const QString shown = i.data(Qt::DisplayRole).toString();
        g->drawText(text, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(f).elidedText(shown, Qt::ElideRight, text.width()));
        g->setClipping(false);
        const bool fav = i.data(FontModel::FavoriteRole).toBool();
        drawStar(*g, QPointF(o.rect.right() - STAR / 2.0, o.rect.center().y() + 0.5), fav ? p.accent : p.border3, fav);
        g->restore();
    }
    static void drawStar(QPainter &g, const QPointF &c, const QColor &color, bool filled)
    {
        QPainterPath star;
        for (int k = 0; k < 10; ++k) {
            const double a = -M_PI / 2 + k * M_PI / 5, r = k % 2 ? 3.6 : 8.4;
            const QPointF pt = c + QPointF(std::cos(a) * r, std::sin(a) * r);
            k ? star.lineTo(pt) : star.moveTo(pt);
        }
        star.closeSubpath();
        g.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(filled ? QBrush(color) : Qt::NoBrush);
        g.drawPath(star);
    }
};

// ---------------------------------------------------------------- estilo

inline QString panelStyle(const QString &id)
{
    using namespace NanquimTheme;
    const Palette &p = palette();
    return QStringLiteral(
        "QFrame#%1 { background: %2; border: 1px solid %3; border-radius: %4px; }"
        "QLabel { background: transparent; color: %5; font-size: %10px; }"
        "QLabel#nqTextTitle { font-size: %11px; font-weight: %12; }"
        "QLabel#nqTextHint { color: %6; font-size: %9px; }"
        "QPushButton, QToolButton { background: %7; color: %5; border: 1px solid %3; border-radius: %8px;"
        "  font-size: %10px; font-weight: 600; min-height: 42px; padding: 0 12px; }"
        "QToolButton { padding: 0; }")
            .arg(id, p.surface.name(), p.border2.name()).arg(Ui::RadiusCard).arg(p.text.name(), p.textMuted.name(), p.elevated.name())
            .arg(Ui::RadiusControl).arg(Ui::FontSmall).arg(Ui::FontBody).arg(Ui::FontSection).arg(Ui::WeightBold)
        + QStringLiteral(
        "QPushButton:hover, QToolButton:hover { border-color: %1; }"
        "QPushButton:pressed, QToolButton:pressed { background: %2; }"
        "QPushButton:checked, QToolButton:checked { background: %3; color: %4; border-color: %3; }"
        "QPushButton#nqTextFont { min-height: 50px; text-align: left; }"
        "QPushButton#nqTextFace { text-align: left; }"
        "QPushButton#nqTextFlat, QToolButton#nqTextFlat { background: transparent; border-color: transparent; }"
        "QPushButton#nqTextFlat:pressed, QToolButton#nqTextFlat:pressed { background: %2; }"
        "QPushButton#nqTextChip { min-height: 34px; padding: 0 12px; font-size: %5px; }"
        "QLineEdit { background: %6; color: %7; border: 1px solid %8; border-radius: %9px; min-height: 42px; padding: 0 12px; font-size: %10px; }"
        "QLineEdit:focus { border-color: %3; }"
        "QScrollArea, QListView { border: none; outline: none; }")
            .arg(p.border3.name(), p.surface2.name(), p.accent.name(), p.bg.name()).arg(Ui::FontSmall)
            .arg(p.bg.name(), p.text.name(), p.border2.name()).arg(Ui::RadiusControl).arg(Ui::FontBody)
        + QStringLiteral(
        "QMenu { background: %1; border: 1px solid %2; border-radius: %3px; padding: 6px; }"
        "QMenu::item { color: %4; font-size: %5px; font-weight: 600; padding: 10px 18px; border-radius: %3px; }"
        "QMenu::item:selected { background: %6; }")
            .arg(p.surface.name(), p.border2.name()).arg(Ui::RadiusControl).arg(p.text.name()).arg(Ui::FontBody).arg(p.surface2.name());
}

// Barra de rolagem fina. O estilo vai nela mesma: vindo do painel, o Qt o ignora quando a
// janela em volta também tem folha de estilo.
inline void thinScrollBar(QAbstractScrollArea *a)
{
    a->verticalScrollBar()->setStyleSheet(QStringLiteral(
        "QScrollBar:vertical { background: transparent; width: 12px; margin: 2px 0 2px 6px; }"
        "QScrollBar::handle:vertical { background: %1; border-radius: 3px; min-height: 30px; }"
        "QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page { background: none; border: none; width: 0; height: 0; }")
        .arg(NanquimTheme::palette().border3.name()));
}

// Letra desenhada como o botão age: B grosso, I inclinado, TT, Tt, sublinhado e riscado
inline QIcon letterIcon(Field f, int extra, const QColor &ink)
{
    const int px = 22;
    QPixmap m(px * 3, px * 3);
    m.setDevicePixelRatio(3.0);
    m.fill(Qt::transparent);
    QPainter g(&m);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QFont font = QApplication::font();
    const QRectF all(0, 0, px, px);
    if (f == Align) {
        // quatro linhas de texto
        const double w[4] = {16, 10, 14, 8};
        for (int i = 0; i < 4; ++i) {
            const double len = extra == AlignJustify ? 16 : w[i];
            const double x = extra == AlignCenter ? 11 - len / 2 : extra == AlignRight ? 19 - len : 3;
            g.drawLine(QPointF(x, 4.5 + i * 4.3), QPointF(x + len, 4.5 + i * 4.3));
        }
        return QIcon(m);
    }
    font.setPixelSize(17);
    font.setWeight(f == Weight ? QFont::Black : QFont::DemiBold);
    font.setItalic(f == Slant);
    font.setUnderline(f == Underline);
    font.setStrikeOut(f == Strike);
    if (f == Caps || f == SmallCaps) {
        font.setPixelSize(15);
        g.setFont(font);
        const int w1 = QFontMetrics(font).horizontalAdvance(QLatin1Char('T'));
        QFont small = font;
        if (f == SmallCaps) small.setPixelSize(11);
        const int w2 = QFontMetrics(small).horizontalAdvance(QLatin1Char('T'));
        const double x = (px - w1 - w2 - 1) / 2.0, base = 16.5;
        g.drawText(QPointF(x, base), QStringLiteral("T"));
        g.setFont(small);
        g.drawText(QPointF(x + w1 + 1, base), QStringLiteral("T"));
        return QIcon(m);
    }
    g.setFont(font);
    g.drawText(all, Qt::AlignCenter, f == Weight ? QStringLiteral("N") : f == Slant ? QStringLiteral("I") : QStringLiteral("S"));
    return QIcon(m);
}

// ---------------------------------------------------------------- escolha de fonte

class FontPicker : public QFrame
{
public:
    std::function<void(QString)> onPick;
    std::function<void()> onAddFont, onListsChanged, onClosed;

    explicit FontPicker(QWidget *parent = nullptr)
        : QFrame(parent)
    {
        setObjectName(QStringLiteral("nanquimFontPicker"));
        QVBoxLayout *l = new QVBoxLayout(this);
        l->setContentsMargins(12, 12, 12, 12);
        l->setSpacing(NanquimTheme::Ui::Space2);
        QHBoxLayout *head = new QHBoxLayout();
        search = new QLineEdit(this);
        search->setPlaceholderText(QStringLiteral("Buscar fonte"));
        search->setClearButtonEnabled(false);
        QToolButton *close = new QToolButton(this);
        close->setObjectName(QStringLiteral("nqTextFlat"));
        close->setText(QStringLiteral("×"));
        close->setAccessibleName(QStringLiteral("Fechar"));
        close->setFixedWidth(NanquimTheme::Ui::HeightDefault);
        close->setFocusPolicy(Qt::NoFocus);
        head->addWidget(search, 1);
        head->addWidget(close);
        l->addLayout(head);
        QHBoxLayout *tabs = new QHBoxLayout();
        tabs->setSpacing(6);
        const QStringList names = {QStringLiteral("Todas"), QStringLiteral("Favoritas"), QStringLiteral("Recentes")};
        for (int i = 0; i < names.size(); ++i) {
            QPushButton *b = new QPushButton(names[i], this);
            b->setObjectName(QStringLiteral("nqTextChip"));
            b->setCheckable(true);
            b->setAutoExclusive(true);
            b->setChecked(i == 0);
            b->setFocusPolicy(Qt::NoFocus);
            tabs->addWidget(b, 1);
            QObject::connect(b, &QPushButton::clicked, this, [this, i]() {
                model->setFilter(FontModel::Filter(i));
                refreshEmpty();
            });
        }
        l->addLayout(tabs);
        model = new FontModel(this);
        delegate = new FontDelegate(this);
        list = new QListView(this);
        list->setModel(model);
        list->setItemDelegate(delegate);
        list->setUniformItemSizes(true);
        list->setSelectionMode(QAbstractItemView::NoSelection);
        list->setFocusPolicy(Qt::NoFocus);
        list->setMouseTracking(true);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->viewport()->setAutoFillBackground(false);
        l->addWidget(list, 1);
        empty = new QLabel(this);
        empty->setObjectName(QStringLiteral("nqTextHint"));
        empty->setAlignment(Qt::AlignCenter);
        empty->setWordWrap(true);
        empty->hide();
        l->addWidget(empty, 1);
        QPushButton *add = new QPushButton(QStringLiteral("Adicionar fonte…"), this);
        add->setFocusPolicy(Qt::NoFocus);
        l->addWidget(add);
        QObject::connect(add, &QPushButton::clicked, this, [this]() { if (onAddFont) onAddFont(); });
        QObject::connect(close, &QToolButton::clicked, this, [this]() { closePicker(); });
        QObject::connect(search, &QLineEdit::textChanged, this, [this](const QString &t) {
            model->setQuery(t);
            refreshEmpty();
        });
        QObject::connect(search, &QLineEdit::returnPressed, this, [this]() {
            if (model->rowCount() > 0) pick(model->index(0).data(FontModel::FamilyRole).toString());
        });
        QObject::connect(list, &QListView::clicked, this, [this](const QModelIndex &i) { clickRow(i, list->viewport()->mapFromGlobal(QCursor::pos())); });
        refreshTheme();
    }
    void clickRow(const QModelIndex &i, const QPoint &pos)
    {
        const QString family = i.data(FontModel::FamilyRole).toString();
        if (pos.x() >= list->visualRect(i).right() - FontDelegate::STAR) {
            model->toggleFavorite(family);
            refreshEmpty();
            if (onListsChanged) onListsChanged();
        } else {
            pick(family);
        }
    }
    void setCurrent(const QString &family)
    {
        delegate->current = family;
        list->viewport()->update();
    }
    void openAtCurrent()
    {
        search->clear();
        const int row = model->rowOf(delegate->current);
        if (row >= 0) list->scrollTo(model->index(row), QAbstractItemView::PositionAtCenter);
    }
    void closePicker()
    {
        hide();
        if (onClosed) onClosed();
    }
    void refreshTheme()
    {
        setStyleSheet(panelStyle(objectName()));
        thinScrollBar(list);
    }

    QLineEdit *search;
    QListView *list;
    QLabel *empty;
    FontModel *model;
    FontDelegate *delegate;

private:
    void pick(const QString &family)
    {
        setCurrent(family);
        model->used(family);
        if (onListsChanged) onListsChanged();
        if (onPick) onPick(family);   // continua aberto: dá para comparar uma fonte atrás da outra
    }
    void refreshEmpty()
    {
        const bool none = model->rowCount() == 0;
        empty->setText(!search->text().isEmpty() ? QStringLiteral("Nenhuma fonte com esse nome.")
                                                 : QStringLiteral("Toque na estrela de uma fonte para guardar aqui."));
        empty->setVisible(none);
        list->setVisible(!none);
    }
};

// ---------------------------------------------------------------- painel

class TextPanel : public QFrame
{
public:
    // estilo com os valores novos e quais campos mudaram
    std::function<void(const TextStyle &, const QSet<int> &)> onEdit;
    std::function<void()> onUseCurrentColor, onOpenFonts, onClose, onPresetsChanged;

    static constexpr int WIDTH = 320;

    explicit TextPanel(QWidget *parent = nullptr)
        : QFrame(parent)
    {
        using namespace NanquimTheme;
        setObjectName(QStringLiteral("nanquimTextPanel"));
        setFixedWidth(WIDTH);
        QVBoxLayout *outer = new QVBoxLayout(this);
        outer->setContentsMargins(16, 12, 4, 12);
        outer->setSpacing(Ui::Space2);

        QHBoxLayout *head = new QHBoxLayout();
        head->setContentsMargins(0, 0, 4, 0);
        QVBoxLayout *titles = new QVBoxLayout();
        titles->setSpacing(0);
        QLabel *title = new QLabel(QStringLiteral("Texto"), this);
        title->setObjectName(QStringLiteral("nqTextTitle"));
        hint = new QLabel(this);
        hint->setObjectName(QStringLiteral("nqTextHint"));
        titles->addWidget(title);
        titles->addWidget(hint);
        head->addLayout(titles, 1);
        QToolButton *close = new QToolButton(this);
        close->setObjectName(QStringLiteral("nqTextFlat"));
        close->setText(QStringLiteral("×"));
        close->setAccessibleName(QStringLiteral("Fechar"));
        close->setFixedWidth(Ui::HeightDefault);
        close->setFocusPolicy(Qt::NoFocus);
        QObject::connect(close, &QToolButton::clicked, this, [this]() { if (onClose) onClose(); });
        head->addWidget(close);
        outer->addLayout(head);

        scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->viewport()->setAutoFillBackground(false);
        body = new QWidget(scroll);
        QVBoxLayout *l = new QVBoxLayout(body);
        l->setContentsMargins(0, 0, 12, 0);
        l->setSpacing(Ui::Space2);
        scroll->setWidget(body);
        body->setAutoFillBackground(false);   // o setWidget liga
        outer->addWidget(scroll, 1);

        fontButton = button(QString(), "nqTextFont");
        QObject::connect(fontButton, &QPushButton::clicked, this, [this]() { if (onOpenFonts) onOpenFonts(); });
        l->addWidget(fontButton);
        faceButton = button(QString(), "nqTextFace");
        QObject::connect(faceButton, &QPushButton::clicked, this, [this]() { openFaces(); });
        l->addWidget(faceButton);

        QGridLayout *grid = new QGridLayout();
        grid->setSpacing(Ui::Space2);
        size = new ScrubField(QStringLiteral("Tamanho"), QStringLiteral("pt"), 0.5, 2000, 0.5, body);
        leading = new ScrubField(QStringLiteral("Entrelinha"), QStringLiteral("pt"), 0.1, 5000, 0.5, body);
        tracking = new ScrubField(QStringLiteral("Entreletras"), QString(), -1000, 10000, 5, body);
        baseline = new ScrubField(QStringLiteral("Subir ou descer"), QStringLiteral("pt"), -2000, 2000, 0.25, body);
        baseline->setOffText(QStringLiteral("Só em letras"));
        baseline->setToolTip(QStringLiteral("Selecione letras dentro do texto para subir ou descer"));
        grid->addWidget(size, 0, 0);
        grid->addWidget(leading, 0, 1);
        grid->addWidget(tracking, 1, 0);
        grid->addWidget(baseline, 1, 1);
        l->addLayout(grid);
        size->onChange = [this](double v) { m_state.style.size = v; edit({Size}); };
        leading->onChange = [this](double v) { m_state.style.leading = v; m_state.style.leadingAuto = false; edit({Leading}); };
        leading->onAuto = [this]() { m_state.style.leadingAuto = true; m_state.mixed.remove(Leading); edit({Leading}); showState(); };
        tracking->onChange = [this](double v) { m_state.style.tracking = v; edit({Tracking}); };
        baseline->onChange = [this](double v) { m_state.style.baseline = v; edit({Baseline}); };

        QHBoxLayout *looks = new QHBoxLayout();
        looks->setSpacing(4);
        struct Look { Field f; const char *tip; };
        for (const Look &k : {Look{Weight, "Negrito"}, Look{Slant, "Itálico"}, Look{Caps, "Tudo em maiúsculas"},
                              Look{SmallCaps, "Versaletes"}, Look{Underline, "Sublinhado"}, Look{Strike, "Riscado"}}) {
            QToolButton *b = toggle(QString::fromUtf8(k.tip));
            const Field f = k.f;
            QObject::connect(b, &QToolButton::clicked, this, [this, f](bool on) { toggleLook(f, on); });
            looks->addWidget(b, 1);
            lookButtons.insert(f, b);
        }
        l->addLayout(looks);

        QHBoxLayout *aligns = new QHBoxLayout();
        aligns->setSpacing(4);
        const char *tips[] = {"Alinhar à esquerda", "Centralizar", "Alinhar à direita", "Justificar"};
        for (int i = 0; i < 4; ++i) {
            QToolButton *b = toggle(QString::fromUtf8(tips[i]));
            QObject::connect(b, &QToolButton::clicked, this, [this, i]() {
                m_state.style.align = i;
                m_state.mixed.remove(Align);
                edit({Align});
                showState();
            });
            aligns->addWidget(b, 1);
            alignButtons << b;
        }
        l->addLayout(aligns);

        colorButton = button(QStringLiteral("Usar a cor do pincel"), "nqTextFace");
        QObject::connect(colorButton, &QPushButton::clicked, this, [this]() { if (onUseCurrentColor) onUseCurrentColor(); });
        l->addWidget(colorButton);

        QHBoxLayout *ph = new QHBoxLayout();
        QLabel *pt = new QLabel(QStringLiteral("Estilos salvos"), body);
        saveButton = button(QStringLiteral("Salvar este"), "nqTextFlat");
        ph->addWidget(pt, 1);
        ph->addWidget(saveButton);
        l->addLayout(ph);
        presetHint = new QLabel(QStringLiteral("Guarde a fonte, o tamanho e os espaços de uma fala, um grito ou uma narração e use de novo com um toque."), body);
        presetHint->setObjectName(QStringLiteral("nqTextHint"));
        presetHint->setWordWrap(true);
        l->addWidget(presetHint);
        presetBox = new QVBoxLayout();
        presetBox->setSpacing(6);
        l->addLayout(presetBox);
        l->addStretch(1);
        QObject::connect(saveButton, &QPushButton::clicked, this, [this]() { savePreset(); });

        refreshTheme();
        setPresets({});
        setState(PanelState());
    }

    void setState(const PanelState &s)
    {
        m_state = s;
        showState();
    }
    const PanelState &state() const { return m_state; }

    void setPresets(const QVector<TextStyle> &list)
    {
        m_presets = list;
        while (QLayoutItem *it = presetBox->takeAt(0)) {
            if (QWidget *w = it->widget()) {
                w->hide();
                w->deleteLater();
            }
            delete it;
        }
        for (int i = 0; i < m_presets.size(); ++i) {
            QPushButton *b = button(QString(), "nqTextFace");
            b->setText(QFontMetrics(b->font()).elidedText(presetName(m_presets[i]), Qt::ElideRight, WIDTH - 60));
            QFont f = previewFont(m_presets[i].family, 16, font());
            f.setWeight(m_presets[i].weight >= 600 ? QFont::Bold : QFont::Normal);
            f.setItalic(m_presets[i].slant != 0);
            b->setStyleSheet(QStringLiteral("QPushButton { font-family: \"%1\"; font-size: 16px; font-weight: %2; font-style: %3; }")
                                 .arg(f.family()).arg(m_presets[i].weight >= 600 ? 700 : 400).arg(m_presets[i].slant ? QStringLiteral("italic") : QStringLiteral("normal")));
            b->setToolTip(QStringLiteral("Toque para usar. Segure ou clique com o botão direito para apagar."));
            b->setContextMenuPolicy(Qt::CustomContextMenu);
            QObject::connect(b, &QPushButton::clicked, this, [this, i]() { usePreset(i); });
            QObject::connect(b, &QWidget::customContextMenuRequested, this, [this, b, i](const QPoint &pos) {
                QMenu *m = new QMenu(this);
                m->setAttribute(Qt::WA_DeleteOnClose);
                QObject::connect(m->addAction(QStringLiteral("Apagar este estilo")), &QAction::triggered, this, [this, i]() { removePreset(i); });
                m->popup(b->mapToGlobal(pos));
            });
            presetBox->addWidget(b);
            b->show();   // já entra na conta da altura do painel
        }
        presetHint->setVisible(m_presets.isEmpty());
    }
    const QVector<TextStyle> &presets() const { return m_presets; }
    void usePreset(int i)
    {
        if (i < 0 || i >= m_presets.size()) return;
        const double baseline = m_state.style.baseline;
        m_state.style = m_presets[i];
        m_state.style.baseline = baseline;
        for (int f : presetFields()) m_state.mixed.remove(f);
        edit(presetFields());
        showState();
    }
    void savePreset()
    {
        QVector<TextStyle> list = m_presets;
        for (int i = list.size() - 1; i >= 0; --i) {
            if (toJson(list[i]) == toJson(m_state.style)) list.removeAt(i);
        }
        list.prepend(m_state.style);
        setPresets(list);
        if (onPresetsChanged) onPresetsChanged();
    }
    void removePreset(int i)
    {
        QVector<TextStyle> list = m_presets;
        list.removeAt(i);
        setPresets(list);
        if (onPresetsChanged) onPresetsChanged();
    }

    // Altura que mostra tudo sem rolar
    int fullHeight() const
    {
        body->layout()->activate();
        layout()->activate();
        const QMargins m = layout()->contentsMargins(), f = contentsMargins();
        const int w = WIDTH - m.left() - m.right() - f.left() - f.right();
        const int bodyH = body->layout()->hasHeightForWidth() ? body->layout()->totalHeightForWidth(w) : body->layout()->totalMinimumSize().height();
        return m.top() + m.bottom() + f.top() + f.bottom() + layout()->itemAt(0)->sizeHint().height() + layout()->spacing() + bodyH + 2;   // + borda
    }
    void refreshTheme()
    {
        setStyleSheet(panelStyle(objectName()));
        thinScrollBar(scroll);
        const NanquimTheme::Palette &p = NanquimTheme::palette();
        auto icon = [&p](Field f, int extra) {
            QIcon i;
            i.addPixmap(letterIcon(f, extra, p.text).pixmap(66, 66), QIcon::Normal, QIcon::Off);
            i.addPixmap(letterIcon(f, extra, p.bg).pixmap(66, 66), QIcon::Normal, QIcon::On);
            return i;
        };
        for (auto it = lookButtons.constBegin(); it != lookButtons.constEnd(); ++it) it.value()->setIcon(icon(Field(it.key()), 0));
        for (int i = 0; i < alignButtons.size(); ++i) alignButtons[i]->setIcon(icon(Align, i));
    }

    QLabel *hint, *presetHint;
    QPushButton *fontButton, *faceButton, *colorButton, *saveButton;
    ScrubField *size, *leading, *tracking, *baseline;
    QHash<int, QToolButton *> lookButtons;
    QVector<QToolButton *> alignButtons;
    QScrollArea *scroll;
    QWidget *body;

    static QString faceLabel(const PanelState &s)
    {
        if (s.mixed.contains(Weight) || s.mixed.contains(Slant) || s.mixed.contains(Stretch)) return QStringLiteral("Vários estilos");
        for (const FaceOption &f : s.faces) {
            if (f.weight == s.style.weight && f.stretch == s.style.stretch && (f.slant != 0) == (s.style.slant != 0)) return f.label;
        }
        const bool bold = s.style.weight >= 600, italic = s.style.slant != 0;
        return bold && italic ? QStringLiteral("Negrito itálico") : bold ? QStringLiteral("Negrito") : italic ? QStringLiteral("Itálico") : QStringLiteral("Normal");
    }

private:
    QPushButton *button(const QString &text, const char *id)
    {
        QPushButton *b = new QPushButton(text, body);
        b->setObjectName(QLatin1String(id));
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    }
    QToolButton *toggle(const QString &tip)
    {
        QToolButton *b = new QToolButton(body);
        b->setCheckable(true);
        b->setToolTip(tip);
        b->setAccessibleName(tip);
        b->setFocusPolicy(Qt::NoFocus);
        b->setIconSize(QSize(22, 22));
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        return b;
    }
    void edit(const QSet<int> &fields)
    {
        if (onEdit) onEdit(m_state.style, fields);
    }
    void toggleLook(Field f, bool on)
    {
        TextStyle &s = m_state.style;
        m_state.mixed.remove(f);
        if (f == Weight) s.weight = on ? 700 : 400;
        else if (f == Slant) s.slant = on ? 1 : 0;
        else if (f == Underline) s.underline = on;
        else if (f == Strike) s.strike = on;
        else {
            // maiúsculas e versaletes se excluem
            s.caps = f == Caps && on;
            s.smallCaps = f == SmallCaps && on;
            m_state.mixed.remove(Caps);
            m_state.mixed.remove(SmallCaps);
            edit({Caps, SmallCaps});
            showState();
            return;
        }
        edit({f});
        showState();
    }
    void openFaces()
    {
        QVector<FaceOption> faces = m_state.faces;
        if (faces.isEmpty()) faces = {{QStringLiteral("Normal"), 400, 100, 0}, {QStringLiteral("Negrito"), 700, 100, 0},
                                      {QStringLiteral("Itálico"), 400, 100, 1}, {QStringLiteral("Negrito itálico"), 700, 100, 1}};
        QMenu *m = new QMenu(this);
        m->setAttribute(Qt::WA_DeleteOnClose);
        m->setMinimumWidth(faceButton->width());
        const QString now = faceLabel(m_state);
        for (const FaceOption &f : faces) {
            QAction *a = m->addAction(f.label);
            a->setCheckable(true);
            a->setChecked(f.label == now);
            QObject::connect(a, &QAction::triggered, this, [this, f]() { chooseFace(f); });
        }
        m->popup(faceButton->mapToGlobal(QPoint(0, faceButton->height() + 4)));
    }
public:
    void chooseFace(const FaceOption &f)
    {
        m_state.style.weight = f.weight;
        m_state.style.stretch = f.stretch;
        m_state.style.slant = f.slant;
        for (int k : {int(Weight), int(Stretch), int(Slant)}) m_state.mixed.remove(k);
        edit({Weight, Stretch, Slant});
        showState();
    }
private:
    void showState()
    {
        const TextStyle &s = m_state.style;
        const QSet<int> &mx = m_state.mixed;
        hint->setText(m_state.scope == SelectedLetters ? QStringLiteral("Muda as letras selecionadas")
                      : m_state.scope == WholeText ? QStringLiteral("Muda o texto inteiro")
                                                   : QStringLiteral("Vale para o próximo texto"));
        const bool manyFonts = mx.contains(Family);
        const QFont f = previewFont(s.family, 18, font());
        fontButton->setText(QFontMetrics(f).elidedText(manyFonts ? QStringLiteral("Várias fontes") : s.family, Qt::ElideRight, WIDTH - 68));
        fontButton->setStyleSheet(manyFonts ? QString() : QStringLiteral("QPushButton { font-family: \"%1\"; font-size: 20px; font-weight: 400; }").arg(f.family()));
        faceButton->setText(faceLabel(m_state));
        size->setValue(s.size, false, mx.contains(Size));
        leading->setValue(s.leadingAuto ? s.size * 1.2 : s.leading, s.leadingAuto, mx.contains(Leading));
        tracking->setValue(s.tracking, false, mx.contains(Tracking));
        baseline->setEnabled(m_state.scope == SelectedLetters);   // o texto inteiro se move com a ferramenta
        baseline->setValue(s.baseline, false, mx.contains(Baseline));
        auto look = [this, &mx](Field k, bool on) { lookButtons.value(k)->setChecked(on && !mx.contains(k)); };
        look(Weight, s.weight >= 600);
        look(Slant, s.slant != 0);
        look(Caps, s.caps);
        look(SmallCaps, s.smallCaps);
        look(Underline, s.underline);
        look(Strike, s.strike);
        for (int i = 0; i < alignButtons.size(); ++i) alignButtons[i]->setChecked(!mx.contains(Align) && s.align == i);
        colorButton->setIcon(swatch(m_state.color, m_state.current));
        colorButton->setIconSize(QSize(44, 24));
        const bool same = m_state.color.rgb() == m_state.current.rgb();
        colorButton->setText(m_state.scope == NextText || same ? QStringLiteral("Na cor do pincel") : QStringLiteral("Usar a cor do pincel"));
        colorButton->setEnabled(m_state.scope != NextText && !same);
    }
    // a cor do texto e, atrás dela, a do pincel
    static QIcon swatch(const QColor &text, const QColor &brush)
    {
        QPixmap m(44 * 3, 24 * 3);
        m.setDevicePixelRatio(3.0);
        m.fill(Qt::transparent);
        QPainter g(&m);
        g.setRenderHint(QPainter::Antialiasing);
        g.setPen(QPen(NanquimTheme::palette().border3, 1.5));
        g.setBrush(brush);
        g.drawEllipse(QPointF(30, 12), 10, 10);
        g.setBrush(text);
        g.drawEllipse(QPointF(13, 12), 11, 11);
        QIcon i;
        i.addPixmap(m, QIcon::Normal);
        i.addPixmap(m, QIcon::Disabled);
        return i;
    }

    PanelState m_state;
    QVector<TextStyle> m_presets;
    QVBoxLayout *presetBox;
};

}

#endif
