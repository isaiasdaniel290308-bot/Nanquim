/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_THEME_H
#define NANQUIM_THEME_H

#include <QApplication>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QSaveFile>
#include <QString>
#include <QStringList>
#include <QWidget>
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
    QString base = QStringLiteral("nanquim");        // nanquim, sumie, preto ou grafite
    QString accent = QStringLiteral("#3e8e7e");      // Verdete padrão (Preto/Grafite)
    int intensity = 0;                               // 0..100% (tinge fundos e painéis)
    // Fundo em volta da página (a "mesa"): pontos, liso ou grade.
    QString desk = QStringLiteral("pontos");
    // Arranjo das barras no modo Tablet: "barra" (fixas) ou "flutuante" (ilhas sobre a mesa).
    QString layoutMode = QStringLiteral("barra");
    // Fonte da interface: "atkinson", "plex", "bricolage", "montserrat" ou "custom".
    QString fontId = QStringLiteral("atkinson");
    QString customFontPath;                          // arquivo .ttf/.otf copiado para nanquim-theme/
    int fontSize = 1;                                // 0 = Compacta, 1 = Padrão, 2 = Grande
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
constexpr int MotionPress = 85;    // resposta ao toque: o botão afunda
constexpr int MotionFast = 120;    // menus, toques, avisos
constexpr int MotionMedium = 260;  // painéis, gavetas, troca de página (260 aprovado no protótipo)
constexpr int MotionSlow = 320;    // telas inteiras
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

inline bool isSumieBase(const Settings &s)
{
    return s.base == QLatin1String("sumie");
}

inline bool isInkBase(const Settings &s)
{
    return s.base == QLatin1String("nanquim") || s.base == QLatin1String("sumie");
}

// Base Nanquim: a interface só em grafite, cinza e branco, como nanquim e
// papel. A única cor na tela é a do desenho. O que está ativo vira "papel":
// fundo claro com o ícone em nanquim (ver inkStyle).
inline Palette inkPalette()
{
    Palette p;
    p.bg          = QColor(0x18, 0x1b, 0x1f);   // barras
    p.surface     = QColor(0x1d, 0x20, 0x25);   // painéis
    p.elevated    = QColor(0x25, 0x29, 0x30);   // controles
    p.surface2    = QColor(0x2d, 0x32, 0x3b);   // pressionado
    p.line        = QColor(0x2e, 0x33, 0x3b);
    p.border2     = QColor(0x36, 0x3c, 0x45);
    p.border3     = QColor(0x41, 0x48, 0x52);
    p.accent      = QColor(0xf3, 0xf4, 0xf6);   // papel: indicadores, réguas, preenchimento de controles
    p.accentDark  = QColor(0x3b, 0x41, 0x48);
    p.accentLight = QColor(0xff, 0xff, 0xff);
    p.accentTint  = QColor(0x29, 0x2e, 0x36);   // seleção desenhada à mão (texto claro por cima)
    p.accentTint2 = QColor(0x36, 0x3d, 0x47);
    p.accentText  = QColor(0xff, 0xff, 0xff);
    p.text        = QColor(0xec, 0xee, 0xf2);
    p.textMuted   = QColor(0x96, 0x9d, 0xa8);
    p.textFaint   = QColor(0x7d, 0x84, 0x90);
    p.paper       = QColor(0xff, 0xff, 0xff);
    p.danger      = QColor(0xff, 0x7a, 0x7a);
    p.success     = QColor(0xec, 0xee, 0xf2);
    p.warning     = QColor(0xe0, 0xa9, 0x4c);
    p.axis[0]     = QColor(0xe3, 0x70, 0x5f);
    p.axis[1]     = QColor(0x86, 0xc6, 0x6f);
    p.axis[2]     = QColor(0x5e, 0x9f, 0xe3);
    return p;
}

