/* PONYHOF switch and key sprites, rendered offline with the knobs' light (tools/knobsprites.c): the rocker caps in
 * their colours (2 and 3 positions, across or upright), the chorus's yellow keys, the sequencer's red keys of clear
 * moulded plastic (lit from below or dark). Seen a little from in front, the softbox up left.
 *   partsprites rocker W H n pos vert colour out | key W H down out | pad W H lit out
 * W, H: the cap in panel units; the sprite is (W + 2M) x (H + 2M) units at S px per unit, raw RGBA. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define S 8.0f
#define M 4.0f
#define SS 3
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float sstep(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static float hash2(int a, int b) { unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
static float vnoise(float x, float y, int s)
{
    int ix = (int)floorf(x), iy = (int)floorf(y); float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = hash2(ix + s * 101, iy), b = hash2(ix + 1 + s * 101, iy), c = hash2(ix + s * 101, iy + 1), d = hash2(ix + 1 + s * 101, iy + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

enum { T_ROCKER, T_KEY, T_PAD, T_JACK };
enum { M_NONE, M_HOLE, M_CAP, M_CHROME };
static int type, n = 2, pos = 0, vert = 0, down = 0, lit = 0, var = 0;
static float glowK = 1.0f, ledK = 1.0f, ledDx = 0.0f, ledDy = 0.0f, hue = 0.0f;
static float W, H, col[3];
const float K = 0.14f;   /* (more from above than the knobs: the switches sit flat) */

static float roundTop(float d, float bev) { if (d <= 0) return 0; if (d >= bev) return 1; float t = 1 - d / bev; return sqrtf(fmaxf(0, 1 - t * t)); }

/* height (panel units, 0 = the panel) and material at a point (x right, y up, the cap's centre at 0) */
static float height(float x, float y, int *mat)
{
    float hw = W * 0.5f, hh = H * 0.5f;
    float dx = hw - fabsf(x), dy = hh - fabsf(y);
    *mat = M_NONE;
    if (type == T_ROCKER) {
        /* the slot round the cap */
        if (dx < -1.6f || dy < -1.6f) return 0;
        float d = fminf(dx, dy) - 0.5f;          /* (the cap a hair inside the slot) */
        if (d <= 0) { *mat = M_HOLE; return -2.0f; }
        *mat = M_CAP;
        float L = vert ? H : W, Wd = vert ? W : H;
        float t = (vert ? -y : x) / (L * 0.5f);   /* -1 .. 1 along the rocker (upright: top to bottom) */
        float hgt;
        if (n == 2) {
            float s = pos ? 1.0f : -1.0f;          /* the end pressed in */
            float a = t * s;                       /* > 0: the pressed half */
            float hi = 0.80f * Wd, mid = 0.34f * Wd, lo = 0.26f * Wd;
            hgt = a < 0 ? mid + (hi - mid) * powf(-a, 1.15f) : mid - (mid - lo) * a;
        } else {
            float c = -2.0f / 3.0f + (float)pos * (2.0f / 3.0f);   /* the pressed third's middle */
            float dd = fabsf(t - c);
            hgt = dd < 1.0f / 3.0f ? 0.20f * Wd : 0.24f * Wd + 0.20f * Wd * (dd - 1.0f / 3.0f) / (4.0f / 3.0f);
            /* (the creases between the thirds) */
            for (int k = 1; k < 3; k++) { float e = fabsf(t - (-1.0f + k * 2.0f / 3.0f)); hgt -= 0.025f * Wd * expf(-(e * L * 0.5f / 0.5f) * (e * L * 0.5f / 0.5f)); }
        }
        return hgt * roundTop(d, 0.10f * Wd) + 0.0f;
    }
    if (type == T_KEY) {
        if (dx < -1.4f || dy < -1.4f) return 0;
        float d = fminf(dx, dy) - 0.5f;
        if (d <= 0) { *mat = M_HOLE; return -2.0f; }
        *mat = M_CAP;
        float top = (down ? 0.13f : 0.20f) * W;
        return top * roundTop(d, 0.07f * W);
    }
    if (type == T_JACK) {   /* a chromed hex nut, its collar, the socket's hole */
        float R = W * 0.5f, r = sqrtf(x * x + y * y), ph = atan2f(y, x);
        float hexR = R * 0.98f * cosf(3.14159f / 6) / cosf(fmodf(ph + 3.14159f * 4 + 3.14159f / 6, 3.14159f / 3) - 3.14159f / 6);
        if (r > hexR) return 0;
        *mat = M_CHROME;
        if (r < R * 0.38f) { *mat = M_HOLE; return R * 0.05f; }
        if (r < R * 0.46f) return R * 0.30f - R * 0.10f * sstep(0.38f * R, 0.46f * R, r) * 0.0f;      /* the sleeve's lip */
        if (r < R * 0.66f) return R * 0.36f * roundTop(R * 0.66f - r, R * 0.05f) + R * 0.0f;        /* the collar */
        float d = hexR - r;
        return R * 0.20f * roundTop(d, R * 0.10f);                                                     /* the nut, chamfered */
    }
    /* a red key / pad: a clear block in its slot */
    if (dx < -1.3f || dy < -1.3f) return 0;     /* (a thin gap to the panel, not a bezel: the key sits in the panel) */
    float d = fminf(dx, dy) - 0.35f;
    if (d <= 0) { *mat = M_HOLE; return -2.0f; }
    *mat = M_CAP;
    float top = (down ? 0.20f : 0.28f) * fminf(W, H);
    return top * roundTop(d, 0.035f * fminf(W, H) + 0.4f);
}

