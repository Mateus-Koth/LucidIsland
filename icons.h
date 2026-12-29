#pragma once
#include "common.h"
// ---- conversao de icones para Sprite ----
inline Sprite resample(const uint32_t* px, int w, int h, int size) {
    int x0 = w, y0 = h, x1 = -1, y1 = -1;       // recorta margens grandes (icones da Store)
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (px[y * w + x] >> 24 > 12) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    Sprite s; if (x1 < 0) return s;
    int side = std::max(x1 - x0, y1 - y0) + 1;
    float cx = (x0 + x1 + 1) / 2.f, cy = (y0 + y1 + 1) / 2.f, sd = side < .8f * std::max(w, h) ? side * 1.04f : (float)std::max(w, h);
    if (sd == (float)std::max(w, h)) { cx = w / 2.f; cy = h / 2.f; }
    s.w = s.h = size; s.px.assign((size_t)size * size, 0);
    using namespace Gdiplus;
    Bitmap src(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)px), dst(size, size, size * 4, PixelFormat32bppPARGB, (BYTE*)s.px.data());
    Graphics g(&dst); g.SetInterpolationMode(InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    ImageAttributes ia; ia.SetWrapMode(WrapModeTileFlipXY);
    g.DrawImage(&src, RectF(0, 0, (float)size, (float)size), cx - sd / 2, cy - sd / 2, sd, sd, UnitPixel, &ia);
    g.Flush(FlushIntentionSync); return s;
}
struct Pix { int w = 0, h = 0; vector<uint32_t> px; };
inline void premul(Pix& p) {
    bool any = false, over = false;
    for (uint32_t c : p.px) { uint32_t a = c >> 24; if (a) any = true; if ((c >> 16 & 255) > a || (c >> 8 & 255) > a || (c & 255) > a) over = true; }
    if (!any && std::all_of(p.px.begin(), p.px.end(), [](uint32_t c) { return !(c & 0xFFFFFF); })) { p = Pix(); return; }     // imagem vazia: tenta outra fonte
    if (!any) { for (auto& c : p.px) c |= 0xFF000000; return; }
    if (over) for (auto& c : p.px) { uint32_t a = c >> 24; c = a << 24 | ((c >> 16 & 255) * a / 255) << 16 | ((c >> 8 & 255) * a / 255) << 8 | (c & 255) * a / 255; }
}
inline Pix fromBitmap(HBITMAP b) {
    Pix p; BITMAP m{}; if (!GetObject(b, sizeof m, &m)) return p;
    p.w = m.bmWidth; p.h = std::abs(m.bmHeight); p.px.resize((size_t)p.w * p.h);
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), p.w, -p.h, 1, 32, BI_RGB };
    HDC dc = GetDC(0); GetDIBits(dc, b, 0, p.h, p.px.data(), &bi, DIB_RGB_COLORS); ReleaseDC(0, dc);
    premul(p); return p;
}
inline Pix fromPng(const vector<BYTE>& b) {
    Pix p; IStream* f = b.empty() ? nullptr : SHCreateMemStream(b.data(), (UINT)b.size()); if (!f) return p; { Gdiplus::Bitmap m(f); UINT w = m.GetWidth(), h = m.GetHeight(); if (m.GetLastStatus() == Gdiplus::Ok && w && h && w <= 512 && h <= 512) { p.w = w; p.h = h; p.px.resize((size_t)w * h); Gdiplus::BitmapData d; d.Width = w; d.Height = h; d.Stride = w * 4; d.PixelFormat = PixelFormat32bppPARGB; d.Scan0 = p.px.data(); d.Reserved = 0; Gdiplus::Rect r(0, 0, w, h); if (m.LockBits(&r, Gdiplus::ImageLockModeRead | Gdiplus::ImageLockModeUserInputBuf, PixelFormat32bppPARGB, &d) == Gdiplus::Ok) m.UnlockBits(&d); else p = Pix(); } } f->Release(); return p;
}
inline Pix fromIcon(HICON ic, int want = 0) {
    Pix p; ICONINFO ii{}; if (!ic || !GetIconInfo(ic, &ii)) return p;
    BITMAP m{}; GetObject(ii.hbmColor ? ii.hbmColor : ii.hbmMask, sizeof m, &m);
    int w = want ? want : m.bmWidth, h = want ? want : (ii.hbmColor ? m.bmHeight : m.bmHeight / 2);
    if (ii.hbmColor) DeleteObject(ii.hbmColor); if (ii.hbmMask) DeleteObject(ii.hbmMask);
    if (w <= 0 || h <= 0 || w > 1024) return p;
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB };
    HDC dc = CreateCompatibleDC(0); uint32_t* bits; HBITMAP d = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&bits, 0, 0);
    HGDIOBJ o = SelectObject(dc, d); size_t n = (size_t)w * h; p.w = w; p.h = h; p.px.resize(n);
    memset(bits, 0, n * 4); DrawIconEx(dc, 0, 0, ic, w, h, 0, 0, DI_NORMAL); GdiFlush();
    bool alpha = false; for (size_t i = 0; i < n; i++) if (bits[i] >> 24) { alpha = true; break; }
    if (alpha) { std::copy(bits, bits + n, p.px.begin()); premul(p); }
    else {  // icone antigo, sem alfa: compara sobre preto e sobre branco
        vector<uint32_t> k(bits, bits + n); std::fill(bits, bits + n, 0x00FFFFFFu); DrawIconEx(dc, 0, 0, ic, w, h, 0, 0, DI_NORMAL); GdiFlush();
        for (size_t i = 0; i < n; i++) { int a = 255 - std::max(0, (int)(bits[i] >> 8 & 255) - (int)(k[i] >> 8 & 255)); p.px[i] = (uint32_t)a << 24 | (k[i] & 0xFFFFFF); }
    }
    SelectObject(dc, o); DeleteObject(d); DeleteDC(dc); return p;
}
inline Pix fromItem(IShellItem* it, int size) {
    Pix p; Com<IShellItemImageFactory> f; if (!it || FAILED(it->QueryInterface(IID_PPV_ARGS(&f)))) return p;
    HBITMAP b = 0; if (SUCCEEDED(f->GetImage(SIZE{ size, size }, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &b)) && b) { p = fromBitmap(b); DeleteObject(b); }
    return p;
}
// ---- desenho vetorial (mascaras brancas, tingidas depois) ----
struct Canvas {
    Sprite s; std::unique_ptr<Gdiplus::Bitmap> bmp; std::unique_ptr<Gdiplus::Graphics> g; float k;
    Canvas(int w, int h, float scale, bool mask = true) : k(scale) {
        s.w = std::max(1, w); s.h = std::max(1, h); s.mask = mask; s.px.assign((size_t)s.w * s.h, 0);
        bmp.reset(new Gdiplus::Bitmap(s.w, s.h, s.w * 4, PixelFormat32bppPARGB, (BYTE*)s.px.data()));
        g.reset(new Gdiplus::Graphics(bmp.get())); g->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf); g->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
    }
    Sprite done() { g->Flush(Gdiplus::FlushIntentionSync); g.reset(); bmp.reset(); return std::move(s); }
    static Gdiplus::Color wh(float a) { return Gdiplus::Color((BYTE)(a * 255), 255, 255, 255); }
};
inline void roundPath(Gdiplus::GraphicsPath& p, float x, float y, float w, float h, float r) {
    r = std::min(r, std::min(w, h) / 2); float d = 2 * r;
    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90); p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90); p.CloseFigure();
}
inline const Gdiplus::FontFamily* face(bool semi) {
    static Gdiplus::FontFamily *A = nullptr, *B = nullptr;
    if (!A) {
        for (auto n : { L"Segoe UI Semibold", L"Open Sans SemiBold", L"Open Sans" }) { auto f = new Gdiplus::FontFamily(n); if (f->IsAvailable()) { A = f; break; } delete f; }
        for (auto n : { L"Segoe UI", L"Open Sans" }) { auto f = new Gdiplus::FontFamily(n); if (f->IsAvailable()) { B = f; break; } delete f; }
        if (!A) A = Gdiplus::FontFamily::GenericSansSerif()->Clone(); if (!B) B = A;
    }
    return semi ? A : B;
}
inline Gdiplus::SizeF textSize(const wstring& t, float px, bool semi) {
    static Gdiplus::Bitmap b(1, 1, PixelFormat32bppPARGB); Gdiplus::Graphics g(&b); g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
    Gdiplus::Font f(face(semi), px, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel); Gdiplus::RectF r;
    g.MeasureString(t.c_str(), -1, &f, Gdiplus::PointF(0, 0), Gdiplus::StringFormat::GenericTypographic(), &r); return Gdiplus::SizeF(r.Width, r.Height);
}
inline void text(Gdiplus::Graphics& g, const wstring& t, float px, bool semi, Gdiplus::RectF box, int align, float a) {
    Gdiplus::Font f(face(semi), px, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::StringFormat sf(Gdiplus::StringFormat::GenericTypographic());
    sf.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap); sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    sf.SetAlignment((Gdiplus::StringAlignment)align); sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::SolidBrush b(Canvas::wh(a)); g.DrawString(t.c_str(), -1, &f, box, &sf, &b);
}
enum Glyph { G_HEAD, G_MOUSE, G_KEY, G_PAD, G_PHONE, G_SPEAKER, G_WATCH, G_DEVICE, G_GRID, G_SUN, G_CHEVRON, G_WIFI, G_ETH, G_NONET, G_VOL, G_BAT, G_DOWN, G_PREV, G_PLAY, G_PAUSE, G_NEXT, G_NOTE, G_SCREEN };
// lado = 24 unidades; v e w = nivel/estado
inline Sprite glyph1(Glyph id, float dip, float scale, float v, int st) {
    using namespace Gdiplus;
    int n = (int)std::lround(dip * scale); int wpx = id == G_BAT ? (int)std::lround(n * 1.25f) : n;
    Canvas c(wpx, n, scale); Graphics& g = *c.g; float u = n / 24.f; g.ScaleTransform(u, u);
    SolidBrush w(Canvas::wh(1)); auto pen = [&](float t, float a) { auto p = std::make_unique<Pen>(Canvas::wh(a), t); p->SetStartCap(LineCapRound); p->SetEndCap(LineCapRound); p->SetLineJoin(LineJoinRound); return p; };
    switch (id) {
    case G_GRID: for (int y = 0; y < 3; y++) for (int x = 0; x < 3; x++) { GraphicsPath p; roundPath(p, 2.6f + x * 7.1f, 2.6f + y * 7.1f, 4.6f, 4.6f, 1.7f); g.FillPath(&w, &p); } break;
    case G_HEAD: { GraphicsPath a, b; g.DrawArc(pen(2.2f, 1).get(), 4.f, 4.f, 16.f, 17.f, 180, 180); roundPath(a, 2.8f, 12.6f, 5, 8, 2.3f); roundPath(b, 16.2f, 12.6f, 5, 8, 2.3f); g.FillPath(&w, &a); g.FillPath(&w, &b); } break;
    case G_MOUSE: { GraphicsPath p; roundPath(p, 6.4f, 3, 11.2f, 18, 5.6f); g.DrawPath(pen(2, 1).get(), &p); g.DrawLine(pen(2.1f, 1).get(), 12.f, 7.2f, 12.f, 9.8f); } break;
    case G_KEY: { GraphicsPath p; roundPath(p, 2.2f, 6, 19.6f, 12, 2.8f); g.DrawPath(pen(1.9f, 1).get(), &p); for (int i = 0; i < 4; i++) g.FillEllipse(&w, 5.2f + i * 3.9f, 8.7f, 2.1f, 2.1f); g.DrawLine(pen(2, 1).get(), 8.4f, 14.5f, 15.6f, 14.5f); } break;
    case G_PAD: { GraphicsPath p; p.AddBezier(7.2f, 6.6f, 3.2f, 6.6f, 2.4f, 11.f, 2.1f, 15.4f); p.AddBezier(2.1f, 15.4f, 1.9f, 19.4f, 5.6f, 19.f, 7.8f, 15.6f); p.AddLine(7.8f, 15.6f, 16.2f, 15.6f); p.AddBezier(16.2f, 15.6f, 18.4f, 19.f, 22.1f, 19.4f, 21.9f, 15.4f); p.AddBezier(21.9f, 15.4f, 21.6f, 11.f, 20.8f, 6.6f, 16.8f, 6.6f); p.CloseFigure(); g.DrawPath(pen(1.9f, 1).get(), &p); g.DrawLine(pen(1.8f, 1).get(), 6.2f, 11.f, 9.6f, 11.f); g.DrawLine(pen(1.8f, 1).get(), 7.9f, 9.3f, 7.9f, 12.7f); g.FillEllipse(&w, 14.f, 11.4f, 2.1f, 2.1f); g.FillEllipse(&w, 16.4f, 8.9f, 2.1f, 2.1f); } break;
    case G_PHONE: { GraphicsPath p; roundPath(p, 6.4f, 2.6f, 11.2f, 18.8f, 2.8f); g.DrawPath(pen(2, 1).get(), &p); g.DrawLine(pen(1.9f, 1).get(), 10.6f, 17.9f, 13.4f, 17.9f); } break;
    case G_SPEAKER: { GraphicsPath p; roundPath(p, 5.4f, 2.8f, 13.2f, 18.4f, 3); g.DrawPath(pen(2, 1).get(), &p); g.DrawEllipse(pen(1.9f, 1).get(), 8.6f, 10.6f, 6.8f, 6.8f); g.FillEllipse(&w, 10.8f, 5.4f, 2.4f, 2.4f); } break;
    case G_WATCH: { GraphicsPath p; roundPath(p, 6, 6, 12, 12, 3.6f); g.DrawPath(pen(2, 1).get(), &p); g.DrawLine(pen(2.6f, 1).get(), 9.4f, 2.7f, 14.6f, 2.7f); g.DrawLine(pen(2.6f, 1).get(), 9.4f, 21.3f, 14.6f, 21.3f); g.DrawLine(pen(1.7f, 1).get(), 12.f, 9.4f, 12.f, 12.3f); g.DrawLine(pen(1.7f, 1).get(), 12.f, 12.3f, 14.f, 13.2f); } break;
    case G_DOWN: { PointF z[] = { { 6.8f, 11.2f }, { 12.f, 16.4f }, { 17.2f, 11.2f } }; g.DrawLine(pen(2.3f, 1).get(), 12.f, 4.f, 12.f, 15.8f); g.DrawLines(pen(2.3f, 1).get(), z, 3); g.DrawLine(pen(2.3f, 1).get(), 6.f, 20.4f, 18.f, 20.4f); } break;
    case G_PLAY: { PointF z[] = { { 7.6f, 5.2f }, { 18.6f, 12.f }, { 7.6f, 18.8f } }; GraphicsPath p; p.AddPolygon(z, 3); g.FillPath(&w, &p); g.DrawPath(pen(2.4f, 1).get(), &p); } break;
    case G_PAUSE: g.DrawLine(pen(3.8f, 1).get(), 8.2f, 6.2f, 8.2f, 17.8f); g.DrawLine(pen(3.8f, 1).get(), 15.8f, 6.2f, 15.8f, 17.8f); break;
    case G_PREV: case G_NEXT: { bool n = id == G_NEXT; auto x = [&](float a) { return n ? a : 24 - a; }; PointF z[] = { { x(6.4f), 6.6f }, { x(14.8f), 12.f }, { x(6.4f), 17.4f } }; GraphicsPath p; p.AddPolygon(z, 3); g.FillPath(&w, &p); g.DrawPath(pen(2, 1).get(), &p); g.DrawLine(pen(2.4f, 1).get(), x(18.2f), 6.4f, x(18.2f), 17.6f); } break;
    case G_NOTE: { GraphicsPath p; p.AddLine(9.2f, 17.6f, 9.2f, 5.8f); p.AddLine(9.2f, 5.8f, 18.6f, 3.9f); p.AddLine(18.6f, 3.9f, 18.6f, 15.8f); g.DrawPath(pen(2.1f, 1).get(), &p); g.FillEllipse(&w, 3.9f, 15.1f, 6.2f, 5.2f); g.FillEllipse(&w, 13.3f, 13.3f, 6.2f, 5.2f); } break;
    case G_DEVICE: g.FillEllipse(&w, 10.f, 10.f, 4.f, 4.f); g.DrawArc(pen(2, 1).get(), 6.f, 6.f, 12.f, 12.f, -50, 100); g.DrawArc(pen(2, 1).get(), 6.f, 6.f, 12.f, 12.f, 130, 100); g.DrawArc(pen(2, 1).get(), 2.f, 2.f, 20.f, 20.f, -46, 92); g.DrawArc(pen(2, 1).get(), 2.f, 2.f, 20.f, 20.f, 134, 92); break;
    case G_SUN: g.DrawEllipse(pen(2.1f, 1).get(), 7.6f, 7.6f, 8.8f, 8.8f); for (int i = 0; i < 8; i++) { float a = i * .7853982f, c1 = std::cos(a), s1 = std::sin(a); g.DrawLine(pen(2.1f, 1).get(), 12 + 7.6f * c1, 12 + 7.6f * s1, 12 + 9.8f * c1, 12 + 9.8f * s1); } break;
    case G_CHEVRON: { PointF p[] = { { 5.5f, 15.2f }, { 12, 8.8f }, { 18.5f, 15.2f } }; g.DrawLines(pen(2.5f, 1).get(), p, 3); } break;
    case G_WIFI: {
        g.FillEllipse(&w, 10.1f, 16.6f, 3.8f, 3.8f);
        const float R[] = { 6.4f, 10.9f, 15.4f };
        for (int i = 0; i < 3; i++) g.DrawArc(pen(2.35f, i < (int)v ? 1 : .32f).get(), 12 - R[i], 18.8f - R[i], 2 * R[i], 2 * R[i], 226, 88);
    } break;
    case G_ETH: {                                                         // monitor com o plugue do cabo de rede no canto
        GraphicsPath p, q; roundPath(p, 1.9f, 2.8f, 16.6f, 11.8f, 2.7f); g.DrawPath(pen(2.05f, 1).get(), &p); g.DrawLine(pen(2.05f, 1).get(), 8.4f, 15.f, 8.4f, 19.f); g.DrawLine(pen(2.05f, 1).get(), 5.f, 19.2f, 10.2f, 19.2f);
        roundPath(q, 13.4f, 10.9f, 9.2f, 8.5f, 1.7f); Pen cp(Color(0, 0, 0, 0), 3.2f), nt(Color(0, 0, 0, 0), 1.1f); cp.SetLineJoin(LineJoinRound);
        g.SetCompositingMode(CompositingModeSourceCopy); g.DrawPath(&cp, &q); g.SetCompositingMode(CompositingModeSourceOver); g.FillPath(&w, &q);
        g.SetCompositingMode(CompositingModeSourceCopy); for (float x : { 15.75f, 18.f, 20.25f }) g.DrawLine(&nt, x, 10.6f, x, 13.9f);
        g.SetCompositingMode(CompositingModeSourceOver); g.DrawLine(pen(2.3f, 1).get(), 18.f, 19.4f, 18.f, 22.3f);
    } break;
    case G_SCREEN: { GraphicsPath p; roundPath(p, 3, 3.5f, 18, 13, 3); g.DrawPath(pen(2.1f, 1).get(), &p); g.DrawLine(pen(2.1f, 1).get(), 12.f, 17.f, 12.f, 20.5f); g.DrawLine(pen(2.1f, 1).get(), 8.f, 20.7f, 16.f, 20.7f); } break;
    case G_NONET: g.DrawEllipse(pen(2.1f, 1).get(), 3.5f, 3.5f, 17.f, 17.f); g.DrawLine(pen(2.1f, 1).get(), 6.4f, 6.4f, 17.6f, 17.6f); break;
    case G_VOL: {
        GraphicsPath p; PointF q[] = { { 2.6f, 9.4f }, { 6.2f, 9.4f }, { 11, 5.2f }, { 11, 18.8f }, { 6.2f, 14.6f }, { 2.6f, 14.6f } }; p.AddPolygon(q, 6);
        g.FillPath(&w, &p); g.DrawPath(pen(1.6f, 1).get(), &p);
        if (st) { g.DrawLine(pen(2.1f, 1).get(), 15.4f, 9.4f, 20.6f, 14.6f); g.DrawLine(pen(2.1f, 1).get(), 20.6f, 9.4f, 15.4f, 14.6f); }
        else { g.DrawArc(pen(2.1f, v > .01f ? 1 : .32f).get(), 9.4f, 8.2f, 7.6f, 7.6f, -48, 96); g.DrawArc(pen(2.1f, v > .5f ? 1 : .32f).get(), 6.4f, 4.4f, 15.2f, 15.2f, -48, 96); }
    } break;
    case G_BAT: {
        GraphicsPath p; roundPath(p, 1.6f, 6.2f, 23.4f, 11.8f, 3.7f); g.DrawPath(pen(1.5f, .55f).get(), &p);
        GraphicsPath t; roundPath(t, 26.6f, 10.1f, 1.8f, 4.f, .9f); SolidBrush d(Canvas::wh(.55f)); g.FillPath(&d, &t);
        float L = std::max(2.4f, 19.6f * v); GraphicsPath f; roundPath(f, 3.5f, 8.1f, L, 8, std::min(2.f, L / 2)); g.FillPath(&w, &f);
        if (st) {   // raio recortado no centro
            PointF z[] = { { 14.6f, 3.6f }, { 8.6f, 12.9f }, { 12.6f, 12.9f }, { 11.6f, 20.4f }, { 17.9f, 10.8f }, { 13.8f, 10.8f } };
            GraphicsPath b; b.AddPolygon(z, 6); g.SetCompositingMode(CompositingModeSourceCopy); SolidBrush clr(Color(0, 0, 0, 0)); Pen cp(Color(0, 0, 0, 0), 2.6f); cp.SetLineJoin(LineJoinRound);
            g.DrawPath(&cp, &b); g.FillPath(&clr, &b); g.SetCompositingMode(CompositingModeSourceOver); g.FillPath(&w, &b);
        }
    } break;
    }
    return c.done();
}
// desenha 4x maior e reduz pela media: bordas suaves em qualquer escala
inline Sprite glyphNew(Glyph id, float dip, float scale, float v = 0, int st = 0) {
    Sprite b = glyph1(id, (float)std::lround(dip * scale) * 4, 1, v, st), s; s.mask = true; s.w = b.w / 4; s.h = b.h / 4; s.px.resize((size_t)s.w * s.h);
    for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++) { uint32_t a = 0; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) a += b.px[(size_t)(y * 4 + j) * b.w + x * 4 + i] >> 24; a /= 16; s.px[(size_t)y * s.w + x] = a * 0x01010101u; }
    return s;
}
inline Sprite glyph(Glyph id, float dip, float scale, float v = 0, int st = 0) {      // guarda os ultimos desenhos
    static std::map<unsigned long long, Sprite> c; static std::mutex m; std::lock_guard<std::mutex> l(m); unsigned long long k = (unsigned long long)id << 48 | (unsigned long long)std::lround(dip * scale) << 32 | (unsigned long long)std::lround(v * 100) << 8 | (unsigned)st; auto i = c.find(k); if (i != c.end()) return i->second; if (c.size() > 80) c.clear(); return c[k] = glyphNew(id, dip, scale, v, st);
}
// O mesmo desenho em varios tamanhos: nitido parado, nitido ampliado e suave no caminho entre os dois.
typedef std::shared_ptr<vector<Sprite>> Levels;
inline vector<float> steps(float zoom) { vector<float> v{ 1 }; while (v.back() < zoom - .01f) v.push_back(std::min(v.back() * 1.35f, zoom)); return v; }
inline Levels glyphLevels(Glyph id, float dip, float scale, float zoom, float v = 0, int st = 0) { auto l = std::make_shared<vector<Sprite>>(); for (float f : steps(zoom)) l->push_back(glyph(id, dip * f, scale, v, st)); return l; }
inline Levels iconLevels(const Sprite& src, int px, float zoom) { auto l = std::make_shared<vector<Sprite>>(); if (src.ok()) for (float f : steps(zoom)) l->push_back(resample(src.px.data(), src.w, src.h, std::max(1, (int)std::lround(px * f)))); return l; }
// O logo do Windows vem sempre de arquivos do proprio Windows instalado; nada e copiado para dentro do app.
struct Mask { int w = 0, h = 0; vector<uint8_t> a; };      // so a forma, sem cor
inline Mask maskGlyph(const wchar_t* face, wchar_t ch, BYTE charset) {      // letra grande desenhada direto pelo GDI: nao depende da altura de linha da fonte
    Mask m; HDC dc = CreateCompatibleDC(0); const int n = 384; HFONT f = CreateFontW(-n * 2 / 3, 0, 0, 0, 400, 0, 0, 0, charset, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, face); HGDIOBJ of = SelectObject(dc, f); wchar_t real[64] = L""; GetTextFaceW(dc, 64, real); WORD gi = 0xFFFF;
    if (!_wcsicmp(real, face) && GetGlyphIndicesW(dc, &ch, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS) == 1 && gi != 0xFFFF && gi) {
        BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), n, -n, 1, 32, BI_RGB }; uint32_t* p; HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&p, 0, 0); HGDIOBJ ob = SelectObject(dc, b); memset(p, 0, n * n * 4); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255)); SetTextAlign(dc, TA_CENTER | TA_BASELINE);
        ExtTextOutW(dc, n / 2, n * 5 / 6, ETO_GLYPH_INDEX, 0, (LPCWSTR)&gi, 1, 0); GdiFlush(); m.w = m.h = n; m.a.resize(n * n); for (int i = 0; i < n * n; i++) m.a[i] = p[i] >> 8 & 255; SelectObject(dc, ob); DeleteObject(b);
    }
    SelectObject(dc, of); DeleteObject(f); DeleteDC(dc); return m;
}
inline bool crop(const Mask& m, int& x0, int& y0, int& x1, int& y1) { x0 = m.w; y0 = m.h; x1 = y1 = -1; for (int y = 0; y < m.h; y++) for (int x = 0; x < m.w; x++) if (m.a[(size_t)y * m.w + x] > 90) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } return x1 - x0 > 8 && y1 - y0 > 8; }
inline bool fourPanes(const Mask& m) {      // quatro paineis cheios separados por uma cruz vazia
    int x0, y0, x1, y1; if (!crop(m, x0, y0, x1, y1)) return false; int w = x1 - x0 + 1, h = y1 - y0 + 1; if (w * 10 < h * 8 || h * 10 < w * 8) return false; auto at = [&](int x, int y) { return m.a[(size_t)y * m.w + x] > 128; };
    int cx = -1, cy = -1; for (int x = x0 + w * 35 / 100; x <= x0 + w * 65 / 100; x++) { int f = 0; for (int y = y0; y <= y1; y++) f += at(x, y); if (f * 100 <= h * 10) { cx = x; break; } } for (int y = y0 + h * 35 / 100; y <= y0 + h * 65 / 100; y++) { int f = 0; for (int x = x0; x <= x1; x++) f += at(x, y); if (f * 100 <= w * 10) { cy = y; break; } } if (cx < 0 || cy < 0) return false;
    for (int q = 0; q < 4; q++) { int a = q & 1 ? cx + 1 : x0, b = q & 1 ? x1 : cx - 1, c = q & 2 ? cy + 1 : y0, d = q & 2 ? y1 : cy - 1, f = 0, t = 0; for (int y = c; y <= d; y++) for (int x = a; x <= b; x++) { t++; f += at(x, y); } if (!t || f * 100 < t * 52) return false; } return true;
}
inline const Mask& logoMask() {
    static const Mask best = [] {
        for (auto n : { L"Segoe Fluent Icons", L"Segoe MDL2 Assets" }) { Mask m = maskGlyph(n, 0xE782, DEFAULT_CHARSET); if (fourPanes(m)) return m; }
        wchar_t sys[MAX_PATH], win[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); GetWindowsDirectoryW(win, MAX_PATH);       // depois, entre os icones dos programas do Windows
        for (wstring f : { wstring(sys) + L"\\winver.exe", wstring(win) + L"\\explorer.exe", wstring(sys) + L"\\imageres.dll", wstring(sys) + L"\\shell32.dll" }) {
            vector<HICON> ic(700, (HICON)0); vector<UINT> id(700); UINT n = PrivateExtractIconsW(f.c_str(), 0, 96, 96, ic.data(), id.data(), (UINT)ic.size(), 0); Mask m; if (n > ic.size()) n = 0;
            for (UINT i = 0; i < n; i++) { if (!ic[i]) continue; if (!m.w) { Pix p = fromIcon(ic[i]); Mask k; k.w = p.w; k.h = p.h; k.a.resize(p.px.size()); for (size_t q = 0; q < p.px.size(); q++) k.a[q] = p.px[q] >> 24; if (fourPanes(k)) m = k; } DestroyIcon(ic[i]); } if (m.w) return m;
        }
        return maskGlyph(L"Wingdings", 0xF0FF, SYMBOL_CHARSET);      // ultimo recurso: o logo classico, presente em todo Windows
    }();
    return best;
}
inline Sprite maskSprite(const Mask& m, int px) {
    Sprite o; int x0, y0, x1, y1; if (!m.w || !crop(m, x0, y0, x1, y1)) return o; float k = std::max(x1 - x0 + 1, y1 - y0 + 1) / (float)px, ox = (x0 + x1 + 1 - px * k) / 2, oy = (y0 + y1 + 1 - px * k) / 2; o.mask = true; o.w = o.h = px; o.px.assign((size_t)px * px, 0);
    auto cover = [](float a, float b, int i) { return std::max(0.f, std::min(b, i + 1.f) - std::max(a, (float)i)); };
    for (int y = 0; y < px; y++) for (int x = 0; x < px; x++) { float ya = oy + y * k, yb = ya + k, xa = ox + x * k, xb = xa + k, s = 0; for (int j = std::max(0, (int)std::floor(ya)); j < std::min((float)m.h, yb); j++) for (int i = std::max(0, (int)std::floor(xa)); i < std::min((float)m.w, xb); i++) s += m.a[(size_t)j * m.w + i] * cover(ya, yb, j) * cover(xa, xb, i); o.px[(size_t)y * px + x] = (uint32_t)std::min(255.f, s / (k * k) + .5f) * 0x01010101u; }
    return o;
}
inline Sprite systemLogo(int px) { return maskSprite(logoMask(), px); }
// simbolo do Bluetooth, tambem da fonte de icones do Windows; sem ela, um desenho generico de ondas
inline Sprite btGlyph(float dip, float scale) { static const Mask m = [] { for (auto n : { L"Segoe Fluent Icons", L"Segoe MDL2 Assets" }) { Mask k = maskGlyph(n, 0xE702, DEFAULT_CHARSET); int a, b, c, d; if (k.w && crop(k, a, b, c, d)) return k; } return Mask(); }(); Sprite s; if (m.w) s = maskSprite(m, (int)std::lround(dip * scale * .92f)); return s.ok() ? s : glyph(G_DEVICE, dip, scale); }
inline Levels logoLevels(float dip, float scale, float zoom) { auto l = std::make_shared<vector<Sprite>>(); for (float f : steps(zoom)) { Sprite s = systemLogo(std::max(4, (int)std::lround(dip * f * scale))); if (!s.ok()) return nullptr; l->push_back(s); } return l; }
