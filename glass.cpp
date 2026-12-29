#include "glass.h"
#include <cstring>
#include <smmintrin.h>
using std::max; using std::min;
#define INL static inline __attribute__((always_inline))      // no Windows, uma chamada de funcao guarda e devolve dez registradores: nos lacos por pixel isso pesa
static const float KD = 1 / 64.f, KR = 1 / 32768.f, KE = 1 / 255.f, KS = .30f / 255;      // escalas dos mapas compactos
INL float cl(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
INL float lerp(float a, float b, float t) { return a + (b - a) * t; }
INL uint32_t pack(float r, float g, float b, float a) {
    return (uint32_t)(a * 255 + .5f) << 24 | (uint32_t)(r * 255 + .5f) << 16 | (uint32_t)(g * 255 + .5f) << 8 | (uint32_t)(b * 255 + .5f);
}
INL float sdRR(float px, float py, float hw, float hh, float r, float& nx, float& ny) {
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
    W = w; H = h; sx = x; sy = y; sw = ww; sh = hh; sr = max(min(r, min(ww, hh) / 2), .5f); sc = scale; y0 = blob.empty() ? max(0, (int)(sy - 9 * sc)) : 0;
    size_t n = (size_t)W * H; dx.assign(n, 0); dy.assign(n, 0); rim.assign(n, 0); edge.assign(n, 0); cov.assign(n, 0); shd.assign(n, 0);
    base.assign(n, 0); blr.resize(n); raw.resize(n); fresh = true; cols(0, W);
}
std::vector<std::pair<int, int>> Glass::reshape(float x, float ww) {
    float ox = sx, oR = sx + sw; float cap = max(sr, sh / 2) + 3, pad = 15 * sc; sx = x; sw = ww; float nR = sx + sw; std::vector<std::pair<int, int>> v;
    int a0 = (int)(min(ox, sx) - pad), a1 = (int)(max(ox, sx) + cap) + 1, b0 = (int)(min(oR, nR) - cap), b1 = (int)(max(oR, nR) + pad) + 1;
    if (a1 >= b0) v.push_back({ max(a0, 0), min(b1, W) }); else { v.push_back({ max(a0, 0), min(a1, W) }); v.push_back({ max(b0, 0), min(b1, W) }); }
    for (auto& p : v) cols(p.first, p.second); return v;
}
// Contas pesadas (potencia e exponencial) viram tabelas por profundidade, com DN pontos por pixel e interpolacao: o erro fica bem abaixo de um tom.
static const int DN = 32, SN = 512; static float SPEC[SN + 2];      // brilho conforme o lado para onde a borda aponta
static bool specInit() { for (int i = 0; i <= SN + 1; i++) { float d = std::min(i * 2.f / SN - 1, 1.f); SPEC[i] = d > 0 ? std::pow(d, 1.6f) : .62f * std::pow(-d, 2.2f); } return true; }
static bool specOk = specInit();
void Glass::curves(float band) {
    const int n = (int)(56 * sc * DN), m = (int)(10 * sc * DN);
    if (kSc != sc || deep.empty()) {
        kSc = sc; kBand = -1; deep.assign((size_t)(n + 2) * 4, 0); veil.assign(m + 2, 0);
        for (int i = 0; i < n; i++) { float dep = (float)i / DN, *o = &deep[(size_t)i * 4]; o[1] = std::exp(-std::pow(max(dep - .55f * sc, 0.f) / (.75f * sc), 2.f)) * 32768; o[2] = std::exp(-dep / (4.5f * sc)) * 32768; o[3] = std::exp(-dep / (2.2f * sc)) * 255; }
        for (int i = 0; i < m; i++) { float s = (float)i / DN / (4.2f * sc); veil[i] = .26f * std::exp(-s * s * .9f - s * .35f); }
    }
    if (kBand == band) return; const float D = band * 1.4f;      // so a lente depende da altura: numa ilha que cresce, refaz so ela
    for (int i = 0, e = min(n, (int)(max(kBand, band) * DN) + 2); i < e; i++) { float t = (float)i / DN / band, *o = &deep[(size_t)i * 4]; o[0] = 0; if (t < 1) { float q = t * 256; int qi = (int)q; o[0] = lerp(LENS[qi], LENS[min(qi + 1, 256)], q - qi) * D * 64; } }
    kBand = band;
}
// sdRR para quatro pixels da mesma linha: ax e ay ja vem sem o sinal e sem o miolo reto
INL __m128 sd4(__m128 ax, float ay, float r, __m128 sxn, float syn, __m128& nx, __m128& ny) {
    const __m128 Z = _mm_setzero_ps(), R = _mm_set1_ps(r), Y = _mm_set1_ps(ay), SY = _mm_set1_ps(syn);
    __m128 side = _mm_cmpgt_ps(ax, Y), v = _mm_max_ps(ax, Y); nx = _mm_and_ps(side, sxn); ny = _mm_andnot_ps(side, SY);
    if (ay > 0) { __m128 cor = _mm_cmpgt_ps(ax, Z); if (_mm_movemask_ps(cor)) { __m128 l = _mm_add_ps(_mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(ax, ax), _mm_mul_ps(Y, Y))), _mm_set1_ps(1e-6f)); v = _mm_blendv_ps(v, l, cor); nx = _mm_blendv_ps(nx, _mm_mul_ps(_mm_div_ps(ax, l), sxn), cor); ny = _mm_blendv_ps(ny, _mm_mul_ps(_mm_div_ps(Y, l), SY), cor); } }
    return _mm_sub_ps(v, R);
}
INL uint32_t bytes(__m128 v) { __m128i i = _mm_cvttps_epi32(v); i = _mm_packus_epi32(i, i); return (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(i, i)); }
// A distancia ate a soma dos pedacos: perto da emenda, as duas formas se puxam em vez de se cortar
struct Row { int n = 0; const Blob* b[8]; float ay[8], as[8], sf[8], sy[8]; };
INL __m128 sdBlobs(const Row& R, __m128 X, float k, bool dir, __m128& nx, __m128& ny) {
    const __m128 Z = _mm_setzero_ps(), ONE = _mm_set1_ps(1), HALF = _mm_set1_ps(.5f), SGN = _mm_set1_ps(-0.f), K = _mm_set1_ps(k), IK = _mm_set1_ps(1 / k); __m128 D = _mm_set1_ps(1e6f); nx = ny = Z;
    for (int i = 0; i < R.n; i++) {
        const Blob& b = *R.b[i]; __m128 p = _mm_sub_ps(X, _mm_set1_ps(b.x)), ax = _mm_andnot_ps(SGN, p), s = _mm_or_ps(ONE, _mm_and_ps(SGN, p)), u, v, d = sd4(_mm_sub_ps(ax, _mm_set1_ps(b.w / 2 - b.r)), R.ay[i], b.r, s, R.sy[i], u, v); if (dir && R.sf[i] > b.r + 1e-4f) sd4(_mm_sub_ps(ax, _mm_set1_ps(b.w / 2 - R.sf[i])), R.as[i], R.sf[i], s, R.sy[i], u, v);
        if (!i) { D = d; nx = u; ny = v; continue; } __m128 h = _mm_mul_ps(_mm_max_ps(_mm_sub_ps(K, _mm_andnot_ps(SGN, _mm_sub_ps(D, d))), Z), IK), q = _mm_mul_ps(h, HALF), w = _mm_blendv_ps(q, _mm_sub_ps(ONE, q), _mm_cmplt_ps(D, d));
        D = _mm_sub_ps(_mm_min_ps(D, d), _mm_mul_ps(_mm_mul_ps(h, h), _mm_mul_ps(K, _mm_set1_ps(.25f)))); if (dir) { nx = _mm_add_ps(u, _mm_mul_ps(_mm_sub_ps(nx, u), w)); ny = _mm_add_ps(v, _mm_mul_ps(_mm_sub_ps(ny, v), w)); }
    }
    if (dir && R.n > 1) { __m128 l = _mm_div_ps(ONE, _mm_add_ps(_mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(nx, nx), _mm_mul_ps(ny, ny))), _mm_set1_ps(1e-6f))); nx = _mm_mul_ps(nx, l); ny = _mm_mul_ps(ny, l); } return D;
}
void Glass::cols(int x0, int x1) {
    float hw = sw / 2, hh2 = sh / 2, cx = sx + hw, cy = sy + hh2, scale = sc;
    float band = min(hh2 * 0.78f, 17 * scale), soft = min(max(sr, band), min(hw, hh2)); curves(band); const float *dp = deep.data(), *vl = veil.data(); const int dn = (int)deep.size() / 4 - 2, vn = (int)veil.size() - 2; const bool one = std::fabs(soft - sr) < 1e-4f;   // cantos retos: a lente curva mesmo assim, sem emenda na diagonal
    float cap = max(sr, hh2) + 2; int m0 = (int)std::ceil(sx + cap), m1 = (int)(sx + sw - cap);   // no miolo toda coluna e igual
    const __m128 Z = _mm_setzero_ps(), ONE = _mm_set1_ps(1), HALF = _mm_set1_ps(.5f), SGN = _mm_set1_ps(-0.f), STEP = _mm_setr_ps(.5f, 1.5f, 2.5f, 3.5f), DD = _mm_set1_ps(DN), HI = _mm_set1_ps(hw - sr), HS = _mm_set1_ps(hw - soft), IX = _mm_set1_ps(1 / (3 * scale)); const __m128i DM = _mm_set1_epi32(dn), VM = _mm_set1_epi32(vn);
    const bool many = !blob.empty(); Row A, V;
    for (int j = y0; j < H; j++) {
        if (many) {      // so entram na conta os pedacos perto desta linha
            A.n = V.n = 0; for (auto& b : blob) { if (A.n > 7) break; auto put = [&](Row& R, float dy) { int i = R.n++; R.b[i] = &b; R.sf[i] = min(max(b.r, band), min(b.w, b.h) / 2); R.ay[i] = std::fabs(dy) - (b.h / 2 - b.r); R.as[i] = std::fabs(dy) - (b.h / 2 - R.sf[i]); R.sy[i] = dy < 0 ? -1.f : 1.f; }; float dy = j + .5f - b.y; if (std::fabs(dy) - b.h / 2 < glue + 1) put(A, dy); dy -= 2 * scale; if (std::fabs(dy) - b.h / 2 < glue + 9 * scale) put(V, dy); }
            if (!A.n && !V.n) { const size_t k = (size_t)j * W + x0, n = x1 - x0; memset(&cov[k], 0, n); memset(&edge[k], 0, n); memset(&shd[k], 0, n); memset(&dx[k], 0, n * 2); memset(&dy[k], 0, n * 2); memset(&rim[k], 0, n * 2); continue; }
        }
        const float py = j + .5f - cy, sy1 = py < 0 ? -1.f : 1.f, ayr = std::fabs(py) - (hh2 - sr), ays = std::fabs(py) - (hh2 - soft), ps = std::fabs(py - 2.f * scale) - (hh2 - sr), rowEx = (float)min(j - y0, H - 1 - j); const size_t R0 = (size_t)j * W;
        for (int i = x0; i < x1; i += 4) {
            size_t k = R0 + i;
            if (!many && i > m0 && i < m1 && i > x0) { int e = min(m1, x1); auto rep = [&](auto& v) { std::fill(v.begin() + k, v.begin() + k + (e - i), v[k - 1]); }; rep(dx); rep(dy); rep(rim); rep(edge); rep(cov); rep(shd); i = e; if (i >= x1) break; k = R0 + i; }
            __m128 px = _mm_add_ps(_mm_set1_ps(i - cx), STEP), ax = _mm_andnot_ps(SGN, px), sxn = _mm_or_ps(ONE, _mm_and_ps(SGN, px)), nx, ny, at = _mm_add_ps(_mm_set1_ps((float)i), STEP), d = many ? sdBlobs(A, at, glue, true, nx, ny) : sd4(_mm_sub_ps(ax, HI), ayr, sr, sxn, sy1, nx, ny), in = _mm_cmplt_ps(d, HALF); uint32_t cv = 0, eg = 0, sd = 0; __m128i DX = _mm_setzero_si128(), DY = DX, RI = DX;
            if (int mask = _mm_movemask_ps(in)) {
                cv = bytes(_mm_add_ps(_mm_mul_ps(_mm_max_ps(_mm_min_ps(_mm_sub_ps(HALF, d), ONE), Z), _mm_set1_ps(255)), HALF)); if (!one && !many) sd4(_mm_sub_ps(ax, HS), ays, soft, sxn, sy1, nx, ny);
                __m128 q = _mm_mul_ps(_mm_max_ps(_mm_sub_ps(Z, d), Z), DD); __m128i qi = _mm_min_epi32(_mm_cvttps_epi32(q), DM); __m128 f = _mm_min_ps(_mm_sub_ps(q, _mm_cvtepi32_ps(qi)), ONE), c[4]; alignas(16) int id[4]; alignas(16) float fr[4]; _mm_store_si128((__m128i*)id, qi); _mm_store_ps(fr, f);
                for (int n = 0; n < 4; n++) { const float* o = dp + (size_t)id[n] * 4; __m128 lo = _mm_loadu_ps(o); c[n] = _mm_add_ps(lo, _mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(o + 4), lo), _mm_set1_ps(fr[n]))); } _MM_TRANSPOSE4_PS(c[0], c[1], c[2], c[3]);
                __m128 dl = _mm_mul_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(nx, _mm_set1_ps(-.45f)), _mm_mul_ps(ny, _mm_set1_ps(-.893f))), ONE), _mm_set1_ps(SN / 2)); qi = _mm_cvttps_epi32(dl); f = _mm_sub_ps(dl, _mm_cvtepi32_ps(qi)); _mm_store_si128((__m128i*)id, qi);
                auto pair = [&](int n) { return _mm_castsi128_ps(_mm_loadl_epi64((const __m128i*)(SPEC + id[n]))); }; __m128 a = _mm_movelh_ps(pair(0), pair(1)), b = _mm_movelh_ps(pair(2), pair(3)), lo = _mm_shuffle_ps(a, b, 0x88), sp = _mm_add_ps(lo, _mm_mul_ps(_mm_sub_ps(_mm_shuffle_ps(a, b, 0xDD), lo), f));       // luz do canto superior esquerdo
                __m128 ri = _mm_add_ps(_mm_mul_ps(c[1], _mm_add_ps(_mm_set1_ps(.16f), _mm_mul_ps(sp, _mm_set1_ps(.72f)))), _mm_mul_ps(c[2], _mm_add_ps(_mm_set1_ps(.03f), _mm_mul_ps(sp, _mm_set1_ps(.15f))))); auto cut = [&](__m128 v) { return _mm_and_ps(v, in); }; __m128 mz = _mm_xor_ps(cut(c[0]), SGN);
                DX = _mm_packs_epi32(_mm_cvtps_epi32(_mm_mul_ps(nx, mz)), DX); DY = _mm_packs_epi32(_mm_cvtps_epi32(_mm_mul_ps(ny, mz)), DY); RI = _mm_packus_epi32(_mm_cvttps_epi32(cut(ri)), RI); eg = bytes(cut(_mm_add_ps(c[3], HALF))); (void)mask;
            }
            __m128 a, b, ds = _mm_mul_ps(_mm_max_ps(many ? sdBlobs(V, at, glue, false, a, b) : sd4(_mm_sub_ps(ax, HI), ps, sr, sxn, 1, a, b), Z), DD); __m128i si = _mm_min_epi32(_mm_cvttps_epi32(ds), VM);
            if (_mm_movemask_epi8(_mm_cmpeq_epi32(si, VM)) != 0xFFFF) {
                alignas(16) int id[4]; _mm_store_si128((__m128i*)id, si); auto pair = [&](int n) { return _mm_castsi128_ps(_mm_loadl_epi64((const __m128i*)(vl + id[n]))); }; __m128 p = _mm_movelh_ps(pair(0), pair(1)), q = _mm_movelh_ps(pair(2), pair(3)), lo = _mm_shuffle_ps(p, q, 0x88), sv = _mm_add_ps(lo, _mm_mul_ps(_mm_sub_ps(_mm_shuffle_ps(p, q, 0xDD), lo), _mm_min_ps(_mm_sub_ps(ds, _mm_cvtepi32_ps(si)), ONE)));
                __m128 I = _mm_add_ps(_mm_set1_ps((float)i - .5f), STEP), ex = _mm_mul_ps(_mm_min_ps(_mm_min_ps(I, _mm_sub_ps(_mm_set1_ps((float)(W - 1)), I)), _mm_set1_ps(rowEx)), IX); sv = _mm_mul_ps(sv, _mm_max_ps(_mm_min_ps(ex, ONE), Z)); sd = bytes(_mm_and_ps(_mm_add_ps(_mm_mul_ps(sv, _mm_set1_ps(1 / KS)), HALF), _mm_cmpge_ps(sv, _mm_set1_ps(.003f))));
            }
            const size_t n = (size_t)min(4, x1 - i); if (n == 4) { memcpy(&cov[k], &cv, 4); memcpy(&edge[k], &eg, 4); memcpy(&shd[k], &sd, 4); _mm_storel_epi64((__m128i*)&dx[k], DX); _mm_storel_epi64((__m128i*)&dy[k], DY); _mm_storel_epi64((__m128i*)&rim[k], RI); }
            else { alignas(16) uint16_t t[8]; auto put = [&](void* o, __m128i v) { _mm_store_si128((__m128i*)t, v); memcpy(o, t, n * 2); }; memcpy(&cov[k], &cv, n); memcpy(&edge[k], &eg, n); memcpy(&shd[k], &sd, n); put(&dx[k], DX); put(&dy[k], DY); put(&rim[k], RI); }
        }
    }
}

