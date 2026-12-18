/* PONYHOF knob sprites, rendered offline (like KONSEQUENT 73's res/moogcap*.png): glossy black phenolic, spun
 * aluminium cap, a studio softbox top left.  Writes raw RGBA (N x N) to stdout files; tools/knobsprites.py packs PNGs.
 *   kind 0  small Moog knob        kind 1  big Moog knob on its flared skirt        kind 2  chicken head (6 positions)
 * build: gcc -O3 -march=native -ffast-math tools/knobsprites.c -o /tmp/ks -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N 400            /* sprite edge (px); the footprint's diameter is N / 1.14, as KONSEQUENT draws it */
#define SS 3
static const float FOOT = 1.14f;
static int kind; static float pa; static float HS, HMAX, K = 0.36f, YOFF;   /* chicken head: pointer angle from up, clockwise */

static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float sstep(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static float hash2(int a, int b) { unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f; }

/* material ids */
enum { M_NONE, M_BLACK, M_ALU, M_CREAM };

/* a rounded top: 1 inside, falling like a quarter circle over the last `bev` of the distance d (d > 0 inside) */
static float roundTop(float d, float bev) { if (d <= 0) return -1; if (d >= bev) return 1; float t = 1 - d / bev; return sqrtf(fmaxf(0, 1 - t * t)); }

/* the chicken head's outline as a signed distance (positive inside), in its own frame: u along the pointer */
static float chickenSdf(float u, float v)
{
    float av = fabsf(v), d;
    /* the hub */
    float hub = 0.40f - sqrtf(u * u + v * v);
    /* the wing: half width along u, narrowing to the tip, widening to the ears at the back */
    float w;
    if (u >= 0) w = 0.05f + 0.17f * (1 - u / 0.97f);
    else w = 0.22f + 0.12f * sstep(0.0f, -0.48f, u);
    float uEnd = -0.64f + 0.07f * expf(-(av / 0.075f) * (av / 0.075f));     /* the notch between the two ears */
    float side = w - av, tip = 0.97f - u, back = u - uEnd;
    d = fminf(side, fminf(tip, back));
    if (back < 0.06f && side < 0.06f) {   /* round the ears' corners */
        float a = 0.06f - back, b = 0.06f - side; d = 0.06f - sqrtf(a * a + b * b);
    }
    return fmaxf(d, hub);
}

/* height and material at a point (y up, footprint radius 1) */
static float height(float x, float y, int *mat, float *extra)
{
    float r = sqrtf(x * x + y * y), ph = atan2f(y, x);
    *mat = M_NONE; *extra = 0;
    if (kind == 0) {
        float rB = 0.955f + 0.011f * cosf(9 * ph);
        if (r > rB) return -1;
        *mat = M_BLACK;
        if (r < 0.585f) { *mat = M_ALU; return 1.0f; }
        if (r < 0.61f) return 0.985f - 0.02f * sstep(0.585f, 0.60f, r);       /* the chamfer around the cap */
        float t = (r - 0.61f) / (rB - 0.61f);
        return 0.98f * sqrtf(fmaxf(0, 1 - powf(t, 1.7f)));
    }
    if (kind == 1) {
        float rS = 0.985f + 0.006f * cosf(22 * ph);
        if (r > rS) return -1;
        *mat = M_BLACK;
        float rB = 0.80f + 0.010f * cosf(10 * ph);
        if (r > rB) {   /* the flared skirt */
            float t = (r - rB) / (rS - rB);
            float h = 0.17f - 0.12f * t;
            *extra = sstep(0.05f, 0.0f, r - rB);   /* (occlusion at the body's foot) */
            return h * roundTop(rS - r, 0.02f);
        }
        if (r < 0.535f) { *mat = M_ALU; return 1.0f; }
        if (r < 0.56f) return 0.985f - 0.02f * sstep(0.535f, 0.55f, r);
        float t = (r - 0.56f) / (rB - 0.56f);
        return 0.25f + 0.73f * sqrtf(fmaxf(0, 1 - powf(t, 2.6f)));
    }
    /* chicken head */
    if (r > 0.99f) return -1;
    float s = sinf(pa), c = cosf(pa);
    float u = x * s + y * c, v = x * c - y * s;
    float d = chickenSdf(u, v);
    *mat = M_BLACK;
    float skirt = (0.24f - 0.20f * r) * roundTop(0.99f - r, 0.03f);
    if (d <= 0) {
        *extra = expf(d / 0.05f);   /* the wing's contact shadow on the skirt */
        return skirt;
    }
    if (r < 0.265f) { *mat = M_ALU; return 0.70f; }
    if (r < 0.285f) return 0.69f;
    float top = 0.68f - 0.16f * sstep(0.30f, 0.97f, u);   /* the wing slopes down toward its tip */
    float wv = u >= 0 ? 0.05f + 0.17f * (1 - u / 0.97f) : 0.22f + 0.12f * sstep(0.0f, -0.48f, u);
    float crown = r < 0.40f ? 0.0f : 0.10f * (1.0f - clampf((v / wv) * (v / wv), 0, 1));   /* the wing's back is crowned */
    float h = skirt + (top + crown - skirt) * roundTop(d, 0.05f);
    if (u > 0.33f && u < 0.90f && fabsf(v) < 0.024f - 0.012f * sstep(0.6f, 0.9f, u) && d > 0.03f) *mat = M_CREAM;
    return h;
}

/* the studio: a softbox top left, a weak strip low right, a dim ceiling */
static float env(float rx, float ry, float rz)
{
    float k1x = -0.80f, k1y = 0.30f, k1z = 0.52f;          /* key: up-left, 34 deg over the panel */
    float l = sqrtf(k1x * k1x + k1y * k1y + k1z * k1z); k1x /= l; k1y /= l; k1z /= l;
    float c1 = rx * k1x + ry * k1y + rz * k1z;
    float key = 12.0f * sstep(0.92f, 0.975f, c1) + 0.20f * sstep(0.55f, 0.90f, c1);
    float f2x = 0.70f, f2y = -0.55f, f2z = 0.45f;
    l = sqrtf(f2x * f2x + f2y * f2y + f2z * f2z); f2x /= l; f2y /= l; f2z /= l;
    float c2 = rx * f2x + ry * f2y + rz * f2z;
    float fill = 0.9f * sstep(0.90f, 0.97f, c2);
    float ceil = 0.006f + 0.06f * sstep(0.0f, 1.0f, -rx * 0.5f + ry * 0.8f) * sstep(0.3f, 0.8f, rz);
    float strip = 2.5f * sstep(0.50f, 0.60f, ry) * sstep(0.85f, 0.75f, ry) * sstep(0.30f, 0.40f, rz) * sstep(0.85f, 0.70f, rz) * sstep(0.75f, 0.2f, fabsf(rx + 0.2f));
    float floorRefl = 0.030f * sstep(0.05f, -0.35f, rz);   /* (the panel's grey, seen in the gloss below the rim) */
    return key + fill + ceil + strip + floorRefl;
}

int main(int argc, char **argv)
{
    if (argc < 3) return 1;
    kind = atoi(argv[1]);
    pa = argc > 3 ? (float)atof(argv[3]) : 0.0f;
    static float img[N * N * 4];
    const float px = 2.0f * FOOT / N;           /* footprint units per pixel */
    const float LA = -0.55f, LB = 0.62f;        /* key azimuth (for the spun metal) */
    const float la = atan2f(LB, LA);
    HS = kind == 0 ? 0.62f : kind == 1 ? 0.62f : 0.48f; HMAX = HS * 1.02f; YOFF = -0.5f * K * HS * 0.6f;
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            float acc[4] = { 0, 0, 0, 0 };
            for (int sj = 0; sj < SS; sj++)
                for (int si = 0; si < SS; si++) {
                    float sx = ((float)i + (si + 0.5f) / SS) * px - FOOT;
                    float sy = FOOT - ((float)j + (sj + 0.5f) / SS) * px - YOFF;
                    /* the camera a little in front: a point at height H shows K*H higher on the screen */
                    int mat = M_NONE; float ex = 0, x = sx, y = sy, h = -1, H = HMAX;
                    const int ST = 160;
                    float prevH = HMAX;
                    for (int st = 0; st <= ST; st++) {
                        H = HMAX * (1.0f - (float)st / ST);
                        float hh = height(sx, sy - K * H, &mat, &ex) * HS;
                        if (mat != M_NONE && hh >= H) {
                            float lo = H, hi = prevH;     /* refine */
                            for (int it = 0; it < 10; it++) {
                                float m = 0.5f * (lo + hi);
                                float hm = height(sx, sy - K * m, &mat, &ex) * HS;
                                if (mat != M_NONE && hm >= m) lo = m; else hi = m;
                            }
                            H = lo; h = height(sx, sy - K * H, &mat, &ex);
                            break;
                        }
                        prevH = H; mat = M_NONE;
                    }
                    if (mat == M_NONE || h < 0) continue;
                    x = sx; y = sy - K * H;
                    const float e = px * 0.35f;
                    int m2; float e2;
                    float hx1 = height(x + e, y, &m2, &e2), hx0 = height(x - e, y, &m2, &e2);
                    float hy1 = height(x, y + e, &m2, &e2), hy0 = height(x, y - e, &m2, &e2);
                    if (hx1 < 0) hx1 = 0; if (hx0 < 0) hx0 = 0; if (hy1 < 0) hy1 = 0; if (hy0 < 0) hy0 = 0;
                    float nx = -(hx1 - hx0) * HS / (2 * e), ny = -(hy1 - hy0) * HS / (2 * e), nz = 1;
                    float nl = sqrtf(nx * nx + ny * ny + nz * nz); nx /= nl; ny /= nl; nz /= nl;
                    float vl = sqrtf(K * K + 1), vx = 0, vy = -K / vl, vz = 1 / vl;
                    float nv = fmaxf(0.0f, nx * vx + ny * vy + nz * vz);
                    float rx = 2 * nv * nx - vx, ry = 2 * nv * ny - vy, rz = 2 * nv * nz - vz;
                    float fr = 0.045f + 0.955f * powf(1 - nv, 5);
                    float occ = 1 - 0.55f * ex;
                    float col[3];
                    if (mat == M_ALU) {
                        float rr = sqrtf(x * x + y * y), ph = atan2f(y, x);
                        float cone = powf(fabsf(cosf(ph - la)), 1.6f);
                        float ring = (hash2((int)(rr * 900), 7) - 0.5f) * 0.05f + (hash2((int)(rr * 260), 3) - 0.5f) * 0.035f;
                        float b = 0.50f + 0.40f * cone + ring + 0.06f * (1 - rr / 0.6f);
                        col[0] = b * 0.97f; col[1] = b * 0.985f; col[2] = b * 1.0f;
                    } else {
                        float base = mat == M_CREAM ? 0.70f : 0.0035f;
                        float dif = fmaxf(0, nx * -0.55f + ny * 0.62f + nz * 0.56f);
                        float spec = fr * env(rx, ry, rz);
                        for (int k = 0; k < 3; k++) {
                            float a = base * (mat == M_CREAM ? (k == 0 ? 1.0f : k == 1 ? 0.96f : 0.84f) : 1.0f);
                            col[k] = (a * (0.25f + 0.85f * dif) + spec) * occ;
                        }
                    }
                    for (int k = 0; k < 3; k++) acc[k] += col[k];
                    acc[3] += 1;
                }
            float *o = &img[(j * N + i) * 4];
            if (acc[3] > 0) for (int k = 0; k < 3; k++) o[k] = acc[k] / acc[3];
            o[3] = acc[3] / (SS * SS);
        }
    FILE *f = fopen(argv[2], "wb");
    for (int p = 0; p < N * N; p++) {
        unsigned char q[4];
        for (int k = 0; k < 3; k++) { float v = img[p * 4 + k]; v = v / (1 + 0.25f * v); v = powf(clampf(v, 0, 1), 1 / 2.2f); q[k] = (unsigned char)lrintf(v * 255); }
        q[3] = (unsigned char)lrintf(clampf(img[p * 4 + 3], 0, 1) * 255);
        fwrite(q, 1, 4, f);
    }
    fclose(f);
    return 0;
}
