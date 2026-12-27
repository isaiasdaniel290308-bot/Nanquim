/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Teste do nome da placa de vídeo (NanquimVideoInfo.h), com relatórios de aparelhos de verdade.

#include <cstdio>
#include "NanquimVideoInfo.h"

using namespace NanquimVideoInfo;

static int falhas = 0;
static void check(bool ok, const char *o_que)
{
    std::printf("   %s  %s\n", ok ? "ok    " : "FALHOU", o_que);
    if (!ok) ++falhas;
}

int main()
{
    const QString pc = QStringLiteral(
        "OpenGL Info\n \n  Qt Platform Name:  \"windows\" \n  Vendor:  \"Google Inc. (NVIDIA)\" \n"
        "  Renderer:  \"ANGLE (NVIDIA, NVIDIA GeForce GTX 1650 Direct3D11 vs_5_0 ps_5_0, D3D11-32.0.16.1714)\" \n"
        "  Driver version:  \"OpenGL ES 3.0.0 (ANGLE 2.1.0 git hash: f2280c0c5f93+krita_qt5)\" \n");
    const QString d3d = rendererLine(pc);
    check(cardName(d3d) == QLatin1String("NVIDIA GeForce GTX 1650"), "placa pelo Direct3D");
    check(isDirect3D(d3d) && !isSoftware(d3d), "caminho Direct3D reconhecido");

    const QString gl = rendererLine(QStringLiteral("  Vendor:  \"NVIDIA Corporation\" \n  Renderer:  \"NVIDIA GeForce GTX 1650/PCIe/SSE2\" \n"));
    check(cardName(gl) == QLatin1String("NVIDIA GeForce GTX 1650"), "placa pelo OpenGL");
    check(!isDirect3D(gl), "caminho OpenGL reconhecido");

    const QString warp = QStringLiteral("ANGLE (Microsoft, Microsoft Basic Render Driver Direct3D11 vs_5_0 ps_5_0, D3D11-10.0.26100.10248)");
    check(isSoftware(warp) && cardName(warp) == QLatin1String("Microsoft Basic Render Driver"), "sem placa: desenho por programa");

    const QString intel = QStringLiteral("ANGLE (Intel, Intel(R) UHD Graphics 630 Direct3D11 vs_5_0 ps_5_0, D3D11)");
    check(cardName(intel) == QLatin1String("Intel(R) UHD Graphics 630"), "nome com parênteses");
    check(cardName(QStringLiteral("Mali-G68")) == QLatin1String("Mali-G68"), "placa do tablet");
    check(rendererLine(QString()).isEmpty() && cardName(QString()).isEmpty(), "relatório vazio");
    return falhas ? 1 : 0;
}
