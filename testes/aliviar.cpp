/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Teste das contas do "Aliviar página" (NanquimPageLight.h).

#include <QCoreApplication>
#include <QTemporaryDir>
#include <cstdio>
#include "NanquimPageLight.h"

using namespace NanquimPageLight;

static int falhas = 0;
static void check(bool ok, const char *o_que)
{
    std::printf("   %s  %s\n", ok ? "ok    " : "FALHOU", o_que);
    if (!ok) ++falhas;
}

template <typename C>
static PixelScan<C> ver(std::initializer_list<int> v)
{
    QVector<C> d;
    for (int x : v) d << C(x);
    PixelScan<C> s;
    s.add(reinterpret_cast<const quint8 *>(d.constData()), d.size() / 4);
    return s;
}

static Signature retrato(const QSize &t, int cor, int alfa, int px = -1, int py = -1, int outra = 0)
{
    Signature s(t);
    QVector<quint8> linha(t.width() * 4);
    for (int y = 0; y < t.height(); ++y) {
        for (int x = 0; x < t.width(); ++x) {
            const int c = (x == px && y == py) ? outra : cor;
            linha[x * 4] = linha[x * 4 + 1] = linha[x * 4 + 2] = quint8(c);
            linha[x * 4 + 3] = quint8(alfa);
        }
        // em dois pedaços, como o iterador do Krita entrega (um por bloco)
        const int m = t.width() / 2;
        s.add<quint8>(linha.constData(), m, 0, y);
        s.add<quint8>(linha.constData() + m * 4, t.width() - m, m, y);
    }
    return s;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    const QRect folha(0, 0, 1000, 500);
    check(alignedPage(folha) == QRect(0, 0, 1024, 512), "a folha é medida em blocos inteiros");
    check(alignedPage(QRect(0, 0, 128, 64)) == QRect(0, 0, 128, 64), "folha que já fecha na grade não cresce");
    check(alignedPage(folha, QPoint(10, -10)) == QRect(-54, -10, 1088, 512), "camada deslocada usa a grade dela");
    {
        const Area a = measure({QRect(-640, 0, 1280, 512), QRect(2048, 0, 64, 64)}, folha);
        check(a.inside == 640 * 512 && a.outside == 640 * 512 + 64 * 64, "separa o que está dentro e fora da folha");
        const Area b = measure({QRect(960, 448, 64, 64)}, folha);
        check(b.inside == 64 * 64 && b.outside == 0, "bloco cortado pela borda não conta como economia");
    }

    check(ver<quint8>({10, 10, 10, 255, 200, 202, 203, 255}).isGray(), "ruído de até 3 níveis ainda é cinza");
    check(!ver<quint8>({10, 10, 10, 255, 200, 200, 204, 255}).isGray(), "4 níveis de diferença já é cor");
    check(ver<quint8>({0, 90, 255, 3, 50, 50, 50, 255}).isGray(), "cor em pixel quase invisível não conta");
    check(!ver<quint8>({0, 90, 255, 40}).isGray(), "cor suave, mas visível, conta");
    check(ver<quint16>({30000, 30400, 30700, 65535}).isGray() && !ver<quint16>({30000, 31200, 30000, 65535}).isGray(), "16 bits usa a mesma régua");

    {
        const QSize t(100, 70);
        const Signature a = retrato(t, 120, 255);
        check(a.difference(retrato(t, 120, 255)).worst == 0.0, "imagens iguais dão diferença zero");
        check(qAbs(a.difference(retrato(t, 121, 255)).worst - 1.0) < 1e-9, "um nível em tudo dá diferença 1");
        check(a.difference(retrato(t, 120, 255, 99, 69, 0)).worst > 1.0, "um pixel diferente no canto aparece");
        check(retrato(t, 10, 0).difference(retrato(t, 240, 0)).worst == 0.0, "cor de pixel transparente não conta");
        check(a.difference(Signature(QSize(90, 70))).worst < 0.0 && Signature().difference(a).worst < 0.0, "tamanhos diferentes não são comparados");
        {
            const QVector<quint16> px(100 * 4, quint16(120 * 257));
            Signature d16(QSize(100, 1)), d8(QSize(100, 1));
            const QVector<quint8> p8(100 * 4, quint8(120));
            d16.add<quint16>(reinterpret_cast<const quint8 *>(px.constData()), 100, 0, 0);
            d8.add<quint8>(p8.constData(), 100, 0, 0);
            check(d16.difference(d8).worst == 0.0, "16 bits é comparado na mesma escala");
        }
        const qint64 tudo = qint64(t.width()) * t.height();
        const auto igual = a.difference(retrato(t, 120, 255, 30, 30, 0));
        check(looksFlattened(true, tudo, t, igual), "cópia achatada: escondida, opaca e igual à imagem final");
        check(!looksFlattened(false, tudo, t, igual) && !looksFlattened(true, tudo / 2, t, igual), "camada visível ou com buracos não é cópia");
        check(!looksFlattened(true, tudo, t, a.difference(retrato(t, 255, 255))), "papel branco escondido não é cópia");
        check(!looksFlattened(true, tudo, t, Signature::Difference()), "sem comparação, não se oferece para tirar");
    }
    {
        QTemporaryDir dir;
        const QString arq = dir.filePath(QStringLiteral("pagina 12.kra"));
        QFile f(arq); f.open(QIODevice::WriteOnly); f.write("x"); f.close();
        const QString b1 = backupPathFor(arq);
        QDir().mkpath(QFileInfo(b1).absolutePath());
        check(QFile::copy(arq, b1) && b1.endsWith(QStringLiteral("Antes de aliviar/pagina 12.kra")), "cópia vai para a pasta ao lado");
        check(backupPathFor(arq).endsWith(QStringLiteral("pagina 12 (2).kra")), "cópia nova nunca apaga a anterior");
        check(backupPathFor(QStringLiteral("/fora/pagina.kra"), dir.path()) == dir.filePath(QStringLiteral("Antes de aliviar/pagina.kra")), "sem permissão ao lado, a cópia vai para a pasta do aplicativo");
    }
    check(megabytes(qint64(1610612736)) == QStringLiteral("1,50 GB") && megabytes(5 * 1024 * 1024) == QStringLiteral("5,0 MB"), "tamanhos escritos em português");

    std::printf("%s\n", falhas ? "FALHAS" : "OK");
    return falhas ? 1 : 0;
}