// Base Estúdio Sumi-ê: carvão quente, papel marfim (cansa menos à noite) e
// vermelho carimbo Hanko reservado só ao filete da camada ativa e alertas.
inline Palette sumiePalette()
{
    Palette p;
    p.bg          = QColor(0x1a, 0x18, 0x16);   // barras
    p.surface     = QColor(0x20, 0x1e, 0x1b);   // painéis
    p.elevated    = QColor(0x29, 0x26, 0x22);   // controles
    p.surface2    = QColor(0x33, 0x2f, 0x2a);   // pressionado
    p.line        = QColor(0x33, 0x2f, 0x2a);
    p.border2     = QColor(0x3d, 0x38, 0x32);
    p.border3     = QColor(0x49, 0x43, 0x3c);
    p.accent      = QColor(0xed, 0xe8, 0xdc);   // papel marfim
    p.accentDark  = QColor(0x44, 0x3e, 0x37);
    p.accentLight = QColor(0xf8, 0xf5, 0xec);
    p.accentTint  = QColor(0x2c, 0x28, 0x23);
    p.accentTint2 = QColor(0x3d, 0x37, 0x30);
    p.accentText  = QColor(0xf8, 0xf5, 0xec);
    p.text        = QColor(0xed, 0xe8, 0xdc);
    p.textMuted   = QColor(0x9c, 0x95, 0x89);
    p.textFaint   = QColor(0x7c, 0x76, 0x6b);
    p.paper       = QColor(0xfb, 0xfa, 0xf6);
    p.danger      = QColor(0xd6, 0x49, 0x33);
    p.success     = QColor(0xed, 0xe8, 0xdc);
    p.warning     = QColor(0xd6, 0x49, 0x33);   // vermelho Hanko para alerta e "não salvo"
    p.axis[0]     = QColor(0xe3, 0x70, 0x5f);
    p.axis[1]     = QColor(0x86, 0xc6, 0x6f);
    p.axis[2]     = QColor(0x5e, 0x9f, 0xe3);
    return p;
}

inline Palette computePalette(const Settings &s)
{
    if (isSumieBase(s)) return sumiePalette();
    if (isInkBase(s)) return inkPalette();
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
    writeAccentForSplash(isInkBase(st.s) ? QStringLiteral("mono") : st.pal.accent.name());
}

inline void ensureLoaded()
{
    State &st = state();
    if (st.loaded) return;
    st.loaded = true;
    KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
    st.s.base            = cfg.readEntry("themeBase", QStringLiteral("nanquim"));
    // o redesign definitivo troca o tema preto pelo Nanquim uma vez; quem
    // escolher Preto, Sumi-ê ou Grafite depois disso fica com a escolha
    if (!cfg.readEntry("themeNanquimV1", false)) {
        cfg.writeEntry("themeNanquimV1", true);
        if (st.s.base == QLatin1String("preto")) st.s.base = QStringLiteral("nanquim");
    }
    st.s.accent          = cfg.readEntry("themeAccent", QStringLiteral("#3e8e7e"));
    st.s.intensity       = qBound(0, cfg.readEntry("themeIntensity", 0), 100);
    st.s.desk            = cfg.readEntry("themeDesk", QStringLiteral("pontos"));
    st.s.layoutMode      = cfg.readEntry("themeLayoutMode", QStringLiteral("barra"));
    st.s.fontId          = cfg.readEntry("themeFontId", QStringLiteral("atkinson"));
    st.s.customFontPath  = cfg.readEntry("themeCustomFontPath", QString());
    st.s.fontSize        = qBound(0, cfg.readEntry("themeFontSize", 1), 2);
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
    cfg.writeEntry("themeLayoutMode", st.s.layoutMode);
    cfg.writeEntry("themeFontId", st.s.fontId);
    cfg.writeEntry("themeCustomFontPath", st.s.customFontPath);
    cfg.writeEntry("themeFontSize", st.s.fontSize);
    cfg.sync();
    rebuildAssets();
}

// Cor em volta da página (a "mesa"): o mais escuro da escala, para o desenho
// ser o ponto mais claro da tela
inline QColor deskColor()
{
    ensureLoaded();
    const QString &b = state().s.base;
    if (b == QLatin1String("grafite")) return QColor(0x1b, 0x1a, 0x17);
    if (b == QLatin1String("sumie"))   return QColor(0x13, 0x12, 0x10);
    if (b == QLatin1String("nanquim")) return QColor(0x11, 0x13, 0x16);
    return QColor(0x0e, 0x0e, 0x0e);
}