static float env(float rx, float ry, float rz)
{
    float k1x = -0.80f, k1y = 0.30f, k1z = 0.52f;
    float l = sqrtf(k1x * k1x + k1y * k1y + k1z * k1z); k1x /= l; k1y /= l; k1z /= l;
    float c1 = rx * k1x + ry * k1y + rz * k1z;
    float key = 12.0f * sstep(0.92f, 0.975f, c1) + 0.20f * sstep(0.55f, 0.90f, c1);
    float f2x = 0.70f, f2y = -0.55f, f2z = 0.45f;
    l = sqrtf(f2x * f2x + f2y * f2y + f2z * f2z); f2x /= l; f2y /= l; f2z /= l;
    float fill = 0.9f * sstep(0.90f, 0.97f, rx * f2x + ry * f2y + rz * f2z);
    float ceil = 0.006f + 0.06f * sstep(0.0f, 1.0f, -rx * 0.5f + ry * 0.8f) * sstep(0.3f, 0.8f, rz);
    float strip = 2.5f * sstep(0.50f, 0.60f, ry) * sstep(0.85f, 0.75f, ry) * sstep(0.30f, 0.40f, rz) * sstep(0.85f, 0.70f, rz) * sstep(0.75f, 0.2f, fabsf(rx + 0.2f));
    float floorRefl = 0.030f * sstep(0.05f, -0.35f, rz);   /* (the panel's grey, seen in the gloss below the rim) */
    return key + fill + ceil + strip + floorRefl;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 1;
    const char *out;
    if (!strcmp(argv[1], "rocker")) {
        type = T_ROCKER; W = atof(argv[2]); H = atof(argv[3]); n = atoi(argv[4]); pos = atoi(argv[5]); vert = atoi(argv[6]);
        unsigned c = (unsigned)strtoul(argv[7], 0, 16);
        for (int k = 0; k < 3; k++) col[k] = powf((float)((c >> (16 - 8 * k)) & 255) / 255.0f, 2.2f);
        out = argv[8];
    } else if (!strcmp(argv[1], "key")) {
        type = T_KEY; W = atof(argv[2]); H = atof(argv[3]); down = atoi(argv[4]); out = argv[5];
        col[0] = powf(0.98f, 2.2f); col[1] = powf(0.74f, 2.2f); col[2] = powf(0.10f, 2.2f);
    } else if (!strcmp(argv[1], "jack")) {
        type = T_JACK; W = H = atof(argv[2]); out = argv[3];
    } else {
        type = T_PAD; W = atof(argv[2]); H = atof(argv[3]); lit = atoi(argv[4]); out = argv[5];
        var = argc > 6 ? atoi(argv[6]) : 0;   /* each key its own: the LED's strength and place, the tint, the moulding */
        ledK = 0.45f + 0.85f * hash2(var, 1); ledDx = (hash2(var, 2) - 0.5f) * 0.07f; ledDy = (hash2(var, 3) - 0.5f) * 0.05f;
        hue = (hash2(var, 4) - 0.5f) * 0.5f;
        glowK = 0.70f + 0.55f * hash2(var, 5);
    }
    const int PW = (int)((W + 2 * M) * S), PH = (int)((H + 2 * M) * S);
    float *img = calloc((size_t)PW * PH * 4, sizeof(float));
    const float HMAX = fmaxf(W, H) * 0.5f;
    const float vl = sqrtf(K * K + 1), vy = -K / vl, vz = 1 / vl;
    for (int j = 0; j < PH; j++)
        for (int i = 0; i < PW; i++) {
            float acc[4] = { 0, 0, 0, 0 };
            for (int sj = 0; sj < SS; sj++)
                for (int si = 0; si < SS; si++) {
                    float sx = ((float)i + (si + 0.5f) / SS) / S - (W * 0.5f + M);
                    float sy = (H * 0.5f + M) - ((float)j + (sj + 0.5f) / SS) / S;
                    /* march down from above: a point at height h shows K*h higher */
                    int mat = M_NONE; float hit = -99, prev = HMAX;
                    for (int st = 0; st <= 200; st++) {
                        float hh = HMAX - (HMAX + 2.0f) * (float)st / 200.0f;
                        int m; float hs = height(sx, sy - K * hh, &m);
                        if (hs >= hh) {
                            float lo = hh, hi2 = prev;
                            for (int it = 0; it < 10; it++) { float mm = 0.5f * (lo + hi2); int m2; if (height(sx, sy - K * mm, &m2) >= mm) lo = mm; else hi2 = mm; }
                            hit = lo; height(sx, sy - K * hit, &mat);
                            break;
                        }
                        prev = hh;
                    }
                    if (mat == M_NONE) continue;          /* the panel: left to the app */
                    float x = sx, y = sy - K * hit;
                    float c[3];
                    if (mat == M_HOLE) {                  /* the slot: black (the pads: a dark grey bezel) */
                        c[0] = c[1] = c[2] = type == T_PAD ? 0.0025f : 0.004f;
                    } else {
                        const float e = 0.5f / S;
                        int m2;
                        float hx1 = height(x + e, y, &m2), hx0 = height(x - e, y, &m2), hy1 = height(x, y + e, &m2), hy0 = height(x, y - e, &m2);
                        float nx = -(hx1 - hx0) / (2 * e), ny = -(hy1 - hy0) / (2 * e), nz = 1;
                        float nl = sqrtf(nx * nx + ny * ny + nz * nz); nx /= nl; ny /= nl; nz /= nl;
                        float nv = fmaxf(0.0f, ny * vy + nz * vz);
                        float rx = 2 * nv * nx, ry = 2 * nv * ny - vy, rz = 2 * nv * nz - vz;
                        float fr = 0.045f + 0.955f * powf(1 - nv, 5);
                        float dif = fmaxf(0, nx * -0.62f + ny * 0.40f + nz * 0.68f);
                        float side = 1.0f - nz;            /* (the walls: shade) */
                        if (mat == M_CHROME) {
                            /* chrome: the room in it; the lamp hard, a soft bright ceiling, a dark floor */
                            float e1 = env(rx, ry, rz);
                            float room = 0.10f + 0.55f * sstep(-0.2f, 0.9f, rz) + 0.25f * sstep(0.2f, 1.0f, ry);
                            float m = 0.80f * (e1 * 0.6f + room) * (0.92f + 0.08f * hash2((int)(x * 40), (int)(y * 40)));
                            for (int k = 0; k < 3; k++) c[k] = m * (k == 2 ? 1.02f : k == 0 ? 0.97f : 1.0f);
                        } else
                        if (type == T_PAD) {
                            /* clear red plastic on an LED, from above (after the photos): a bright cloudy inner square,
                               zigzag moulding down its left and right sides, a darker red band round it, a thin dark
                               outline; the LED a small yellow-green point high in the middle. Bright parts turn a
                               little pink. Off: smoked dark red glass. */
                            float u = (x + W * 0.5f) / W, v = (y + H * 0.5f) / H;
                            float mn = fminf(W, H);
                            float bw = 0.15f * mn;                                     /* the band's width (units) */
                            float zz = 0.035f * mn * (fabsf(fmodf(v * H / mn * 8.0f + 10.0f, 1.0f) - 0.5f) * 2.0f);
                            float inX = fminf(u * W - bw - zz, (1 - u) * W - bw - zz);
                            float inY = fminf(v * H - bw * 0.8f, (1 - v) * H - bw * 0.8f);
                            float inner = fminf(inX, inY) / mn;
                            float win = sstep(-0.012f, 0.012f, inner);
                            float outer = fminf(fminf(u, 1 - u) * W, fminf(v, 1 - v) * H) / mn;
                            float lip = sstep(0.0f, 0.03f, outer);
                            float cloud = vnoise(u * W / mn * 3.0f, v * H / mn * 3.0f, 11 + var * 7) * 0.6f + vnoise(u * W / mn * 8.0f, v * H / mn * 8.0f, 13 + var * 5) * 0.4f;
                            float streak = vnoise(u * W / mn * 18.0f, v * 2.0f, 7 + var * 3);
                            float ex2 = (u - 0.5f - ledDx) * W / mn, ey2 = (v - 0.74f - ledDy) * H / mn;
                            float d2 = ex2 * ex2 + ey2 * ey2;
                            float core = expf(-d2 / 0.0030f), halo = expf(-d2 / 0.016f);
                            float I;
                            if (lit) {
                                float glowc = expf(-d2 / 0.12f) * ledK;
                                float window = 0.22f + 0.22f * cloud + 0.08f * streak + 0.75f * glowc + 0.6f * halo;
                                float band = 0.11f + 0.06f * streak + 0.16f * glowc;
                                I = (win * window + (1 - win) * band) * (0.30f + 0.70f * lip) + 0.45f * side;
                            } else {
                                float window = 0.035f + 0.025f * cloud;
                                float band = 0.022f;
                                I = (win * window + (1 - win) * band) * (0.5f + 0.5f * lip) + 0.03f * side;
                            }
                            I *= lit ? glowK : (0.6f + 0.8f * (glowK - 0.70f) / 0.55f);
                            float pk = fmaxf(0.0f, I - 0.6f);                             /* (bright: toward pink) */
                            float em[3] = { 0.06f * I + 0.25f * pk, 0.78f * I + 0.20f * pk, 1.0f * I + 0.15f * pk };   /* (cyan: the one light colour) */
                            if (lit) { float lk = ledK * ledK; em[0] += (1.2f + 0.3f * hue) * core * lk; em[1] += 1.7f * core * lk + 0.10f * halo * ledK; em[2] += 1.8f * core * lk; }
                            else { em[0] += 0.05f * core; em[1] += 0.05f * core; }
                            if (!lit) {   /* off: smoked, nearly black glass; only a hint of red deep in it */
                                float g0 = 0.048f + 0.008f * cloud - 0.008f * (1 - win) + 0.010f * side;
                                em[0] = g0 * 0.95f; em[1] = g0 * 1.0f; em[2] = g0 * 1.12f;   /* (slate grey, as in the photo with the lights off) */
                            }
                            float spec = fr * env(rx, ry, rz) * (lit ? 0.45f : 0.9f);
                            for (int k = 0; k < 3; k++) c[k] = em[k] + spec;
                        } else {
                            float gloss = type == T_KEY ? 0.40f : 0.30f;          /* (the yellow keys: satin) */
                            float spec = fr * env(rx, ry, rz) * gloss;
                            if (type == T_KEY) spec += 0.05f * sstep(0.6f, 1.0f, nz) * (0.6f + 0.4f * (-x / W + y / H + 1.0f) * 0.5f);
                            for (int k = 0; k < 3; k++) c[k] = col[k] * (0.35f + 0.95f * dif) * (1.0f - 0.35f * side) + spec;
                        }
                    }
                    for (int k = 0; k < 3; k++) acc[k] += c[k];
                    acc[3] += 1;
                }
            float *o = &img[((size_t)j * PW + i) * 4];
            if (acc[3] > 0) for (int k = 0; k < 3; k++) o[k] = acc[k] / acc[3];
            o[3] = acc[3] / (SS * SS);
        }
    FILE *f = fopen(out, "wb");
    fprintf(f, "%d %d\n", PW, PH);
    for (int p = 0; p < PW * PH; p++) {
        unsigned char q[4];
        for (int k = 0; k < 3; k++) { float v = img[p * 4 + k]; v = v / (1 + 0.25f * v); v = powf(clampf(v, 0, 1), 1 / 2.2f); q[k] = (unsigned char)lrintf(v * 255); }
        q[3] = (unsigned char)lrintf(clampf(img[p * 4 + 3], 0, 1) * 255);
        fwrite(q, 1, 4, f);
    }
    fclose(f);
    return 0;
}
