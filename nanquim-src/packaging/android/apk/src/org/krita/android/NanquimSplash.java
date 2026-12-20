package org.krita.android;

import android.animation.AnimatorListenerAdapter;
import android.animation.ValueAnimator;
import android.app.Activity;
import android.graphics.Color;
import android.graphics.ColorMatrix;
import android.graphics.ColorMatrixColorFilter;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.DisplayMetrics;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.PathInterpolator;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;

import org.krita.R;

/**
 * Nanquim: tela de abertura nativa.
 *
 * Aparece por cima de tudo assim que a MainActivity é criada, enquanto o
 * Krita carrega, e some quando o lado C++ avisa que terminou (setLoaded).
 *
 * Desenho "faixa embaixo" (protótipo de marca, dez/2026): a arte do Kiki
 * (Tyson Tan, CC BY-SA, a mesma do Krita 5.3) ocupa quase a tela toda, e uma
 * faixa de grafite embaixo leva a gota azul, a marca NANQUIM e a barra de
 * carregamento. A marca fica sobre o grafite, nunca sobre o céu ou o mar.
 * O azul da gota é a cor da marca e não segue a cor de destaque do app.
 */
public final class NanquimSplash {
    private static final String TAG = "nanquim.Splash";
    private static final int BG = 0xFF121417;        // mesa, atrás da arte enquanto ela decodifica
    private static final int BAND = 0xFF181B1F;      // barras do tema Nanquim
    private static final int LINE = 0xFF2E333B;
    private static final int TEXT = 0xFFECEEF2;
    private static final int MUTED = 0xFF969DA8;
    private static final int GUESS_MS = 9000;        // a barra anda até 85% nesse tempo enquanto carrega
    private static final int FINISH_MS = 160;
    private static final int OUT_MS = 200;

    private static FrameLayout sRoot;
    private static TextView sStatus;
    private static View sFill;
    private static ValueAnimator sGuess;
    private static int sTrackW;
    private static boolean sHiding;

    private NanquimSplash() {}

    // cubic-bezier(0.23, 1, 0.32, 1): entra rápido e assenta
    private static PathInterpolator easeOut() {
        return new PathInterpolator(0.23f, 1f, 0.32f, 1f);
    }

    public static void show(Activity a) {
        if (sRoot != null) {
            return;
        }
        NanquimCrashLog.saveLastCrash(a);
        try {
            build(a);
        } catch (Throwable t) {
            Log.e(TAG, "não consegui montar a abertura", t);
            sRoot = null;
        }
    }

    private static int dp(float d, float v) {
        return Math.round(v * d);
    }

    private static void build(Activity a) {
        DisplayMetrics dm = a.getResources().getDisplayMetrics();
        final float d = dm.density;

        final FrameLayout root = new FrameLayout(a);
        root.setBackgroundColor(BG);
        root.setClickable(true);   // não deixa toques passarem enquanto a abertura está na tela
        root.setFocusable(true);

        final LinearLayout column = new LinearLayout(a);
        column.setOrientation(LinearLayout.VERTICAL);
        root.addView(column, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));

