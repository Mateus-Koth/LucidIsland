#pragma once
#include "icons.h"
#include <dwrite.h>
#include <dwrite_1.h>
// Texto desenhado pelo DirectWrite, o mesmo do Windows. Como o vidro e opaco por dentro, da para usar ClearType:
// cada pixel guarda a cobertura separada de vermelho, verde e azul, o que deixa a letra bem mais nitida.
struct TextEngine : IDWriteTextRenderer {
    IDWriteFactory* f = 0; IDWriteGdiInterop* gi = 0; IDWriteBitmapRenderTarget* rt = 0; IDWriteRenderingParams* pr = 0; int rw = 0, rh = 0; bool lcd = true, snap = true, tall = false; wstring fam; std::map<int, IDWriteTextFormat*> fmts; COLORREF ink = 0; std::mutex m; HDC cdc = 0; HBITMAP cbm = 0; uint32_t* bits = 0; int cw = 0, ch = 0;
    HRESULT WINAPI QueryInterface(REFIID r, void** p) override { if (r == __uuidof(IUnknown) || r == __uuidof(IDWritePixelSnapping) || r == __uuidof(IDWriteTextRenderer)) { *p = this; return S_OK; } *p = 0; return E_NOINTERFACE; }
    ULONG WINAPI AddRef() override { return 2; } ULONG WINAPI Release() override { return 1; }
    HRESULT WINAPI IsPixelSnappingDisabled(void*, BOOL* d) override { *d = FALSE; return S_OK; }
    HRESULT WINAPI GetCurrentTransform(void*, DWRITE_MATRIX* t) override { *t = { 1, 0, 0, 1, 0, 0 }; return S_OK; }
    HRESULT WINAPI GetPixelsPerDip(void*, FLOAT* p) override { *p = 1; return S_OK; }
    HRESULT WINAPI DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE mm, const DWRITE_GLYPH_RUN* g, const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown*) override { return rt->DrawGlyphRun(x, std::floor(y + .5f), mm, g, pr, ink, 0); }
    HRESULT WINAPI DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*) override { return S_OK; }
    HRESULT WINAPI DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*, IUnknown*) override { return S_OK; }
    HRESULT WINAPI DrawInlineObject(void* c, FLOAT x, FLOAT y, IDWriteInlineObject* o, BOOL s, BOOL r, IUnknown* e) override { return o->Draw(c, this, x, y, s, r, e); }

    void setup(float scale, HMONITOR mon, bool tall) {      // chamada ao abrir e quando a escala ou o monitor mudam; monitor em pe nao usa ClearType
        std::lock_guard<std::mutex> l(m); this->tall = tall; if (!f && FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&f))) { f = 0; return; } if (!gi && FAILED(f->GetGdiInterop(&gi))) { gi = 0; return; }
        for (auto& p : fmts) p.second->Release(); fmts.clear(); cache.clear(); cached = 0; if (rt) { rt->Release(); rt = 0; } if (pr) { pr->Release(); pr = 0; }
        BOOL sm = TRUE; UINT ty = 2; SystemParametersInfoW(SPI_GETFONTSMOOTHING, 0, &sm, 0); SystemParametersInfoW(SPI_GETFONTSMOOTHINGTYPE, 0, &ty, 0); lcd = sm && ty == 2 && !tall;      // respeita a escolha da pessoa no Windows
        snap = scale < 1.45f; Com<IDWriteFontCollection> fc; f->GetSystemFontCollection(&fc, FALSE); fam = L"Segoe UI";
        auto has = [&](const wchar_t* n) { UINT32 i; BOOL ok = FALSE; return fc.p && SUCCEEDED(fc->FindFamilyName(n, &i, &ok)) && ok; }; for (auto n : { snap ? L"Segoe UI" : L"Segoe UI Variable Text", L"Segoe UI", L"Open Sans", L"Arial" }) if (has(n)) { fam = n; break; }     // em escalas menores a Segoe UI, ajustada pixel a pixel, e a mais nitida
        Com<IDWriteRenderingParams> b; if (SUCCEEDED(f->CreateMonitorRenderingParams(mon, &b)) && b.p) f->CreateCustomRenderingParams(b->GetGamma(), std::clamp(b->GetEnhancedContrast() + .25f, .6f, 1.f), !lcd ? 0 : _wgetenv(L"ILHAS_LCD") ? 1 : b->GetClearTypeLevel(), b->GetPixelGeometry() == DWRITE_PIXEL_GEOMETRY_FLAT && lcd ? DWRITE_PIXEL_GEOMETRY_RGB : b->GetPixelGeometry(), DWRITE_RENDERING_MODE_DEFAULT, &pr);
        if (!pr) f->CreateRenderingParams(&pr);
    }
    float px(float p) const { return snap ? std::round(p) : p; }
    IDWriteTextLayout* layout(const wstring& t, float size, bool semi, float w, float h, int al) {
        size = px(size); int key = (int)(size * 8) * 2 + semi; auto& t0 = fmts[key]; if (!t0) { if (FAILED(f->CreateTextFormat(fam.c_str(), 0, semi ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"pt-BR", &t0))) { fmts.erase(key); return 0; }
            t0->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); t0->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); Com<IDWriteInlineObject> el; if (SUCCEEDED(f->CreateEllipsisTrimmingSign(t0, &el))) { DWRITE_TRIMMING tr{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 }; t0->SetTrimming(&tr, el); } }
        IDWriteTextLayout* L = 0; HRESULT r = snap ? f->CreateGdiCompatibleTextLayout(t.c_str(), (UINT32)t.size(), t0, w, h, 1, 0, TRUE, &L) : f->CreateTextLayout(t.c_str(), (UINT32)t.size(), t0, w, h, &L); if (FAILED(r) || !L) return 0; L->SetTextAlignment(al == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER : al == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING); return L;
    }
    float width(const wstring& t, float size, bool semi) { std::lock_guard<std::mutex> l(m); if (!f) return size * t.size() * .55f; IDWriteTextLayout* L = layout(t, size, semi, 4000, 100, 0); if (!L) return 0; DWRITE_TEXT_METRICS q{}; L->GetMetrics(&q); L->Release(); return std::ceil(q.widthIncludingTrailingWhitespace); }
    static Sprite blank(int w, int h) { Sprite s; s.w = std::max(1, w); s.h = std::max(1, h); s.mask = s.lcd = true; s.px.assign((size_t)s.w * s.h, 0); return s; }
    // palavras ja desenhadas ficam guardadas (so a parte com tinta): arrastar o volume ou reabrir o painel nao desenha tudo de novo
    struct Ink { int x = 0, y = 0, w = 0, h = 0; vector<uint32_t> px; }; std::map<wstring, Ink> cache; size_t cached = 0;
    // soma o texto a uma camada; dark = letra escura (o ajuste de contraste e diferente)
    void draw(Sprite& d, const wstring& t, float size, bool semi, float x, float y, float w, float h, int al, float a, bool dark) {
        std::lock_guard<std::mutex> l(m); if (!f || !gi || t.empty() || w < 1 || h < 1) return; const int P = 4; int W = (int)std::ceil(w) + 2 * P, H = (int)std::ceil(h) + 2 * P, X = (int)std::floor(x + .5f) - P, Y = (int)std::floor(y + .5f) - P, k = (int)(std::clamp(a, 0.f, 1.f) * 256);
        wstring key = t; for (int v : { (int)(px(size) * 8), W, H, al * 4 + semi * 2 + dark }) { key += L'\x1'; key += std::to_wstring(v); } auto it = cache.find(key);
        if (it == cache.end()) { if (cached > 600000) { cache.clear(); cached = 0; } Ink n; if (!raster(n, t, size, semi, std::ceil(w), std::ceil(h), al, dark, W, H, P)) return; cached += n.px.size() + 32; it = cache.emplace(key, std::move(n)).first; }
        const Ink& n = it->second; for (int j = 0; j < n.h; j++) { int yy = Y + n.y + j; if (yy < 0 || yy >= d.h) continue; const uint32_t* s = &n.px[(size_t)j * n.w]; uint32_t* o = &d.px[(size_t)yy * d.w]; for (int i = 0; i < n.w; i++) { int xx = X + n.x + i; if (xx < 0 || xx >= d.w) continue; uint32_t v = s[i]; if (!v) continue; uint32_t q = 0, mx = o[xx] >> 24; for (int c = 0; c < 24; c += 8) { uint32_t z = std::max((v >> c & 255) * k >> 8, o[xx] >> c & 255); q |= z << c; mx = std::max(mx, z); } o[xx] = q | mx << 24; } }
    }
    bool raster(Ink& n, const wstring& t, float size, bool semi, float w, float h, int al, bool dark, int W, int H, int P) {
        IDWriteTextLayout* L = layout(t, size, semi, w, h, al); if (!L) return false;
        if (!rt || W > rw || H > rh) { if (rt) { rt->Release(); rt = 0; } rw = std::max(W, rw) + 64; rh = std::max(H, rh) + 8; HDC s = GetDC(0); if (FAILED(gi->CreateBitmapRenderTarget(s, rw, rh, &rt))) rt = 0; ReleaseDC(0, s); if (!rt) { rw = rh = 0; L->Release(); return false; } rt->SetPixelsPerDip(1); Com<IDWriteBitmapRenderTarget1> r1; if (!lcd && SUCCEEDED(rt->QueryInterface(__uuidof(IDWriteBitmapRenderTarget1), (void**)&r1))) r1->SetTextAntialiasMode(DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE); }
        HDC dc = rt->GetMemoryDC(); RECT rc{ 0, 0, W, H }; ink = dark ? RGB(0, 0, 0) : RGB(255, 255, 255); FillRect(dc, &rc, (HBRUSH)GetStockObject(dark ? WHITE_BRUSH : BLACK_BRUSH)); GdiFlush(); L->Draw(0, this, (float)P, (float)P); L->Release(); GdiFlush();
        if (W > cw || H > ch) {      // copia de cima para baixo: nao depende de como o DirectWrite guarda a imagem
            if (cdc) { DeleteDC(cdc); DeleteObject(cbm); } cw = std::max(W, cw) + 64; ch = std::max(H, ch) + 8; BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), cw, -ch, 1, 32, BI_RGB }; cdc = CreateCompatibleDC(0); cbm = CreateDIBSection(cdc, &bi, DIB_RGB_COLORS, (void**)&bits, 0, 0); if (!cbm) { DeleteDC(cdc); cdc = 0; cw = ch = 0; return false; } SelectObject(cdc, cbm);
        }
        BitBlt(cdc, 0, 0, W, H, dc, 0, 0, SRCCOPY); GdiFlush(); const uint32_t inv = dark ? 0xFFFFFF : 0; int x0 = W, y0 = H, x1 = -1, y1 = -1;
        for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) if ((bits[(size_t)j * cw + i] & 0xFFFFFF) ^ inv) { x0 = std::min(x0, i); x1 = std::max(x1, i); y0 = std::min(y0, j); y1 = j; }
        if (x1 < 0) return true; n.x = x0; n.y = y0; n.w = x1 - x0 + 1; n.h = y1 - y0 + 1; n.px.resize((size_t)n.w * n.h); for (int j = 0; j < n.h; j++) for (int i = 0; i < n.w; i++) n.px[(size_t)j * n.w + i] = (bits[(size_t)(y0 + j) * cw + x0 + i] & 0xFFFFFF) ^ inv; return true;
    }
    ~TextEngine() {}
};
static TextEngine texts[6]; static TextEngine* txp = &texts[0];      // um por tipo de monitor: nitidez e escala mudam de uma tela para outra
#define TX (*txp)
