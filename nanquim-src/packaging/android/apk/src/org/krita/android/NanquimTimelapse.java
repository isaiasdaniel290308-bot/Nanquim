/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

package org.krita.android;

import android.media.Image;
import android.media.MediaCodec;
import android.media.MediaCodecInfo;
import android.media.MediaFormat;
import android.media.MediaMuxer;
import android.util.Log;

import java.nio.ByteBuffer;

/**
 * Nanquim: grava o vídeo do time-lapse (MP4/H.264) com o codificador do próprio aparelho
 * (MediaCodec), já que o FFmpeg do Krita não existe no Android. Os quadros chegam prontos do C++
 * (NanquimTimelapse.inc.h), em YUV 4:2:0, sempre da mesma thread.
 *
 * Os métodos devolvem o erro, ou null quando deu certo.
 */
public final class NanquimTimelapse {
    private static final String TAG = "nanquim.Timelapse";
    private static final int FPS = 30;

    private static MediaCodec sEncoder;
    private static MediaMuxer sMuxer;
    private static MediaCodec.BufferInfo sInfo;
    private static int sWidth, sHeight, sTrack;
    private static boolean sStarted;
    private static long sFrames;
    private static byte[] sRow;

    private NanquimTimelapse() {}

    public static String begin(String path, int w, int h, int bitRate) {
        try {
            sWidth = w;
            sHeight = h;
            sFrames = 0;
            sTrack = -1;
            sStarted = false;
            sInfo = new MediaCodec.BufferInfo();
            sEncoder = MediaCodec.createEncoderByType(MediaFormat.MIMETYPE_VIDEO_AVC);
            MediaCodecInfo.VideoCapabilities can = sEncoder.getCodecInfo()
                    .getCapabilitiesForType(MediaFormat.MIMETYPE_VIDEO_AVC).getVideoCapabilities();
            if (can != null && !can.isSizeSupported(w, h)) {
                return fail("o aparelho não grava vídeo de " + w + " × " + h, null);
            }
            MediaFormat format = MediaFormat.createVideoFormat(MediaFormat.MIMETYPE_VIDEO_AVC, w, h);
            format.setInteger(MediaFormat.KEY_COLOR_FORMAT, MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420Flexible);
            format.setInteger(MediaFormat.KEY_BIT_RATE, bitRate);
            format.setInteger(MediaFormat.KEY_FRAME_RATE, FPS);
            format.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 1);
            // as cores que o C++ usou, para o player não adivinhar
            format.setInteger(MediaFormat.KEY_COLOR_STANDARD, MediaFormat.COLOR_STANDARD_BT709);
            format.setInteger(MediaFormat.KEY_COLOR_RANGE, MediaFormat.COLOR_RANGE_LIMITED);
            format.setInteger(MediaFormat.KEY_COLOR_TRANSFER, MediaFormat.COLOR_TRANSFER_SDR_VIDEO);
            sEncoder.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE);
            sEncoder.start();
            sMuxer = new MediaMuxer(path, MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
            return null;
        } catch (Throwable t) {
            return fail("o codificador não abriu", t);
        }
    }

    /** Planos Y, U e V, um depois do outro. */
    public static String frame(byte[] yuv) {
        try {
            int in;
            int tries = 0;
            while ((in = sEncoder.dequeueInputBuffer(10000)) < 0) {
                drain(false);   // libera a saída enquanto espera espaço na entrada
                if (++tries > 1500) {
                    return fail("o codificador parou de responder", null);
                }
            }
            Image image = sEncoder.getInputImage(in);
            if (image == null) {
                return fail("sem acesso ao quadro de entrada", null);
            }
            Image.Plane[] planes = image.getPlanes();
            ByteBuffer yb = planes[0].getBuffer();
            int stride = planes[0].getRowStride();
            for (int row = 0; row < sHeight; row++) {
                yb.position(row * stride);
                yb.put(yuv, row * sWidth, sWidth);
            }
            // cor: respeita o formato do aparelho (planos separados ou intercalados)
            int cw = sWidth / 2, ch = sHeight / 2;
            for (int p = 1; p <= 2; p++) {
                int from = sWidth * sHeight + (p - 1) * cw * ch;
                ByteBuffer cb = planes[p].getBuffer();
                stride = planes[p].getRowStride();
                int step = planes[p].getPixelStride();
                for (int row = 0; row < ch; row++, from += cw) {
                    cb.position(row * stride);
                    if (step == 1) {
                        cb.put(yuv, from, cw);
                        continue;
                    }
                    // intercalado: lê a linha, troca só esta cor e devolve de uma vez
                    int n = (cw - 1) * step + 1;
                    if (sRow == null || sRow.length < n) {
                        sRow = new byte[n];
                    }
                    cb.get(sRow, 0, n);
                    for (int i = 0, at = 0; i < cw; i++, at += step) {
                        sRow[at] = yuv[from + i];
                    }
                    cb.position(row * stride);
                    cb.put(sRow, 0, n);
                }
            }
            // cada quadro entra com o seu tempo exato: quadro N = N/30 s
            sEncoder.queueInputBuffer(in, 0, sWidth * sHeight * 3 / 2, sFrames * 1_000_000L / FPS, 0);
            sFrames++;
            drain(false);
            return null;
        } catch (Throwable t) {
            return fail("o codificador falhou no quadro " + sFrames, t);
        }
    }

    public static String finish() {
        try {
            int in;
            int tries = 0;
            while ((in = sEncoder.dequeueInputBuffer(10000)) < 0) {
                drain(false);
                if (++tries > 1500) {
                    return fail("o codificador não terminou", null);
                }
            }
            sEncoder.queueInputBuffer(in, 0, 0, sFrames * 1_000_000L / FPS, MediaCodec.BUFFER_FLAG_END_OF_STREAM);
            boolean ended = drain(true);
            if (!sStarted || !ended) {
                return fail("o vídeo ficou incompleto", null);
            }
            sMuxer.stop();
            release();
            return null;
        } catch (Throwable t) {
            return fail("não consegui fechar o vídeo", t);
        }
    }

    public static void abort() {
        release();
    }

    private static String fail(String what, Throwable t) {
        Log.e(TAG, what, t);
        release();
        return t == null || t.getMessage() == null ? what : what + " (" + t.getMessage() + ")";
    }

    private static void release() {
        if (sEncoder != null) {
            try { sEncoder.stop(); } catch (Exception ignored) { }
            sEncoder.release();
            sEncoder = null;
        }
        if (sMuxer != null) {
            try { sMuxer.release(); } catch (Exception ignored) { }
            sMuxer = null;
        }
        sRow = null;
    }

    /** Passa os quadros codificados para o arquivo MP4. Devolve se o vídeo chegou ao fim. */
    private static boolean drain(boolean end) {
        int idle = 0;
        while (true) {
            int index = sEncoder.dequeueOutputBuffer(sInfo, end ? 10000 : 0);
            if (index == MediaCodec.INFO_TRY_AGAIN_LATER) {
                if (!end || ++idle > 1000) {
                    return false;
                }
            } else if (index == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                if (!sStarted) {
                    sTrack = sMuxer.addTrack(sEncoder.getOutputFormat());
                    sMuxer.start();
                    sStarted = true;
                }
            } else if (index >= 0) {
                idle = 0;
                ByteBuffer data = sEncoder.getOutputBuffer(index);
                boolean config = (sInfo.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG) != 0;
                if (data != null && !config && sInfo.size > 0 && sStarted) {
                    data.position(sInfo.offset);
                    data.limit(sInfo.offset + sInfo.size);
                    sMuxer.writeSampleData(sTrack, data, sInfo);
                }
                sEncoder.releaseOutputBuffer(index, false);
                if ((sInfo.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) {
                    return true;
                }
            }
        }
    }
}