        // --- arte ---------------------------------------------------------------
        final FrameLayout artBox = new FrameLayout(a);
        final ImageView art = new ImageView(a);
        art.setScaleType(ImageView.ScaleType.CENTER_CROP);
        try {
            art.setImageResource(R.drawable.nanquim_splash);
        } catch (Throwable t) {
            Log.w(TAG, "arte da abertura indisponível", t);
        }
        artBox.addView(art, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));

        final TextView credit = new TextView(a);
        credit.setText("Arte: Tyson Tan · CC BY-SA");
        credit.setTextColor(0xFFFFFFFF);
        credit.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 12);
        credit.setPadding(dp(d, 8), dp(d, 4), dp(d, 8), dp(d, 4));
        android.graphics.drawable.GradientDrawable chip = new android.graphics.drawable.GradientDrawable();
        chip.setColor(0x8C0C0E10);
        chip.setCornerRadius(6 * d);
        credit.setBackground(chip);
        FrameLayout.LayoutParams cp = new FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.END);
        cp.topMargin = dp(d, 14);
        cp.rightMargin = dp(d, 16);
        artBox.addView(credit, cp);
        column.addView(artBox, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        // --- faixa de grafite -----------------------------------------------------
        final View divider = new View(a);
        divider.setBackgroundColor(LINE);
        column.addView(divider, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                Math.max(1, dp(d, 1))));

        final LinearLayout band = new LinearLayout(a);
        band.setOrientation(LinearLayout.HORIZONTAL);
        band.setGravity(Gravity.CENTER_VERTICAL);
        band.setBackgroundColor(BAND);
        band.setPadding(dp(d, 28), 0, dp(d, 28), 0);
        column.addView(band, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(d, 88)));

        final ImageView drop = new ImageView(a);
        drop.setImageResource(R.drawable.nanquim_drop);
        band.addView(drop, new LinearLayout.LayoutParams(dp(d, 40), dp(d, 40)));

        final TextView word = new TextView(a);
        word.setText("NANQUIM");
        word.setTextColor(TEXT);
        word.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 24);
        word.setTypeface(font(a, R.font.brand_bold, Typeface.create("sans-serif", Typeface.BOLD)));
        word.setLetterSpacing(0.2f);
        word.setIncludeFontPadding(false);
        word.setSingleLine(true);
        LinearLayout.LayoutParams wp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        wp.leftMargin = dp(d, 16);
        band.addView(word, wp);

        band.addView(new View(a), new LinearLayout.LayoutParams(0, 1, 1f));

        final LinearLayout loading = new LinearLayout(a);
        loading.setOrientation(LinearLayout.VERTICAL);
        loading.setGravity(Gravity.END);
        final TextView status = new TextView(a);
        status.setText("Carregando…");
        status.setTextColor(MUTED);
        status.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 12);
        status.setSingleLine(true);
        status.setGravity(Gravity.END);
        loading.addView(status, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));

        sTrackW = dp(d, 180);
        final FrameLayout track = new FrameLayout(a);
        android.graphics.drawable.GradientDrawable trackBg = new android.graphics.drawable.GradientDrawable();
        trackBg.setColor(LINE);
        trackBg.setCornerRadius(2 * d);
        track.setBackground(trackBg);
        final View fill = new View(a);
        android.graphics.drawable.GradientDrawable fillBg = new android.graphics.drawable.GradientDrawable();
        fillBg.setColor(TEXT);
        fillBg.setCornerRadius(2 * d);
        fill.setBackground(fillBg);
        fill.setPivotX(0f);
        fill.setScaleX(0f);
        track.addView(fill, new FrameLayout.LayoutParams(sTrackW, ViewGroup.LayoutParams.MATCH_PARENT));
        LinearLayout.LayoutParams tp = new LinearLayout.LayoutParams(sTrackW, Math.max(2, dp(d, 3)));
        tp.topMargin = dp(d, 8);
        loading.addView(track, tp);
        band.addView(loading, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));

        // por cima de tudo: a decorView não é trocada quando o Qt chama setContentView
        ViewGroup decor = (ViewGroup) a.getWindow().getDecorView();
        decor.addView(root, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        sRoot = root;
        sStatus = status;
        sFill = fill;

        // o Krita não informa o progresso; a barra anda devagar até 85% e fecha quando ele termina
        ValueAnimator guess = ValueAnimator.ofFloat(0f, 0.85f);
        guess.setDuration(GUESS_MS);
        guess.setInterpolator(new android.view.animation.DecelerateInterpolator(1.6f));
        guess.addUpdateListener(an -> fill.setScaleX((float) an.getAnimatedValue()));
        guess.start();
        sGuess = guess;

        // nunca deixar a abertura presa: some sozinha depois de 90 s
        new Handler(Looper.getMainLooper()).postDelayed(NanquimSplash::hideNow, 90000);
    }

    // Montserrat (SIL OFL) em res/font; em Android antigo fica a fonte do sistema
    private static Typeface font(Activity a, int id, Typeface fallback) {
        if (Build.VERSION.SDK_INT >= 26) {
            try {
                return a.getResources().getFont(id);
            } catch (Exception e) {
                Log.w(TAG, "fonte indisponível", e);
            }
        }
        return fallback;
    }

    public static void setStatus(final Activity a, final String text) {
        if (a == null || text == null || text.isEmpty()) {
            return;
        }
        a.runOnUiThread(() -> {
            if (sStatus != null) {
                sStatus.setText(text);
            }
        });
    }

    public static void hide(Activity a) {
        if (a != null) {
            a.runOnUiThread(NanquimSplash::hideNow);
        }
    }

    private static void hideNow() {
        final FrameLayout root = sRoot;
        if (root == null || sHiding) {
            return;
        }
        sHiding = true;
        if (sGuess != null) {
            sGuess.cancel();
            sGuess = null;
        }
        // a barra fecha e a abertura some por cima da tela inicial
        if (sFill != null) {
            sFill.animate().scaleX(1f).setDuration(FINISH_MS).setInterpolator(easeOut()).start();
        }
        root.animate().alpha(0f).setStartDelay(FINISH_MS).setDuration(OUT_MS)
                .setInterpolator(easeOut()).withEndAction(() -> {
            ViewGroup parent = (ViewGroup) root.getParent();
            if (parent != null) {
                parent.removeView(root);
            }
            sRoot = null;
            sStatus = null;
            sFill = null;
            sHiding = false;
        }).start();
    }

}
