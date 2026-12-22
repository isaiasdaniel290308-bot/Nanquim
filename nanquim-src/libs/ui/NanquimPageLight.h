/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_PAGE_LIGHT_H
#define NANQUIM_PAGE_LIGHT_H

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QRect>
#include <QSize>
#include <QString>
#include <QVector>
#include <QtGlobal>
#include <algorithm>

/**
 * Contas do "Aliviar página". Só depende do Qt, para ter teste (testes/aliviar.cpp).
 * A parte que conversa com o Krita está em NanquimPageLightSheet.inc.h.
 */
namespace NanquimPageLight
{

constexpr int TILE = 64;   // o Krita guarda cada camada em blocos de 64 x 64 px

// Quanto de uma lista de retângulos fica dentro e fora da folha, em pixels.
// A folha é arredondada para fora até a grade de blocos: um bloco cortado ao
// meio pela borda continua ocupando memória depois do corte.
struct Area {
    qint64 inside = 0;
    qint64 outside = 0;
};

inline QRect alignedPage(const QRect &page, const QPoint &offset = QPoint())
{
    auto down = [](int v) { return v >= 0 ? v / TILE * TILE : -((-v + TILE - 1) / TILE) * TILE; };
    const int l = down(page.left() - offset.x()) + offset.x();
    const int t = down(page.top() - offset.y()) + offset.y();
    const int r = down(page.right() - offset.x()) + TILE + offset.x();
    const int b = down(page.bottom() - offset.y()) + TILE + offset.y();
    return QRect(l, t, r - l, b - t);
}

inline Area measure(const QVector<QRect> &rects, const QRect &page, const QPoint &offset = QPoint())
{
    Area a;
    const QRect p = alignedPage(page, offset);
    for (const QRect &r : rects) {
        const QRect in = r & p;
        const qint64 total = qint64(r.width()) * r.height();
        const qint64 i = in.isEmpty() ? 0 : qint64(in.width()) * in.height();
        a.inside += i;
        a.outside += total - i;
    }
    return a;
}

// Olha os pixels de uma camada RGBA e diz se ela já é cinza e se cobre a folha toda.
// Channel: quint8 ou quint16, na ordem do Krita (azul, verde, vermelho, alfa).
template <typename Channel>
class PixelScan
{
public:
    void add(const quint8 *raw, int count)
    {
        const Channel *p = reinterpret_cast<const Channel *>(raw);
        for (int i = 0; i < count; ++i, p += 4) {
            const int a = p[3];
            if (a >= MostlyOpaque) ++m_opaque;
            // pixels quase transparentes trazem restos de cor que ninguém vê
            if (a < BarelyVisible) continue;
            const int hi = std::max({int(p[0]), int(p[1]), int(p[2])});
            const int lo = std::min({int(p[0]), int(p[1]), int(p[2])});
            if (hi - lo > m_spread) m_spread = hi - lo;
        }
    }
    // até 3 níveis em 255: ruído de conversão, não cor
    bool isGray() const { return m_spread <= 3 * Unit; }
    double spread() const { return m_spread / double(Unit); }
    qint64 opaque() const { return m_opaque; }

private:
    static constexpr int Unit = sizeof(Channel) == 1 ? 1 : 257;
    static constexpr int MostlyOpaque = 250 * Unit;
    static constexpr int BarelyVisible = 8 * Unit;
    int m_spread = 0;
    qint64 m_opaque = 0;
};

// Retrato leve da imagem final: soma dos canais em blocos de 16 x 16 px. Serve para
// comparar antes e depois sem guardar uma segunda cópia da página na memória.
class Signature
{
public:
    static constexpr int BLOCK = 16;

    Signature() = default;
    explicit Signature(const QSize &page)
        : m_size(page)
        , m_cols((page.width() + BLOCK - 1) / BLOCK)
        , m_rows((page.height() + BLOCK - 1) / BLOCK)
        , m_sum(m_cols * m_rows * 4, 0)
    {
    }
    bool isValid() const { return !m_sum.isEmpty(); }

