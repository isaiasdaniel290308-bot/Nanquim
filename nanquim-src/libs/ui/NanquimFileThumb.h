/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_FILE_THUMB_H
#define NANQUIM_FILE_THUMB_H

#include <QByteArray>
#include <QFile>
#include <QImage>
#include <QString>
#include <QtEndian>

/**
 * Miniatura que o Photoshop já grava dentro do PSD, PSB e TIFF (um JPEG de até 256 px).
 *
 * O Krita abre o arquivo inteiro, com todas as camadas, só para desenhar o ícone nos
 * Recentes. Num TIFF de 1,4 GB isso levava 10 minutos e 5 GB de RAM a cada abertura do
 * aplicativo, e o fechamento esperava terminar. Aqui são lidos alguns KB.
 * Só depende do Qt, para ter teste (testes/miniatura.cpp).
 */
namespace NanquimFileThumb
{

// acima disto, sem miniatura gravada, o arquivo fica com o ícone comum em vez de ser aberto
constexpr qint64 MAX_FULL_LOAD = qint64(64) * 1024 * 1024;

namespace detail
{

inline quint32 num(const uchar *p, int bytes, bool big)
{
    if (bytes == 2) return big ? qFromBigEndian<quint16>(p) : qFromLittleEndian<quint16>(p);
    return big ? qFromBigEndian<quint32>(p) : qFromLittleEndian<quint32>(p);
}

inline bool readAt(QFile &f, qint64 pos, qint64 size, QByteArray &out)
{
    if (pos < 0 || size <= 0 || pos + size > f.size() || !f.seek(pos)) return false;
    out = f.read(size);
    return out.size() == size;
}

// Percorre os recursos "8BIM" do Photoshop entre from e to, e lê só o da miniatura.
inline QImage fromResources(QFile &f, qint64 from, qint64 to)
{
    qint64 pos = from;
    QByteArray h;
    while (pos + 12 <= to) {
        if (!readAt(f, pos, 7, h) || !h.startsWith("8BIM")) return QImage();
        const quint32 id = num(reinterpret_cast<const uchar *>(h.constData()) + 4, 2, true);
        const int nameLen = uchar(h.at(6));
        pos += 6 + ((nameLen + 2) & ~1);   // nome com 1 byte de tamanho, fechado em par
        if (!readAt(f, pos, 4, h)) return QImage();
        const qint64 size = num(reinterpret_cast<const uchar *>(h.constData()), 4, true);
        pos += 4;
        if (pos + size > to) return QImage();
        if (id == 1036 && size > 28 && size < 4 * 1024 * 1024) {
            QByteArray jpeg;
            if (!readAt(f, pos + 28, size - 28, jpeg)) return QImage();
            return QImage::fromData(jpeg, "JPG");
        }
        pos += (size + 1) & ~qint64(1);
    }
    return QImage();
}

inline QImage fromPsd(QFile &f)
{
    QByteArray n;
    // cabeçalho de 26 bytes, depois a seção de cores e a de recursos
    if (!readAt(f, 26, 4, n)) return QImage();
    const qint64 res = 30 + qint64(num(reinterpret_cast<const uchar *>(n.constData()), 4, true));
    if (!readAt(f, res, 4, n)) return QImage();
    const qint64 size = num(reinterpret_cast<const uchar *>(n.constData()), 4, true);
    return fromResources(f, res + 4, qMin(res + 4 + size, f.size()));
}

inline QImage fromTiff(QFile &f, bool big)
{
    QByteArray b;
    if (!readAt(f, 4, 4, b)) return QImage();
    const qint64 ifd = num(reinterpret_cast<const uchar *>(b.constData()), 4, big);
    if (!readAt(f, ifd, 2, b)) return QImage();
    const int count = num(reinterpret_cast<const uchar *>(b.constData()), 2, big);
    if (count <= 0 || !readAt(f, ifd + 2, qint64(count) * 12, b)) return QImage();
    for (int i = 0; i < count; ++i) {
        const uchar *e = reinterpret_cast<const uchar *>(b.constData()) + i * 12;
        if (num(e, 2, big) != 34377) continue;   // recursos do Photoshop
        const qint64 size = num(e + 4, 4, big);
        const qint64 pos = num(e + 8, 4, big);
        return fromResources(f, pos, qMin(pos + size, f.size()));
    }
    return QImage();
}

}

inline QImage embedded(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QImage();
    const QByteArray magic = f.read(4);
    if (magic == "8BPS") return detail::fromPsd(f);
    if (magic == QByteArray("II*\0", 4)) return detail::fromTiff(f, false);
    if (magic == QByteArray("MM\0*", 4)) return detail::fromTiff(f, true);
    return QImage();
}

// o Krita só pode abrir o arquivo inteiro para fazer o ícone se ele for pequeno
inline bool mayLoadWhole(qint64 fileSize)
{
    return fileSize <= MAX_FULL_LOAD;
}

}

#endif
