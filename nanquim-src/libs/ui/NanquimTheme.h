/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_THEME_H
#define NANQUIM_THEME_H

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QtMath>
#include <cmath>

#include <kconfiggroup.h>
#include <ksharedconfig.h>

/**
 * Motor de tema, texturas e imagem de fundo dos painéis do Nanquim.
 *
 * Inspirado na proposta de personalização ("Color Intensity", retícula e imagem
 * no canto do painel de camadas) do redesign de u/JuhoSprite (r/krita).
 *
 * Tudo é pré-renderizado em PNG leve em cache somente quando o usuário altera
 * uma opção: custo zero durante o desenho na página OpenGL.
 */
namespace NanquimTheme
{

struct Settings {
    QString base = QStringLiteral("preto");          // preto (Material escuro) ou grafite (o de antes)
    QString accent = QStringLiteral("#3e8e7e");      // Verdete padrão do Nanquim
    int intensity = 0;                               // 0..100% (tinge fundos e painéis)
    // Fundo em volta da página (a "mesa"): pontos, liso ou grade. As texturas
    // de painel e a imagem no painel de camadas saíram: o tema preto pinta os
    // painéis por cima e elas não apareciam mais.
    QString desk = QStringLiteral("pontos");
};

struct Palette {
    QColor bg;          // #24231f (grafite)
    QColor surface;     // #2e2d29 (superfície)
    QColor elevated;    // #34332e (botões/cartões)
    QColor surface2;    // #3a3934 (pressionado)
    QColor line;        // #4a4842 (bordas/divisórias)
    QColor border2;     // #524f48 (borda relevo 2)
    QColor border3;     // #5a574f (borda relevo 3)
    QColor accent;      // #3e8e7e (destaque)
    QColor accentDark;  // #2f7568 (botão principal)
    QColor accentLight; // #6fbfad (toque/ativo)
    QColor accentTint;  // #2a3d38 (seleção suave)
    QColor accentTint2; // #2f4a43 (checked barra)
    QColor accentText;  // #cde9e1 (texto claro sobre seleção)

    // Texto e cores de função (fixos: não mudam com a cor de destaque)
    QColor text;        // #eeeae0 (texto principal)
    QColor textMuted;   // #a8a398 (legendas e informações)
    QColor textFaint;   // #7a766d (dicas, rótulos desativados)
    QColor paper;       // #f3eee3 (página creme, amostras de traço)
    QColor danger;      // #ff6b8b (coral: borracha, erro, ação que apaga)
    QColor success;     // #5ec98c (verde: pronto, salvo)
    QColor warning;     // #e6b45a (âmbar: rascunho, atenção)
    QColor axis[3];     // eixos 3D: #e3705f, #86c66f, #5e9fe3 (Dobrar/X, Abrir/Y, Girar/Z)
};

// ---------------------------------------------------------------------------------
// Medidas do sistema de design (docs/AUDITORIA-interface.md). Tela nova usa estes
// valores; tela antiga vai migrando por área.
// ---------------------------------------------------------------------------------
namespace Ui
{
// Cantos
constexpr int RadiusSmall = 6;     // etiquetas, miniaturas pequenas
constexpr int RadiusControl = 10;  // botões e campos
constexpr int RadiusCard = 14;     // cartões e painéis
// (chips e barras flutuantes: pílula = metade da altura)

// Alturas de toque
constexpr int HeightCompact = 36;  // só em listas e grades densas (é também o mínimo de um alvo)
constexpr int HeightDefault = 44;
constexpr int HeightLarge = 52;    // ação principal da folha

// Tipografia (px) e pesos
constexpr int FontCaption = 11;
constexpr int FontSmall = 12;
constexpr int FontBody = 14;
constexpr int FontSection = 16;
constexpr int FontTitle = 20;
constexpr int WeightRegular = 400;
constexpr int WeightMedium = 600;
constexpr int WeightBold = 700;

// Espaçamento
constexpr int Space1 = 4;
constexpr int Space2 = 8;
constexpr int Space3 = 12;
constexpr int Space4 = 16;
constexpr int Space6 = 24;

// Movimento (ms)
constexpr int MotionFast = 120;    // menus, toques, avisos
constexpr int MotionMedium = 180;  // painéis, gavetas, troca de página
constexpr int MotionSlow = 260;    // telas inteiras
}

inline QColor mixColor(const QColor &a, const QColor &b, qreal w)
{
    const qreal t = qBound(0.0, w, 1.0);
    return QColor(
        qBound(0, qRound(a.red()   + (b.red()   - a.red())   * t), 255),
        qBound(0, qRound(a.green() + (b.green() - a.green()) * t), 255),
        qBound(0, qRound(a.blue()  + (b.blue()  - a.blue())  * t), 255));
}

struct State {
    Settings s;
    Palette pal;
    bool loaded = false;
    int generation = 0;
    QString texPath;
    QString layerBgPath;
    QPixmap texPixmap;
};

inline State &state()
{
    static State st;
    return st;
}

inline QString themeDataDir()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir dir(base);
    dir.mkpath(QStringLiteral("nanquim-theme"));
    return dir.filePath(QStringLiteral("nanquim-theme"));
}

