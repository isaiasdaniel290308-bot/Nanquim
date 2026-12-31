/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Prévia da Cena 3D: leve na hora enquanto algo muda, completa logo depois em outra thread.
// Confere que a completa é igual à desenhada direto, que a tela não espera por ela e que fechar o
// painel no meio não derruba nada. Sai com 1 se algo falhar.

#include <QApplication>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <cstdio>
#include "NanquimScene3d.h"

using namespace NanquimScene3d;

static int falhas = 0;
static void check(bool ok, const char *o_que)
{
    std::printf("   %s  %s\n", ok ? "ok    " : "FALHOU", o_que);
    if (!ok) ++falhas;
}

struct Visor : Scene3dViewport {
    using Scene3dViewport::previewRect;
    using Scene3dViewport::previewOptions;
};

static QImage tela(Visor &v) // só a cena, sem a etiqueta do canto
{
    return v.grab(v.previewRect().adjusted(0, 0, 0, -60)).toImage().convertToFormat(QImage::Format_RGB32);
}

static QImage direta(const Visor &v)
{
    const QSize sz = v.previewRect().size();
    QImage img(sz, QImage::Format_RGB32);
    SceneGeometryCache geo;
    geo.ensureBuilt(v.objects);
    RenderOptions ro = v.previewOptions();
    ro.geomCache = &geo;
    QPainter g(&img);
    g.setFont(v.font());
    paintScene(g, QRectF(QPointF(), QSizeF(sz)), v.camera, v.objects, ro);
    g.end();
    if (v.look != LookColor) toGray(img); // o visor abre em cinza
    return img.copy(QRect(QPoint(), sz).adjusted(0, 0, 0, -60));
}

static bool espera(Visor &v, const QImage &alvo, int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        if (tela(v) == alvo) return true;
    }
    return false;
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication app(argc, argv);
    Visor *v = new Visor;
    v->showGizmo = false;
    v->resize(1100, 760);
    loadPreset(12, v->objects, v->camera); // Esquina NY: uma das mais cheias
    v->selectedIndex = -1;
    v->show();

    const QImage certa = direta(*v);
    tela(*v);
    check(tela(*v) != certa, "a primeira imagem sai na versao leve");
    check(espera(*v, certa, 8000), "parado, chega na versao completa, igual a desenhada direto");

    QElapsedTimer t;
    t.start();
    for (int i = 0; i < 20; ++i) tela(*v);
    const double parado = t.nsecsElapsed() / 2e7;
    t.start();
    direta(*v);
    const double completa = t.nsecsElapsed() / 1e6;
    std::printf("   completa %.0f ms | repetir a tela parada %.1f ms\n", completa, parado);
    check(parado < completa * 0.3, "repetir a tela sem mudanca nao redesenha a cena");

    double pior = 0.0, soma = 0.0;
    for (int i = 0; i < 40; ++i) { // controle deslizante do sol e giro da camera
        v->sunAzimuthDeg += 2.0;
        v->camera.yawDeg += 1.5;
        t.start();
        tela(*v);
        QApplication::processEvents();
        const double ms = t.nsecsElapsed() / 1e6;
        soma += ms;
        pior = qMax(pior, ms);
    }
    std::printf("   mudando sem parar: media %.1f ms, pior %.1f ms por quadro\n", soma / 40, pior);
    check(soma / 40 < completa * 0.5, "enquanto muda, a tela nao espera pela versao completa");
    check(espera(*v, direta(*v), 8000), "depois de mudar varias vezes, para na versao certa");

    v->objects[0].x += 3.0; // mexer em um bloco tambem conta como mudanca
    check(espera(*v, direta(*v), 8000), "bloco movido aparece na versao completa");

    for (double x : {1.0, -1.0, 1.0}) { // vai, volta e vai de novo antes de a contagem acabar
        v->objects[0].x += x;
        tela(*v);
    }
    check(espera(*v, direta(*v), 8000), "ir e voltar depressa tambem termina na completa");

    v->camera.yawDeg += 40.0;
    tela(*v);
    t.start();
    while (t.elapsed() < 160) QApplication::processEvents(QEventLoop::AllEvents, 10); // a completa ja comecou
    delete v;
    t.start();
    while (t.elapsed() < 400) QApplication::processEvents(QEventLoop::AllEvents, 10);
    check(true, "fechar o painel com a completa no meio nao derruba o app");
    return falhas ? 1 : 0;
}
