/* Lock button / icon renderer. Plain C, no Windows dependencies.
 * Draws an anti-aliased round badge with a padlock (closed = blocking on,
 * open = blocking off) and an optional "hold" progress ring. */
#ifndef KIDLOCK_DRAW_H
#define KIDLOCK_DRAW_H

#include <math.h>

typedef struct { float r, g, b, a; } kl_px; /* premultiplied */

static float kl_clamp(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
static float kl_len(float x, float y) { return sqrtf(x * x + y * y); }

static float kl_sd_circle(float x, float y, float cx, float cy, float r) {
    return kl_len(x - cx, y - cy) - r;
}

static float kl_sd_roundbox(float x, float y, float cx, float cy,
                            float hx, float hy, float r) {
    float qx = fabsf(x - cx) - hx + r, qy = fabsf(y - cy) - hy + r;
    float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
    float in = fminf(fmaxf(qx, qy), 0.0f);
    return kl_len(ox, oy) + in - r;
}

static float kl_sd_segment(float x, float y, float ax, float ay, float bx, float by) {
    float pax = x - ax, pay = y - ay, bax = bx - ax, bay = by - ay;
    float h = kl_clamp((pax * bax + pay * bay) / (bax * bax + bay * bay), 0.0f, 1.0f);
    return kl_len(pax - bax * h, pay - bay * h);
}

static float kl_cov(float d, float pw) { return kl_clamp(0.5f - d / pw, 0.0f, 1.0f); }

static void kl_over(kl_px *d, float r, float g, float b, float a) {
    d->r = r * a + d->r * (1 - a);
    d->g = g * a + d->g * (1 - a);
    d->b = b * a + d->b * (1 - a);
    d->a = a + d->a * (1 - a);
}

/* out: s*s pixels, 4 bytes each, B,G,R,A order, top-down rows.
 * on:       1 = closed lock on red (blocking), 0 = open lock on grey
 * progress: 0..1, draws the hold ring (button only)
 * small:    1 = tray/icon style (no white rim, bigger lock, no keyhole)
 * premul:   1 = premultiplied alpha (UpdateLayeredWindow), 0 = straight (icons) */
static void kl_draw_lock(unsigned char *out, int s, int on, float progress,
                         int small, int premul) {
    const float TAU = 6.2831853f;
    float R = s * 0.5f, pw = 1.0f / R;
    float bgR, bgG, bgB;
    if (on) { bgR = 0.83f; bgG = 0.18f; bgB = 0.18f; }   /* red */
    else    { bgR = 0.38f; bgG = 0.49f; bgB = 0.55f; }   /* blue-grey */
    float diskR = small ? 0.98f : 0.86f;
    float k = small ? 1.15f : 1.0f; /* lock scale */
    float pw2 = pw / k;

    for (int y = 0; y < s; y++) {
        for (int x = 0; x < s; x++) {
            float u = (x + 0.5f - R) / R, v = (y + 0.5f - R) / R;
            kl_px p = {0, 0, 0, 0};

            if (!small) /* white rim so it stands out on any wallpaper */
                kl_over(&p, 1, 1, 1, 0.95f * kl_cov(kl_sd_circle(u, v, 0, 0, 0.97f), pw));
            kl_over(&p, bgR, bgG, bgB, kl_cov(kl_sd_circle(u, v, 0, 0, diskR), pw));

            if (!small && progress > 0) {
                float c = kl_cov(fabsf(kl_len(u, v) - 0.74f) - 0.065f, pw);
                kl_over(&p, 1, 1, 1, 0.30f * c);              /* track */
                float a = atan2f(u, -v);                       /* 0 at top, clockwise */
                if (a < 0) a += TAU;
                if (a <= progress * TAU) kl_over(&p, 1.0f, 0.84f, 0.31f, c); /* amber */
            }

            /* padlock */
            float lu = u / k, lv = v / k;
            float body = kl_sd_roundbox(lu, lv, 0, 0.16f, 0.34f, 0.26f, 0.08f);
            float cy = on ? -0.12f : -0.28f, r = 0.20f, t = 0.065f;
            float arc = (lv <= cy) ? fabsf(kl_len(lu, lv - cy) - r) - t : 1e9f;
            float legL = kl_sd_segment(lu, lv, -r, cy, -r, -0.02f) - t;
            float legR = on ? kl_sd_segment(lu, lv, r, cy, r, -0.02f) - t
                            : kl_sd_segment(lu, lv, r, cy, r, cy + 0.05f) - t;
            float lock = fminf(body, fminf(arc, fminf(legL, legR)));
            kl_over(&p, 1, 1, 1, kl_cov(lock, pw2));

            if (!small) { /* keyhole */
                float kh = fminf(kl_sd_circle(lu, lv, 0, 0.11f, 0.06f),
                                 kl_sd_roundbox(lu, lv, 0, 0.20f, 0.025f, 0.08f, 0.01f));
                kl_over(&p, bgR, bgG, bgB, kl_cov(kh, pw2) * kl_cov(body, pw2));
            }

            unsigned char *o = out + ((size_t)y * s + x) * 4;
            float a = p.a;
            float rr = p.r, gg = p.g, bb = p.b;
            if (!premul && a > 0) { rr /= a; gg /= a; bb /= a; }
            o[0] = (unsigned char)(kl_clamp(bb, 0, 1) * 255.0f + 0.5f);
            o[1] = (unsigned char)(kl_clamp(gg, 0, 1) * 255.0f + 0.5f);
            o[2] = (unsigned char)(kl_clamp(rr, 0, 1) * 255.0f + 0.5f);
            o[3] = (unsigned char)(kl_clamp(a, 0, 1) * 255.0f + 0.5f);
        }
    }
}

#endif
