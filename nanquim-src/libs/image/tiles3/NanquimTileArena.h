/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once

// De onde sai a memória dos blocos de 64x64 da imagem.
//
// O Krita guardava os blocos numa reserva (boost::pool) que só voltava para o sistema com todos
// os desenhos fechados. Com isso, mandar um bloco para o arquivo de troca não baixava o uso de RAM:
// numa animação de 573 MiB, ele guardava tudo comprimido em 55 MiB e o processo seguia com 617 MiB.
//
// Aqui cada bloco livre devolve as suas páginas ao sistema na hora, e o endereço fica guardado para
// o próximo. Quem evita ir ao sistema a cada pincelada é o SimpleCache, que segura os últimos
// blocos usados.

#include <QMutex>
#include <QMutexLocker>
#include <QVector>
#include <QtGlobal>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/mman.h>
#endif

class NanquimTileArena
{
public:
    explicit NanquimTileArena(size_t blockSize) : m_block(blockSize) {}

    quint8 *alloc()
    {
        QMutexLocker locker(&m_lock);
        if (!m_empty.isEmpty()) {
            quint8 *p = m_empty.takeLast();
#ifdef Q_OS_WIN
            if (!VirtualAlloc(p, m_block, MEM_COMMIT, PAGE_READWRITE)) {
                m_empty.append(p);
                return nullptr;
            }
#endif
            return p;
        }
        if (m_next == m_end && !grow()) return nullptr;
        quint8 *p = m_next;
        m_next += m_block;
        return p;
    }

    void release(quint8 *p)
    {
        if (!p) return;
#ifdef Q_OS_WIN
        VirtualFree(p, m_block, MEM_DECOMMIT);
#else
        madvise(p, m_block, MADV_DONTNEED);
#endif
        QMutexLocker locker(&m_lock);
        m_empty.append(p);
    }

private:
    // 4 MiB de cada vez, alinhados a 64 KiB: o bloco de 16 KiB ocupa páginas inteiras mesmo nos
    // aparelhos com página de 16 KiB
    bool grow()
    {
        const size_t slab = size_t(4) << 20;
#ifdef Q_OS_WIN
        quint8 *p = static_cast<quint8 *>(VirtualAlloc(nullptr, slab, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!p) return false;
#else
        const size_t align = size_t(64) << 10;
        void *raw = mmap(nullptr, slab + align, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (raw == MAP_FAILED) return false;
        quint8 *p = reinterpret_cast<quint8 *>((reinterpret_cast<quintptr>(raw) + align - 1) & ~quintptr(align - 1));
#endif
        m_next = p;
        m_end = p + slab;
        return true;
    }

    const size_t m_block;
    QMutex m_lock;
    QVector<quint8 *> m_empty; // endereços sem memória por trás
    quint8 *m_next = nullptr;
    quint8 *m_end = nullptr;
};