inline bool inkActive()
{
    ensureLoaded();
    return isInkBase(state().s);
}

inline bool sumieActive()
{
    ensureLoaded();
    return isSumieBase(state().s);
}

inline bool isFloatingLayout()
{
    ensureLoaded();
    return state().s.layoutMode == QLatin1String("flutuante");
}

// Cor do filete lateral da camada ativa: papel no Nanquim, carimbo Hanko no Sumi-ê
inline QColor layerSelectBarColor()
{
    ensureLoaded();
    if (isSumieBase(state().s)) return QColor(0xd6, 0x49, 0x33);
    if (isInkBase(state().s))   return QColor(0xf3, 0xf4, 0xf6);
    return state().pal.accent;
}

// Cor da barra de opacidade das camadas (sem vazar verdete nos temas monocromáticos)
inline QColor layerSliderColor()
{
    ensureLoaded();
    if (isSumieBase(state().s)) return QColor(0x4a, 0x43, 0x3b);
    if (isInkBase(state().s))   return QColor(0x43, 0x4a, 0x55);
    return state().pal.accentTint2;
}

// ---------------------------------------------------------------------------
// Registro e troca global de fontes (embutidas + fonte própria .ttf/.otf)
// ---------------------------------------------------------------------------
struct FontRegistry {
    bool initialized = false;
    QHash<QString, QString> families;   // fontId -> nome real da família no Qt
    QString customLoadedPath;
    QString customFamily;
};

inline FontRegistry &fontRegistry()
{
    static FontRegistry reg;
    return reg;
}

inline QString registerFontFile(const QString &path)
{
    QFile f(path);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return QString();
    const QByteArray bytes = f.readAll();
    if (bytes.isEmpty()) return QString();
    const int id = QFontDatabase::addApplicationFontFromData(bytes);
    if (id < 0) return QString();
    const QStringList fams = QFontDatabase::applicationFontFamilies(id);
    return fams.isEmpty() ? QString() : fams.first();
}

// Onde está uma fonte que veio no pacote: dentro do app no Android, na pasta do programa no PC
inline QString bundledFont(const QString &fileName)
{
    const QStringList candidates = {
        QStringLiteral(":/splash/fonts/") + fileName,
        QStringLiteral("assets:/fonts/") + fileName,
        QCoreApplication::applicationDirPath() + QStringLiteral("/fonts/") + fileName,
        QCoreApplication::applicationDirPath() + QStringLiteral("/../share/nanquim/fonts/") + fileName,
    };
    for (const QString &p : candidates) {
        if (QFileInfo::exists(p)) return p;
    }
    return candidates.first();
}

inline void registerBundledFonts()
{
    FontRegistry &reg = fontRegistry();
    if (reg.initialized) return;
    reg.initialized = true;

    // 1. Atkinson Hyperlegible Next (padrão)
    QString atk;
    for (const char *w : {"regular", "medium", "bold"}) {
        const QString fam = registerFontFile(bundledFont(QStringLiteral("ui-%1.otf").arg(QLatin1String(w))));
        if (atk.isEmpty() && !fam.isEmpty()) atk = fam;
    }
    if (!atk.isEmpty()) reg.families.insert(QStringLiteral("atkinson"), atk);

    // 2. Montserrat
    QString mont;
    for (const char *w : {"Regular", "Medium", "SemiBold", "Bold"}) {
        const QString fam = registerFontFile(bundledFont(QStringLiteral("Montserrat-%1.ttf").arg(QLatin1String(w))));
        if (mont.isEmpty() && !fam.isEmpty()) mont = fam;
    }
    reg.families.insert(QStringLiteral("montserrat"), mont.isEmpty() ? QStringLiteral("Montserrat") : mont);

    // 3. IBM Plex Sans e Bricolage Grotesque
    auto loadAssetFamily = [&](const QString &key, const QString &prefix) {
        QString fam;
        for (const char *w : {"Regular", "Medium", "SemiBold", "Bold"}) {
            const QString got = registerFontFile(bundledFont(QStringLiteral("%1-%2.ttf").arg(prefix, QLatin1String(w))));
            if (fam.isEmpty() && !got.isEmpty()) fam = got;
        }
        if (!fam.isEmpty()) reg.families.insert(key, fam);
    };
    loadAssetFamily(QStringLiteral("plex"), QStringLiteral("IBMPlexSans"));
    loadAssetFamily(QStringLiteral("bricolage"), QStringLiteral("BricolageGrotesque"));
}

