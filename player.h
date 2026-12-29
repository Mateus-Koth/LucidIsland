#pragma once
// Tocador de vidro. Pode ser uma terceira ilha, ao lado da ilha da direita, ou sair de dentro dela.
// Pequeno, mostra a capa e as barrinhas; com o mouse em cima, cresce e mostra o nome, os botoes e a posicao. So existe na tela principal.
static Music music;
struct Player {
    enum { OW = 290, OH = 112 }; Surface s; Spring R, B, W, H, A, O, la, hx, ha; Light L{ 0, 0, 0 }; Song song; Sprite big, small, mini, full; Glyph shown = G_PLAY; bool vis = false, open = false, lift = false, over = false, tight = false, redraw = false, ink = false, was = false; int hot = -1; double openAt = 1e9, closeAt = 1e9, quietAt = 0, beatAt = 0, barAt = 0; float anchor = 0; RECT aimed{}; Spring C; double goneAt = 0; bool hid = false;      // C: capa, nome e barrinhas; hid: sumiu por outro motivo (jogo, monitor), entao volta sem a gota
    static bool own() { return cfg.musAt < .5f; }
    bool ready() const { return cfg.mus > .5f && song.on && (song.playing || secs() < quietAt) && scr[0].on && !scr[0].asleep && mode != SLEEP; }      // pausada: fica mais 2 minutos e sai sozinha
    static bool liquid() { return own() && cfg.musDrop > .5f && mode == NORMAL && !bars[0].stat.off && bars[0].stat.s.h; }
    bool away_() const { return !vis || (gota.dir < 0 && gota.t < gota.hand() + .045f); }      // sem janela propria, quem desenha a ilha da musica e a gota; na troca as duas desenham juntas por um quadro, para nao piscar
    void replay() {      // trocou o tipo nas configuracoes: mostra na hora, com ou sem musica
        if (!liquid()) { bool d = gota.on; gota.stop(); if (d) { aimed = RECT{}; syncStat(); } return; } bool m = ready(); if (vis) { shrink(); vanish(); } gota.start((int)cfg.musDrop, !m); syncStat(); syncApps();
    }
    // largura pequena: capa, nome (se couber) e barrinhas
    static float pic() { return std::min(30.f, cfg.height - 16); } float mw() const { float in = (cfg.height - pic()) / 2 + 1; return in + pic() + (tight ? 0 : 88) + (cfg.musBars > .5f ? 40 : tight ? in - 2 : 14); } float row() const { return cfg.height * S; }
    float room() const { return BI == 0 && own() && (ready() || gota.on) ? mw() * S + 10 * S : 0; }      // espaco que ela pede entre as duas ilhas (px)
    Island& stat() const { return bars[0].stat; } float edge() const { auto& t = stat(); return t.s.g.W ? t.s.x + t.s.g.sx - 10 * S : MON.right - cfg.side * S - t.width.t - 10 * S; }      // encostada na ilha da direita, mesmo quando ela cresce com o mouse
    // ---- desenhos ----
    static Sprite round(const Sprite& c, int px_, float r) { Sprite q = resample(c.px.data(), c.w, c.h, px_); for (int y = 0; y < q.h; y++) for (int x = 0; x < q.w; x++) { float ax = std::max(std::fabs(x + .5f - q.w / 2.f) - q.w / 2.f + r, 0.f), ay = std::max(std::fabs(y + .5f - q.h / 2.f) - q.h / 2.f + r, 0.f), a = std::clamp(r - std::sqrt(ax * ax + ay * ay) + .5f, 0.f, 1.f); if (a < 1) { uint32_t& p = q.px[(size_t)y * q.w + x], o = 0; for (int b = 0; b < 32; b += 8) o |= (uint32_t)((p >> b & 255) * a) << b; p = o; } } return q; }
    static std::shared_ptr<Sprite> blank_() {      // sem capa: uma nota sobre um degrade
        static std::shared_ptr<Sprite> b; if (b) return b; b = std::make_shared<Sprite>(); Canvas c(192, 192, 1, false); Gdiplus::LinearGradientBrush g(Gdiplus::PointF(0, 0), Gdiplus::PointF(192, 192), Gdiplus::Color(255, 90, 98, 220), Gdiplus::Color(255, 196, 84, 190)); c.g->FillRectangle(&g, 0, 0, 192, 192); Sprite n = glyph(G_NOTE, 104, 1); Gdiplus::Bitmap m(n.w, n.h, n.w * 4, PixelFormat32bppPARGB, (BYTE*)n.px.data()); c.g->DrawImage(&m, 44, 42, n.w, n.h); *b = c.done(); return b;
    }
    void art() { auto c = song.cover ? song.cover : blank_(); big = round(*c, px(52), 12 * S); small = round(*c, px(pic()), 8 * S); }
    wstring title() const { return song.title.empty() ? wstring(TL(L"Tocando agora")) : song.title; }
    void words() {
        ink = s.dark.t > .5f; int w = px(78), h = px(cfg.height); mini = TextEngine::blank(w, h); TX.draw(mini, title(), 13 * S, true, 0, 0, w, h - 1, 0, 1, ink); int W_ = px(OW), H_ = px(OH); full = TextEngine::blank(W_, H_); TX.draw(full, title(), 14.5f * S, true, 80 * S, 17 * S, (OW - 96) * S, 24 * S, 0, 1, ink); TX.draw(full, song.artist, 12.5f * S, false, 80 * S, 41 * S, (OW - 96) * S, 20 * S, 0, .8f, ink);
    }
    // ---- estados ----
    void sync() {      // chegou novidade da musica
        Song o = song; song = music.get(); if (song.playing || !o.on) quietAt = 0; else if (o.playing) quietAt = secs() + 120;      // ja estava pausada quando apareceu: nem mostra
        if (song.on) { if (o.art != song.art || !o.on) big = Sprite(); if (o.title != song.title || o.artist != song.artist) full = Sprite(); } redraw = true; syncStat();      // ao sair, continua com a capa que tinha
    }
    void grow() { if (!vis || open) return; if (gota.on) { openAt = secs() + .05; wakeAt(openAt); return; } open = true; openAt = 1e9; tip.hide(); peek.hide(); music.watch(true); float need = (OW - mw()) * S + 8 * S, dock = bars[0].dock.off ? MON.left : bars[0].dock.s.x + bars[0].dock.s.g.sx + bars[0].dock.s.g.sw; lift = !own() || edge() - mw() * S - dock < need; aim_(true); }
    void shrink() { if (!open) return; open = false; closeAt = openAt = 1e9; hot = -1; ha.t = 0; music.watch(false); }
    void ask(float x) { anchor = x; closeAt = 1e9; if (open) return; if (!vis) { appear(); openAt = secs() + .16; } wakeAt(openAt); }      // mouse na capa dentro da ilha da direita
    void away() { if (own()) return; if (open) closeAt = std::min(closeAt, secs() + .3); else openAt = 1e9; }
    void vanish() { vis = open = over = false; goneAt = 0; openAt = closeAt = 1e9; hot = -1; ShowWindow(s.h, SW_HIDE); s.release(); A.set(0); aimed = RECT{}; }      // a janela sai e a gota continua de onde ela estava
    void kill() { gota.stop(); hid = song.on; goneAt = 0; if (open) music.watch(false); open = over = false; openAt = closeAt = 1e9; hot = -1; if (vis) { vis = false; ShowWindow(s.h, SW_HIDE); s.feed->stop(); s.release(); } A.set(0); big = small = mini = full = Sprite(); aimed = RECT{}; }
    void aim_(bool wide) {      // area do fundo a vigiar: so a linha das ilhas ou, aberta, tudo o que ela pode ocupar
        if (!s.excluded || !s.feed || gota.on) return; int m = px(14), rx = (int)edge(); RECT r = own() ? RECT{ rx - px(wide ? OW + 30 : mw() + 24), MON.bottom - px(cfg.margin) - (wide ? px(cfg.height + 12 + OH) : px(cfg.height)) - m, rx + px(40), MON.bottom } : RECT{ (int)anchor - px(OW), MON.bottom - px(cfg.margin + cfg.height + 12 + OH) - m, std::min((int)anchor + px(OW), (int)MON.right), MON.bottom }; if (EqualRect(&r, &aimed)) return; aimed = r; s.feed->aim(r); eyes[0].poke();
    }
    void appear() { if (vis) return; vis = true; s.feed = &eyes[0].song; s.frozen = false; s.needBlur = -1; s.g.W = 0; aimed = RECT{}; O.set(0); A.set(0); ha.set(0); la.set(0); R.set(own() ? edge() : 0); W.set(mw() * S); H.set(row()); B.set(cfg.margin * S); aim_(!own()); C.set(1); redraw = true; }
    bool ghost() const {      // ao subir, o lugar de onde ela saiu continua valendo como dentro
        POINT p; GetCursorPos(&p); float x1 = edge(), x0 = x1 - mw() * S; if (!own()) { x0 = anchor - 34 * S; x1 = anchor + 34 * S; } return lift && p.x >= x0 && p.x <= x1 && p.y >= MON.bottom - (cfg.margin + cfg.height + 14) * S;
    }
    bool dance() const { return (vis || (!own() && ready())) && song.playing && cfg.musBars > .5f && mode == NORMAL; }
    float bar(int i, double t) const { if (!song.playing) return .26f; if (mode != NORMAL) return i == 1 ? .8f : .5f; static const double f[] = { 7.1, 9.7, 8.3 }, g[] = { 3.1, 2.3, 4.2 }; return (float)(.62 + .26 * std::sin(t * f[i] + i * 2) + .12 * std::sin(t * g[i] * 2 + i)); }
    bool busy() {
        if (gota.on) return true; if (goneAt > 0 && secs() < goneAt + .3) wakeAt(goneAt + .301); if (openAt < 1e8) wakeAt(openAt); if (closeAt < 1e8) wakeAt(closeAt); if (song.on && !song.playing && secs() < quietAt) wakeAt(quietAt + .05); if (!vis) return false; if (dance()) wakeAt(beatAt); if (open && song.playing) wakeAt(barAt);
        return R.busy() || B.busy() || W.busy() || H.busy() || A.busy() || O.busy() || C.busy() || la.busy() || hx.busy() || ha.busy() || s.dark.busy() || s.dirty || redraw;
    }
    void frame(double t, float dt) {
        bool rd = ready(), ow = own(), lq = liquid(); if (rd) goneAt = 0; else if (vis && lq && !scr[0].asleep && !gota.on) { if (goneAt <= 0) goneAt = t; rd = t - goneAt < .3; }      // entre uma faixa e outra alguns apps somem por um instante: espera para ver se foi mesmo embora
        if (rd != was) { was = rd; syncStat(); } if (!s.h) return; if (gota.on && !lq) { gota.stop(); gota.ended = true; } if (gota.ended) { gota.ended = false; aimed = RECT{}; if (!vis) s.feed->stop(); syncStat(); syncApps(); }
        if (gota.on) { if (rd) gota.demo = false; if (!gota.demo) gota.dir = rd ? 1 : -1; if (gota.demo) {} else if (!vis && rd && gota.t >= gota.hand()) { appear(); A.set(1); C.set(0); s.dark.set(bars[0].stat.s.dark.x); aimed = songR; } else if (vis && !rd && gota.t < gota.hand()) vanish(); }
        else if (rd && ow && !vis) { if (lq && !hid) { gota.start((int)cfg.musDrop); syncStat(); } else appear(); hid = false; } else if (!rd && vis && ow && lq && !open && O.x < .05f && A.x > .9f) { shrink(); gota.back(); }
        if (!rd) { shrink(); openAt = 1e9; } if (gota.on && openAt < 1e8) openAt = std::max(openAt, t + .05);
        if (t >= openAt) { openAt = 1e9; grow(); } if (panel.open && open) shrink(); if (t >= closeAt) { if (ghost()) closeAt = t + .12; else { closeAt = 1e9; if (!over) shrink(); } } if (!vis) return; A.t = rd ? ow || open : gota.on || (lq && O.x >= .05f); C.k = 220; C.c = 27; C.t = !gota.on || (rd && gota.t >= gota.hand());
        for (Spring* q : { &R, &B, &W, &H }) { q->k = 330; q->c = 31; } O.k = 260; O.c = 30; A.k = 300; A.c = 30; hx.k = 420; hx.c = 36; W.t = open || !ow ? OW * S : mw() * S; H.t = open || !ow ? OH * S : row(); B.t = open && !lift && ow ? cfg.margin * S : open || !ow ? (cfg.margin + cfg.height + 9) * S : cfg.margin * S; O.t = open || !ow; if (!ow) { O.set(1); W.set(W.t); H.set(H.t); B.set(B.t); }
        if (ow) { float e = edge(); if (stat().width.busy() || std::fabs(e - R.x) < 40 * S) R.set(e); R.t = e; } else { R.t = std::clamp(anchor + OW * S / 2, MON.left + 12 * S + OW * S, MON.right - cfg.side * S); if (A.x < .05f) R.set(R.t); }
        if (gota.on) { const Blob& b = gota.ex; R.set(edge() + 10 * S + b.x + b.w / 2); W.set(b.w); H.set(b.h); B.set(cfg.margin * S + row() / 2 - b.y - b.h / 2); O.set(0); redraw = true; }      // o fim do movimento ja e nesta janela
        bool an = R.step(dt) | B.step(dt) | W.step(dt) | H.step(dt) | A.step(dt) | O.step(dt) | C.step(dt) | la.step(dt) | hx.step(dt) | ha.step(dt) | s.dark.step(dt); if (A.t == 0 && A.x < .03f && (!rd || openAt > 1e8)) { kill(); hid = false; return; } if (!open && ow && !O.busy() && !B.busy()) aim_(false);
        int pad = px(14), w = std::max((int)std::lround(W.x), px(20)), h = std::max((int)std::lround(H.x), px(20)), nx = (int)std::lround(R.x) - w - pad, ny = MON.bottom - (int)std::lround(B.x) - h - pad, gw = w + 2 * pad, gh = h + pad + std::max(std::min(pad, std::max((int)std::lround(B.x), px(4))), lift && ow ? (int)std::lround(B.x - cfg.margin * S) : 0); float o = std::clamp(O.x, 0.f, 1.f), r = (row() / 2 * cfg.round) * (1 - o) + std::min((9 + 12 * cfg.round) * S, h / 2.f) * o; bool mv = nx != s.x || ny != s.y || s.g.W != gw || s.g.H != gh;
        s.x = nx; s.y = ny; if (s.g.W != gw || s.g.H != gh || std::fabs(s.g.sr - std::max(r, .5f)) > .3f) { s.g.shape(gw, gh, pad, pad, w, h, r, S); s.dirty = mv = true; } if (mv && s.excluded) s.feed->watch(nx - aimed.left, nx - aimed.left + gw, 0, gota.on ? 1 << 20 : 0);
        Style st = style, pl = panel.look(); st.blur += (pl.blur - st.blur) * o; st.opac += (pl.opac - st.opac) * o; if (s.dark.busy()) s.dirty = true; bool up = s.update(t, st, mv);
        if (!big.ok()) art(); if (!full.ok() || ink != (s.dark.t > .5f)) { words(); redraw = true; } bool step = ow && dance() && t >= beatAt; if (step) beatAt = t + .0625; if (!ow && open && song.playing) wakeAt(barAt); if (open && song.playing && t >= barAt) { barAt = t + .5; redraw = true; }
        if (up || an || redraw || (step && ((O.x > .02f && O.x < .4f) || C.x < 1))) { redraw = false; draw(t); if (lift && ow && B.x > cfg.margin * S + 2) keep(); s.present(A.x); } else if (step && O.x <= .02f) patch(s, s.g.sx + s.g.sw - 25 * S, s.g.sy + s.g.sh / 2, 1, A.x, t); if (!IsWindowVisible(s.h)) ShowWindow(s.h, SW_SHOWNOACTIVATE);
    }
    static constexpr float BX[3] = { 34, 74, 114 }; static constexpr float BY = 88;
    void draw(double t) {
        auto& g = s.g; float D = s.dark.x, o = std::clamp(O.x, 0.f, 1.f), c = std::clamp(C.x, 0.f, 1.f), a0 = std::clamp(1 - o * 3, 0.f, 1.f) * c, a1 = std::clamp(o * 2.2f - 1.2f, 0.f, 1.f), x0 = g.sx, y0 = g.sy, mid = g.sy + g.sh / 2; g.begin(); g.light({ L.x, L.y, la.x }, D); if (ha.x > .01f && a1 > 0) g.pill({ x0 + hx.x, y0 + BY * S, 38 * S, 34 * S, ha.x * a1, (6 + 10 * cfg.round) * S }, D);
        float cs = small.w / 2.f, in = (row() - small.w) / 2 + 1 * S, cx = x0 + (in + cs) * (1 - o) + 42 * S * o, cy = (y0 + g.sh - row() / 2) * (1 - o) + (y0 + 40 * S) * o; if (o < .02f) cy = mid; float want = small.w + (big.w - small.w) * o; if (o < .02f) g.sprite(small, cx, cy, 1, c, D); else g.sprite(big, cx, cy, want / big.w, c, D);
        if (a0 > 0) { if (!tight) g.sprite(mini, x0 + in + small.w + 10 * S + mini.w / 2.f, mid, 1, a0, D); if (cfg.musBars > .5f) beats(g, x0 + g.sw - 25 * S, mid, 1, a0, D, t); }
        if (a1 > 0) {
            g.sprite(full, x0 + full.w / 2.f, y0 + full.h / 2.f, 1, a1, D); Glyph m[] = { G_PREV, song.playing ? G_PAUSE : G_PLAY, G_NEXT }; bool en[] = { song.prev, song.toggle, song.next }; for (int i = 0; i < 3; i++) g.sprite(glyph(m[i], i == 1 ? 21 : 19, S), x0 + BX[i] * S, y0 + BY * S, 1, a1 * (en[i] ? 1 : .35f), D);
            if (song.len > 1) { float bx = 146, bw = OW - 146 - 18, f = (float)std::clamp(song.now(t) / song.len, 0., 1.); g.dot(x0 + (bx + bw / 2) * S, y0 + BY * S, bw * S, 5 * S, .26f * a1, D); float fw = std::max(bw * f, 5.f); g.dot(x0 + (bx + fw / 2) * S, y0 + BY * S, fw * S, 5 * S, .95f * a1, D); }
        }
    }
    void beats(Glass& g, float cx, float cy, float z, float a, float D, double t) const { for (int i = 0; i < 3; i++) g.dot(cx + (i - 1) * 6 * S * z, cy, 3.2f * S * z, 18 * S * z * bar(i, t), a, D); }
    void keep() {      // quando ela sobe, o lugar de onde saiu continua pegando o mouse: quase invisivel (1 de 255), mas o clique nao cai na janela de tras
        auto& g = s.g; int x1 = std::min(g.W, (int)R.x - s.x), x0 = std::max(0, x1 - (int)(mw() * S)), y0 = std::max(0, (int)(MON.bottom - (cfg.margin + cfg.height + 9) * S) - s.y); g.touch(x0, y0, x1, g.H); for (int y = y0; y < g.H; y++) for (int x = x0; x < x1; x++) { uint32_t& o = g.out[(size_t)y * g.W + x]; if (!(o >> 24)) o = 0x01000000; }
    }
    void patch(Surface& q, float cx, float cy, float z, float a, double t) const {      // so o pedacinho das barrinhas: o resto da ilha nem e tocado
        auto& g = q.g; RECT r{ std::max(0L, (LONG)(cx - 10 * S * z)), std::max(0L, (LONG)(cy - 11 * S * z)), std::min((LONG)g.W, (LONG)(cx + 10 * S * z) + 1), std::min((LONG)g.H, (LONG)(cy + 11 * S * z) + 1) }; if (r.right <= r.left || r.bottom <= r.top) return; for (int y = r.top; y < r.bottom; y++) memcpy(&g.out[(size_t)y * g.W + r.left], &g.base[(size_t)y * g.W + r.left], (r.right - r.left) * 4); beats(g, cx, cy, z, 1, q.dark.x, t); q.present(a, &r);
    }
    // ---- mouse ----
    int at(int mx, int my) const { if (O.x < .8f) return -1; float x = (mx - s.g.sx) / S, y = (my - s.g.sy) / S; for (int i = 0; i < 3; i++) if (std::fabs(x - BX[i]) < 20 && std::fabs(y - BY) < 19) return i; return y < 72 && y > 0 && x > 0 && x < OW ? 9 : -1; }
    void move(int mx, int my) { over = true; closeAt = 1e9; L.x = mx; L.y = my; la.t = cfg.light > .5f; if (la.t > 0) redraw = true; if (!open && openAt > 1e8) { openAt = secs() + .14; wakeAt(openAt); } int i = at(mx, my); if (i == hot) return; hot = i; bool b = i >= 0 && i < 3 && (i == 0 ? song.prev : i == 1 ? song.toggle : song.next); if (b) { float x = BX[i] * S; if (ha.x < .05f) hx.set(x); hx.t = x; } ha.t = b; redraw = true; }
    void leave() { over = false; hot = -1; ha.t = la.t = 0; openAt = 1e9; if (open) closeAt = secs() + .3; redraw = true; }
    void click(int mx, int my, bool mid) {
        if (mid) { music.order(Music::TOGGLE); return; } if (!open) { grow(); return; } if (my > s.g.sy + s.g.sh + 2) return; int i = at(mx, my); if (i == 1 && song.toggle) { music.order(Music::TOGGLE); song.pos = song.now(secs()); song.at = secs(); song.playing = !song.playing; if (!song.playing) quietAt = secs() + 120; redraw = true; } else if (i == 0 && song.prev) music.order(Music::PREV); else if (i == 2 && song.next) music.order(Music::NEXT);
        else if (i == 9) { wstring q = lower(song.app); for (auto& a : apps.list) { wstring e = lower(a->exe); size_t p = e.find_last_of(L'\\'); if (!a->wins.empty() && (lower(a->aumid) == q || e == q || (p != wstring::npos && e.substr(p + 1) == q))) { Apps::show(a->wins[0]); break; } } }      // clique no nome: mostra quem esta tocando
    }
} player;
static void songHover(float x) { player.ask(x); } static void songAway() { player.away(); }
