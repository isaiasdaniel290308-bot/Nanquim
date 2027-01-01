/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef NANQUIM_TIMELAPSE_FILE_H
#define NANQUIM_TIMELAPSE_FILE_H

// A gravação do time-lapse, sem nada do Krita (só Qt): formato do arquivo, leitura, escolha dos
// quadros do vídeo e a montagem de cada quadro. Testada em testes/timelapse.cpp.
//
// Cada passo guarda só os quadradinhos de 16 px que mudaram, juntos num JPEG pequeno. Um traço
// ocupa poucos KB, então dá para gravar todos, tocar no app sem esperar e levar a gravação dentro
// do .kra. De tempos em tempos entra um quadro inteiro, para pular direto para qualquer ponto.

#include <QBuffer>
#include <QByteArray>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QMutex>
#include <QPainter>
#include <QRect>
#include <QSaveFile>
#include <QString>
#include <QVector>
#include <QtEndian>
#include <QtMath>

#include <atomic>
#include <cstring>
#include <functional>

namespace NanquimTimelapse
{

constexpr int BLOCK = 16;                          // múltiplo do bloco do JPEG: vizinhos não se misturam
constexpr int LONG_SIDE = 1600;                    // lado maior do que fica gravado
constexpr int FPS = 30;
constexpr qint64 MAX_BYTES = 40LL * 1024 * 1024;   // passou disso, a gravação é resumida
constexpr int RECORD = 30;                         // cabeçalho de cada passo
constexpr quint32 MAGIC = 0x3146514e;              // "NQF1"
inline QByteArray fileHeader() { return QByteArray("NQTL1\n\0\0", 8); }

struct Frame {
    qint64 at = 0;          // onde começa o conteúdo (índices + JPEG)
    quint32 blocks = 0;     // quantos quadradinhos mudaram
    quint32 bytes = 0;      // tamanho do JPEG
    quint32 time = 0;       // segundos desde 1970
    quint64 hash = 0;       // resumo da página inteira depois deste passo
    quint16 w = 0, h = 0;
    bool key = false;       // quadro inteiro
    bool list = true;       // traz a lista do que mudou (o primeiro quadro de cada sessão não traz)
    qint64 listBytes() const { return list ? qint64(blocks) * 2 : 0; }
};

// Quem lê, escreve ou troca o arquivo passa por aqui. A troca espera não haver ninguém lendo:
// o Windows não deixa substituir um arquivo aberto.
inline QMutex &fileMutex() { static QMutex m; return m; }
inline std::atomic<int> &readers() { static std::atomic<int> n{0}; return n; }

inline QSize recordedSize(const QSize &page)
{
    const qreal scale = qMin(1.0, qreal(LONG_SIDE) / qMax(1, qMax(page.width(), page.height())));
    return QSize(qMax(16, qRound(page.width() * scale)), qMax(16, qRound(page.height() * scale)))
        .boundedTo(page.expandedTo(QSize(1, 1)));
}
inline int blocksAcross(int px) { return (px + BLOCK - 1) / BLOCK; }

/// Marca os quadradinhos que um retângulo da página toca. `grid` tem um byte por quadradinho.
inline void markBlocks(QByteArray &grid, const QSize &page, const QSize &reduced, const QRect &changed)
{
    const QRect r = changed & QRect(QPoint(0, 0), page);
    if (r.isEmpty()) return;
    const int cols = blocksAcross(reduced.width());
    const auto block = [](qint64 v, int from, int to, int extra, int limit) {
        return int(qBound(qint64(0), v * to / from + extra, qint64(limit - 1))) / BLOCK;
    };
    const int x0 = block(r.left(), page.width(), reduced.width(), -1, reduced.width());
    const int x1 = block(r.right(), page.width(), reduced.width(), 1, reduced.width());
    const int y0 = block(r.top(), page.height(), reduced.height(), -1, reduced.height());
    const int y1 = block(r.bottom(), page.height(), reduced.height(), 1, reduced.height());
    for (int y = y0; y <= y1; y++) memset(grid.data() + y * cols + x0, 1, size_t(x1 - x0 + 1));
}

/// Percorre os passos de uma gravação. Um passo cortado no fim (queda de energia) é ignorado.
inline QVector<Frame> scan(QIODevice &io, qint64 *validEnd = nullptr)
{
    QVector<Frame> frames;
    qint64 pos = fileHeader().size();
    if (validEnd) *validEnd = 0;
    if (!io.seek(0) || io.read(pos) != fileHeader()) return frames;
    const qint64 size = io.size();
    uchar h[RECORD];
    while (pos + RECORD <= size && io.seek(pos) && io.read(reinterpret_cast<char *>(h), RECORD) == RECORD) {
        if (qFromLittleEndian<quint32>(h) != MAGIC) break;
        Frame f;
        f.key = h[4] != 0;
        f.list = h[4] != 1;
        f.w = qFromLittleEndian<quint16>(h + 6);
        f.h = qFromLittleEndian<quint16>(h + 8);
        f.time = qFromLittleEndian<quint32>(h + 10);
        f.hash = qFromLittleEndian<quint64>(h + 14);
        f.blocks = qFromLittleEndian<quint32>(h + 22);
        f.bytes = qFromLittleEndian<quint32>(h + 26);
        f.at = pos + RECORD;
        const qint64 next = f.at + f.listBytes() + f.bytes;
        if (next > size || f.w == 0 || f.h == 0 || (frames.isEmpty() && !f.key)) break;
        frames << f;
        pos = next;
    }
    if (validEnd) *validEnd = pos;
    return frames;
}

inline QByteArray toJpeg(const QImage &image, int quality)
{
    QByteArray out;
    QBuffer buffer(&out);
    buffer.open(QIODevice::WriteOnly);
    QImageWriter writer(&buffer, "jpg");
    writer.setQuality(quality);
    writer.setOptimizedWrite(true);
    return writer.write(image) ? out : QByteArray();
}

inline QRect blockRect(int index, const QSize &reduced)
{
    const int cols = blocksAcross(reduced.width());
    return QRect((index % cols) * BLOCK, (index / cols) * BLOCK, BLOCK, BLOCK) & QRect(QPoint(0, 0), reduced);
}

inline void copyBlock(const QImage &from, const QPoint &src, QImage &to, const QPoint &dst, const QSize &size)
{
    for (int y = 0; y < size.height(); y++) {
        memcpy(reinterpret_cast<QRgb *>(to.scanLine(dst.y() + y)) + dst.x(),
               reinterpret_cast<const QRgb *>(from.constScanLine(src.y() + y)) + src.x(),
               size_t(size.width()) * sizeof(QRgb));
    }
}

/// Escreve passos no arquivo. Guarda a página reduzida como está agora.
class Writer
{
public:
    explicit Writer(const QString &path) : m_path(path) {}