inline bool hasFontOption(const QString &fontId)
{
    registerBundledFonts();
    if (fontId == QLatin1String("custom")) {
        ensureLoaded();
        return !state().s.customFontPath.isEmpty() && QFileInfo::exists(state().s.customFontPath);
    }
    return fontRegistry().families.contains(fontId);
}

inline QString importCustomFont(const QString &sourcePath)
{
    QFileInfo src(sourcePath);
    if (!src.exists() || !src.isFile()) return QString();
    const QString ext = src.suffix().toLower();
    if (ext != QLatin1String("ttf") && ext != QLatin1String("otf")) return QString();
    const QString dest = QDir(themeDataDir()).filePath(QStringLiteral("custom-ui-font.%1").arg(ext));
    QFile::remove(dest);
    if (!QFile::copy(sourcePath, dest)) return QString();
    const QString fam = registerFontFile(dest);
    if (fam.isEmpty()) {
        QFile::remove(dest);
        return QString();
    }
    FontRegistry &reg = fontRegistry();
    reg.customLoadedPath = dest;
    reg.customFamily = fam;
    return dest;
}

inline QString uiFontFamily()
{
    ensureLoaded();
    registerBundledFonts();
    FontRegistry &reg = fontRegistry();
    const Settings &s = state().s;

    if (s.fontId == QLatin1String("custom") && !s.customFontPath.isEmpty()) {
        if (reg.customLoadedPath != s.customFontPath || reg.customFamily.isEmpty()) {
            const QString fam = registerFontFile(s.customFontPath);
            if (!fam.isEmpty()) {
                reg.customLoadedPath = s.customFontPath;
                reg.customFamily = fam;
            }
        }
        if (!reg.customFamily.isEmpty()) return reg.customFamily;
    }
    if (reg.families.contains(s.fontId)) return reg.families.value(s.fontId);
    if (reg.families.contains(QStringLiteral("atkinson"))) return reg.families.value(QStringLiteral("atkinson"));
    if (reg.families.contains(QStringLiteral("montserrat"))) return reg.families.value(QStringLiteral("montserrat"));
    return qApp ? qApp->font().family() : QStringLiteral("sans-serif");
}

inline QFont uiFont(int pixelSize = 0, QFont::Weight weight = QFont::Normal)
{
    ensureLoaded();
    QFont f = qApp ? qApp->font() : QFont();
    const QString fam = uiFontFamily();
    if (!fam.isEmpty()) f.setFamily(fam);
    if (pixelSize > 0) {
        const int delta = state().s.fontSize == 0 ? -1 : (state().s.fontSize == 2 ? +1 : 0);
        f.setPixelSize(qMax(10, pixelSize + delta));
    }
    if (weight != QFont::Normal) f.setWeight(weight);
    return f;
}

inline void applyAppFont()
{
    if (!qApp) return;
    ensureLoaded();
    registerBundledFonts();
    const QString fam = uiFontFamily();
    if (fam.isEmpty()) return;
    QFont f = qApp->font();
    f.setFamily(fam);
    const qreal basePt = state().s.fontSize == 0 ? 9.5 : (state().s.fontSize == 2 ? 11.5 : 10.5);
    f.setPointSizeF(basePt);
    qApp->setFont(f);
    // propaga a troca de fonte na hora para todas as janelas abertas
    const QWidgetList tops = QApplication::topLevelWidgets();
    for (QWidget *w : tops) {
        if (!w) continue;
        QFont wf = w->font();
        wf.setFamily(fam);
        w->setFont(wf);
        w->update();
    }
}