    // count pixels seguidos de 4 canais (quint8 ou quint16), a partir de (x, y)
    template <typename Channel>
    void add(const quint8 *raw, int count, int x, int y)
    {
        if (y < 0 || y >= m_size.height()) return;
        const Channel *p = reinterpret_cast<const Channel *>(raw);
        constexpr int down = sizeof(Channel) == 1 ? 0 : 8;
        quint32 *row = m_sum.data() + (y / BLOCK) * m_cols * 4;
        for (int i = 0; i < count; ++i, ++x, p += 4) {
            if (x < 0 || x >= m_size.width()) continue;
            quint32 *b = row + (x / BLOCK) * 4;
            // cor vezes alfa: a cor de um pixel transparente não conta
            const int a = p[3] >> down;
            b[0] += (p[0] >> down) * a / 255;
            b[1] += (p[1] >> down) * a / 255;
            b[2] += (p[2] >> down) * a / 255;
            b[3] += a;
        }
    }

    // diferença entre duas imagens, em níveis de 0 a 255: a do pior bloco e a média de todos.
    // Valores negativos: não dá para comparar.
    struct Difference {
        double worst = -1.0;
        double average = -1.0;
    };
    Difference difference(const Signature &o) const
    {
        Difference out;
        if (!isValid() || m_size != o.m_size) return out;
        double worst = 0.0, sum = 0.0;
        for (int r = 0; r < m_rows; ++r) {
            const int h = std::min(BLOCK, m_size.height() - r * BLOCK);
            for (int c = 0; c < m_cols; ++c) {
                const int w = std::min(BLOCK, m_size.width() - c * BLOCK);
                for (int k = 0; k < 4; ++k) {
                    const int i = (r * m_cols + c) * 4 + k;
                    const double d = std::abs(double(m_sum[i]) - double(o.m_sum[i])) / (w * h);
                    if (d > worst) worst = d;
                    sum += d;
                }
            }
        }
        out.worst = worst;
        out.average = sum / m_sum.size();
        return out;
    }

private:
    QSize m_size;
    int m_cols = 0;
    int m_rows = 0;
    QVector<quint32> m_sum;
};

// Cópia achatada: escondida, opaca na folha inteira e parecida com a imagem final. As três
// juntas, para não confundir com um fundo de papel ou uma versão alternativa escondida.
inline bool looksFlattened(bool hidden, qint64 opaquePixels, const QSize &page, const Signature::Difference &fromFinal)
{
    const qint64 total = qint64(page.width()) * page.height();
    return hidden && total > 0 && opaquePixels >= total * 97 / 100
        && fromFinal.average >= 0.0 && fromFinal.average <= 6.0;
}

// Nome livre para a cópia de segurança: numa pasta ao lado do arquivo, ou dentro de base.
inline QString backupPathFor(const QString &file, const QString &base = QString())
{
    const QFileInfo fi(file);
    const QDir dir((base.isEmpty() ? fi.absoluteDir() : QDir(base)).filePath(QStringLiteral("Antes de aliviar")));
    QString name = dir.filePath(fi.fileName());
    for (int n = 2; QFile::exists(name); ++n) {
        name = dir.filePath(QStringLiteral("%1 (%2).%3").arg(fi.completeBaseName()).arg(n).arg(fi.suffix()));
    }
    return name;
}

inline QString megabytes(qint64 bytes)
{
    const double mb = qMax<qint64>(0, bytes) / (1024.0 * 1024.0);
    if (mb >= 1024.0) return QStringLiteral("%1 GB").arg(QString::number(mb / 1024.0, 'f', 2).replace(QLatin1Char('.'), QLatin1Char(',')));
    if (mb >= 10.0) return QStringLiteral("%1 MB").arg(qRound(mb));
    return QStringLiteral("%1 MB").arg(QString::number(mb, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')));
}

}

#endif
