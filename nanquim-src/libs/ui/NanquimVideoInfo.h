/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef NANQUIM_VIDEO_INFO_H
#define NANQUIM_VIDEO_INFO_H

// Nome da placa de vídeo e do caminho em uso, tirados do relatório do Krita. Só depende do Qt.

#include <QRegularExpression>
#include <QString>

namespace NanquimVideoInfo
{

/// O texto da linha "Renderer:" do relatório de OpenGL do Krita (vazio se não houver).
inline QString rendererLine(const QString &report)
{
    static const QRegularExpression re(QStringLiteral("\\bRenderer:\\s*\"([^\"]*)\""));
    return re.match(report).captured(1).trimmed();
}

/// Só o nome da placa: "NVIDIA GeForce GTX 1650", "Mali-G68"...
inline QString cardName(const QString &renderer)
{
    QString name = renderer;
    if (name.startsWith(QLatin1String("ANGLE ("))) {
        // ANGLE (fabricante, placa Direct3D11 vs_5_0 ps_5_0, driver)
        name = name.mid(7);
        if (name.endsWith(QLatin1Char(')'))) name.chop(1);
        const int comma = name.indexOf(QLatin1String(", "));
        if (comma >= 0) name = name.mid(comma + 2);
        const int d3d = name.indexOf(QLatin1String(" Direct3D"));
        if (d3d >= 0) name = name.left(d3d);
    }
    const int slash = name.indexOf(QLatin1String("/PCIe"));   // "…GTX 1650/PCIe/SSE2"
    if (slash >= 0) name = name.left(slash);
    return name.trimmed();
}

/// A página é desenhada pelo Direct3D (ANGLE) ou direto pelo OpenGL da placa?
inline bool isDirect3D(const QString &renderer)
{
    return renderer.startsWith(QLatin1String("ANGLE ("));
}

/// O Windows entrega este "desenhista" por programa quando não acha uma placa de verdade.
inline bool isSoftware(const QString &renderer)
{
    return renderer.contains(QLatin1String("Basic Render Driver")) || renderer.contains(QLatin1String("llvmpipe"))
        || renderer.contains(QLatin1String("GDI Generic"));
}

}

#endif // NANQUIM_VIDEO_INFO_H