    const QString &path() const { return m_path; }
    const QImage &canvas() const { return m_canvas; }
    qint64 fileBytes() const { return m_fileBytes; }
    /// Não deu para gravar (disco cheio): recomece com outro Writer.
    bool failed() const { return m_failed; }

    /// Lê da página um retângulo em ARGB32 sem pré-multiplicar.
    using Source = std::function<void(const QRect &, QRgb *)>;

    /// Grava um passo. `dirty` tem um byte por quadradinho (vazio = conferir a página toda).
    /// Devolve falso se nada mudou ou se não deu para gravar.
    bool capture(const QSize &page, const QByteArray &dirty, const Source &source, quint32 time)
    {
        const QSize reduced = recordedSize(page);
        const int count = blocksAcross(reduced.width()) * blocksAcross(reduced.height());
        const bool restart = m_page != page || m_canvas.isNull();
        if (restart) {
            m_page = page;
            m_canvas = QImage(reduced, QImage::Format_RGB32);
            m_canvas.fill(Qt::white);
            m_hashes = QVector<quint64>(count, 0);
            m_sum = (quint64(reduced.width()) << 32 | quint64(reduced.height())) * 0x9E3779B97F4A7C15ULL;
        }
        const bool all = restart || dirty.size() != count;
        QVector<quint16> changed;
        for (int i = 0; i < count; i++) {
            if (!all && !dirty[i]) continue;
            const QRect r = blockRect(i, reduced);
            const quint64 hash = shrink(page, reduced, r, i, source);
            if (hash == m_hashes[i]) continue;
            m_sum += hash - m_hashes[i];
            m_hashes[i] = hash;
            for (int y = 0; y < r.height(); y++) {
                memcpy(reinterpret_cast<QRgb *>(m_canvas.scanLine(r.y() + y)) + r.x(), m_cell + y * BLOCK,
                       size_t(r.width()) * sizeof(QRgb));
            }
            changed << quint16(i);
        }
        if (changed.isEmpty()) return false;
        m_failed = !append(changed, m_sum, time, restart);
        return !m_failed;
    }

