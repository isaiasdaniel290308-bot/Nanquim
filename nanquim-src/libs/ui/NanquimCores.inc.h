/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Núcleos do processador (Configurações > Desempenho). Incluído por NanquimSettings.inc.h.
//
// Junta de novo as camadas de um pedaço da página aberta com todos os núcleos e com menos, algumas vezes
// cada, e fica com o mais rápido. Não muda nada no desenho.

struct CoresRun {
    KisImageSP image;
    QRect area;
    QVector<NanquimCores::Trial> trials;
    int step = 0;
};

QString coresReport(const QVector<NanquimCores::Trial> &trials)
{
    QStringList parts;
    for (const NanquimCores::Trial &t : trials) {
        parts << i18nc("tempo e núcleos", "%1 ms com %2", qRound(NanquimCores::median(t.ms)), t.cores);
    }
    return parts.join(QStringLiteral(" · "));
}

void coresStep(QPointer<QWidget> row, std::shared_ptr<CoresRun> run, std::function<void(const QString &, bool)> tell)
{
    constexpr int ROUNDS = 6; // a primeira volta só aquece
    const int kinds = run->trials.size();
    const int normal = KisImageConfig(true).maxNumberOfThreads();
    if (!row || !run->image->isIdle()) { // fechou a tela, ou a página voltou a trabalhar
        run->image->setWorkingThreadsLimit(normal);
        if (row) tell(i18n("A página estava ocupada. Tente de novo."), true);
        return;
    }
    NanquimCores::Trial &t = run->trials[run->step % kinds];
    run->image->setWorkingThreadsLimit(t.cores);
    QElapsedTimer took;
    took.start();
    run->image->refreshGraphAsync(run->image->root(), QVector<QRect>{run->area}, run->image->bounds());
    run->image->waitForDone();
    if (run->step >= kinds) t.ms.push_back(took.nsecsElapsed() / 1e6);
    if (++run->step < kinds * ROUNDS) {
        tell(i18n("Medindo… %1%", run->step * 100 / (kinds * ROUNDS)), false);
        QTimer::singleShot(15, row, [row, run, tell]() { coresStep(row, run, tell); });
        return;
    }
    const int all = QThread::idealThreadCount();
    const int pick = NanquimCores::best(run->trials, all);
    KisImageConfig(false).setMaxNumberOfThreads(pick);
    run->image->setWorkingThreadsLimit(pick);
    KisImageConfigNotifier::instance()->notifyConfigChanged();
    KisUsageLogger::log(QStringLiteral("[Nanquim] nucleos: ") + coresReport(run->trials) + QStringLiteral(" -> ") + QString::number(pick));
    tell(coresReport(run->trials) + QStringLiteral(". ")
             + (pick == all ? i18n("Todos os núcleos continuam sendo o melhor.") : i18n("Ficou com %1 núcleos.", pick)),
         true);
}

QWidget *coresRow(KisMainWindow *mw, QWidget *p)
{
    const int all = QThread::idealThreadCount();
    if (NanquimCores::candidates(all).size() < 2) return nullptr;
    QPushButton *go = nqButton(i18n("Medir"), p);
    QWidget *row = settingRow(p, i18n("Núcleos do processador"),
                              i18n("Junta as camadas da página aberta com mais e com menos núcleos e fica com o mais rápido. "
                                   "Leva alguns segundos e não muda o desenho. Use numa página pesada."), go);
    QLabel *out = nqLabel(QString(), "nqSmall", row, true);
    if (QLayout *texts = row->layout()->itemAt(0)->layout()) texts->addWidget(out);
    const int now = KisImageConfig(true).maxNumberOfThreads();
    out->setText(now >= all ? i18n("Em uso: todos os %1.", all) : i18n("Em uso: %1 de %2.", now, all));

    QPointer<KisViewManager> vm(mw->viewManager());
    go->setEnabled(vm && vm->image());
    QObject::connect(go, &QPushButton::clicked, row, [row, go, out, vm, all]() {
        KisImageSP image = vm ? KisImageSP(vm->image()) : KisImageSP();
        if (!image) return;
        image->requestStrokeEnd(); // transformação aberta seguraria a espera para sempre
        if (!image->tryBarrierLock(true)) {
            out->setText(i18n("A página estava ocupada. Tente de novo."));
            return;
        }
        image->unlock();
        auto run = std::make_shared<CoresRun>();
        run->image = image;
        const QRect page = image->bounds();
        QRect area(0, 0, qMin(2048, page.width()), qMin(2048, page.height()));
        area.moveCenter(page.center());
        run->area = area & page;
        for (int n : NanquimCores::candidates(all)) {
            NanquimCores::Trial t;
            t.cores = n;
            run->trials.push_back(t);
        }
        go->setEnabled(false);
        QPointer<QPushButton> button(go);
        QPointer<QLabel> label(out);
        coresStep(row, run, [button, label](const QString &text, bool done) {
            if (label) label->setText(text);
            if (button && done) button->setEnabled(true);
        });
    });
    return row;
}
