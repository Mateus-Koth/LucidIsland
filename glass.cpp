#include "glass.h"
#include <cstring>
#include <smmintrin.h>
using std::max; using std::min;
static const float KD = 1 / 64.f, KR = 1 / 32768.f, KE = 1 / 255.f, KS = .30f / 255;      // escalas dos mapas compactos
static inline float cl(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
static inline uint32_t pack(float r, float g, float b, float a) {
    return (uint32_t)(a * 255 + .5f) << 24 | (uint32_t)(r * 255 + .5f) << 16 | (uint32_t)(g * 255 + .5f) << 8 | (uint32_t)(b * 255 + .5f);
}
static inline float sdRR(float px, float py, float hw, float hh, float r, float& nx, float& ny) {
    float ax = std::fabs(px) - (hw - r), ay = std::fabs(py) - (hh - r);
    float sxn = px < 0 ? -1.f : 1.f, syn = py < 0 ? -1.f : 1.f;
    if (ax > 0 && ay > 0) { float l = std::sqrt(ax * ax + ay * ay) + 1e-6f; nx = ax / l * sxn; ny = ay / l * syn; return l - r; }
    if (ax > ay) { nx = sxn; ny = 0; return ax - r; }
    nx = 0; ny = syn; return ay - r;
}
// Perfil da lente: borda convexa (squircle) + lei de Snell, n = 1.5
static float LENS[257];
static bool lensInit() {
    for (int i = 0; i <= 256; i++) {
        float t = max(i / 256.f, 0.004f), u = 1 - t, u4 = u * u * u * u;
        float f = std::pow(1 - u4, 0.25f), sl = u * u * u * std::pow(1 - u4, -0.75f);
        float ti = std::atan(sl), tt = std::asin(std::sin(ti) / 1.5f);
        LENS[i] = (0.35f * f + 1.0f) * std::tan(ti - tt);
    }
    return true;
}
static bool lensOk = lensInit();

void Glass::shape(int w, int h, float x, float y, float ww, float hh, float r, float scale) {
    W = w; H = h; sx = x; sy = y; sw = ww; sh = hh; sr = max(min(r, min(ww, hh) / 2), .5f); sc = scale; y0 = max(0, (int)(sy - 9 * sc));
    size_t n = (size_t)W * H; dx.assign(n, 0); dy.assign(n, 0); rim.assign(n, 0); edge.assign(n, 0); cov.assign(n, 0); shd.assign(n, 0);
    base.assign(n, 0); blr.resize(n); raw.resize(n); cols(0, W);
}
std::vector<std::pair<int, int>> Glass::reshape(float x, float ww) {
    float ox = sx, oR = sx + sw; float cap = max(sr, sh / 2) + 3, pad = 15 * sc; sx = x; sw = ww; float nR = sx + sw; std::vector<std::pair<int, int>> v;
    int a0 = (int)(min(ox, sx) - pad), a1 = (int)(max(ox, sx) + cap) + 1, b0 = (int)(min(oR, nR) - cap), b1 = (int)(max(oR, nR) + pad) + 1;
    if (a1 >= b0) v.push_back({ max(a0, 0), min(b1, W) }); else { v.push_back({ max(a0, 0), min(a1, W) }); v.push_back({ max(b0, 0), min(b1, W) }); }
    for (auto& p : v) cols(p.first, p.second); return v;
}
void Glass::cols(int x0, int x1) {
    float hw = sw / 2, hh2 = sh / 2, cx = sx + hw, cy = sy + hh2, scale = sc;
    float band = min(hh2 * 0.78f, 17 * scale), D = band * 1.4f, soft = min(max(sr, band), min(hw, hh2));   // cantos retos: a lente curva mesmo assim, sem emenda na diagonal
    const float lx = -0.45f, ly = -0.893f; float cap = max(sr, hh2) + 2; int m0 = (int)std::ceil(sx + cap), m1 = (int)(sx + sw - cap);   // no miolo toda coluna e igual
    for (int j = y0; j < H; j++) for (int i = x0; i < x1; i++) {
        size_t k = (size_t)j * W + i;
        if (i > m0 && i < m1 && i > x0) { int e = min(m1, x1); auto rep = [&](auto& v) { std::fill(v.begin() + k, v.begin() + k + (e - i), v[k - 1]); }; rep(dx); rep(dy); rep(rim); rep(edge); rep(cov); rep(shd); i = e - 1; continue; }
        float nx, ny, tx, ty, px = i + .5f - cx, py = j + .5f - cy;
        float d = sdRR(px, py, hw, hh2, sr, tx, ty);
        cov[k] = (uint8_t)(cl(.5f - d) * 255 + .5f);
        if (d < .5f) {
            sdRR(px, py, hw, hh2, soft, nx, ny); float dep = max(-d, 0.f), t = dep / band;
            float m = 0;
            if (t < 1) { float q = t * 256; int qi = (int)q; m = lerp(LENS[qi], LENS[min(qi + 1, 256)], q - qi) * D; }
            dx[k] = (int16_t)std::lround(max(-32000.f, min(32000.f, -nx * m * 64))); dy[k] = (int16_t)std::lround(max(-32000.f, min(32000.f, -ny * m * 64)));
            float dl = nx * lx + ny * ly;                         // luz do canto superior esquerdo
            float spec = dl > 0 ? std::pow(dl, 1.6f) : 0.62f * std::pow(-dl, 2.2f);
            float line = std::exp(-std::pow(max(dep - .55f * scale, 0.f) / (.75f * scale), 2.f));
            float glow = std::exp(-dep / (4.5f * scale));
            rim[k] = (uint16_t)min((line * (.16f + .72f * spec) + glow * (.03f + .15f * spec)) * 32768, 65535.f);
            edge[k] = (uint8_t)(std::exp(-dep / (2.2f * scale)) * 255 + .5f);
        } else { dx[k] = dy[k] = rim[k] = edge[k] = 0; }
        float a, b, ds = sdRR(px, py - 2.f * scale, hw, hh2, sr, a, b);
        float s = max(ds, 0.f) / (4.2f * scale);
        float sv = .26f * std::exp(-s * s * .9f - s * .35f);
        float ex = min(min((float)i, (float)(W - 1 - i)), min((float)(j - y0), (float)(H - 1 - j))) / (3 * scale);
        sv *= cl(ex); shd[k] = sv < .003f ? 0 : (uint8_t)(sv / KS + .5f);
    }
}

static inline __m128i px4(uint32_t p) { return _mm_cvtepu8_epi32(_mm_cvtsi32_si128((int)p)); }
static inline uint32_t un4(__m128i v) { v = _mm_packus_epi32(v, v); return (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(v, v)); }
// media movel na horizontal: os 4 canais de uma vez
static void boxH(const uint32_t* s, uint32_t* d, int n, int r) {
    const __m128 inv = _mm_set1_ps(1.f / (2 * r + 1)); __m128i sum = _mm_setzero_si128(); auto at = [&](int i) { return px4(s[i < 0 ? 0 : i >= n ? n - 1 : i]); };
    for (int i = -r; i <= r; i++) sum = _mm_add_epi32(sum, at(i));
    for (int i = 0; i < n; i++) { d[i] = un4(_mm_cvtps_epi32(_mm_mul_ps(_mm_cvtepi32_ps(sum), inv))); sum = _mm_sub_epi32(_mm_add_epi32(sum, at(i + r + 1)), at(i - r)); }
}
// vertical linha a linha: anda na ordem da memoria em vez de pular de coluna em coluna
static void boxV(const uint32_t* s, uint32_t* d, int W, int H, int r) {
    static std::vector<int> acc; acc.assign((size_t)W * 4, 0); int* S = acc.data(); const float inv = 1.f / (2 * r + 1); auto row = [&](int y) { return (const uint8_t*)(s + (size_t)(y < 0 ? 0 : y >= H ? H - 1 : y) * W); };
    for (int y = -r; y <= r; y++) { const uint8_t* p = row(y); for (int i = 0; i < W * 4; i++) S[i] += p[i]; }
    for (int y = 0; y < H; y++) {
        const uint8_t *in = row(y + r + 1), *ou = row(y - r); uint8_t* o = (uint8_t*)(d + (size_t)y * W);
        for (int i = 0; i < W * 4; i++) { o[i] = (uint8_t)(int)(S[i] * inv + .5f); S[i] += in[i] - ou[i]; }
    }
}
void Glass::blurRaw(float rad) {
    static std::vector<uint32_t> t2; t2.resize(raw.size()); size_t o = (size_t)y0 * W; int h = H - y0;
    int r = (int)std::lround(rad * .6f);
    std::copy(raw.begin() + o, raw.end(), blr.begin() + o);
    if (r > 0) for (int p = 0; p < 2 + (r > 2); p++) { for (int y = y0; y < H; y++) boxH(&blr[(size_t)y * W], &t2[(size_t)y * W], W, r); boxV(&t2[o], &blr[o], W, h, r); }
    double L = 0; int n = 0;
    for (int y = (int)sy; y < sy + sh; y += 3) for (int x = (int)(sx + sr / 2); x < sx + sw - sr / 2; x += 5) {
        uint32_t p = blr[(size_t)y * W + x]; L += .2126 * (p >> 16 & 255) + .7152 * (p >> 8 & 255) + .0722 * (p & 255); n++;
    }
    if (n) lum = (float)(L / n / 255);
}
static inline void samp(const std::vector<uint32_t>& s, int W, int H, float x, float y, float* rgb) {
    x = x < 0 ? 0 : x > W - 1.001f ? W - 1.001f : x; y = y < 0 ? 0 : y > H - 1.001f ? H - 1.001f : y;
    int ix = (int)x, iy = (int)y; float fx = x - ix, fy = y - iy;
    const uint32_t* p = &s[(size_t)iy * W + ix]; __m128 FX = _mm_set1_ps(fx), a = _mm_cvtepi32_ps(px4(p[0])), b = _mm_cvtepi32_ps(px4(p[1])), c = _mm_cvtepi32_ps(px4(p[W])), d = _mm_cvtepi32_ps(px4(p[W + 1]));
    a = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), FX)); c = _mm_add_ps(c, _mm_mul_ps(_mm_sub_ps(d, c), FX)); a = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(c, a), _mm_set1_ps(fy)));
    alignas(16) float o[4]; _mm_store_ps(o, a); rgb[0] = o[2]; rgb[1] = o[1]; rgb[2] = o[0];
}
void Glass::build(const Style& s, float dark, float ex, int x0, int x1, bool rimOnly) {
    x1 = min(x1, W);
    float f = s.refr * ex, op = s.opac;
    float tr = s.r, tg = s.g, tb = s.b;
    if (s.neutral) { tr = lerp(.055f, 1, dark); tg = lerp(.06f, 1, dark); tb = lerp(.075f, 1, dark); }
    const float sat = 1.28f, I = 1 / 255.f;
    for (int y = y0; y < H; y++) {
        float v = cl((y + .5f - sy) / sh), grad = lerp(.05f, -.03f, v);
        for (int x = x0; x < x1; x++) {
            size_t k = (size_t)y * W + x; if (rimOnly && !dx[k] && !dy[k]) continue;      // no miolo nada muda quando so a refracao se anima
            float c = cov[k] * KE, sh_ = min(shd[k] * KS * s.shadow, 1.f);
            if (c <= 0) { base[k] = (uint32_t)(sh_ * 255 + .5f) << 24; continue; }
            float r, g, b, ax = dx[k] * KD * f, ay = dy[k] * KD * f;
            if (ax * ax + ay * ay < 9 && ax * ax + ay * ay > .1f) {   // desvio pequeno: a dispersao nao apareceria
                float B[3]; samp(blr, W, H, x + ax, y + ay, B); r = B[0] * I; g = B[1] * I; b = B[2] * I;
            } else if (ax * ax + ay * ay >= 9) {        // dispersao: cada cor refrata um pouco diferente
                float A[3], B[3], C[3];
                samp(blr, W, H, x + ax * .93f, y + ay * .93f, A); samp(blr, W, H, x + ax, y + ay, B); samp(blr, W, H, x + ax * 1.07f, y + ay * 1.07f, C);
                r = A[0] * I; g = B[1] * I; b = C[2] * I;
            } else { uint32_t p = blr[k]; r = (p >> 16 & 255) * I; g = (p >> 8 & 255) * I; b = (p & 255) * I; }
            float l = .2126f * r + .7152f * g + .0722f * b;
            r = lerp(l, r, sat); g = lerp(l, g, sat); b = lerp(l, b, sat);
            r = lerp(r, tr, op) + grad; g = lerp(g, tg, op) + grad; b = lerp(b, tb, op) + grad;
            float e = edge[k] * KE * .10f;             // leve sombra interna
            r = cl(r * (1 - e)); g = cl(g * (1 - e)); b = cl(b * (1 - e));
            float m = min(rim[k] * KR * s.rim, 1.f);
            r += (1 - r) * m; g += (1 - g) * m; b += (1 - b) * m;
            base[k] = pack(r * c, g * c, b * c, c + sh_ * (1 - c));
        }
    }
}
void Glass::release() {      // devolve a memoria enquanto as ilhas estao escondidas
    for (auto* v : { &raw, &blr, &base, &out }) { v->clear(); v->shrink_to_fit(); } auto z = [](auto& v) { v.clear(); v.shrink_to_fit(); }; z(dx); z(dy); z(rim); z(edge); z(cov); z(shd); W = H = 0;
}
void Glass::light(const Light& l, float dark) {
    if (l.a < .01f) return;
    float R = 78 * sc; float body = lerp(.15f, .22f, dark);
    int x0 = max(0, (int)(l.x - R)), x1 = min(W, (int)(l.x + R) + 1), y0 = max(0, (int)(l.y - R)), y1 = min(H, (int)(l.y + R) + 1);
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        size_t k = (size_t)y * W + x; float c = cov[k] * KE; if (c <= 0) continue;
        float d2 = ((x - l.x) * (x - l.x) + (y - l.y) * (y - l.y)) / (R * R); if (d2 >= 1) continue;
        float q = (1 - d2) * (1 - d2) * l.a; float add = min(q * (body + .75f * KE * edge[k]), .9f);
        uint32_t p = out[k]; float a = p >> 24, r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255, F = 255 * c;
        r += max(F - r, 0.f) * add; g += max(F - g, 0.f) * add; b += max(F - b, 0.f) * add;
        out[k] = (uint32_t)a << 24 | (uint32_t)(r + .5f) << 16 | (uint32_t)(g + .5f) << 8 | (uint32_t)(b + .5f);
    }
}
void Glass::pill(const Pill& p, float dark) {
    if (p.a < .01f) return;
    float hw = p.w / 2, hh = p.h / 2, r = max(min(min(hw, hh), p.r), 1.f), band = min(hh * .7f, 9 * sc);
    int x0 = max(0, (int)(p.x - hw - 2)), x1 = min(W, (int)(p.x + hw + 3)), y0 = max(0, (int)(p.y - hh - 2)), y1 = min(H, (int)(p.y + hh + 3));
    float fill = lerp(.20f, .38f, dark);
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        float nx, ny, d = sdRR(x + .5f - p.x, y + .5f - p.y, hw, hh, r, nx, ny), c = cl(.5f - d) * p.a;
        if (c <= 0) continue;
        size_t k = (size_t)y * W + x;
        float dep = max(-d, 0.f), t = dep / band, m = 0;
        if (t < 1) m = LENS[(int)(t * 256)] * band * .9f * p.a;
        float s[3]; uint32_t o = out[k];
        samp(base, W, H, x - nx * m, y - ny * m, s);
        float dl = nx * -.45f + ny * -.893f, sp = dl > 0 ? dl * dl : .5f * dl * dl;
        float rm = std::exp(-std::pow(max(dep - .4f * sc, 0.f) / (.7f * sc), 2.f)) * (.20f + .62f * sp);
        float w = min(fill + rm, 1.f), dk = dark * .10f * std::exp(-dep / (1.2f * sc));
        for (int q = 0; q < 3; q++) { s[q] += (255 - s[q]) * w; s[q] *= 1 - dk; }
        float R = lerp(o >> 16 & 255, s[0], c), G = lerp(o >> 8 & 255, s[1], c), B = lerp(o & 255, s[2], c), A = max((float)(o >> 24), max(R, max(G, B)));
        out[k] = (uint32_t)A << 24 | (uint32_t)R << 16 | (uint32_t)G << 8 | (uint32_t)B;
    }
}
void Glass::sprite(const Sprite& s, float cx, float cy, float scale, float al, float dark) {
    if (!s.ok() || al < .004f || scale < .02f) return;
    float w = s.w * scale, h = s.h * scale, ox = cx - w / 2, oy = cy - h / 2;
    if (std::fabs(scale - 1) < .002f) { ox = std::floor(ox + .5f); oy = std::floor(oy + .5f); w = s.w; h = s.h; scale = 1; }
    int x0 = max(0, (int)std::floor(ox)), x1 = min(W, (int)std::ceil(ox + w)), y0 = max(0, (int)std::floor(oy)), y1 = min(H, (int)std::ceil(oy + h));
    float tint = lerp(255, 22, dark), inv = 1 / scale;
    if (scale == 1) {      // tamanho natural: sem interpolar e pulando o que e transparente
        int dx0 = (int)ox, dy0 = (int)oy, T = (int)(tint + .5f), K = (int)(al * 256 + .5f);
        for (int y = y0; y < y1; y++) {
            const uint32_t* sp = &s.px[(size_t)(y - dy0) * s.w]; uint32_t* o = &out[(size_t)y * W];
            for (int x = x0; x < x1; x++) {
                uint32_t p = sp[x - dx0]; if (!p) continue; uint32_t q = o[x]; int A = (int)(p >> 24) * K >> 8, r0 = q >> 16 & 255, g0 = q >> 8 & 255, b0 = q & 255;
                if (s.lcd) { int r = (int)(p >> 16 & 255) * K >> 8, g = (int)(p >> 8 & 255) * K >> 8, b = (int)(p & 255) * K >> 8; r0 += (T - r0) * r / 255; g0 += (T - g0) * g / 255; b0 += (T - b0) * b / 255; o[x] = max(q >> 24, (uint32_t)A) << 24 | (uint32_t)r0 << 16 | (uint32_t)g0 << 8 | (uint32_t)b0; continue; }
                int ia = 255 - A, r, g, b; if (s.mask) r = g = b = T * A / 255; else { r = (int)(p >> 16 & 255) * K >> 8; g = (int)(p >> 8 & 255) * K >> 8; b = (int)(p & 255) * K >> 8; }
                o[x] = (uint32_t)min(A + (int)(q >> 24) * ia / 255, 255) << 24 | (uint32_t)min(r + r0 * ia / 255, 255) << 16 | (uint32_t)min(g + g0 * ia / 255, 255) << 8 | (uint32_t)min(b + b0 * ia / 255, 255);
            }
        }
        return;
    }
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        float u = (x + .5f - ox) * inv - .5f, v = (y + .5f - oy) * inv - .5f;
        int iu = (int)std::floor(u), iv = (int)std::floor(v); float fu = u - iu, fv = v - iv;
        float R = 0, G = 0, B = 0, A = 0;
        for (int q = 0; q < 4; q++) {
            int a = iu + (q & 1), b = iv + (q >> 1); float wt = (q & 1 ? fu : 1 - fu) * (q >> 1 ? fv : 1 - fv);
            if (wt < .0005f || a < 0 || b < 0 || a >= s.w || b >= s.h) continue;
            uint32_t p = s.px[(size_t)b * s.w + a]; A += wt * (p >> 24); R += wt * (p >> 16 & 255); G += wt * (p >> 8 & 255); B += wt * (p & 255);
        }
        A *= al; if (A < .4f) continue;
        if (s.lcd) {      // cada canal mistura com a propria cobertura
            size_t k = (size_t)y * W + x; uint32_t o = out[k]; float r0 = o >> 16 & 255, g0 = o >> 8 & 255, b0 = o & 255; R = R * al / 255; G = G * al / 255; B = B * al / 255; if (scale != 1) R = G = B = (R + G + B) / 3;
            out[k] = max(o >> 24, (uint32_t)A) << 24 | (uint32_t)(r0 + (tint - r0) * R + .5f) << 16 | (uint32_t)(g0 + (tint - g0) * G + .5f) << 8 | (uint32_t)(b0 + (tint - b0) * B + .5f); continue;
        }
        if (s.mask) R = G = B = tint * A / 255; else { R *= al; G *= al; B *= al; }
        size_t k = (size_t)y * W + x; uint32_t o = out[k]; float ia = 1 - A / 255;
        out[k] = (uint32_t)min(A + (o >> 24) * ia + .5f, 255.f) << 24 | (uint32_t)min(R + (o >> 16 & 255) * ia + .5f, 255.f) << 16 |
                 (uint32_t)min(G + (o >> 8 & 255) * ia + .5f, 255.f) << 8 | (uint32_t)min(B + (o & 255) * ia + .5f, 255.f);
    }
}
void Glass::dot(float cx, float cy, float w, float h, float al, float dark, uint32_t rgb, bool colored) {
    if (al < .01f) return;
    float tint = lerp(255, 22, dark), cr = tint, cg = tint, cb = tint;
    if (colored) { cr = rgb >> 16 & 255; cg = rgb >> 8 & 255; cb = rgb & 255; }
    int x0 = max(0, (int)(cx - w / 2 - 2)), x1 = min(W, (int)(cx + w / 2 + 3)), y0 = max(0, (int)(cy - h / 2 - 2)), y1 = min(H, (int)(cy + h / 2 + 3));
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        float nx, ny, a = cl(.5f - sdRR(x + .5f - cx, y + .5f - cy, w / 2, h / 2, min(w, h) / 2, nx, ny)) * al; if (a <= 0) continue;
        size_t k = (size_t)y * W + x; uint32_t o = out[k]; float ia = 1 - a;
        out[k] = (uint32_t)min(255 * a + (o >> 24) * ia + .5f, 255.f) << 24 | (uint32_t)(cr * a + (o >> 16 & 255) * ia) << 16 | (uint32_t)(cg * a + (o >> 8 & 255) * ia) << 8 | (uint32_t)(cb * a + (o & 255) * ia);
    }
}