    /// Grava um passo a partir de uma página já reduzida (resumir a gravação).
    bool replay(const QImage &canvas, const QVector<quint16> &changed, quint64 hash, quint32 time)
    {
        const bool restart = m_canvas.size() != canvas.size();
        m_canvas = canvas;
        return append(changed, hash, time, restart);
    }

private:
    // Média de todos os pixels da página que caem em cada pixel da gravação: linha fina não some
    // nem serrilha. O resultado depende só da página, então um desfazer volta exatamente igual.
    quint64 shrink(const QSize &page, const QSize &reduced, const QRect &r, int index, const Source &source)
    {
        const auto sx = [&](int v) { return int(qint64(v) * page.width() / reduced.width()); };
        const auto sy = [&](int v) { return int(qint64(v) * page.height() / reduced.height()); };
        const QRect area(QPoint(sx(r.left()), sy(r.top())), QPoint(sx(r.right() + 1) - 1, sy(r.bottom() + 1) - 1));
        m_raw.resize(area.width() * area.height());
        source(area, m_raw.data());
        quint64 hash = quint64(index + 1) * 0x9E3779B97F4A7C15ULL;
        for (int y = 0; y < r.height(); y++) {
            const int y0 = sy(r.top() + y) - area.top(), y1 = sy(r.top() + y + 1) - area.top();
            for (int x = 0; x < r.width(); x++) {
                const int x0 = sx(r.left() + x) - area.left(), x1 = sx(r.left() + x + 1) - area.left();
                quint32 red = 0, green = 0, blue = 0;
                for (int v = y0; v < y1; v++) {
                    const QRgb *line = m_raw.constData() + v * area.width();
                    for (int u = x0; u < x1; u++) {
                        const quint32 a = qAlpha(line[u]), paper = 255 * (255 - a);
                        red += qRed(line[u]) * a + paper;
                        green += qGreen(line[u]) * a + paper;
                        blue += qBlue(line[u]) * a + paper;
                    }
                }
                const quint32 n = quint32((y1 - y0) * (x1 - x0)) * 255;
                const QRgb c = qRgb(int((red + n / 2) / n), int((green + n / 2) / n), int((blue + n / 2) / n));
                m_cell[y * BLOCK + x] = c;
                hash = (hash ^ c) * 0x9E3779B97F4A7C15ULL;
                hash ^= hash >> 29;
            }
        }
        return hash;
    }

