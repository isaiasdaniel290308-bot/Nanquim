/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Teste do painel de Texto (NanquimTextPanel.h): números, busca de fontes, estilos salvos e
// o que cada botão muda no texto.

#include <QApplication>
#include <QScrollBar>
#include <QTest>
#include <cstdio>
#include "NanquimTextPanel.h"

using namespace NanquimText;

static int falhas = 0;
static void check(bool ok, const char *o_que)
{
    std::printf("   %s  %s\n", ok ? "ok    " : "FALHOU", o_que);
    if (!ok) ++falhas;
}

static double num(const char *t)
{
    double v = -999;
    return parseNumber(QString::fromUtf8(t), &v) ? v : -999;
}

static void arrastar(QWidget *w, int dx, int y = 26)
{
    QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, QPoint(60, y));
    auto mover = [&](int x) {
        QMouseEvent m(QEvent::MouseMove, QPoint(x, y), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(w, &m);
    };
    const int dir = dx > 0 ? 1 : -1;
    mover(60 + dir * 7);                 // passa da folga
    for (int i = 1; i <= qAbs(dx); ++i) mover(60 + dir * 7 + dir * i);
    QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, QPoint(60 + dir * 7 + dx, y));
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    check(num("9,5") == 9.5 && num("9.5 pt") == 9.5 && num(" 12 PT") == 12, "aceita vírgula, ponto e \"pt\"");
    check(num("9+2") == 11 && num("20/2") == 10 && num("-3") == -3 && num("10-2,5") == 7.5, "faz contas simples no campo");
    check(num("") == -999 && num("abc") == -999 && num("4/0") == -999, "texto que não é número é recusado");
    check(formatNumber(9.5) == QStringLiteral("9,5") && formatNumber(12) == QStringLiteral("12") && formatNumber(100) == QStringLiteral("100") && formatNumber(-0.001) == QStringLiteral("0"),
          "números escritos em português, sem zeros sobrando");

    check(matches(QStringLiteral("Comic Neue"), QStringLiteral("neue com")) && matches(QStringLiteral("Ação Sans"), QStringLiteral("acao"))
              && matches(QStringLiteral("CC-Wild Words"), QStringLiteral("wild")) && !matches(QStringLiteral("Anton"), QStringLiteral("bang")),
          "busca por pedaços, sem ligar para acento nem ordem");
    {
        FontModel m;
        m.setFonts({{QStringLiteral("Bangers"), QStringLiteral("Bangers")}, {QStringLiteral("Anton"), QStringLiteral("Anton")}, {QStringLiteral("Comic Neue"), QStringLiteral("Comic Neue")}});
        check(m.rowCount() == 3 && m.index(0).data().toString() == QStringLiteral("Anton"), "lista em ordem alfabética");
        m.toggleFavorite(QStringLiteral("Bangers"));
        m.setFilter(FontModel::Favorites);
        check(m.rowCount() == 1 && m.index(0).data().toString() == QStringLiteral("Bangers"), "favoritas");
        m.used(QStringLiteral("Anton"));
        m.used(QStringLiteral("Comic Neue"));
        m.used(QStringLiteral("Anton"));
        m.setFilter(FontModel::Recent);
        check(m.rowCount() == 2 && m.index(0).data().toString() == QStringLiteral("Anton"), "recentes: a última usada primeiro, sem repetir");
    }
    {
        TextStyle s;
        s.family = QStringLiteral("Bangers"); s.weight = 700; s.slant = 1; s.size = 9.25; s.leadingAuto = false; s.leading = 10.5;
        s.tracking = -20; s.caps = true; s.align = AlignCenter;
        check(toJson(fromJson(toJson(s))) == toJson(s), "estilo salvo volta igual");
        const TextStyle estranho = fromJson(QJsonObject{{QStringLiteral("tamanho"), -5}, {QStringLiteral("alinhamento"), 99}});
        check(estranho.size > 0 && estranho.align == 3 && estranho.leadingAuto, "arquivo estragado não gera valor impossível");
    }

    TextPanel p;
    TextStyle ultimo;
    QSet<int> campos;
    int avisos = 0;
    p.onEdit = [&](const TextStyle &s, const QSet<int> &f) { ultimo = s; campos = f; ++avisos; };
    PanelState st;
    st.scope = WholeText;
    st.style.family = QStringLiteral("DejaVu Sans");
    st.style.size = 9;
    st.faces = {{QStringLiteral("Book"), 400, 100, 0}, {QStringLiteral("Bold"), 700, 100, 0}, {QStringLiteral("Condensed Bold"), 700, 75, 0}};
    p.setState(st);
    p.show();
    check(avisos == 0, "mostrar um texto não muda o texto");
    check(p.leading->shownText() == QStringLiteral("Auto") && p.size->shownText() == QStringLiteral("9 pt") && p.faceButton->text() == QStringLiteral("Book"), "mostra os valores do texto");

    p.lookButtons[Weight]->click();
    check(ultimo.weight == 700 && campos == QSet<int>{Weight} && p.faceButton->text() == QStringLiteral("Bold"), "Negrito muda só o peso");
    p.lookButtons[Weight]->click();
    check(ultimo.weight == 400, "Negrito de novo volta ao normal");
    p.lookButtons[Caps]->click();
    p.lookButtons[SmallCaps]->click();
    check(!ultimo.caps && ultimo.smallCaps && !p.lookButtons[Caps]->isChecked(), "versaletes desliga maiúsculas");
    p.alignButtons[AlignCenter]->click();
    check(ultimo.align == AlignCenter && campos == QSet<int>{Align} && p.alignButtons[1]->isChecked() && !p.alignButtons[0]->isChecked(), "alinhamento é um só");
    p.chooseFace(st.faces[2]);
    check(ultimo.weight == 700 && ultimo.stretch == 75 && campos.size() == 3 && p.faceButton->text() == QStringLiteral("Condensed Bold"), "estilo da fonte: peso e largura juntos");

    avisos = 0;
    arrastar(p.size, 40);
    QTest::qWait(60);
    check(qFuzzyCompare(ultimo.size, 14.0) && campos == QSet<int>{Size}, "arrastar 40 px no tamanho soma 5 pt");
    check(avisos >= 1 && avisos < 12, "arrastar não manda uma mudança por pixel");
    arrastar(p.leading, 8);
    QTest::qWait(60);
    check(!ultimo.leadingAuto && campos == QSet<int>{Leading}, "arrastar a entrelinha sai do Auto");
    {
        QTest::mouseClick(p.leading, Qt::LeftButton, Qt::NoModifier, QPoint(60, 26));
        QLineEdit *e = p.leading->findChild<QLineEdit *>();
        check(e != nullptr, "tocar no número abre para digitar");
        if (e) {
            e->setText(QStringLiteral("auto"));
            QTest::keyClick(e, Qt::Key_Return);
        }
        check(ultimo.leadingAuto && p.leading->shownText() == QStringLiteral("Auto"), "digitar \"auto\" volta a entrelinha automática");
        QTest::mouseClick(p.size, Qt::LeftButton, Qt::NoModifier, QPoint(60, 26));
        avisos = 0;
        if (QLineEdit *e2 = p.size->findChild<QLineEdit *>()) {
            e2->setText(QStringLiteral("8,5"));
            QTest::keyClick(e2, Qt::Key_Return);
        }
        QTest::qWait(30);
        check(ultimo.size == 8.5 && avisos == 1, "digitar aplica uma vez só");
    }

    PanelState misto = p.state();
    misto.mixed = {Family, Size, Weight, Align};
    misto.scope = SelectedLetters;
    p.setState(misto);
    check(p.size->shownText() == QStringLiteral("vários") && p.fontButton->text() == QStringLiteral("Várias fontes") && !p.lookButtons[Weight]->isChecked(),
          "seleção com valores diferentes não finge um valor");
    check(p.baseline->isEnabled(), "subir ou descer vale para letras selecionadas");
    p.setState(st);
    check(!p.baseline->isEnabled() && p.baseline->shownText() == QStringLiteral("Só em letras"), "no texto inteiro, subir ou descer explica por que está parado");

    p.savePreset();
    p.savePreset();
    check(p.presets().size() == 1, "salvar o mesmo estilo duas vezes não duplica");
    PanelState outro = st;
    outro.style.family = QStringLiteral("DejaVu Serif");
    outro.style.size = 20;
    outro.style.baseline = 3;
    p.setState(outro);
    p.usePreset(0);
    check(ultimo.family == QStringLiteral("DejaVu Sans") && ultimo.size == 9 && ultimo.baseline == 3 && campos == presetFields(), "usar um estilo salvo troca tudo, menos a linha de base");

    p.resize(TextPanel::WIDTH, p.fullHeight());
    QTest::qWait(20);
    check(p.scroll->verticalScrollBar()->maximum() == 0, "na altura cheia nada fica escondido");
    bool cabe = true;
    for (QWidget *w : p.body->findChildren<QWidget *>()) {
        if (w->isVisibleTo(&p) && w->mapTo(p.body, QPoint(w->width(), 0)).x() > p.body->width()) cabe = false;
    }
    check(cabe && p.scroll->horizontalScrollBar()->maximum() == 0, "nenhum botão passa da largura do painel");

    {
        FontPicker f;
        QString escolhida;
        f.onPick = [&](const QString &s) { escolhida = s; };
        f.model->setFonts({{QStringLiteral("DejaVu Sans"), QStringLiteral("DejaVu Sans")}, {QStringLiteral("DejaVu Serif"), QStringLiteral("DejaVu Serif")}});
        f.resize(320, 420);
        f.show();
        QTest::qWait(20);
        const QRect r = f.list->visualRect(f.model->index(1));
        f.clickRow(f.model->index(1), QPoint(r.left() + 40, r.center().y()));
        check(escolhida == QStringLiteral("DejaVu Serif") && f.isVisible(), "escolher uma fonte aplica e a lista continua aberta");
        escolhida.clear();
        f.clickRow(f.model->index(1), QPoint(r.right() - 10, r.center().y()));
        check(escolhida.isEmpty() && f.model->favorites() == QStringList{QStringLiteral("DejaVu Serif")}, "a estrela guarda sem trocar a fonte do texto");
        f.search->setText(QStringLiteral("zzz"));
        check(f.empty->isVisible() && !f.list->isVisible(), "busca sem resultado avisa");
    }

    std::printf("%s\n", falhas ? "FALHAS" : "OK");
    return falhas ? 1 : 0;
}