// Base Nanquim / Sumi-ê: em cada regra cujo fundo próprio (nunca
// selection-background-color!) é da família do destaque (marcado, selecionado,
// botão principal), o fundo vira papel e o texto vira nanquim.
// Os ícones acompanham no NqThemedIconEngine (estado On em nanquim).
inline QString inkStyle(const QString &qss)
{
    static const QRegularExpression block(QStringLiteral("\\{([^{}]*)\\}"));
    // (?<![-\w]) impede casar selection-background-color em QAbstractItemView!
    static const QRegularExpression fill(QStringLiteral(
        "(?<![-\\w])(background(?:-color)?\\s*:\\s*)(#2f7568|#2a3d38|#2f4a43|#3e8e7e)(?![0-9a-fA-F])"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression textColor(QStringLiteral("(?<![-\\w])color\\s*:\\s*#[0-9a-fA-F]{6}"));

    const bool sumie = isSumieBase(state().s);
    const QString paperHex = sumie ? QStringLiteral("#ede8dc") : QStringLiteral("#f3f4f6");
    const QString inkHex   = sumie ? QStringLiteral("#151311") : QStringLiteral("#15171a");
    const QString mutedHex = sumie ? QStringLiteral("#524d45") : QStringLiteral("#4b5058");

    QString out;
    out.reserve(qss.size() + 384);
    int last = 0;
    QRegularExpressionMatchIterator it = block.globalMatch(qss);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        QString body = m.captured(1);
        if (body.contains(fill)) {
            body.replace(fill, QStringLiteral("\\1") + paperHex);
            if (body.contains(textColor)) {
                body.replace(textColor, QStringLiteral("color: ") + inkHex);
            } else {
                body += QStringLiteral(" color: ") + inkHex + QLatin1Char(';');
            }
        }
        out += qss.midRef(last, m.capturedStart(0) - last);
        out += QLatin1Char('{') + body + QLatin1Char('}');
        last = m.capturedEnd(0);
    }
    out += qss.midRef(last);
    // nomes dentro de um cartão marcado. O Qt ignora o ":checked" do pai, e pintava assim os cartões todos:
    // a marca nqOn vai em cada nome (ver cardLabels)
    if (out.contains(QLatin1String("nqCard:checked"))) {
        out += QStringLiteral(
            " QLabel[nqOn=\"true\"], QLabel#nqItem[nqOn=\"true\"] { color: %1; background: transparent; }"
            " QLabel#nqSmall[nqOn=\"true\"], QLabel#nqHint[nqOn=\"true\"] { color: %2; background: transparent; }")
            .arg(inkHex, mutedHex);
    }
    return out;
}

// Desenhinhos dos controles, na cor do tema: visto, ponto e as setas de lista e de número
// (com o campo arredondado, o Qt desenhava a seta dele num quadrado por cima da borda)
enum class Mark { Check, Dot, Down, Up };
inline QString markImage(Mark m)
{
    ensureLoaded();
    const bool arrow = m == Mark::Down || m == Mark::Up;
    const QString color = arrow ? state().pal.textMuted.name()
                                : isSumieBase(state().s) ? QStringLiteral("#151311")
                                : isInkBase(state().s) ? QStringLiteral("#15171a") : QStringLiteral("#ffffff");
    const char *names[] = {"visto", "ponto", "desce", "sobe"};
    const char *shapes[] = {
        "<path d=\"M5 11.6 9.2 15.8 17 6.9\" fill=\"none\" stroke=\"%1\" stroke-width=\"2.8\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/>",
        "<circle cx=\"11\" cy=\"11\" r=\"4.5\" fill=\"%1\"/>",
        "<path d=\"M5 8 11 14 17 8\" fill=\"none\" stroke=\"%1\" stroke-width=\"2.6\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/>",
        "<path d=\"M5 14 11 8 17 14\" fill=\"none\" stroke=\"%1\" stroke-width=\"2.6\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/>"};
    const int i = int(m);
    const QString path = QDir(themeDataDir()).filePath(QStringLiteral("%1-%2.svg").arg(QLatin1String(names[i]), color.mid(1)));
    if (!QFileInfo::exists(path)) {
        QSaveFile f(path);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"22\" height=\"22\" viewBox=\"0 0 22 22\">%1</svg>")
                    .arg(QString::fromLatin1(shapes[i]).arg(color)).toUtf8());
            f.commit();
        }
    }
    return QStringLiteral("url(\"%1\")").arg(path);
}