inline QString themeCacheDir()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir dir(base);
    dir.mkpath(QStringLiteral("nanquim-theme"));
    return dir.filePath(QStringLiteral("nanquim-theme"));
}

inline Palette computePalette(const Settings &s)
{
    QColor acc(s.accent);
    if (!acc.isValid()) acc = QColor(0x3e, 0x8e, 0x7e);
    const qreal t = qBound(0, s.intensity, 100) / 100.0;

    // Escala de superfícies. Preto: quanto mais perto da mão, mais claro, e a
    // profundidade vem só do tom (sem sombra). Grafite: o tom quente de antes.
    const bool black = s.base != QLatin1String("grafite");
    const QColor base[7] = {
        black ? QColor(0x14, 0x14, 0x14) : QColor(0x24, 0x23, 0x1f),  // barra
        black ? QColor(0x17, 0x17, 0x17) : QColor(0x2e, 0x2d, 0x29),  // painel
        black ? QColor(0x1c, 0x1c, 0x1c) : QColor(0x34, 0x33, 0x2e),  // controle
        black ? QColor(0x24, 0x24, 0x24) : QColor(0x3a, 0x39, 0x34),  // pressionado
        black ? QColor(0x26, 0x26, 0x26) : QColor(0x4a, 0x48, 0x42),  // linha
        black ? QColor(0x2e, 0x2e, 0x2e) : QColor(0x52, 0x4f, 0x48),  // borda 2
        black ? QColor(0x3a, 0x3a, 0x3a) : QColor(0x5a, 0x57, 0x4f),  // borda 3
    };
    Palette p;
    p.bg          = mixColor(base[0], acc, t * 0.30);
    p.surface     = mixColor(base[1], acc, t * 0.42);
    p.elevated    = mixColor(base[2], acc, t * 0.48);
    p.surface2    = mixColor(base[3], acc, t * 0.55);
    p.line        = mixColor(base[4], acc, t * 0.55);
    p.border2     = mixColor(base[5], acc, t * 0.55);
    p.border3     = mixColor(base[6], acc, t * 0.55);
    p.accent      = acc;
    p.accentDark  = mixColor(acc, QColor(0, 0, 0), 0.18);
    p.accentLight = mixColor(acc, QColor(255, 255, 255), 0.35);
    p.accentTint  = mixColor(p.surface, acc, black ? 0.26 : 0.32);
    p.accentTint2 = mixColor(p.surface, acc, black ? 0.34 : 0.42);
    p.accentText  = mixColor(acc, QColor(255, 255, 255), 0.72);
    // texto neutro no preto (16,5 : 1, 6,5 : 1 e 3,6 : 1 sobre a barra)
    p.text        = black ? QColor(0xf2, 0xf2, 0xf2) : QColor(0xee, 0xea, 0xe0);
    p.textMuted   = black ? QColor(0x9a, 0x9a, 0x9a) : QColor(0xa8, 0xa3, 0x98);
    p.textFaint   = black ? QColor(0x6e, 0x6e, 0x6e) : QColor(0x7a, 0x76, 0x6d);
    p.paper       = QColor(0xf3, 0xee, 0xe3);
    p.danger      = QColor(0xff, 0x6b, 0x8b);
    p.success     = QColor(0x5e, 0xc9, 0x8c);
    p.warning     = QColor(0xe6, 0xb4, 0x5a);
    p.axis[0]     = QColor(0xe3, 0x70, 0x5f);
    p.axis[1]     = QColor(0x86, 0xc6, 0x6f);
    p.axis[2]     = QColor(0x5e, 0x9f, 0xe3);
    return p;
}


// Guarda a cor de destaque num arquivo pequeno para a abertura do Android
// (Java, antes do Qt existir) pintar a gota com a mesma cor do app
inline void writeAccentForSplash(const QString &accent)
{
    const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dirPath.isEmpty()) return;
    QDir().mkpath(dirPath);
    QFile f(QDir(dirPath).filePath(QStringLiteral("nanquim_accent")));
    if (f.open(QIODevice::ReadOnly)) {
        if (QString::fromLatin1(f.readAll()).trimmed() == accent) return;
        f.close();
    }
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(accent.toLatin1());
    }
}

inline void rebuildAssets()
{
    State &st = state();
    st.pal = computePalette(st.s);
    ++st.generation;
    st.texPath.clear();
    st.layerBgPath.clear();
    st.texPixmap = QPixmap();
    writeAccentForSplash(st.pal.accent.name());
}

inline void ensureLoaded()
{
    State &st = state();
    if (st.loaded) return;
    st.loaded = true;
    KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
    st.s.base            = cfg.readEntry("themeBase", QStringLiteral("preto"));
    st.s.accent          = cfg.readEntry("themeAccent", QStringLiteral("#3e8e7e"));
    st.s.intensity       = qBound(0, cfg.readEntry("themeIntensity", 0), 100);
    st.s.desk            = cfg.readEntry("themeDesk", QStringLiteral("pontos"));
    rebuildAssets();
}