    bool append(const QVector<quint16> &changed, quint64 hash, quint32 time, bool restart)
    {
        const QSize reduced = m_canvas.size();
        const int count = blocksAcross(reduced.width()) * blocksAcross(reduced.height());
        const bool key = restart || m_sinceKey < 0 || changed.size() > count * 6 / 10
                      || (m_framesSinceKey >= 100 && m_sinceKey >= 4 * m_keyBytes);
        // mudança grande (balde, filtro, pincel enorme) aceita um pouco mais de compressão
        const int quality = changed.size() > count / 4 ? 80 : 88;
        QByteArray jpeg;
        if (key) {
            jpeg = toJpeg(m_canvas, quality);
        } else {
            const int across = qBound(1, qCeil(std::sqrt(double(changed.size()))), 1000);
            QImage sheet(across * BLOCK, ((changed.size() + across - 1) / across) * BLOCK, QImage::Format_RGB32);
            sheet.fill(Qt::white);
            for (int i = 0; i < changed.size(); i++) {
                const QRect r = blockRect(changed[i], reduced);
                copyBlock(m_canvas, r.topLeft(), sheet, QPoint(i % across, i / across) * BLOCK, r.size());
            }
            jpeg = toJpeg(sheet, quality);
        }
        if (jpeg.isEmpty()) return false;

        QByteArray record(RECORD, '\0');
        uchar *h = reinterpret_cast<uchar *>(record.data());
        qToLittleEndian<quint32>(MAGIC, h);
        const bool list = !(key && changed.size() == count);
        h[4] = !key ? 0 : list ? 2 : 1;
        qToLittleEndian<quint16>(quint16(reduced.width()), h + 6);
        qToLittleEndian<quint16>(quint16(reduced.height()), h + 8);
        qToLittleEndian<quint32>(time, h + 10);
        qToLittleEndian<quint64>(hash, h + 14);
        qToLittleEndian<quint32>(quint32(changed.size()), h + 22);
        qToLittleEndian<quint32>(quint32(jpeg.size()), h + 26);
        if (list) {
            const int at = record.size();
            record.resize(at + changed.size() * 2);
            qToLittleEndian<quint16>(changed.constData(), changed.size(), record.data() + at);
        }
        record += jpeg;

        QMutexLocker lock(&fileMutex());
        QFile file(m_path);
        if (!file.open(QIODevice::ReadWrite)) return false;
        if (!m_checked) {
            // a sessão anterior pode ter parado no meio de um passo
            qint64 end = 0;
            if (file.size() > 0) scan(file, &end);
            if (end <= 0) {
                if (!file.resize(0) || !file.seek(0) || file.write(fileHeader()) != fileHeader().size()) return false;
            } else if (end < file.size() && !file.resize(end)) {
                return false;
            }
            m_checked = true;
        }
        const qint64 before = file.size();
        if (!file.seek(before) || file.write(record) != record.size() || !file.flush()) {
            file.resize(before);   // disco cheio: o que já estava gravado continua valendo
            return false;
        }
        m_fileBytes = before + record.size();
        if (key) {
            m_sinceKey = 0;
            m_framesSinceKey = 0;
            m_keyBytes = record.size();
        } else {
            m_sinceKey += record.size();
            m_framesSinceKey++;
        }
        return true;
    }

    QString m_path;
    QSize m_page;
    QImage m_canvas;
    QVector<quint64> m_hashes;
    quint64 m_sum = 0;
    QVector<QRgb> m_raw;
    QRgb m_cell[BLOCK * BLOCK];
    bool m_checked = false;
    bool m_failed = false;
    qint64 m_fileBytes = 0;
    qint64 m_sinceKey = -1;
    qint64 m_keyBytes = 0;
    int m_framesSinceKey = 0;
};

/// Lê a gravação e devolve a página em qualquer passo.
class Reader
{
public:
    Reader() { readers()++; }
    ~Reader() { m_file.close(); readers()--; }
    Reader(const Reader &) = delete;
    Reader &operator=(const Reader &) = delete;