inline QString recolorStyle(const QString &qssIn)
{
    ensureLoaded();
    const QString qss = isInkBase(state().s) ? inkStyle(qssIn) : qssIn;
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
        // tons da paleta antiga usados só numa peça ou outra
        {"rgba(29, 28, 25,",  "__NQ_BRGBA3__", bgRgba},
        {"#292824", "__NQ_BG2__",   p.bg.name()},
        {"#2a2925", "__NQ_SURF3__", p.surface.name()},
        {"#3d3c37", "__NQ_LINE2__", p.line.name()},
        {"#6b675d", "__NQ_B4__",    p.border3.name()},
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
        // texto: neutro no tema preto, quente no grafite e no sumi-ê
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
    const QPair<const char*, Mark> marks[] = {{"nq-visto", Mark::Check}, {"nq-ponto", Mark::Dot},
                                              {"nq-desce", Mark::Down}, {"nq-sobe", Mark::Up}};
    for (const auto &m : marks) {
        if (out.contains(QLatin1String(m.first))) out.replace(QLatin1String(m.first), markImage(m.second));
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

// Estilo único para todos os QMenu do app: alvos confortáveis para toque (~40 px),
// cantos de 10 px, borda de 1 px e destaque elevado discreto (sem bloco branco).
inline QString unifiedMenuStyle()
{
    ensureLoaded();
    const Palette &p = state().pal;
    const QColor border = mixColor(p.border3, p.text, 0.22);
    return QStringLiteral(
        "QMenu { background: %1; color: %2; border: 1px solid %3; border-radius: 10px; padding: 6px; }"
        "QMenu::item { background: transparent; color: %2; padding: 10px 18px; min-height: 20px;"
        "  border-radius: 6px; font-size: 14px; font-weight: 600; }"
        "QMenu::item:selected { background: %4; color: %2; }"
        "QMenu::item:disabled { color: %5; background: transparent; }"
        "QMenu::icon { padding-left: 8px; }"
        "QMenu::separator { height: 1px; background: %6; margin: 6px 10px; }"
        "QMenu::right-arrow { width: 12px; height: 12px; padding-right: 8px; }")
        .arg(p.elevated.name(), p.text.name(), border.name(),
             p.surface2.name(), p.textFaint.name(), p.border2.name());
}

// Dicas (QToolTip) alinhadas ao estilo fosco dos painéis, sem borda branca dura.
inline QString tooltipStyle()
{
    ensureLoaded();
    const Palette &p = state().pal;
    return QStringLiteral(
        "QToolTip { background: %1; color: %2; border: 1px solid %3;"
        "  border-radius: 6px; padding: 6px 10px; font-size: 12px; }")
        .arg(p.surface.name(), p.text.name(), p.border2.name());
}

// Barra de rolagem: uma só no aplicativo inteiro, fina e sem setas (quem põe é o MessageStyler,
// em cada barra que nasce sem estilo próprio). O vão do lado de dentro afasta do conteúdo.
inline QString scrollBarStyle()
{
    ensureLoaded();
    const Palette &p = state().pal;
    return QStringLiteral(
        "QScrollBar { background: transparent; border: none; }"
        "QScrollBar:vertical { width: 14px; margin: 3px 2px 3px 6px; }"
        "QScrollBar:horizontal { height: 14px; margin: 6px 3px 2px 3px; }"
        "QScrollBar::handle { background: %1; border-radius: 3px; }"
        "QScrollBar::handle:hover, QScrollBar::handle:pressed { background: %2; }"
        "QScrollBar::handle:vertical { min-height: 32px; }"
        "QScrollBar::handle:horizontal { min-width: 32px; }"
        "QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page"
        " { background: none; border: none; width: 0; height: 0; }")
        .arg(p.textFaint.name(), p.textMuted.name());
}

} // namespace NanquimTheme

#endif
