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
// Desfoque por media movel em inteiros de 16 bits: 8 valores por instrucao. "rows" linhas de uma vez, "p" passadas seguidas.
static inline __m128i two(const uint32_t* a, const uint32_t* b, int i) { return _mm_cvtepu8_epi16(_mm_unpacklo_epi32(_mm_cvtsi32_si128((int)a[i]), _mm_cvtsi32_si128((int)b[i]))); }
static void boxH2(const uint32_t* a, const uint32_t* b, uint32_t* oa, uint32_t* ob, int n, int r) {      // a e b ja vem com r + 1 pixels repetidos de cada lado
    const __m128i inv = _mm_set1_epi16((short)(65536 / (2 * r + 1) + 1)), half = _mm_set1_epi16((short)r); __m128i sum = half; for (int i = -r; i <= r; i++) sum = _mm_add_epi16(sum, two(a, b, i));
    for (int i = 0; i < n; i++) { __m128i v = _mm_mulhi_epu16(sum, inv); v = _mm_packus_epi16(v, v); oa[i] = (uint32_t)_mm_cvtsi128_si32(v); ob[i] = (uint32_t)_mm_extract_epi32(v, 1); sum = _mm_sub_epi16(_mm_add_epi16(sum, two(a, b, i + r + 1)), two(a, b, i - r)); }
}
static void boxV(const uint32_t* s, uint32_t* d, int W, int n, int H, int r) {      // W: passo entre linhas; n: colunas
    static std::vector<uint16_t> acc; acc.assign((size_t)n * 4 + 16, (uint16_t)r); uint16_t* S = acc.data(); const __m128i inv = _mm_set1_epi16((short)(65536 / (2 * r + 1) + 1)), Z = _mm_setzero_si128();
    auto row = [&](int y) { return (const uint8_t*)(s + (size_t)(y < 0 ? 0 : y >= H ? H - 1 : y) * W); }; for (int y = -r; y <= r; y++) { const uint8_t* p = row(y); for (int i = 0; i < n * 4; i++) S[i] = (uint16_t)(S[i] + p[i]); }
    for (int y = 0; y < H; y++) {
        const uint8_t *in = row(y + r + 1), *ou = row(y - r); uint8_t* o = (uint8_t*)(d + (size_t)y * W); int i = 0;
        for (; i + 16 <= n * 4; i += 16) {
            __m128i A = _mm_loadu_si128((__m128i*)(S + i)), B = _mm_loadu_si128((__m128i*)(S + i + 8)), I = _mm_loadu_si128((const __m128i*)(in + i)), O = _mm_loadu_si128((const __m128i*)(ou + i));
            _mm_storeu_si128((__m128i*)(o + i), _mm_packus_epi16(_mm_mulhi_epu16(A, inv), _mm_mulhi_epu16(B, inv)));
            _mm_storeu_si128((__m128i*)(S + i), _mm_sub_epi16(_mm_add_epi16(A, _mm_unpacklo_epi8(I, Z)), _mm_unpacklo_epi8(O, Z))); _mm_storeu_si128((__m128i*)(S + i + 8), _mm_sub_epi16(_mm_add_epi16(B, _mm_unpackhi_epi8(I, Z)), _mm_unpackhi_epi8(O, Z)));
        }
        const unsigned q = 65536 / (2 * r + 1) + 1; for (; i < n * 4; i++) { o[i] = (uint8_t)(S[i] * q >> 16); S[i] = (uint16_t)(S[i] + in[i] - ou[i]); }
    }
}
void Glass::blurRaw(float rad, bool wide) {
    int r = (int)std::lround(rad * .6f), P = 2 + (r > 2), m = P * r + 3; bx0 = wide ? 0 : max(0, (int)sx - m), bx1 = wide ? W : min(W, (int)(sx + sw) + m + 1); int n = bx1 - bx0, h = H - y0; size_t o = (size_t)y0 * W + bx0;      // so as colunas que a ilha usa
    if (r <= 0) for (int y = 0; y < h; y++) memcpy(&blr[o + (size_t)y * W], &raw[o + (size_t)y * W], (size_t)n * 4);
    else {
        static std::vector<uint32_t> t2, ln; t2.resize(raw.size()); int L = n + 2 * r + 2; ln.resize((size_t)L * 4); uint32_t *l[4] = { &ln[r + 1], &ln[(size_t)L + r + 1], &ln[(size_t)L * 2 + r + 1], &ln[(size_t)L * 3 + r + 1] };
        auto pad = [&](uint32_t* p) { for (int i = 1; i <= r + 1; i++) { p[-i] = p[0]; p[n - 1 + i] = p[n - 1]; } }; std::vector<uint32_t>& d0 = P & 1 ? t2 : blr;
        for (int y = 0; y < h; y += 2) {
            int y2 = min(y + 1, h - 1); memcpy(l[0], &raw[o + (size_t)y * W], (size_t)n * 4); memcpy(l[1], &raw[o + (size_t)y2 * W], (size_t)n * 4); int c = 0;
            for (int p = 0; p < P; p++, c ^= 2) { pad(l[c]); pad(l[c + 1]); boxH2(l[c], l[c + 1], l[c ^ 2], l[(c ^ 2) + 1], n, r); } memcpy(&d0[o + (size_t)y * W], l[c], (size_t)n * 4); memcpy(&d0[o + (size_t)y2 * W], l[c + 1], (size_t)n * 4);
        }
        for (int p = 0; p < P; p++) { bool f = (P - p) & 1; boxV(f ? &t2[o] : &blr[o], f ? &blr[o] : &t2[o], W, n, h, r); }
    }
    double L = 0; int c = 0;
    for (int y = (int)sy; y < sy + sh; y += 3) for (int x = (int)(sx + sr / 2); x < sx + sw - sr / 2; x += 5) {
        uint32_t p = blr[(size_t)y * W + x]; L += .2126 * (p >> 16 & 255) + .7152 * (p >> 8 & 255) + .0722 * (p & 255); c++;
    }
    if (c) lum = (float)(L / c / 255);
}
static inline void samp(const std::vector<uint32_t>& s, int W, int H, float x, float y, float* rgb) {
    x = x < 0 ? 0 : x > W - 1.001f ? W - 1.001f : x; y = y < 0 ? 0 : y > H - 1.001f ? H - 1.001f : y;
    int ix = (int)x, iy = (int)y; float fx = x - ix, fy = y - iy;
    const uint32_t* p = &s[(size_t)iy * W + ix]; __m128 FX = _mm_set1_ps(fx), a = _mm_cvtepi32_ps(px4(p[0])), b = _mm_cvtepi32_ps(px4(p[1])), c = _mm_cvtepi32_ps(px4(p[W])), d = _mm_cvtepi32_ps(px4(p[W + 1]));
    a = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), FX)); c = _mm_add_ps(c, _mm_mul_ps(_mm_sub_ps(d, c), FX)); a = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(c, a), _mm_set1_ps(fy)));
    alignas(16) float o[4]; _mm_store_ps(o, a); rgb[0] = o[2]; rgb[1] = o[1]; rgb[2] = o[0];
}
static inline __m128 smp(const std::vector<uint32_t>& s, int W, int H, float x, float y) {      // B, G, R, A em 0..255
    x = x < 0 ? 0 : x > W - 1.001f ? W - 1.001f : x; y = y < 0 ? 0 : y > H - 1.001f ? H - 1.001f : y; int ix = (int)x, iy = (int)y; __m128 FX = _mm_set1_ps(x - ix); const uint32_t* p = &s[(size_t)iy * W + ix];
    __m128i u = _mm_cvtepu8_epi16(_mm_loadl_epi64((const __m128i*)p)), v = _mm_cvtepu8_epi16(_mm_loadl_epi64((const __m128i*)(p + W))), Z = _mm_setzero_si128();
    __m128 a = _mm_cvtepi32_ps(_mm_unpacklo_epi16(u, Z)), b = _mm_cvtepi32_ps(_mm_unpackhi_epi16(u, Z)), c = _mm_cvtepi32_ps(_mm_unpacklo_epi16(v, Z)), d = _mm_cvtepi32_ps(_mm_unpackhi_epi16(v, Z));
    a = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), FX)); c = _mm_add_ps(c, _mm_mul_ps(_mm_sub_ps(d, c), FX)); return _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(c, a), _mm_set1_ps(y - iy)));
}
void Glass::build(const Style& s, float dark, float ex, int x0, int x1, bool rimOnly) {
    x0 = max(x0, max(0, (int)(sx - 16 * sc))); x1 = min(min(x1, W), (int)(sx + sw + 16 * sc) + 1);      // fora daqui nem a sombra chega
    float f = s.refr * ex, op = s.opac, tr = s.r, tg = s.g, tb = s.b;
    if (s.neutral) { tr = lerp(.055f, 1, dark); tg = lerp(.06f, 1, dark); tb = lerp(.075f, 1, dark); }
    // As contas de cor sao todas lineares: por pixel sobra corta(K1 * cor + K2 * luz + T) * mul + soma
    const float sat = 1.28f, k1 = (1 - op) * sat, k2 = (1 - op) * (1 - sat); const __m128 LW = _mm_setr_ps(.0722f, .7152f, .2126f, 0), ZERO = _mm_setzero_ps(), TOP = _mm_set1_ps(255), TI = _mm_setr_ps(tb * op * 255, tg * op * 255, tr * op * 255, 0), RGB1 = _mm_setr_ps(1, 1, 1, 0);
    float cap = max(sr, sh / 2) + 2; int m0 = max(x0, (int)std::ceil(sx + cap) + 1), m1 = min(x1, (int)(sx + sw - cap)); static std::vector<uint32_t> tmp;
    for (int y = y0; y < H; y++) {
        float v = cl((y + .5f - sy) / sh), grad = lerp(.05f, -.03f, v) * 255; const size_t R0 = (size_t)y * W; const __m128 T = _mm_add_ps(TI, _mm_mul_ps(RGB1, _mm_set1_ps(grad)));
        auto one = [&](int x) {
            size_t k = R0 + x; if (rimOnly && !dx[k] && !dy[k]) return;      // no miolo nada muda quando so a refracao se anima
            float c = cov[k] * KE, q = min(shd[k] * KS * s.shadow, 1.f); if (c <= 0) { base[k] = (uint32_t)(q * 255 + .5f) << 24; return; }
            float ax = dx[k] * KD * f, ay = dy[k] * KD * f, d2 = ax * ax + ay * ay; __m128 p;
            if (d2 >= 9) p = _mm_blend_ps(_mm_blend_ps(smp(blr, W, H, x + ax * 1.07f, y + ay * 1.07f), smp(blr, W, H, x + ax, y + ay), 2), smp(blr, W, H, x + ax * .93f, y + ay * .93f), 4);      // dispersao: cada cor refrata um pouco diferente
            else p = d2 > .1f ? smp(blr, W, H, x + ax, y + ay) : _mm_cvtepi32_ps(px4(blr[k]));
            __m128 l = _mm_mul_ps(p, LW); l = _mm_add_ps(l, _mm_movehl_ps(l, l)); l = _mm_add_ss(l, _mm_shuffle_ps(l, l, 1)); l = _mm_shuffle_ps(l, l, 0);
            float e = 1 - edge[k] * KE * .10f, m = min(rim[k] * KR * s.rim, 1.f); p = _mm_add_ps(_mm_add_ps(_mm_mul_ps(p, _mm_set1_ps(k1)), _mm_mul_ps(l, _mm_set1_ps(k2))), T); p = _mm_min_ps(_mm_max_ps(_mm_mul_ps(p, _mm_set1_ps(e)), ZERO), TOP);
            p = _mm_add_ps(_mm_mul_ps(p, _mm_set1_ps((1 - m) * c)), _mm_set1_ps(m * c * 255 + .5f)); __m128i i = _mm_cvttps_epi32(p); i = _mm_packus_epi32(i, i); uint32_t o = (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(i, i)); base[k] = (o & 0xFFFFFF) | (uint32_t)((c + q * (1 - c)) * 255 + .5f) << 24;
        };
        int x = x0; for (; x < min(m0, x1); x++) one(x);
        if (m1 > x) {      // miolo: todas as colunas usam os mesmos valores, entao vao de 4 em 4 pixels
            size_t k = R0 + x; int n = m1 - x; float c = cov[k] * KE, q = min(shd[k] * KS * s.shadow, 1.f), ay = dy[k] * KD * f, d2 = ay * ay; if (rimOnly && !dy[k] && !dx[k]) { x = m1; }
            else if (c <= 0) { std::fill_n(&base[k], n, (uint32_t)(q * 255 + .5f) << 24); x = m1; }
            else {
                const uint32_t* S = &blr[k]; tmp.resize((size_t)n + 4);
                if (d2 > .1f) {
                    float g[3] = { ay * 1.07f, ay, ay * .93f }; const uint32_t *A[3], *B[3]; int w[3]; for (int j = 0; j < 3; j++) { float yy = y + (d2 >= 9 ? g[j] : ay); yy = yy < 0 ? 0 : yy > H - 1.001f ? H - 1.001f : yy; int iy = (int)yy; w[j] = (int)((yy - iy) * 256 + .5f); A[j] = &blr[(size_t)iy * W + x]; B[j] = A[j] + W; }
                    const __m128i mB = _mm_set1_epi32(0xFF), mG = _mm_set1_epi32(0xFF00), mR = _mm_set1_epi32(0xFF0000), Z = _mm_setzero_si128(), wb = _mm_setr_epi16((short)w[0], (short)w[1], (short)w[2], 0, (short)w[0], (short)w[1], (short)w[2], 0), wa = _mm_sub_epi16(_mm_set1_epi16(256), wb), rd = _mm_set1_epi16(128);
                    auto row = [&](const uint32_t** r, int i) { auto L = [&](int j) { return _mm_loadu_si128((const __m128i*)(r[j] + i)); }; return _mm_or_si128(_mm_or_si128(_mm_and_si128(L(0), mB), _mm_and_si128(L(1), mG)), _mm_and_si128(L(2), mR)); };
                    int i = 0; for (; i + 4 <= n; i += 4) { __m128i a = row(A, i), b = row(B, i); auto mx = [&](__m128i p, __m128i t) { return _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(_mm_mullo_epi16(p, wa), _mm_mullo_epi16(t, wb)), rd), 8); }; _mm_storeu_si128((__m128i*)&tmp[i], _mm_packus_epi16(mx(_mm_unpacklo_epi8(a, Z), _mm_unpacklo_epi8(b, Z)), mx(_mm_unpackhi_epi8(a, Z), _mm_unpackhi_epi8(b, Z)))); }
                    for (; i < n; i++) { uint32_t o = 0; for (int j = 0; j < 3; j++) { int h = j * 8; o |= (uint32_t)(((A[j][i] >> h & 255) * (256 - w[j]) + (B[j][i] >> h & 255) * w[j] + 128) >> 8) << h; } tmp[i] = o; } S = tmp.data();
                }
                float e = 1 - edge[k] * KE * .10f, m = min(rim[k] * KR * s.rim, 1.f); const __m128 a1 = _mm_set1_ps(k1 * e), l1 = _mm_set1_ps(k2 * e * .2126f), l2 = _mm_set1_ps(k2 * e * .7152f), l3 = _mm_set1_ps(k2 * e * .0722f), tR = _mm_set1_ps((tr * op * 255 + grad) * e), tG = _mm_set1_ps((tg * op * 255 + grad) * e), tB = _mm_set1_ps((tb * op * 255 + grad) * e), mu = _mm_set1_ps((1 - m) * c), ad = _mm_set1_ps(m * c * 255 + .5f); const uint32_t al = (uint32_t)((c + q * (1 - c)) * 255 + .5f) << 24; const __m128i AL = _mm_set1_epi32((int)al), M = _mm_set1_epi32(255);
                auto four = [&](__m128i p) { __m128 b = _mm_cvtepi32_ps(_mm_and_si128(p, M)), g = _mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(p, 8), M)), r = _mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(p, 16), M)), l = _mm_add_ps(_mm_add_ps(_mm_mul_ps(r, l1), _mm_mul_ps(g, l2)), _mm_mul_ps(b, l3)); auto fin = [&](__m128 v, __m128 t) { return _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(_mm_min_ps(_mm_max_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(v, a1), l), t), ZERO), TOP), mu), ad)); }; return _mm_or_si128(_mm_or_si128(AL, _mm_slli_epi32(fin(r, tR), 16)), _mm_or_si128(_mm_slli_epi32(fin(g, tG), 8), fin(b, tB))); };
                int i = 0; uint32_t* o = &base[k]; for (; i + 4 <= n; i += 4) _mm_storeu_si128((__m128i*)(o + i), four(_mm_loadu_si128((const __m128i*)(S + i)))); for (; i < n; i++) o[i] = (uint32_t)_mm_cvtsi128_si32(four(_mm_cvtsi32_si128((int)S[i]))); x = m1;
            }
        }
        for (; x < x1; x++) one(x);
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
        int dx0 = (int)ox, dy0 = (int)oy, T = (int)(tint + .5f), K0 = (int)(al * 256 + .5f), K = K0; x0 = max(x0, c0); x1 = min(x1, c1);
        for (int y = y0; y < y1; y++) {
            const uint32_t* sp = &s.px[(size_t)(y - dy0) * s.w]; uint32_t* o = &out[(size_t)y * W];
            for (int x = x0; x < x1; x++) {
                uint32_t p = sp[x - dx0]; if (!p) continue; if (soft) K = K0 * min(soft, min(x - c0, c1 - 1 - x)) / soft; uint32_t q = o[x]; int A = (int)(p >> 24) * K >> 8, r0 = q >> 16 & 255, g0 = q >> 8 & 255, b0 = q & 255;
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