    bool open(const QString &path)
    {
        QMutexLocker lock(&fileMutex());
        m_file.setFileName(path);
        if (!m_file.open(QIODevice::ReadOnly)) return false;
        m_frames = scan(m_file);
        return !m_frames.isEmpty();
    }
    const QVector<Frame> &frames() const { return m_frames; }
    /// Os quadradinhos que mudaram no passo.
    QVector<quint16> changed(int index)
    {
        QVector<quint16> list;
        if (index < 0 || index >= m_frames.size()) return list;
        const Frame &f = m_frames[index];
        if (!f.list) {
            for (int i = 0, n = blocksAcross(f.w) * blocksAcross(f.h); i < n; i++) list << quint16(i);
            return list;
        }
        if (!m_file.seek(f.at)) return list;
        const QByteArray raw = m_file.read(qint64(f.blocks) * 2);
        if (raw.size() != int(f.blocks) * 2) return list;
        list.resize(int(f.blocks));
        qFromLittleEndian<quint16>(raw.constData(), list.size(), list.data());
        return list;
    }

    const QImage &page(int index)
    {
        if (m_frames.isEmpty()) return m_canvas;
        index = qBound(0, index, m_frames.size() - 1);
        if (index == m_at) return m_canvas;
        // volta até um quadro inteiro, ou só até onde a leitura parou
        int from = index;
        while (from > 0 && !m_frames[from].key && from != m_at + 1) from--;
        for (int i = from; i <= index; i++) apply(i);
        m_at = index;
        return m_canvas;
    }

private:
    void apply(int index)
    {
        const Frame &f = m_frames[index];
        const QVector<quint16> list = f.key ? QVector<quint16>() : changed(index);
        if (!m_file.seek(f.at + f.listBytes())) return;
        QByteArray data = m_file.read(f.bytes);
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImage image = QImageReader(&buffer, "jpg").read();
        if (image.isNull()) return;
        if (image.format() != QImage::Format_RGB32) image = image.convertToFormat(QImage::Format_RGB32);
        if (f.key) {
            m_canvas = image;
            return;
        }
        if (m_canvas.size() != QSize(f.w, f.h)) return;
        const int across = image.width() / BLOCK;
        const int limit = blocksAcross(f.w) * blocksAcross(f.h);
        for (int i = 0; i < list.size(); i++) {
            const QPoint cell(i % across * BLOCK, i / across * BLOCK);
            if (list[i] >= limit || cell.y() + BLOCK > image.height()) continue;
            const QRect r = blockRect(list[i], m_canvas.size());
            copyBlock(image, cell, m_canvas, r.topLeft(), r.size());
        }
    }

