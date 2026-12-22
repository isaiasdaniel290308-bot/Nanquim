/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Teste da miniatura gravada em PSD e TIFF (NanquimFileThumb.h).

#include <QBuffer>
#include <QCoreApplication>
#include <QTemporaryDir>
#include <cstdio>
#include "NanquimFileThumb.h"

static int falhas = 0;
static void check(bool ok, const char *o_que)
{
    std::printf("   %s  %s\n", ok ? "ok    " : "FALHOU", o_que);
    if (!ok) ++falhas;
}

static QByteArray n(quint32 v, int bytes, bool big = true)
{
    QByteArray b(bytes, 0);
    for (int i = 0; i < bytes; ++i) b[big ? bytes - 1 - i : i] = char(v >> (8 * i));
    return b;
}
static QByteArray recurso(int id, const QByteArray &dados, const QByteArray &nome = QByteArray())
{
    QByteArray r = "8BIM" + n(id, 2) + char(nome.size()) + nome;
    if ((nome.size() + 1) % 2) r += '\0';
    r += n(dados.size(), 4) + dados;
    if (dados.size() % 2) r += '\0';
    return r;
}
static QString gravar(const QTemporaryDir &d, const char *nome, const QByteArray &b, qint64 crescer = 0)
{
    const QString p = d.filePath(QString::fromLatin1(nome));
    QFile f(p);
    f.open(QIODevice::WriteOnly);
    f.write(b);
    if (crescer) f.resize(crescer);
    return p;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc > 1) {   // arquivo de verdade, para conferir à mão
        const QImage i = NanquimFileThumb::embedded(QString::fromLocal8Bit(argv[1]));
        std::printf("%d x %d\n", i.width(), i.height());
        return 0;
    }
    QTemporaryDir d;
    QImage foto(160, 113, QImage::Format_RGB32);
    foto.fill(qRgb(200, 30, 30));
    QByteArray jpeg;
    QBuffer buf(&jpeg);
    buf.open(QIODevice::WriteOnly);
    foto.save(&buf, "JPG", 95);
    const QByteArray mini(QByteArray(28, 0) + jpeg);
    const QByteArray recursos = recurso(1005, QByteArray(16, 1)) + recurso(1060, "xml", "abc") + recurso(1036, mini) + recurso(1010, "z");
    auto certa = [](const QImage &i) { return i.size() == QSize(160, 113) && qAbs(qRed(i.pixel(80, 50)) - 200) < 8; };

    const QByteArray psd = "8BPS" + n(1, 2) + QByteArray(20, 0) + n(4, 4) + "cor!" + n(recursos.size(), 4) + recursos;
    check(certa(NanquimFileThumb::embedded(gravar(d, "a.psd", psd + QByteArray(500, 7)))), "PSD: lê a miniatura gravada");
    check(certa(NanquimFileThumb::embedded(gravar(d, "grande.psd", psd, qint64(3) << 30))), "PSD de 3 GB: lê igual, sem abrir o arquivo");

    for (bool big : {false, true}) {
        // recursos no começo e a tabela no fim, como o Photoshop grava
        const QByteArray corpo = recursos + QByteArray(1000, 9);
        const int ifd = 8 + corpo.size();
        QByteArray t = (big ? QByteArray("MM\0*", 4) : QByteArray("II*\0", 4)) + n(ifd, 4, big) + corpo;
        t += n(2, 2, big);
        t += n(256, 2, big) + n(4, 2, big) + n(1, 4, big) + n(6071, 4, big);
        t += n(34377, 2, big) + n(1, 2, big) + n(recursos.size(), 4, big) + n(8, 4, big);
        t += n(0, 4, big);
        check(certa(NanquimFileThumb::embedded(gravar(d, "a.tif", t))), big ? "TIFF de Mac (MM): lê a miniatura" : "TIFF de PC (II): lê a miniatura");
        check(NanquimFileThumb::embedded(gravar(d, "b.tif", t.left(ifd + 20))).isNull(), "TIFF cortado no meio: sem miniatura e sem travar");
    }
    check(NanquimFileThumb::embedded(gravar(d, "c.psd", psd.left(60))).isNull(), "PSD cortado: sem miniatura e sem travar");
    QByteArray mentira = psd;
    mentira.replace(psd.indexOf("8BIM") + 8, 4, n(0xffffffff, 4));
    check(NanquimFileThumb::embedded(gravar(d, "d.psd", mentira)).isNull(), "tamanho absurdo dentro do arquivo não é seguido");
    check(NanquimFileThumb::embedded(gravar(d, "e.txt", "oi")).isNull() && NanquimFileThumb::embedded(QStringLiteral("/nada")).isNull(), "outros arquivos: sem miniatura");
    check(NanquimFileThumb::mayLoadWhole(5 << 20) && !NanquimFileThumb::mayLoadWhole(qint64(1400) << 20), "só arquivo pequeno pode ser aberto para o ícone");
    std::printf("%s\n", falhas ? "FALHAS" : "OK");
    return falhas ? 1 : 0;
}