INL __m128i px4(uint32_t p) { return _mm_cvtepu8_epi32(_mm_cvtsi32_si128((int)p)); }
// Desfoque por media movel em inteiros de 16 bits: 8 valores por instrucao. "rows" linhas de uma vez, "p" passadas seguidas.
static void boxH(const uint16_t* a, uint16_t* o, int n, int r) {      // quatro linhas de uma vez, intercaladas (16 valores por coluna), ja com r + 1 colunas repetidas de cada lado
    const __m128i inv = _mm_set1_epi16((short)(65536 / (2 * r + 1) + 1)); __m128i s = _mm_set1_epi16((short)r), t = s; auto at = [&](int i, int h) { return _mm_loadu_si128((const __m128i*)(a + (ptrdiff_t)i * 16 + h)); };
    for (int i = -r; i <= r; i++) { s = _mm_add_epi16(s, at(i, 0)); t = _mm_add_epi16(t, at(i, 8)); }
    for (int i = 0; i < n; i++) {
        uint16_t* q = o + (ptrdiff_t)i * 16; _mm_storeu_si128((__m128i*)q, _mm_mulhi_epu16(s, inv)); _mm_storeu_si128((__m128i*)(q + 8), _mm_mulhi_epu16(t, inv));
        __m128i d = _mm_sub_epi16(at(i + r + 1, 0), at(i - r, 0)), e = _mm_sub_epi16(at(i + r + 1, 8), at(i - r, 8)); __asm__("" : "+x"(d), "+x"(e)); s = _mm_add_epi16(s, d); t = _mm_add_epi16(t, e);      // primeiro a diferenca, depois a soma: a coluna seguinte espera um passo so
    }
}
INL void turn4(__m128i& a, __m128i& b, __m128i& c, __m128i& d) { __m128i p = _mm_unpacklo_epi32(a, b), q = _mm_unpackhi_epi32(a, b), r = _mm_unpacklo_epi32(c, d), s = _mm_unpackhi_epi32(c, d); a = _mm_unpacklo_epi64(p, r); b = _mm_unpackhi_epi64(p, r); c = _mm_unpacklo_epi64(q, s); d = _mm_unpackhi_epi64(q, s); }
void Glass::blurRaw(float rad, bool wide) {
    int r = (int)std::lround(rad * .6f), P = 2 + (r > 2), m = P * r + 3; bx0 = wide ? 0 : max(0, (int)sx - m), bx1 = wide ? W : min(W, (int)(sx + sw) + m + 1); int n = bx1 - bx0, h = H - y0; size_t o = (size_t)y0 * W + bx0;      // so as colunas que a ilha usa
    if (r <= 0) for (int y = 0; y < h; y++) memcpy(&blr[o + (size_t)y * W], &raw[o + (size_t)y * W], (size_t)n * 4);
    else {
        static std::vector<uint16_t> ln; const int N = max(n, h); const size_t L = (((size_t)(N + 2 * r + 2) * 16 + 2047) & ~(size_t)2047) + 1024; ln.resize(L * 2 + 16); uint16_t* B0 = (uint16_t*)(((uintptr_t)ln.data() + 31) & ~(uintptr_t)31) + (size_t)(r + 1) * 16; uint16_t* l[2] = { B0, B0 + L };      // meia pagina de distancia: ler de uma e gravar na outra nao se atrapalham no cache
        auto LD = [](const void* p) { return _mm_loadu_si128((const __m128i*)p); }; auto ST = [](void* p, __m128i v) { _mm_storeu_si128((__m128i*)p, v); }; const __m128i Z = _mm_setzero_si128();
        auto in4 = [&](uint16_t* p, __m128i v) { ST(p, _mm_unpacklo_epi8(v, Z)); ST(p + 8, _mm_unpackhi_epi8(v, Z)); }; auto out4 = [&](const uint16_t* p) { return _mm_packus_epi16(LD(p), LD(p + 8)); };
        auto pass = [&](int c) { uint16_t *a = l[0], *b = l[1]; for (int p = 0; p < P; p++) { for (int i = 1; i <= r + 1; i++) { memcpy(a - (ptrdiff_t)i * 16, a, 32); memcpy(a + (size_t)(c - 1 + i) * 16, a + (size_t)(c - 1) * 16, 32); } boxH(a, b, c, r); std::swap(a, b); } return a; };
        for (int y = 0; y < h; y += 4) {      // de lado: quatro linhas por vez
            const uint32_t* s[4]; uint32_t* d[4]; for (int q = 0; q < 4; q++) { size_t k = o + (size_t)min(y + q, h - 1) * W; s[q] = &raw[k]; d[q] = &blr[k]; } uint16_t* a = l[0]; int x = 0;
            for (; x + 4 <= n; x += 4) { __m128i e = LD(s[0] + x), f = LD(s[1] + x), g = LD(s[2] + x), i = LD(s[3] + x); turn4(e, f, g, i); uint16_t* p = a + (size_t)x * 16; in4(p, e); in4(p + 16, f); in4(p + 32, g); in4(p + 48, i); } for (; x < n; x++) in4(a + (size_t)x * 16, _mm_setr_epi32((int)s[0][x], (int)s[1][x], (int)s[2][x], (int)s[3][x]));
            a = pass(n);
            for (x = 0; x + 4 <= n; x += 4) { const uint16_t* p = a + (size_t)x * 16; __m128i e = out4(p), f = out4(p + 16), g = out4(p + 32), i = out4(p + 48); turn4(e, f, g, i); ST(d[0] + x, e); ST(d[1] + x, f); ST(d[2] + x, g); ST(d[3] + x, i); } for (; x < n; x++) { alignas(16) uint32_t t[4]; _mm_store_si128((__m128i*)t, out4(a + (size_t)x * 16)); for (int q = 0; q < 4; q++) d[q][x] = t[q]; }
        }
        for (int x = 0; x < n; x += 4) {      // de cima para baixo: quatro colunas por vez, do mesmo jeito, sempre dentro da memoria mais rapida
            const int m = min(4, n - x); uint32_t t[4] = { 0, 0, 0, 0 }, *q = &blr[o + x]; uint16_t* a = l[0]; if (m == 4) for (int y = 0; y < h; y++) in4(a + (size_t)y * 16, LD(q + (size_t)y * W)); else for (int y = 0; y < h; y++) { memcpy(t, q + (size_t)y * W, (size_t)m * 4); in4(a + (size_t)y * 16, LD(t)); }
            a = pass(h); if (m == 4) for (int y = 0; y < h; y++) ST(q + (size_t)y * W, out4(a + (size_t)y * 16)); else for (int y = 0; y < h; y++) { ST(t, out4(a + (size_t)y * 16)); memcpy(q + (size_t)y * W, t, (size_t)m * 4); }
        }
    }
    double L = 0; int c = 0;
    for (int y = max(0, (int)sy); y < min(sy + sh, (float)H); y += 3) for (int x = max(0, (int)(sx + sr / 2)); x < min(sx + sw - sr / 2, (float)W); x += 5) {
        uint32_t p = blr[(size_t)y * W + x]; L += .2126 * (p >> 16 & 255) + .7152 * (p >> 8 & 255) + .0722 * (p & 255); c++;
    }
    if (c) lum = (float)(L / c / 255);
}
INL void samp(const std::vector<uint32_t>& s, int W, int H, float x, float y, float* rgb) {
    x = x < 0 ? 0 : x > W - 1.001f ? W - 1.001f : x; y = y < 0 ? 0 : y > H - 1.001f ? H - 1.001f : y;
    int ix = (int)x, iy = (int)y; float fx = x - ix, fy = y - iy;
    const uint32_t* p = &s[(size_t)iy * W + ix]; __m128 FX = _mm_set1_ps(fx), a = _mm_cvtepi32_ps(px4(p[0])), b = _mm_cvtepi32_ps(px4(p[1])), c = _mm_cvtepi32_ps(px4(p[W])), d = _mm_cvtepi32_ps(px4(p[W + 1]));
    a = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), FX)); c = _mm_add_ps(c, _mm_mul_ps(_mm_sub_ps(d, c), FX)); a = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(c, a), _mm_set1_ps(fy)));
    alignas(16) float o[4]; _mm_store_ps(o, a); rgb[0] = o[2]; rgb[1] = o[1]; rgb[2] = o[0];
}
INL __m128 smp(const std::vector<uint32_t>& s, int W, int H, float x, float y) {      // B, G, R, A em 0..255
    x = x < 0 ? 0 : x > W - 1.001f ? W - 1.001f : x; y = y < 0 ? 0 : y > H - 1.001f ? H - 1.001f : y; int ix = (int)x, iy = (int)y; __m128 FX = _mm_set1_ps(x - ix); const uint32_t* p = &s[(size_t)iy * W + ix];
    __m128i u = _mm_cvtepu8_epi16(_mm_loadl_epi64((const __m128i*)p)), v = _mm_cvtepu8_epi16(_mm_loadl_epi64((const __m128i*)(p + W))), Z = _mm_setzero_si128();
    __m128 a = _mm_cvtepi32_ps(_mm_unpacklo_epi16(u, Z)), b = _mm_cvtepi32_ps(_mm_unpackhi_epi16(u, Z)), c = _mm_cvtepi32_ps(_mm_unpacklo_epi16(v, Z)), d = _mm_cvtepi32_ps(_mm_unpackhi_epi16(v, Z));
    a = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), FX)); c = _mm_add_ps(c, _mm_mul_ps(_mm_sub_ps(d, c), FX)); return _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(c, a), _mm_set1_ps(y - iy)));
}
INL __m128 smp3(const uint32_t* s, int W, int H, float x, float y, float ax, float ay) {      // cada cor vem de um ponto: azul mais longe, vermelho mais perto
    const __m128 F = _mm_setr_ps(1.07f, 1, .93f, 0), Z = _mm_setzero_ps(); __m128 X = _mm_min_ps(_mm_max_ps(_mm_add_ps(_mm_set1_ps(x), _mm_mul_ps(_mm_set1_ps(ax), F)), Z), _mm_set1_ps(W - 1.001f)), Y = _mm_min_ps(_mm_max_ps(_mm_add_ps(_mm_set1_ps(y), _mm_mul_ps(_mm_set1_ps(ay), F)), Z), _mm_set1_ps(H - 1.001f));
    __m128i ix = _mm_cvttps_epi32(X), iy = _mm_cvttps_epi32(Y), at = _mm_add_epi32(_mm_mullo_epi32(iy, _mm_set1_epi32(W)), ix); X = _mm_sub_ps(X, _mm_cvtepi32_ps(ix)); Y = _mm_sub_ps(Y, _mm_cvtepi32_ps(iy)); const uint32_t *p = s + _mm_cvtsi128_si32(at), *q = s + _mm_extract_epi32(at, 1), *r = s + _mm_extract_epi32(at, 2);
    auto two = [&](int o) { auto L = [&](const uint32_t* v) { return _mm_loadl_epi64((const __m128i*)(v + o)); }; return _mm_cvtepu8_epi16(_mm_or_si128(_mm_or_si128(_mm_and_si128(L(p), _mm_set1_epi32(0xFF)), _mm_and_si128(L(q), _mm_set1_epi32(0xFF00))), _mm_and_si128(L(r), _mm_set1_epi32(0xFF0000)))); };
    __m128i u = two(0), v = two(W), O = _mm_setzero_si128(); __m128 a = _mm_cvtepi32_ps(_mm_unpacklo_epi16(u, O)), b = _mm_cvtepi32_ps(_mm_unpackhi_epi16(u, O)), c = _mm_cvtepi32_ps(_mm_unpacklo_epi16(v, O)), d = _mm_cvtepi32_ps(_mm_unpackhi_epi16(v, O));
    a = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), X)); c = _mm_add_ps(c, _mm_mul_ps(_mm_sub_ps(d, c), X)); return _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(c, a), Y));
}
void Glass::build(const Style& s, float dark, float ex, int x0, int x1, bool rimOnly) {
    const bool many = !blob.empty(); x0 = max(x0, many ? 0 : max(0, (int)(sx - 16 * sc))); x1 = min(x1, many ? W : min(W, (int)(sx + sw + 16 * sc) + 1));      // fora daqui nem a sombra chega
    float f = s.refr * ex, op = s.opac, tr = s.r, tg = s.g, tb = s.b;
    if (s.neutral) { tr = lerp(.055f, 1, dark); tg = lerp(.06f, 1, dark); tb = lerp(.075f, 1, dark); }
    // As contas de cor sao todas lineares: por pixel sobra corta(K1 * cor + K2 * luz + T) * mul + soma
    const float sat = 1.28f, k1 = (1 - op) * sat, k2 = (1 - op) * (1 - sat); const __m128 LW = _mm_setr_ps(.0722f, .7152f, .2126f, 0), ZERO = _mm_setzero_ps(), TOP = _mm_set1_ps(255), TI = _mm_setr_ps(tb * op * 255, tg * op * 255, tr * op * 255, 0), RGB1 = _mm_setr_ps(1, 1, 1, 0);
    uint32_t SH[256]; for (int i = 0; i < 256; i++) SH[i] = (uint32_t)(min(i * KS * s.shadow, 1.f) * 255 + .5f) << 24; float cap = max(sr, sh / 2) + 2; int m0 = many ? x1 : max(x0, (int)std::ceil(sx + cap) + 1), m1 = min(x1, (int)(sx + sw - cap)); static std::vector<uint32_t> tmp;
    for (int y = y0; y < H; y++) {
        float v = cl((y + .5f - sy) / sh), grad = lerp(.05f, -.03f, v) * 255; const size_t R0 = (size_t)y * W; const __m128 T = _mm_add_ps(TI, _mm_mul_ps(RGB1, _mm_set1_ps(grad)));
        auto one = [&](int x) __attribute__((always_inline)) {
            size_t k = R0 + x; if (rimOnly && !dx[k] && !dy[k]) return;      // no miolo nada muda quando so a refracao se anima
            if (!cov[k]) { base[k] = SH[shd[k]]; return; } float c = cov[k] * KE, q = min(shd[k] * KS * s.shadow, 1.f);
            float ax = dx[k] * KD * f, ay = dy[k] * KD * f, d2 = ax * ax + ay * ay; __m128 p;
            if (d2 >= 9) p = smp3(blr.data(), W, H, (float)x, (float)y, ax, ay);      // dispersao: cada cor refrata um pouco diferente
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
                auto four = [&](__m128i p) __attribute__((always_inline)) { __m128 b = _mm_cvtepi32_ps(_mm_and_si128(p, M)), g = _mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(p, 8), M)), r = _mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(p, 16), M)), l = _mm_add_ps(_mm_add_ps(_mm_mul_ps(r, l1), _mm_mul_ps(g, l2)), _mm_mul_ps(b, l3)); auto fin = [&](__m128 v, __m128 t) { return _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(_mm_min_ps(_mm_max_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(v, a1), l), t), ZERO), TOP), mu), ad)); }; return _mm_or_si128(_mm_or_si128(AL, _mm_slli_epi32(fin(r, tR), 16)), _mm_or_si128(_mm_slli_epi32(fin(g, tG), 8), fin(b, tB))); };
                int i = 0; uint32_t* o = &base[k]; for (; i + 4 <= n; i += 4) _mm_storeu_si128((__m128i*)(o + i), four(_mm_loadu_si128((const __m128i*)(S + i)))); for (; i < n; i++) o[i] = (uint32_t)_mm_cvtsi128_si32(four(_mm_cvtsi32_si128((int)S[i]))); x = m1;
            }
        }
        for (; x < x1; x++) one(x);
    }
}
void Glass::release() {      // devolve a memoria enquanto as ilhas estao escondidas
    for (auto* v : { &raw, &blr, &base, &out }) { v->clear(); v->shrink_to_fit(); } auto z = [](auto& v) { v.clear(); v.shrink_to_fit(); }; z(dx); z(dy); z(rim); z(edge); z(cov); z(shd); W = H = 0; fresh = true;
}
void Glass::begin() {
    Area a; if (blob.empty()) a.add(max(0, (int)(sx - 18 * sc)), y0, min(W, (int)(sx + sw + 18 * sc) + 1), H); else a.add(0, 0, W, H); if (fresh || out.size() != base.size()) { out = base; fresh = false; was = Area(); was.add(0, 0, W, H); now = a; return; }
    was.add(now); Area c = now; c.add(a); now = a; for (int y = c.t; y < c.b; y++) memcpy(&out[(size_t)y * W + c.l], &base[(size_t)y * W + c.l], (size_t)(c.r - c.l) * 4);      // fora daqui o quadro anterior ja estava vazio
}
// Quatro pixels por vez, cada cor em uma variavel
INL __m128 ch(__m128i p, int s) { return _mm_cvtepi32_ps(_mm_and_si128(_mm_srl_epi32(p, _mm_cvtsi32_si128(s)), _mm_set1_epi32(255))); }
INL __m128i join(__m128i a, __m128 r, __m128 g, __m128 b) { return _mm_or_si128(_mm_or_si128(_mm_slli_epi32(a, 24), _mm_slli_epi32(_mm_cvttps_epi32(r), 16)), _mm_or_si128(_mm_slli_epi32(_mm_cvttps_epi32(g), 8), _mm_cvttps_epi32(b))); }
INL __m128 mix4(__m128 a, __m128 b, __m128 t) { return _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), t)); }
void Glass::light(const Light& l, float dark) {
    if (l.a < .01f) return;
    float R = 78 * sc; float body = lerp(.15f, .22f, dark); const __m128 ONE = _mm_set1_ps(1), Z = _mm_setzero_ps(), HALF = _mm_set1_ps(.5f), IR = _mm_set1_ps(1 / (R * R)), LA = _mm_set1_ps(l.a), BO = _mm_set1_ps(body), ED = _mm_set1_ps(.75f * KE), LIM = _mm_set1_ps(.9f), STEP = _mm_setr_ps(0, 1, 2, 3);
    int y0 = max(0, (int)(l.y - R)), y1 = min(H, (int)(l.y + R) + 1);
    for (int y = y0; y < y1; y++) {
        float dy = y - l.y, w = R * R - dy * dy; if (w <= 0) continue; w = std::sqrt(w); int x0 = max(0, (int)(l.x - w)), x1 = min(W, (int)(l.x + w) + 2); const __m128 DY = _mm_set1_ps(dy * dy);
        for (int x = x0; x < x1; x += 4) {
            int n = min(4, W - x); size_t k = (size_t)y * W + x; alignas(16) uint32_t o[4] = { 0, 0, 0, 0 }; uint32_t cv = 0, eg = 0; if (n == 4) { memcpy(&cv, &cov[k], 4); if (!cv) continue; memcpy(&eg, &edge[k], 4); memcpy(o, &out[k], 16); } else { memcpy(&cv, &cov[k], n); if (!cv) continue; memcpy(&eg, &edge[k], n); memcpy(o, &out[k], n * 4); }
            __m128 X = _mm_add_ps(_mm_set1_ps(x - l.x), STEP), q = _mm_max_ps(_mm_sub_ps(ONE, _mm_mul_ps(_mm_add_ps(_mm_mul_ps(X, X), DY), IR)), Z), F = _mm_cvtepi32_ps(px4(cv)); q = _mm_mul_ps(_mm_mul_ps(q, q), LA);
            __m128 add = _mm_min_ps(_mm_mul_ps(q, _mm_add_ps(BO, _mm_mul_ps(ED, _mm_cvtepi32_ps(px4(eg))))), LIM); __m128i p = _mm_load_si128((__m128i*)o); auto c = [&](int s) { __m128 v = ch(p, s); return _mm_add_ps(_mm_add_ps(v, _mm_mul_ps(_mm_max_ps(_mm_sub_ps(F, v), Z), add)), HALF); };
            p = join(_mm_srli_epi32(p, 24), c(16), c(8), c(0)); if (n == 4) _mm_storeu_si128((__m128i*)&out[k], p); else { _mm_store_si128((__m128i*)o, p); memcpy(&out[k], o, n * 4); }
        }
    }
}
void Glass::pill(const Pill& p, float dark) {
    if (p.a < .01f) return;
    float hw = p.w / 2, hh = p.h / 2, r = max(min(min(hw, hh), p.r), 1.f), band = min(hh * .7f, 9 * sc);
    int x0 = max(0, (int)(p.x - hw - 2)), x1 = min(W, (int)(p.x + hw + 3)), y0 = max(0, (int)(p.y - hh - 2)), y1 = min(H, (int)(p.y + hh + 3)); touch(x0, y0, x1, y1);
    float fill = lerp(.20f, .38f, dark), T = max(band, 3 * sc) + .01f; static float FX[2][20 * DN], fsc = 0; if (fsc != sc) { fsc = sc; for (int i = 0; i < 20 * DN; i++) { float dep = i * sc / DN; FX[0][i] = std::exp(-std::pow(max(dep - .4f * sc, 0.f) / (.7f * sc), 2.f)); FX[1][i] = std::exp(-dep / (1.2f * sc)); } }
    const float qs = DN / sc; const __m128 FI = _mm_set1_ps(fill), PA = _mm_set1_ps(p.a), M = _mm_set1_ps(255);
    for (int y = y0; y < y1; y++) {
        float ay = std::fabs(y + .5f - p.y) - (hh - r), in = r - T; int a = x1, b = x1; if (ay <= in) { float hx = ay <= 0 ? hw - T : hw - r + std::sqrt(in * in - ay * ay); a = max(x0, (int)std::ceil(p.x - hx - .5f)); b = min(x1, (int)std::floor(p.x + hx + .5f)); if (b <= a) a = b = x1; }      // de a ate b: dentro da lente, longe da borda, so clareia
        for (int x = x0; x < x1; x++) {
            if (x == a) { for (; x + 4 <= b; x += 4) {
                size_t k = (size_t)y * W + x; __m128i s = _mm_loadu_si128((const __m128i*)&base[k]), o = _mm_loadu_si128((const __m128i*)&out[k]); auto c = [&](int h) { __m128 v = ch(s, h); return mix4(ch(o, h), mix4(v, M, FI), PA); }; __m128 R = c(16), G = c(8), B = c(0);
                _mm_storeu_si128((__m128i*)&out[k], join(_mm_max_epi32(_mm_srli_epi32(o, 24), _mm_cvttps_epi32(_mm_max_ps(R, _mm_max_ps(G, B)))), R, G, B)); } if (x >= x1) break; }
            float nx, ny, d = sdRR(x + .5f - p.x, y + .5f - p.y, hw, hh, r, nx, ny), c = cl(.5f - d) * p.a;
            if (c <= 0) continue;
            size_t k = (size_t)y * W + x;
            float dep = max(-d, 0.f), t = dep / band, m = 0;
            if (t < 1) m = LENS[(int)(t * 256)] * band * .9f * p.a;
            float s[3]; uint32_t o = out[k];
            samp(base, W, H, x - nx * m, y - ny * m, s);
            float dl = nx * -.45f + ny * -.893f, sp = dl > 0 ? dl * dl : .5f * dl * dl, q = min(dep * qs, 20 * DN - 1.01f); int qi = (int)q; q -= qi;
            float rm = lerp(FX[0][qi], FX[0][qi + 1], q) * (.20f + .62f * sp);
            float w = min(fill + rm, 1.f), dk = dark * .10f * lerp(FX[1][qi], FX[1][qi + 1], q);
            for (int q = 0; q < 3; q++) { s[q] += (255 - s[q]) * w; s[q] *= 1 - dk; }
            float R = lerp(o >> 16 & 255, s[0], c), G = lerp(o >> 8 & 255, s[1], c), B = lerp(o & 255, s[2], c), A = max((float)(o >> 24), max(R, max(G, B)));
            out[k] = (uint32_t)A << 24 | (uint32_t)R << 16 | (uint32_t)G << 8 | (uint32_t)B;
        }
    }
}
INL __m128i by255(__m128i x) { return _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(x, _mm_set1_epi16(1)), _mm_srli_epi16(x, 8)), 8); }      // divide por 255, exato ate 65534
void Glass::sprite(const Sprite& s, float cx, float cy, float scale, float al, float dark) {
    if (!s.ok() || al < .004f || scale < .02f) return;
    float w = s.w * scale, h = s.h * scale, ox = cx - w / 2, oy = cy - h / 2;
    if (std::fabs(scale - 1) < .002f) { ox = std::floor(ox + .5f); oy = std::floor(oy + .5f); w = s.w; h = s.h; scale = 1; }
    int x0 = max(0, (int)std::floor(ox)), x1 = min(W, (int)std::ceil(ox + w)), y0 = max(0, (int)std::floor(oy)), y1 = min(H, (int)std::ceil(oy + h));
    float tint = lerp(255, 22, dark), inv = 1 / scale; const __m128i O0 = _mm_setzero_si128();
    if (scale == 1) {      // tamanho natural: sem interpolar e pulando o que e transparente
        int dx0 = (int)ox, dy0 = (int)oy, T = (int)(tint + .5f), K0 = (int)(al * 256 + .5f), K = K0; x0 = max(x0, c0); x1 = min(x1, c1); touch(x0, y0, x1, y1);
        const __m128i KK = _mm_set1_epi16((short)K0), TT = _mm_set1_epi16((short)T), FF = _mm_set1_epi16(255);
        auto two = [&](__m128i p, __m128i q) __attribute__((always_inline)) {      // dois pixels em 16 bits, com as mesmas contas inteiras do caminho simples
            p = _mm_srli_epi16(_mm_mullo_epi16(p, KK), 8); if (s.lcd) { __m128i t = _mm_sub_epi16(TT, q), r = _mm_add_epi16(q, _mm_sign_epi16(by255(_mm_mullo_epi16(_mm_abs_epi16(t), p)), t)); return _mm_blend_epi16(r, _mm_max_epi16(q, p), 0x88); }
            __m128i A = _mm_shufflehi_epi16(_mm_shufflelo_epi16(p, 0xFF), 0xFF); if (s.mask) p = _mm_blend_epi16(by255(_mm_mullo_epi16(TT, A)), A, 0x88); return _mm_add_epi16(p, by255(_mm_mullo_epi16(q, _mm_sub_epi16(FF, A)))); };
        for (int y = y0; y < y1; y++) {
            const uint32_t* sp = &s.px[(size_t)(y - dy0) * s.w]; uint32_t* o = &out[(size_t)y * W]; int x = x0;
            if (!soft) for (; x + 4 <= x1; x += 4) {
                __m128i p = _mm_loadu_si128((const __m128i*)(sp + x - dx0)); if (_mm_testz_si128(p, p)) continue; __m128i q = _mm_loadu_si128((const __m128i*)(o + x));
                _mm_storeu_si128((__m128i*)(o + x), _mm_packus_epi16(two(_mm_unpacklo_epi8(p, O0), _mm_unpacklo_epi8(q, O0)), two(_mm_unpackhi_epi8(p, O0), _mm_unpackhi_epi8(q, O0))));
            }
            for (; x < x1; x++) {
                uint32_t p = sp[x - dx0]; if (!p) continue; if (soft) K = K0 * min(soft, min(x - c0, c1 - 1 - x)) / soft; uint32_t q = o[x]; int A = (int)(p >> 24) * K >> 8, r0 = q >> 16 & 255, g0 = q >> 8 & 255, b0 = q & 255;
                if (s.lcd) { int r = (int)(p >> 16 & 255) * K >> 8, g = (int)(p >> 8 & 255) * K >> 8, b = (int)(p & 255) * K >> 8; r0 += (T - r0) * r / 255; g0 += (T - g0) * g / 255; b0 += (T - b0) * b / 255; o[x] = max(q >> 24, (uint32_t)A) << 24 | (uint32_t)r0 << 16 | (uint32_t)g0 << 8 | (uint32_t)b0; continue; }
                int ia = 255 - A, r, g, b; if (s.mask) r = g = b = T * A / 255; else { r = (int)(p >> 16 & 255) * K >> 8; g = (int)(p >> 8 & 255) * K >> 8; b = (int)(p & 255) * K >> 8; }
                o[x] = (uint32_t)min(A + (int)(q >> 24) * ia / 255, 255) << 24 | (uint32_t)min(r + r0 * ia / 255, 255) << 16 | (uint32_t)min(g + g0 * ia / 255, 255) << 8 | (uint32_t)min(b + b0 * ia / 255, 255);
            }
        }
        return;
    }
    touch(x0, y0, x1, y1); const __m128 AL = _mm_set1_ps(al), HALF = _mm_set1_ps(.5f), TOP = _mm_set1_ps(255), TI = _mm_set1_ps(tint); const float t2 = tint / 255;
    for (int y = y0; y < y1; y++) {
        float v = (y + .5f - oy) * inv - .5f; int iv = (int)std::floor(v); const uint32_t *r0 = iv >= 0 && iv < s.h ? &s.px[(size_t)iv * s.w] : 0, *r1 = iv + 1 >= 0 && iv + 1 < s.h ? &s.px[(size_t)(iv + 1) * s.w] : 0; if (!r0 && !r1) continue; const __m128 FV = _mm_set1_ps(v - iv); uint32_t* o = &out[(size_t)y * W];
        for (int x = x0; x < x1; x++) {
            float u = (x + .5f - ox) * inv - .5f; int iu = (int)(u + 1) - 1; __m128i a, b;      // u nunca passa de -1
            if (iu >= 0 && iu + 1 < s.w && r0 && r1) { a = _mm_loadl_epi64((const __m128i*)(r0 + iu)); b = _mm_loadl_epi64((const __m128i*)(r1 + iu)); }
            else { auto at = [&](const uint32_t* r, int i) { return r && i >= 0 && i < s.w ? (int)r[i] : 0; }; a = _mm_setr_epi32(at(r0, iu), at(r0, iu + 1), 0, 0); b = _mm_setr_epi32(at(r1, iu), at(r1, iu + 1), 0, 0); }      // fora da figura e transparente
            __m128i any = _mm_or_si128(a, b); if (_mm_testz_si128(any, any)) continue; const __m128 FU = _mm_set1_ps(u - iu); a = _mm_cvtepu8_epi16(a); b = _mm_cvtepu8_epi16(b); auto f = [&](__m128i q) { return mix4(_mm_cvtepi32_ps(_mm_unpacklo_epi16(q, O0)), _mm_cvtepi32_ps(_mm_unpackhi_epi16(q, O0)), FU); };
            __m128 p = _mm_mul_ps(mix4(f(a), f(b), FV), AL); float A = _mm_cvtss_f32(_mm_shuffle_ps(p, p, 0xFF)); if (A < .4f) continue; __m128 q = _mm_cvtepi32_ps(px4(o[x])), n;
            if (s.lcd) { __m128 t = _mm_add_ss(_mm_add_ss(p, _mm_shuffle_ps(p, p, 1)), _mm_movehl_ps(p, p)); t = _mm_mul_ss(t, _mm_set_ss(1 / 765.f)); t = _mm_shuffle_ps(t, t, 0); n = _mm_blend_ps(_mm_add_ps(mix4(q, TI, t), HALF), _mm_max_ps(q, p), 8); }      // letra ampliada: media das tres coberturas
            else { if (s.mask) p = _mm_blend_ps(_mm_set1_ps(A * t2), p, 8); n = _mm_min_ps(_mm_add_ps(_mm_add_ps(p, _mm_mul_ps(q, _mm_set1_ps(1 - A / 255))), HALF), TOP); }
            __m128i i = _mm_cvttps_epi32(n); i = _mm_packus_epi32(i, i); o[x] = (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(i, i));
        }
    }
}
void Glass::dot(float cx, float cy, float w, float h, float al, float dark, uint32_t rgb, bool colored) {
    if (al < .01f) return;
    float tint = lerp(255, 22, dark), cr = tint, cg = tint, cb = tint;
    if (colored) { cr = rgb >> 16 & 255; cg = rgb >> 8 & 255; cb = rgb & 255; }
    int x0 = max(0, (int)(cx - w / 2 - 2)), x1 = min(W, (int)(cx + w / 2 + 3)), y0 = max(0, (int)(cy - h / 2 - 2)), y1 = min(H, (int)(cy + h / 2 + 3)); touch(x0, y0, x1, y1); const float r = min(w, h) / 2;
    const __m128 Z = _mm_setzero_ps(), ONE = _mm_set1_ps(1), HALF = _mm_set1_ps(.5f), SGN = _mm_set1_ps(-0.f), STEP = _mm_setr_ps(.5f, 1.5f, 2.5f, 3.5f), HX = _mm_set1_ps(w / 2 - r), AL = _mm_set1_ps(al), CR = _mm_set1_ps(cr), CG = _mm_set1_ps(cg), CB = _mm_set1_ps(cb);
    for (int y = y0; y < y1; y++) { const float ay = std::fabs(y + .5f - cy) - (h / 2 - r); if (ay >= r + .5f) continue; for (int x = x0; x < x1; x += 4) {
        __m128 nx, ny, d = sd4(_mm_sub_ps(_mm_andnot_ps(SGN, _mm_add_ps(_mm_set1_ps(x - cx), STEP)), HX), ay, r, ONE, 1, nx, ny), a = _mm_mul_ps(_mm_max_ps(_mm_min_ps(_mm_sub_ps(HALF, d), ONE), Z), AL); if (!_mm_movemask_ps(_mm_cmpgt_ps(a, Z))) continue;
        const size_t k = (size_t)y * W + x, n = (size_t)min(4, x1 - x) * 4; alignas(16) uint32_t t[4] = { 0, 0, 0, 0 }; memcpy(t, &out[k], n); __m128i o = _mm_load_si128((__m128i*)t); __m128 al4 = _mm_min_ps(_mm_add_ps(mix4(_mm_cvtepi32_ps(_mm_srli_epi32(o, 24)), _mm_set1_ps(255), a), HALF), _mm_set1_ps(255));
        _mm_store_si128((__m128i*)t, join(_mm_cvttps_epi32(al4), mix4(ch(o, 16), CR, a), mix4(ch(o, 8), CG, a), mix4(ch(o, 0), CB, a))); memcpy(&out[k], t, n);
    } }
}