    QFile m_file;
    QVector<Frame> m_frames;
    QImage m_canvas;
    int m_at = -1;
};

/// Os passos que contam. Quando a página volta a ficar igual a pouco antes (desfazer, esconder e
/// mostrar uma camada), o vai e volta sai do vídeo.
inline QVector<int> keptFrames(const QVector<Frame> &frames, bool skipUndone)
{
    QVector<int> kept;
    QHash<quint64, int> where;   // resumo da página -> posição em kept
    constexpr int REACH = 60;    // apagar tudo depois de uma hora não é um desfazer
    for (int i = 0; i < frames.size(); i++) {
        if (skipUndone) {
            const int at = where.value(frames[i].hash, -1);
            if (at >= 0 && at < kept.size() && frames[kept[at]].hash == frames[i].hash && kept.size() - at <= REACH) {
                kept.resize(at + 1);
                continue;
            }
            where.insert(frames[i].hash, kept.size());
        }
        kept << i;
    }
    return kept;
}

struct Options {
    int seconds = 30;           // 0 = completo
    bool skipUndone = true;
    bool startFinished = false; // mostra o desenho pronto antes de começar
};

/// O passo que aparece em cada quadro do vídeo (30 por segundo).
/// Num vídeo curto, os passos que mudam mais a página ganham mais tempo que os pontinhos.
inline QVector<int> plan(const QVector<Frame> &frames, const Options &o)
{
    const QVector<int> kept = keptFrames(frames, o.skipUndone);
    QVector<int> out;
    if (kept.isEmpty()) return out;
    const int last = kept.last();
    const int head = o.startFinished ? FPS : 0;
    const int tail = o.seconds > 0 && o.seconds <= 15 ? FPS * 3 / 2 : FPS * 2;   // segura o desenho pronto
    for (int i = 0; i < head; i++) out << last;
    if (o.seconds <= 0) {
        const int times = kept.size() < 600 ? 3 : kept.size() <= 1800 ? 2 : 1;
        for (int f : kept) for (int k = 0; k < times; k++) out << f;
    } else {
        const int total = qMin(qMax(FPS, o.seconds * FPS - head - tail), kept.size() * 8);
        QVector<double> until(kept.size());
        double sum = 0;
        for (int i = 0; i < kept.size(); i++) {
            const Frame &f = frames[kept[i]];
            const int all = qMax(1, blocksAcross(f.w) * blocksAcross(f.h));
            sum += 1.0 + 3.0 * std::sqrt(qMin(1.0, f.blocks / double(all)));
            until[i] = sum;
        }
        int at = 0;
        for (int v = 0; v < total; v++) {
            const double want = (v + 0.5) * sum / total;
            while (at < kept.size() - 1 && until[at] < want) at++;
            out << kept[at];
        }
    }
    for (int i = 0; i < tail; i++) out << last;
    return out;
}

/// Tempo desenhando, em segundos: pausas de mais de um minuto não contam.
inline int workSeconds(const QVector<Frame> &frames)
{
    qint64 total = 0;
    for (int i = 1; i < frames.size(); i++) {
        const qint64 gap = qint64(frames[i].time) - qint64(frames[i - 1].time);
        if (gap > 0) total += gap <= 60 ? gap : 5;
    }
    return int(total);
}

/// Regrava com menos passos: primeiro saem os desfeitos, depois um sim, um não.
inline bool condense(const QString &path, const std::atomic<bool> &stop)
{
    const QString temp = path + QStringLiteral(".novo");
    QFile::remove(temp);
    {
        Reader reader;
        if (!reader.open(path)) return false;
        const QVector<Frame> &frames = reader.frames();
        const QVector<int> kept = keptFrames(frames, true);
        QVector<bool> keep(frames.size(), false);
        for (int i = 0; i < kept.size(); i += 2) keep[kept[i]] = true;
        keep[kept.last()] = true;
        Writer writer(temp);
        QByteArray pending;
        for (int i = 0; i < frames.size(); i++) {
            if (stop) { QFile::remove(temp); return false; }
            const QImage canvas = reader.page(i);
            const int count = blocksAcross(canvas.width()) * blocksAcross(canvas.height());
            if (pending.size() != count) pending = QByteArray(count, '\1');
            for (quint16 b : reader.changed(i)) if (b < count) pending[b] = 1;
            if (!keep[i]) continue;
            QVector<quint16> changed;
            for (int b = 0; b < count; b++) if (pending[b]) changed << quint16(b);
            if (!writer.replay(canvas, changed, frames[i].hash, frames[i].time)) { QFile::remove(temp); return false; }
            pending.fill('\0');
        }
    }
    QMutexLocker lock(&fileMutex());
    if (readers() > 0) { QFile::remove(temp); return false; }
    const QString old = path + QStringLiteral(".velho");
    QFile::remove(old);
    if (!QFile::rename(path, old)) { QFile::remove(temp); return false; }
    if (!QFile::rename(temp, path)) { QFile::rename(old, path); return false; }
    QFile::remove(old);
    return true;
}

/// Duas gravações do mesmo desenho viram uma: tudo de `after`, e antes dela o que `before` gravou
/// até ela começar. O primeiro passo de uma gravação é sempre a página inteira, então a emenda fecha.
inline bool join(const QString &before, const QString &after, const QString &to)
{
    QFile a(before), b(after), out(to);
    QMutexLocker lock(&fileMutex());
    qint64 endA = 0, endB = 0;
    QVector<Frame> fa, fb;
    if (!before.isEmpty() && a.open(QIODevice::ReadOnly)) fa = scan(a, &endA);
    if (!after.isEmpty() && b.open(QIODevice::ReadOnly)) fb = scan(b, &endB);
    if (fa.isEmpty() && fb.isEmpty()) return false;
    if (!fb.isEmpty()) {
        endA = fileHeader().size();
        for (const Frame &f : fa) {
            if (f.time >= fb.first().time) break;
            endA = f.at + f.listBytes() + f.bytes;
        }
    }
    if (!out.open(QIODevice::WriteOnly) || out.write(fileHeader()) != fileHeader().size()) return false;
    const auto copy = [&out](QFile &in, qint64 end) {
        qint64 left = end - fileHeader().size();
        if (left <= 0) return true;
        if (!in.seek(fileHeader().size())) return false;
        while (left > 0) {
            const QByteArray part = in.read(qMin<qint64>(left, 1 << 20));
            if (part.isEmpty() || out.write(part) != part.size()) return false;
            left -= part.size();
        }
        return true;
    };
    return (fa.isEmpty() || copy(a, endA)) && (fb.isEmpty() || copy(b, endB)) && out.flush();
}

/// Passa a gravação antiga (um JPEG por quadro numa pasta) para o formato novo.
inline bool convertOld(const QStringList &jpegs, const QString &path, const std::atomic<bool> &stop)
{
    const QString temp = path + QStringLiteral(".novo");
    QFile::remove(temp);
    Writer writer(temp);
    int written = 0;
    for (const QString &name : jpegs) {
        if (stop) { QFile::remove(temp); return false; }
        const QImage image = QImage(name).convertToFormat(QImage::Format_RGB32);
        if (image.isNull()) continue;
        const auto source = [&image](const QRect &r, QRgb *to) {
            for (int y = r.top(); y <= r.bottom(); y++, to += r.width()) {
                memcpy(to, reinterpret_cast<const QRgb *>(image.constScanLine(y)) + r.left(), size_t(r.width()) * sizeof(QRgb));
            }
        };
        if (writer.capture(image.size(), QByteArray(), source,
                           quint32(QFileInfo(name).lastModified().toSecsSinceEpoch()))) written++;
    }
    QMutexLocker lock(&fileMutex());
    if (!written || QFile::exists(path)) { QFile::remove(temp); return false; }
    return QFile::rename(temp, path);
}

// ---------------------------------------------------------------------------
// O quadro do vídeo
// ---------------------------------------------------------------------------
enum Shape { Original, Tall, Square, Portrait, Wide, Classic };   // como o desenho, 9:16, 1:1, 4:5, 16:9, 4:3

struct Look {
    Shape shape = Original;
    int size = 1080;            // lado menor do vídeo
    QColor background = Qt::black;
    QImage mark;                // marca já desenhada (branca, com transparência), no tamanho do vídeo de 1080
};

/// Tamanho do vídeo. Fora 1080, os lados são múltiplos de 16, que todo codificador aceita.
inline QSize videoSize(const QSize &canvas, const Look &look)
{
    static const double ratios[] = {0, 9.0 / 16, 1.0, 4.0 / 5, 16.0 / 9, 4.0 / 3};
    const double ratio = look.shape == Original && !canvas.isEmpty()
                       ? qBound(0.3, canvas.width() / double(canvas.height()), 3.3) : ratios[qMax(1, int(look.shape))];
    double w = ratio >= 1 ? look.size * ratio : look.size;
    double h = ratio >= 1 ? look.size : look.size / ratio;
    const double shrink = qMin(1.0, 1920.0 / qMax(w, h));
    const auto side = [](double v) { return qAbs(v - 1080) < 0.5 ? 1080 : qMax(64, qRound(v / 16) * 16); };
    return QSize(side(w * shrink), side(h * shrink));
}

/// O retângulo do vídeo que o desenho ocupa. Com a forma do desenho, ele enche o quadro.
inline QRect canvasRect(const QSize &canvas, const QSize &video, const Look &look)
{
    if (canvas.isEmpty()) return QRect(QPoint(0, 0), video);
    const QSize fit = canvas.scaled(video, Qt::KeepAspectRatio);
    // o arredondamento para 16 deixaria um fio de fundo na borda
    if (look.shape == Original && qAbs(fit.width() - video.width()) < 20 && qAbs(fit.height() - video.height()) < 20) {
        return QRect(QPoint(0, 0), video);
    }
    return QRect(QPoint((video.width() - fit.width()) / 2, (video.height() - fit.height()) / 2), fit);
}

inline QImage compose(const QImage &canvas, const QSize &video, const Look &look, const QSize &target)
{
    QImage out(target, QImage::Format_RGB32);
    out.fill(look.background);
    if (canvas.isNull()) return out;
    const double zoom = target.width() / double(video.width());
    const QRect at = canvasRect(canvas.size(), video, look);
    const QRect r(qRound(at.x() * zoom), qRound(at.y() * zoom), qRound(at.width() * zoom), qRound(at.height() * zoom));
    QPainter g(&out);
    g.drawImage(r.topLeft(), canvas.scaled(r.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    if (!look.mark.isNull()) {
        const double k = zoom * qMin(video.width(), video.height()) / 1080.0;
        const QSize size = (QSizeF(look.mark.size()) * k).toSize();
        const int gap = qRound(36 * k);
        const QRect where(QPoint(target.width() - gap - size.width(), target.height() - gap - size.height()), size);
        // escura sobre papel, clara sobre fundo escuro
        qint64 light = 0;
        int n = 0;
        const QRect probe = where & out.rect();
        for (int y = probe.top(); y <= probe.bottom(); y += 4) {
            const QRgb *line = reinterpret_cast<const QRgb *>(out.constScanLine(y));
            for (int x = probe.left(); x <= probe.right(); x += 4, n++) light += qGray(line[x]);
        }
        QImage mark = look.mark.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                          .convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (n && light / n > 128) {
            QPainter tint(&mark);
            tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
            tint.fillRect(mark.rect(), Qt::black);
        }
        g.setOpacity(0.7);
        g.drawImage(where.topLeft(), mark);
    }
    return out;
}

/// RGB para YUV 4:2:0 (BT.709, faixa de vídeo): planos Y, U e V, um depois do outro.
/// 709 é o que os players supõem num vídeo HD; com 601 as cores saíam um pouco trocadas.
inline void toYuv(const QImage &image, uchar *yuv)
{
    const int w = image.width(), h = image.height();
    uchar *u = yuv + w * h, *v = u + (w / 2) * (h / 2);
    for (int y = 0; y < h; y++) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        uchar *to = yuv + y * w;
        for (int x = 0; x < w; x++) {
            to[x] = uchar(((47 * qRed(line[x]) + 157 * qGreen(line[x]) + 16 * qBlue(line[x]) + 128) >> 8) + 16);
        }
        if (y % 2 || y + 1 >= h) continue;
        const QRgb *below = reinterpret_cast<const QRgb *>(image.constScanLine(y + 1));
        for (int x = 0; x + 1 < w; x += 2) {
            const int r = (qRed(line[x]) + qRed(line[x + 1]) + qRed(below[x]) + qRed(below[x + 1]) + 2) >> 2;
            const int g = (qGreen(line[x]) + qGreen(line[x + 1]) + qGreen(below[x]) + qGreen(below[x + 1]) + 2) >> 2;
            const int b = (qBlue(line[x]) + qBlue(line[x + 1]) + qBlue(below[x]) + qBlue(below[x + 1]) + 2) >> 2;
            *u++ = uchar(((-26 * r - 86 * g + 112 * b + 128) >> 8) + 128);
            *v++ = uchar(((112 * r - 102 * g - 10 * b + 128) >> 8) + 128);
        }
    }
}

inline int bitrate(const QSize &video) { return qBound(4000000, video.width() * video.height() * 5, 16000000); }

}

#endif // NANQUIM_TIMELAPSE_FILE_H