inline const Settings &settings()
{
    ensureLoaded();
    return state().s;
}

inline const Palette &palette()
{
    ensureLoaded();
    return state().pal;
}

inline const QPixmap &texturePixmap()
{
    ensureLoaded();
    return state().texPixmap;
}

inline bool isPerspectiveTexture()
{
    return false;
}

inline void saveAndRebuild(const Settings &next)
{
    ensureLoaded();
    State &st = state();
    st.s = next;
    KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
    cfg.writeEntry("themeBase", st.s.base);
    cfg.writeEntry("themeAccent", st.s.accent);
    cfg.writeEntry("themeIntensity", st.s.intensity);
    cfg.writeEntry("themeDesk", st.s.desk);
    cfg.sync();
    rebuildAssets();
}

// Cor em volta da página (a "mesa"): o mais escuro da escala, para o desenho
// ser o ponto mais claro da tela
inline QColor deskColor()
{
    ensureLoaded();
    return state().s.base == QLatin1String("grafite") ? QColor(0x1b, 0x1a, 0x17) : QColor(0x0e, 0x0e, 0x0e);
}

inline QString recolorStyle(const QString &qss)
{
    ensureLoaded();
    const Palette &p = state().pal;
    // Substituição em duas passagens (marcador -> cor final) evita colisão entre cores
    struct Map { const char *from; const char *tok; QString to; };
    const QString surfRgba = QStringLiteral("rgba(%1,%2,%3,")
        .arg(p.surface.red()).arg(p.surface.green()).arg(p.surface.blue());
    const QString bgRgba = QStringLiteral("rgba(%1,%2,%3,")
        .arg(p.bg.red()).arg(p.bg.green()).arg(p.bg.blue());
    const QString accRgba = QStringLiteral("rgba(%1,%2,%3,")
        .arg(p.accent.red()).arg(p.accent.green()).arg(p.accent.blue());
    const QString acclRgba = QStringLiteral("rgba(%1,%2,%3,")
        .arg(p.accentLight.red()).arg(p.accentLight.green()).arg(p.accentLight.blue());
    const Map maps[] = {
        {"rgba(46,45,41,",    "__NQ_SRGBA__",  surfRgba},
        {"rgba(46, 45, 41,",  "__NQ_SRGBA2__", surfRgba},
        {"rgba(36,35,31,",    "__NQ_BRGBA__",  bgRgba},
        {"rgba(36, 35, 31,",  "__NQ_BRGBA2__", bgRgba},
        {"rgba(62,142,126,",  "__NQ_ARGBA__",  accRgba},
        {"rgba(62, 142, 126,","__NQ_ARGBA2__", accRgba},
        {"rgba(111,191,173,", "__NQ_LRGBA__",  acclRgba},
        {"rgba(111, 191, 173,","__NQ_LRGBA2__", acclRgba},
        {"#24231f", "__NQ_BG__",    p.bg.name()},
        {"#2e2d29", "__NQ_SURF__",  p.surface.name()},
        {"#34332e", "__NQ_ELEV__",  p.elevated.name()},
        {"#3a3934", "__NQ_SURF2__", p.surface2.name()},
        {"#4a4842", "__NQ_LINE__",  p.line.name()},
        {"#524f48", "__NQ_B2__",    p.border2.name()},
        {"#5a574f", "__NQ_B3__",    p.border3.name()},
        {"#3e8e7e", "__NQ_ACC__",   p.accent.name()},
        {"#2f7568", "__NQ_ACCD__",  p.accentDark.name()},
        {"#6fbfad", "__NQ_ACCL__",  p.accentLight.name()},
        {"#2a3d38", "__NQ_TINT__",  p.accentTint.name()},
        {"#2f4a43", "__NQ_TINT2__", p.accentTint2.name()},
        {"#253d37", "__NQ_TINT3__", p.accentTint.name()},
        {"#253430", "__NQ_TINT4__", p.accentTint.name()},
        {"#cde9e1", "__NQ_ACCT__",  p.accentText.name()},
        {"#d8f2eb", "__NQ_ACCT2__", p.accentText.name()},
        // texto: neutro no tema preto, quente no grafite
        {"#eeeae0", "__NQ_TXT__",   p.text.name()},
        {"#a8a398", "__NQ_TXTM__",  p.textMuted.name()},
        {"#7a766d", "__NQ_TXTF__",  p.textFaint.name()},
        {"#cfcabf", "__NQ_TXTI__",  mixColor(p.text, p.textMuted, 0.4).name()},
    };
    QString out = qss;
    for (const Map &m : maps) {
        out.replace(QLatin1String(m.from), QLatin1String(m.tok), Qt::CaseInsensitive);
    }
    for (const Map &m : maps) {
        out.replace(QLatin1String(m.tok), m.to);
    }
    return out;
}

// Texturas de painel aposentadas (o tema preto pinta os painéis por cima).
// As chamadas ficam para não mexer em cada painel; devolvem regra vazia.
inline QString panelTextureRule(const QString &)
{
    return QString();
}

inline QString layerBackgroundRule()
{
    return QString();
}

} // namespace NanquimTheme

#endif
