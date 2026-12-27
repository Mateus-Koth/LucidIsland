#pragma once
// Previa das janelas: miniaturas ao vivo feitas pelo proprio Windows (DWM), dentro de um painel de vidro.
// Cada miniatura e uma janelinha presa ao painel; quem desenha e a placa de video, so enquanto a previa esta aberta.
static LRESULT CALLBACK thumbProc(HWND, UINT, WPARAM, LPARAM);
struct Peek {
    enum { MAX = 6 }; Surface s; Spring X, W, A, hx, ha, la; Light L{ 0, 0, 0 }; std::shared_ptr<App> app, want, block; vector<HWND> wins; vector<wstring> names; HWND th[MAX]{}; HTHUMBNAIL ht[MAX]{}; SIZE sz[MAX]{}; bool live_[MAX]{};
    Sprite mask, txt, icon, big; bool ink = false, on = false, vis = false, over = false, placed = false, redraw = false, stale = false; double since = 0, closeAt = 1e9; float wantX = 0, bottom = 0; int mon = 0, n = 0, extra = 0, hot = -1; bool hotX = false;
    float tw() const { return 200 * cfg.peekSize; } float thh() const { return 116 * cfg.peekSize; } float card() const { return tw() + 14; } float high() const { return thh() + 52; } float wide() const { return 14 + n * card() + std::max(0, n - 1) * 4 + (extra ? 72 : 0); } float left(int i) const { return 7 + i * (card() + 4); }
    void ask(std::shared_ptr<App> a, float x, float b, double t) { if (mon != BI) { kill(); mon = BI; } if (a == block) return; block = nullptr; if (!on) since = t; on = true; want = a; wantX = x; bottom = b; closeAt = 1e9f; if (vis && A.t == 0) A.t = 1; }
    void now_(std::shared_ptr<App> a, float x, float b) { block = nullptr; ask(a, x, b, secs()); since = -9; }
    void away() { block = nullptr; if (!vis) { on = false; return; } if (!over) closeAt = std::min(closeAt, secs() + .3f); }     // da tempo de levar o mouse ate a previa
    void hide() { on = over = false; closeAt = 1e9f; hot = -1; if (vis) { A.t = 0; drop(); redraw = true; } }
    void kill() { hide(); if (vis) { vis = false; ShowWindow(s.h, SW_HIDE); s.feed->stop(); s.release(); } A.set(0); mask = txt = icon = big = Sprite(); app = want = block = nullptr; }
    wstring title(HWND h) const { wstring t = winText(h), e = L" - " + app->name; if (t.size() > e.size() && !t.compare(t.size() - e.size(), e.size(), e)) t.resize(t.size() - e.size()); return t; }     // o nome do app ja esta no icone
    void drop() { for (int i = 0; i < MAX; i++) { if (ht[i] && !testing) DwmUnregisterThumbnail(ht[i]); ht[i] = 0; live_[i] = false; if (th[i] && placed) ShowWindow(th[i], SW_HIDE); } placed = false; }
    void reset() { drop(); for (auto& h : th) if (h) { DestroyWindow(h); h = 0; } }
    void fill() {
        drop(); app = want; wins.clear(); for (HWND h : here(*app)) if (IsWindow(h)) wins.push_back(h); int fit = std::clamp((int)((MON.right - MON.left) / S - 100) / (int)(card() + 4), 1, (int)MAX); n = std::min((int)wins.size(), fit); extra = (int)wins.size() - n; names.clear(); hot = -1; ha.t = 0;
        for (int i = 0; i < n; i++) {
            names.push_back(title(wins[i])); if (IsIconic(wins[i])) continue;      // minimizada: o Windows nao guarda a imagem para outros programas
            if (!th[i]) { th[i] = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"IlhasPrevia", L"", WS_POPUP, 0, 0, 10, 10, s.h, 0, HI, 0); int r = 3; DwmSetWindowAttribute(th[i], 33, &r, sizeof r); DWORD no = 0xFFFFFFFE; DwmSetWindowAttribute(th[i], 34, &no, sizeof no); if (s.excluded && !testing) SetWindowDisplayAffinity(th[i], 0x11); }
            if (testing) { ht[i] = (HTHUMBNAIL)1; sz[i] = SIZE{ i & 1 ? 900 : 1600, 900 }; live_[i] = true; continue; }
            if (FAILED(DwmRegisterThumbnail(th[i], wins[i], &ht[i])) || !ht[i]) { ht[i] = 0; continue; } if (SUCCEEDED(DwmQueryThumbnailSourceSize(ht[i], &sz[i])) && sz[i].cx > 8 && sz[i].cy > 8) live_[i] = true; else { DwmUnregisterThumbnail(ht[i]); ht[i] = 0; }
        }
        W.t = px(wide()); if (app->src.ok()) { icon = resample(app->src.px.data(), app->src.w, app->src.h, px(16)); big = resample(app->src.px.data(), app->src.w, app->src.h, px(40)); } else icon = big = Sprite(); paint(); redraw = true; stale = false;
    }
    void place() {      // so depois que o painel para de se mexer
        placed = true; for (int i = 0; i < n; i++) {
            if (!live_[i]) continue; float bw = tw() * S, bh = thh() * S, k = std::min(1.f, std::min(bw / sz[i].cx, bh / sz[i].cy)); int w = std::max(8, (int)(sz[i].cx * k)), h = std::max(8, (int)(sz[i].cy * k)), x = s.x + (int)(s.g.sx + (left(i) + 7) * S + (bw - w) / 2), y = s.y + (int)(s.g.sy + 38 * S + (bh - h) / 2);
            if (!testing) { DWM_THUMBNAIL_PROPERTIES p{}; p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY; p.rcDestination = RECT{ 0, 0, w, h }; p.fVisible = TRUE; p.opacity = 255; p.fSourceClientAreaOnly = FALSE; DwmUpdateThumbnailProperties(ht[i], &p); }
            SetWindowPos(th[i], HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
    }
    void paint() {
        using namespace Gdiplus; int w = px(wide()), h = px(high()); Canvas m(w, h, S); m.g->ScaleTransform(S, S); txt = TextEngine::blank(w, h); ink = s.dark.t > .5f;
        for (int i = 0; i < n; i++) {
            float x = left(i); TX.draw(txt, names[i], 12.5f * S, i == 0 && n == 1, (x + 31) * S, 8 * S, (card() - 62) * S, 28 * S, 0, 1, ink); Pen q(Canvas::wh(i == hot && hotX ? 1 : .62f), 1.6f); q.SetStartCap(LineCapRound); q.SetEndCap(LineCapRound); float cx = x + card() - 17, cy = 22; m.g->DrawLine(&q, cx - 4, cy - 4, cx + 4, cy + 4); m.g->DrawLine(&q, cx + 4, cy - 4, cx - 4, cy + 4);
            if (!live_[i]) { GraphicsPath p; roundPath(p, x + 7, 38, tw(), thh(), 7); SolidBrush b(Canvas::wh(.10f)); m.g->FillPath(&b, &p); if (IsIconic(wins[i])) TX.draw(txt, TL(L"Minimizada"), 12 * S, false, (x + 7) * S, (38 + thh() / 2 + 24) * S, tw() * S, 18 * S, 1, .8f, ink); }
        }
        if (extra) TX.draw(txt, TL(L"mais {}", extra), 13 * S, true, (left(n) + 2) * S, 0, 62 * S, h, 1, .9f, ink); mask = m.done();
    }
    void draw() {
        auto& g = s.g; float D = s.dark.x, ox = g.sx + (g.sw - px(wide())) / 2, a = std::clamp(1 - std::fabs(W.t - W.x) / (90 * S), 0.f, 1.f); g.begin(); g.light({ L.x, L.y, la.x }, D); if (hot >= 0 || ha.x > .01f) g.pill({ ox + hx.x, g.sy + g.sh / 2, card() * S, g.sh - 10 * S, ha.x, (6 + 10 * cfg.round) * S }, D);
        float cx = std::floor(ox) + mask.w / 2.f, cy = g.sy + mask.h / 2.f; g.sprite(mask, cx, cy, 1, a, D); g.sprite(txt, cx, cy, 1, a, D);
        for (int i = 0; i < n; i++) { if (icon.ok()) g.sprite(icon, ox + (left(i) + 18) * S, g.sy + 22 * S, 1, a, D); if (!live_[i] && big.ok()) g.sprite(big, ox + (left(i) + 7 + tw() / 2) * S, g.sy + (38 + thh() / 2 - (IsIconic(wins[i]) ? 4 : 0)) * S, 1, a * .95f, D); }
    }
    bool busy() { if (on && !vis) wakeAt(since + cfg.peekWait + .005f); if (!vis) return false; if (closeAt < 1e8f) wakeAt(closeAt); return X.busy() || W.busy() || A.busy() || hx.busy() || ha.busy() || la.busy() || s.dark.busy() || s.dirty || redraw || stale || (on && want != app); }
    void frame(double t, float dt) {
        if (vis && t >= closeAt && !over) hide();
        if (on && want && here(*want).empty()) { if (vis) hide(); else on = false; }
        if (on && !vis && want && t - since > cfg.peekWait) { fill(); if (!n) { on = false; return; } X.set(wantX); W.set(W.t); A.k = 420; A.c = 37; A.set(0); A.t = 1; ha.set(0); la.set(0); vis = true; s.feed = &eyes[BI].view; s.frozen = !s.excluded; if (s.frozen) s.snap(RECT{ MON.left, (LONG)bottom - px(high() + 40), MON.right, (LONG)bottom + px(20) }); eyes[BI].poke(); s.needBlur = -1; s.g.W = 0; ShowWindow(s.h, SW_SHOWNOACTIVATE); }
        if (!vis) return; if (on && want && (want != app || (stale && !same()))) { fill(); if (!n) { hide(); return; } } else if (stale) { stale = false; bool ch = false; for (int i = 0; i < n; i++) { wstring q = title(wins[i]); if (q != names[i]) { names[i] = q; ch = true; } } if (ch) { paint(); redraw = true; } }
        if (on) X.t = wantX; X.k = W.k = 340; X.c = W.c = 34; hx.k = 420; hx.c = 36; bool an = X.step(dt) | W.step(dt) | A.step(dt) | hx.step(dt) | ha.step(dt) | la.step(dt) | s.dark.step(dt); if (A.t == 0 && A.x < .03f) { bool k = on; kill(); on = k && want; return; }
        int pad = px(14), w = (int)std::lround(W.x), h = px(high()), nx = (int)std::lround(std::clamp(X.x - w / 2.f, MON.left + 8 * S, std::max(MON.left + 8 * S, MON.right - 8 * S - w))) - pad, ny = (int)bottom - h - pad; bool mv = nx != s.x || ny != s.y || s.g.W != w + 2 * pad || s.g.H != h + 2 * pad; if (s.frozen && mv) s.needBlur = -1; if (mv && placed) { placed = false; for (int i = 0; i < n; i++) if (th[i]) ShowWindow(th[i], SW_HIDE); }
        if (s.excluded) { s.feed->aim(RECT{ MON.left, ny, MON.right, ny + h + 2 * pad }); if (mv) s.feed->watch(nx - MON.left, nx - MON.left + w + 2 * pad, 0, 0); }
        s.x = nx; s.y = ny; if (s.g.W != w + 2 * pad || s.g.H != h + 2 * pad) { s.g.shape(w + 2 * pad, h + 2 * pad, pad, pad, w, h, std::min((9 + 12 * cfg.round) * S, h / 2.f), S); s.dirty = true; } if (A.busy() && A.t > 0) s.rim = true; if (s.dark.busy()) s.dirty = true;
        bool up = s.update(t, panel.look(), mv, 1 + 1.6f * (1 - std::clamp(A.x, 0.f, 1.f))); if (ink != (s.dark.t > .5f)) { paint(); redraw = true; } if (up || an || redraw) { redraw = false; draw(); s.present(A.x); }
        if (!placed && A.t > 0 && A.x > .55f && std::fabs(W.t - W.x) < 1 && std::fabs(X.t - X.x) < 1) { W.set(W.t); X.set(X.t); if (!mv) place(); else redraw = true; }
    }
    bool same() const { size_t k = 0; for (HWND h : here(*app)) { if (k >= wins.size() || wins[k] != h) return false; k++; } if (k != wins.size()) return false; for (int i = 0; i < n; i++) if (live_[i] == (bool)IsIconic(wins[i])) return false; return true; }
    int at(int mx, int my, bool& x) { float ox = s.g.sx + (s.g.sw - px(wide())) / 2, u = (mx - ox) / S, v = (my - s.g.sy) / S; x = false; if (v < 0 || v > high()) return -1; for (int i = 0; i < n; i++) if (u >= left(i) && u < left(i) + card()) { x = v < 37 && u > left(i) + card() - 32; return i; } return extra && u >= left(n) ? n : -1; }
    void move(int mx, int my) { over = true; closeAt = 1e9f; L.x = mx; L.y = my; la.t = cfg.light > .5f; if (la.t > 0) redraw = true; bool x; int i = at(mx, my, x); if (i != hot || x != hotX) { redraw = true; bool d = x != hotX || (hotX && i != hot); hot = i; hotX = x; if (d) paint(); if (i >= 0 && i < n) { float c = (left(i) + card() / 2) * S; if (ha.x < .05f) hx.set(c); hx.t = c; ha.t = 1; } else ha.t = 0; } }
    bool inside() { POINT p; GetCursorPos(&p); HWND w = WindowFromPoint(p); if (w == s.h) return true; for (HWND q : th) if (q && q == w) return true; return false; }
    void leave() { if (inside()) return; over = false;      // passou do vidro para a miniatura (ou o contrario): continua dentro
        hot = -1; hotX = false; ha.t = la.t = 0; closeAt = secs() + .25f; redraw = true; }
    void click(int mx, int my, bool mid);
} peek;
static LRESULT CALLBACK thumbProc(HWND h, UINT m, WPARAM w, LPARAM l) {     // as miniaturas repassam o mouse para o painel
    Use u(peek.mon); POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; auto conv = [&] { ClientToScreen(h, &p); p.x -= peek.s.x; p.y -= peek.s.y; };
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_SETCURSOR: SetCursor(LoadCursor(0, IDC_ARROW)); return 1;
    case WM_MOUSEMOVE: { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); conv(); if (peek.vis) peek.move(p.x, p.y); } return 0;
    case WM_MOUSELEAVE: if (peek.vis) peek.leave(); return 0;
    case WM_LBUTTONUP: case WM_MBUTTONUP: conv(); if (peek.vis) peek.click(p.x, p.y, m == WM_MBUTTONUP); return 0;
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); HBRUSH b = CreateSolidBrush(testing ? RGB(70, 110, 150) : RGB(24, 26, 32)); FillRect((HDC)w, &r, b); DeleteObject(b); } return 1;
    case WM_CLOSE: case WM_DPICHANGED: return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
