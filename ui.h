#pragma once
// Janela de personalizacao: so existe na memoria enquanto esta aberta. Usa cfg, apply() e commit() do main.cpp.
static void ui_say(const wchar_t* s);
struct Ui {
    enum T { TITLE, HEAD, NOTE, GROUP, SHOW, SLIDER, TOGGLE, SEG, SWATCH, HUE, CARD, BTN, PICK };
    struct Ctl { T t; wstring label, note; float x = 0, y = 0, w = 0, h = 0; float Cfg::*v = 0; float lo = 0, hi = 1; int unit = 0; bool geo = false, demo = false, on = false, primary = false; vector<wstring> opts; std::function<int()> cur; std::function<void(int)> pick; std::function<void()> fn, del; int id = 0; bool focusable() const { return t >= SLIDER; } };
    struct Pal { Gdiplus::Color bg, side, card, line, text, dim, track, accent, onAccent, hover; bool dark; } p;
    HWND h = 0; float Z = 1; int tab = 0, W = 0, H = 0; float scroll = 0, full = 0; vector<Ctl> c; int hot = -1, drag = -1, focus = -1; bool keys = false; Dib back; std::map<int, Sprite> thumbs; Scene scene; int seek = 0, takes = 0; Sprite bigS; int bigId = -9; wstring status; double statusT = 0;
    static constexpr float SW = 196, PAD = 30; static constexpr int QUIT = -30; float cw() const { return W / Z - SW - 2 * PAD; }
    enum { NT = 7 }; static const wchar_t* tabName(int i) { static const wchar_t* n[] = { L"Estilos", L"Forma", L"\u00CDcones e mouse", L"Vidro e cor", L"Itens", L"Pr\u00E9vias e som", L"Sistema" }; return TL(n[i]); }

    void palette() {
        DWORD lt = 1, n = 4; RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, 0, &lt, &n); auto C = [](DWORD x) { return Gdiplus::Color(0xFF000000 | x); };
        if (lt) p = { C(0xF6F7F9), C(0xE9ECF1), C(0xFFFFFF), C(0xE2E5EA), C(0x14171C), C(0x5E6673), C(0xD3D8E0), C(0x0A6CDB), C(0xFFFFFF), Gdiplus::Color(16, 0, 20, 50), false };
        else p = { C(0x191C22), C(0x121419), C(0x22262E), C(0x2E333D), C(0xF1F3F6), C(0x9CA5B3), C(0x3D4450), C(0x4C9DFF), C(0x07121F), Gdiplus::Color(18, 255, 255, 255), true };
        BOOL d = p.dark; DwmSetWindowAttribute(h, 20, &d, sizeof d); COLORREF cap = RGB(p.side.GetR(), p.side.GetG(), p.side.GetB()); DwmSetWindowAttribute(h, 35, &cap, sizeof cap);
    }
    // ---- conteudo de cada aba ----
    float y = 0; int grp = -1;
    Ctl& add(T t, const wchar_t* s, float hh) { Ctl k; k.t = t; k.label = s; k.x = 0; k.w = cw(); k.y = y; k.h = hh; y += hh; c.push_back(k); return c.back(); }
    void head(const wchar_t* s) { y += 14; add(HEAD, s, 28); }
    void open_() { grp = (int)c.size(); add(GROUP, L"", 0); y += 4; }
    void close_() { y += 4; c[grp].h = y - c[grp].y; grp = -1; }
    void sl(const wchar_t* s, float Cfg::*v, int unit, bool geo, bool demo = false) { Ctl& k = add(SLIDER, s, 46); k.v = v; k.unit = unit; k.geo = geo; k.demo = demo; for (auto& f : FIELDS) if (f.p == v) { k.lo = f.lo; k.hi = f.hi; } }
    void tg(const wchar_t* s, const wchar_t* note, float Cfg::*v, bool geo, std::function<void()> after = {}) { Ctl& k = add(TOGGLE, s, *note ? 60 : 46); k.note = note; k.v = v; k.geo = geo; k.on = cfg.*v > .5f; k.fn = [this, v, geo, after] { cfg.*v = cfg.*v < .5f; if (after) after(); apply(geo); commit(); }; }
    void build() {
        c.clear(); bigId = -9; y = 0; add(TITLE, tabName(tab), 50);
        if (tab == 0) {
            add(SHOW, L"", 190); y -= 4;
            head(TL(L"Minhas predefini\u00E7\u00F5es")); vector<int> ids; Cfg t = cfg; if (readCfg(ini(), L"anterior", t, MINE)) ids.push_back(LAST); int freeId = -1; for (int i = 0; i < 8; i++) { t = cfg; if (readCfg(ini(), sec(100 + i).c_str(), t, MINE)) ids.push_back(100 + i); else if (freeId < 0) freeId = 100 + i; } if (freeId >= 0) ids.push_back(-freeId);
            cards((int)ids.size(), [this, ids](Ctl& k, int i) {
                int id = ids[i]; bool has = id > 0; id = std::abs(id); wstring s = sec(id); Cfg q = cfg; if (has) readCfg(ini(), s.c_str(), q, MINE); k.id = id; k.primary = has; k.on = has && same(cfg, q, MINE); k.label = !has ? TL(L"Salvar o atual") : id == LAST ? TL(L"\u00DAltimo ajuste") : TL(L"Predefini\u00E7\u00E3o ") + std::to_wstring(id - 99);
                k.fn = [this, s, has, id] { if (has) { Cfg n = cfg; readCfg(ini(), s.c_str(), n, MINE); swap(n); } else { bool ok = writeCfg(ini(), s.c_str(), cfg, MINE); thumbs.erase(id); say(ok ? TL(L"Predefini\u00E7\u00E3o salva") : TL(L"N\u00E3o foi poss\u00EDvel gravar")); } };
                if (has) k.del = [this, s, id] { WritePrivateProfileStringW(s.c_str(), 0, 0, ini()); thumbs.erase(id); say(TL(L"Predefini\u00E7\u00E3o apagada")); };
            });
            head(TL(L"Estilos prontos")); cards(8, [this](Ctl& k, int i) { k.id = i; k.label = TL(PRESETS[i].name); k.on = same(cfg, presetCfg(cfg, i), LOOK); k.fn = [this, i] { swap(presetCfg(cfg, i)); }; });
            y += 4; btn(TL(L"Importar\u2026"), [this] { file(false); }, 0, 116); btn(TL(L"Exportar\u2026"), [this] { file(true); }, 126, 116);
        } else if (tab == 1) {
            open_(); Ctl& s = add(SEG, TL(L"Formato"), 56); s.opts = { TL(L"C\u00E1psula"), TL(L"Retangular"), TL(L"Quase reto") }; s.cur = [] { return cfg.round > .85f ? 0 : cfg.round > .24f ? 1 : 2; }; s.pick = [](int i) { cfg.round = i == 0 ? 1.f : i == 1 ? .42f : .14f; apply(true); commit(); };
            sl(TL(L"Arredondamento"), &Cfg::round, 0, true); sl(TL(L"Altura"), &Cfg::height, 1, true); close_(); y += 14;
            open_(); Ctl& q = add(SEG, TL(L"Posi\u00E7\u00E3o dos apps"), 56); q.opts = { TL(L"Esquerda"), TL(L"Centro") }; q.cur = [] { return cfg.align > .5f ? 1 : 0; }; q.pick = [](int i) { cfg.align = i; apply(true); commit(); };
            sl(TL(L"Espa\u00E7o entre \u00EDcones"), &Cfg::gap, 1, true); sl(TL(L"Dist\u00E2ncia de baixo"), &Cfg::margin, 1, true); sl(TL(L"Dist\u00E2ncia dos lados"), &Cfg::side, 1, true); close_();
        } else if (tab == 2) {
            open_(); sl(TL(L"Tamanho dos \u00EDcones"), &Cfg::icon, 1, true); close_(); head(TL(L"Ao passar o mouse")); open_(); sl(TL(L"Amplia\u00E7\u00E3o"), &Cfg::zoom, 2, true, true); sl(TL(L"Alcance nos vizinhos"), &Cfg::reach, 0, false, true); sl(TL(L"Velocidade"), &Cfg::speed, 0, true, true); close_(); y += 14;
            open_(); tg(TL(L"Lente atr\u00E1s do \u00EDcone"), L"", &Cfg::lens, false, [] { demoHover(); }); tg(TL(L"Luz que segue o mouse"), TL(L"Vale para a barra, os pain\u00E9is e as pr\u00E9vias."), &Cfg::light, false, [] { demoHover(); }); tg(TL(L"Mostrar o nome"), L"", &Cfg::names, false); close_(); head(TL(L"Ordem dos apps"));
            open_(); tg(TL(L"Arrastar para mudar a ordem"), TL(L"Segure um app e leve para o lado. A barra do Windows n\u00E3o muda."), &Cfg::drag, false); close_(); if (!apps.order.empty()) { y += 10; btn(TL(L"Voltar \u00E0 ordem do Windows"), [this] { apps.order.clear(); saveOrder(); apps.setPins(); syncApps(); build(); redraw(); }, 0, 230); y += 34; }
        } else if (tab == 3) {
            open_(); sl(TL(L"Transpar\u00EAncia"), &Cfg::transp, 0, false); sl(TL(L"Desfoque"), &Cfg::blur, 3, false); sl(TL(L"Refra\u00E7\u00E3o"), &Cfg::refr, 0, false); sl(TL(L"Brilho da borda"), &Cfg::rim, 0, false); sl(TL(L"Sombra"), &Cfg::shadow, 0, false); close_(); head(TL(L"Cor do vidro")); open_(); add(SWATCH, TL(L"Cores prontas"), 58); Ctl& u = add(HUE, TL(L"Cor pr\u00F3pria"), 50); u.v = &Cfg::hue; u.hi = 360; close_();
            y += 8; add(NOTE, cfg.aut > 1.5f ? TL(L"A cor est\u00E1 seguindo o papel de parede. Escolha uma aqui para voltar a ficar fixa.") : TL(L"A cor aparece mais com menos transpar\u00EAncia."), 26);
            head(TL(L"Autom\u00E1tico"));
            open_(); Ctl& s = add(SEG, TL(L"Estilo autom\u00E1tico"), 56); s.opts = { TL(L"Desligado"), TL(L"Dia e noite"), TL(L"Papel de parede") }; s.cur = [] { return (int)cfg.aut; }; s.pick = [](int i) { setAuto(i); };
            if (cfg.aut > .5f && cfg.aut < 1.5f) {
                Ctl& q = add(SEG, TL(L"Trocar por"), 56); q.opts = { TL(L"Hor\u00E1rio"), TL(L"Tema do Windows") }; q.cur = [] { return cfg.autoBy > .5f ? 1 : 0; }; q.pick = [](int i) { cfg.autoBy = i; autoTick(false); commit(); }; if (cfg.autoBy < .5f) { sl(TL(L"O dia come\u00E7a"), &Cfg::dayAt, 5, false); sl(TL(L"A noite come\u00E7a"), &Cfg::nightAt, 5, false); } close_(); y += 14;
                open_(); picker(TL(L"Estilo do dia"), &Cfg::dayP); picker(TL(L"Estilo da noite"), &Cfg::nightP); close_(); y += 8; add(NOTE, TL(L"\u201CMeu estilo\u201D \u00E9 o ajuste que voc\u00EA montou nas outras abas."), 26);
            } else if (cfg.aut > 1.5f) { sl(TL(L"Intensidade da cor"), &Cfg::tint, 0, false); close_(); y += 8; add(NOTE, TL(L"O vidro acompanha a cor principal do papel de parede e muda junto com ele."), 26); }
            else { close_(); y += 8; add(NOTE, TL(L"Troque de estilo sozinho pelo hor\u00E1rio, ou siga a cor do papel de parede."), 26); }
        } else if (tab == 4) {
            open_(); tg(TL(L"Bot\u00E3o Iniciar"), L"", &Cfg::start, true); if (cfg.start > .5f) { Ctl& s = add(SEG, TL(L"\u00CDcone do Iniciar"), 56); s.opts = { L"Windows", TL(L"Pontos") }; s.cur = [] { return cfg.logo > .5f ? 0 : 1; }; s.pick = [](int i) { cfg.logo = i == 0; apply(true); commit(); }; } close_(); head(TL(L"Ilha da direita")); open_(); tg(TL(L"Seta da bandeja"), L"", &Cfg::chev, true); tg(TL(L"Rede"), L"", &Cfg::net, true); tg(L"Volume", L"", &Cfg::vol, true); tg(TL(L"Bateria"), L"", &Cfg::bat, true); tg(TL(L"Data embaixo da hora"), L"", &Cfg::date, true); tg(TL(L"Brilho no painel r\u00E1pido"), TL(L"S\u00F3 aparece na tela em que o Windows consegue mudar o brilho."), &Cfg::sun, false); close_();
            head(TL(L"M\u00FAsica")); open_(); tg(TL(L"M\u00FAsica na ilha"), TL(L"Spotify, navegador e outros. Aparece quando toca e some sozinha."), &Cfg::mus, false, [] { musicSync(); syncStat(); syncApps(); }); if (cfg.mus > .5f) { Ctl& s = add(SEG, TL(L"Onde fica"), 56); s.opts = { TL(L"Ilha pr\u00F3pria"), TL(L"Na ilha da direita") }; s.cur = [] { return cfg.musAt > .5f ? 1 : 0; }; s.pick = [this](int i) { if (i == (int)cfg.musAt) return; cfg.musAt = (float)i; player.kill(); player.hid = false; syncStat(); syncApps(); commit(); auto u = this; u->build(); u->redraw(); }; if (cfg.musAt < .5f) { Ctl& d = add(SEG, TL(L"Quando a m\u00FAsica come\u00E7a"), 56); d.opts = { TL(L"Estica e solta"), TL(L"Salta e cai"), TL(L"S\u00F3 aparece") }; d.cur = [] { return ((int)cfg.musDrop + 2) % 3; }; d.pick = [](int i) { cfg.musDrop = (float)((i + 1) % 3); player.replay(); commit(); }; } tg(TL(L"Barrinhas em movimento"), TL(L"Ficam paradas durante os jogos."), &Cfg::musBars, false, [] { syncStat(); syncApps(); player.redraw = true; }); tg(TL(L"Esconder o YouTube"), TL(L"V\u00EDdeos do YouTube n\u00E3o aparecem. O YouTube Music continua."), &Cfg::noYt, false, [] { musicSync(); }); } close_();
            head(TL(L"Calend\u00E1rio")); open_(); tg(TL(L"Calend\u00E1rio de vidro"), TL(L"Abre ao clicar na hora. Desligado, abre o painel do Windows."), &Cfg::cal, false); if (cfg.cal > .5f) { Ctl& s = add(SEG, TL(L"A semana come\u00E7a"), 56); s.opts = { TL(L"Autom\u00E1tico"), TL(L"Domingo"), TL(L"Segunda") }; s.cur = [] { return (int)cfg.week; }; s.pick = [](int i) { cfg.week = (float)i; commit(); }; } close_();
        } else if (tab == 5) {
            open_(); tg(TL(L"Pr\u00E9via das janelas"), TL(L"Miniaturas ao vivo ao passar o mouse em um app aberto."), &Cfg::peek, false, [] { if (cfg.peek < .5f) peek.hide(); }); if (cfg.peek > .5f) { sl(TL(L"Tamanho"), &Cfg::peekSize, 2, false); sl(TL(L"Tempo para aparecer"), &Cfg::peekWait, 4, false); } close_();
            head(TL(L"Painel de som")); open_(); tg(TL(L"Escolher a sa\u00EDda de som"), TL(L"Trocar entre caixa, fone e TV no painel do volume."), &Cfg::outs, false); tg(TL(L"Volume de cada app"), TL(L"Um controle para cada app que usa o som."), &Cfg::mix, false); close_();
        } else {
            open_(); { Ctl& g = add(SEG, TL(L"Idioma"), 56); g.opts = { langName(0), langName(1), langName(2), langName(3) }; g.cur = [] { return (int)cfg.lang; }; g.pick = [](int i) { setLang(i); }; } close_(); y += 14;
            open_(); Ctl& a = add(TOGGLE, TL(L"Abrir ao iniciar o Windows"), 60); a.note = TL(L"Arquivo: ") + myPath(); a.on = autostart(); a.fn = [this] { if (!setAutostart(!autostart())) say(TL(L"O Windows n\u00E3o deixou gravar essa op\u00E7\u00E3o")); };
            tg(TL(L"Aparecer em capturas de tela"), TL(L"O vidro passa a usar s\u00F3 o papel de parede como fundo."), &Cfg::shots, false, [] { if (cfg.shots > .5f) cfg.rt = 0; applyShots(); rtSync(); }); close_();
            head(TL(L"Monitores"));
            open_(); { Ctl& s = add(SEG, TL(L"Nos outros monitores"), 56); s.opts = { TL(L"Desligado"), TL(L"Tudo"), TL(L"S\u00F3 apps"), TL(L"S\u00F3 a hora") }; s.cur = [] { return (int)cfg.mons; }; s.pick = [](int i) { setMons(i); }; }
            if (cfg.mons > .5f && cfg.mons < 2.5f) { Ctl& s = add(SEG, TL(L"Apps em cada tela"), 56); s.opts = { TL(L"Todos"), TL(L"S\u00F3 os da tela") }; s.cur = [] { return cfg.monApps > .5f ? 1 : 0; }; s.pick = [](int i) { cfg.monApps = (float)i; syncApps(); commit(); }; } close_(); y += 8;
            add(NOTE, cfg.mons < .5f ? TL(L"Desligado, a barra do Windows continua nos outros monitores.") : found < 2 ? TL(L"S\u00F3 h\u00E1 um monitor ligado agora. As ilhas aparecem no outro assim que voc\u00EA ligar.") : TL(L"Com jogo em tela cheia em um monitor, as ilhas do outro continuam."), 26);
            head(TL(L"Atualiza\u00E7\u00F5es")); open_(); tg(TL(L"Avisar quando sair vers\u00E3o nova"), TL(L"Pergunta ao GitHub uma vez por dia. Nada sobre voc\u00EA \u00E9 enviado."), &Cfg::upd, false, [] { newsSync(); }); close_(); y += 10;
            btn(newsButton().c_str(), [] { if (news.ver) newsGo(); else newsLook(true); }, 0, 190); y += 8; { Ctl& n = add(NOTE, L"", 26); n.x = 206; n.w -= 206; n.id = 78; }
            head(TL(L"Desempenho")); open_(); { Ctl& r = add(TOGGLE, TL(L"Vidro em tempo real"), 60); r.note = TL(L"Acompanha as janelas que passam por tr\u00E1s da barra. Usa mais o computador."); r.on = cfg.rt > .5f; r.fn = [] { if (live) setRt(cfg.rt < .5f); }; }
            if (cfg.rt > .5f) { sl(TL(L"Quadros por segundo"), &Cfg::rtFps, 6, false); c.back().hi = (float)std::max(hertz, 31); tg(TL(L"Economizar na bateria"), TL(L"O tempo real s\u00F3 funciona com o computador na tomada."), &Cfg::rtBat, false, [] { rtSync(); }); }
            tg(TL(L"Modo leve"), TL(L"Para jogos em janela. Em tela cheia o app j\u00E1 pausa sozinho."), &Cfg::lite, false, [] { if (cfg.lite > .5f) cfg.rt = 0; slowAt = 0; rtSync(); }); close_(); y += 8; { Ctl& n = add(NOTE, L"", 26); n.id = 77; }
            y += 16; btn(TL(L"Restaurar padr\u00E3o"), [this] { Cfg d; d.lang = cfg.lang; swap(d); applyShots(); say(TL(L"Ajustes restaurados")); }, 0, 150);
        }
        for (auto& k : c) if (k.t == BTN) { y = std::max(y, k.y + k.h); } full = y + 24; if (focus >= (int)c.size()) focus = -1;
    }
    vector<int> styles() { vector<int> v{ OWN }; for (int i = 0; i < 8; i++) { Cfg t = cfg; if (readCfg(ini(), sec(100 + i).c_str(), t, LOOK)) v.push_back(100 + i); } for (int i = 0; i < 8; i++) v.push_back(i); return v; }
    static wstring styleName(int id) { return id == OWN ? TL(L"Meu estilo") : id < 8 ? wstring(TL(PRESETS[id].name)) : TL(L"Predefini\u00E7\u00E3o ") + std::to_wstring(id - 99); }
    void picker(const wchar_t* s, float Cfg::*v) { Ctl& k = add(PICK, s, 84); k.v = v; k.id = (int)(cfg.*v); auto all = styles(); if (std::find(all.begin(), all.end(), k.id) == all.end()) k.id = OWN; k.pick = [this, v, id = k.id, all](int d) { int at = (int)(std::find(all.begin(), all.end(), id) - all.begin()), n = (int)all.size(); cfg.*v = (float)all[(at + d + n) % n]; if ((v == &Cfg::nightP) == nightNow()) autoTick(true); commit(); }; }
    void btn(const wchar_t* s, std::function<void()> f, float x, float w) { float o = y; Ctl& k = add(BTN, s, 34); k.x = x; k.w = w; k.fn = f; y = o; }
    enum { LAST = 199, OWN = 200 }; static const wchar_t* ini() { static const wstring p = iniPath(); return p.c_str(); } static wstring sec(int id) { return id == LAST ? L"anterior" : id == OWN ? L"meu" : L"salvo" + std::to_wstring(id - 99); }
    void swap(const Cfg& n, bool show = true) {      // troca de estilo sem perder nada: ajuste que ainda nao esta guardado em lugar nenhum vira "Ultimo ajuste"
        bool kept = same(cfg, n, MINE); Cfg d; for (int i = 0; i < 8 && !kept; i++) { Cfg q = d; kept = readCfg(ini(), sec(100 + i).c_str(), q, MINE) && same(cfg, q, MINE); } for (int i = 0; i < 8 && !kept; i++) kept = same(cfg, presetCfg(cfg, i), LOOK); if (!kept && !show) { Cfg q = d; kept = readCfg(ini(), sec(OWN).c_str(), q, LOOK) && same(cfg, q, LOOK); }      // troca automatica: o estilo da pessoa ja esta guardado em [meu]
        if (!kept) { writeCfg(ini(), sec(LAST).c_str(), cfg, MINE); thumbs.erase(LAST); } cfg = n; apply(true); commit(); if (show) demoHover();
    }
    template <class F> void cards(int n, F f) { float g = 14, w = (cw() - 3 * g) / 4, hh = w * .60f + 30; for (int i = 0; i < n; i++) { Ctl& k = add(CARD, L"", hh); y -= hh; k.x = (i % 4) * (w + g); k.y = y + (i / 4) * (hh + 10); k.w = w; f(k, i); } y += ((n + 3) / 4) * (hh + 10); }
    void say(const wchar_t* s) { status = s; statusT = secs() + 2.5f; }
    // ---- papel de parede da pessoa atras dos estilos ----
    void look() {
        scene = Scene(); thumbs.clear(); bigId = -9; int n = ++seek; if (!testing) { int r = scene.screen(MON, B->dock.s.excluded, bornAgo() < 3); if (r > 0) { note(); return; } if (r < 0) { takes = 6; return; } } scene = Scene(); ask(n);
    }
    bool seen() {      // esta janela ainda sai na foto? compara um pedaco da tela com o que foi desenhado aqui
        if (!back.p || W < 200 || H < 100) return false; POINT o{ 0, 0 }; ClientToScreen(h, &o); Dib d; d.size(180, 80); HDC s = GetDC(0); BitBlt(d.dc, 0, 0, 180, 80, s, o.x + 10, o.y + 10, SRCCOPY); ReleaseDC(0, s); GdiFlush(); int same = 0; for (int j = 0; j < 80; j++) for (int i = 0; i < 180; i++) same += !((d.p[(size_t)j * d.w + i] ^ back.p[(size_t)(j + 10) * back.w + i + 10]) & 0xFFFFFF); d.free(); return same > 180 * 80 * .7f;
    }
    void again() {      // a barra do Windows ainda estava na tela: tenta de novo, com esta janela fora da foto
        if (takes <= 0 || !h) { KillTimer(h, 7); return; } bool away = SetWindowDisplayAffinity(h, 0x11); DwmFlush(); Sleep(30); DwmFlush(); int r = !away || seen() ? -1 : scene.screen(MON, B->dock.s.excluded, false); SetWindowDisplayAffinity(h, 0); if (r < 0 && --takes > 0) return; takes = 0; KillTimer(h, 7); if (r > 0) { thumbs.clear(); bigId = -9; note(); redraw(); } else { scene = Scene(); ask(seek); }
    }
    void ask(int n) {
        std::thread([n, m = MON, hm = scr[BI].hm, f = wallFile(), real = !testing || _wgetenv(L"ILHAS_CENA")] { CoInitializeEx(0, COINIT_APARTMENTTHREADED); auto* s = new Scene; s->find(m, hm, f, real); CoUninitialize(); if (!PostMessageW(ctrl, WM_APP + 16, n, (LPARAM)s)) delete s; }).detach();
    }
    void note() {
#ifdef MUS_LOG
        trayNote(std::string("fundo dos estilos: ") + scene.from + " " + std::to_string(scene.w) + "x" + std::to_string(scene.h));
#endif
    }
    void got(int n, Scene* s) { if (h && n == seek) { scene = std::move(*s); thumbs.clear(); bigId = -9; note(); redraw(); } delete s; }
    static Cfg styleAt(int id) { Cfg k = cfg; if (id >= 100) readCfg(ini(), sec(id).c_str(), k, MINE); else if (id >= 0) k = presetCfg(cfg, id); return k; }
    int shown() const { int i = hot >= 0 ? hot : keys ? focus : -1; return i >= 0 && i < (int)c.size() && c[i].t == CARD && (c[i].primary || c[i].id < 100) ? c[i].id : -1; }
    float stuck() const { return tab == 0 && c.size() > 1 && c[1].t == SHOW && scroll - 10 > c[1].y ? 12 + c[1].h + 8 : 0; }      // a previa fica presa no alto quando a lista rola; devolve onde ela termina
    // a parte de baixo da tela, com as duas ilhas no lugar em que vao ficar (um pouco maiores do que na escala, para dar para avaliar)
    const Sprite& big(int id, int w, int hh) {
        auto& t = bigS; if (t.w == w && t.h == hh && bigId == id) return t; bigId = id; t = Sprite(); t.w = w; t.h = hh; t.px.assign((size_t)w * hh, 0); const Cfg k = styleAt(id); const Style st = id < 0 ? style : styleOf(k);
        const float s = (float)w / (MON.right - MON.left), part = std::min(1.f, hh / s / (MON.bottom - MON.top)), gs = std::clamp(k.icon * .68f, 15.f, k.height * .56f), sp = k.gap * .94f, F = std::clamp(k.height / 48, .84f, 1.3f);
        const bool dt = k.date > .5f; wstring T = fmtTime(), E = fmtDate(LANG == L_EN ? L"ddd, MMM d" : LANG == L_FR ? L"ddd d MMM" : L"ddd, d MMM"); const float tw = std::max(TX.width(T, (dt ? 13.5f : 15) * F * 4, true), dt ? TX.width(E, 11.5f * F * 4, false) : 0.f) / 4;
        struct G { Glyph g; float d, w, v; int st; }; vector<G> right; auto two = [&](bool on, Glyph g, float d, float w, float v = 0, int q = 0) { if (on) right.push_back({ g, d, w, v, q }); }; two(k.chev > .5f, G_CHEVRON, gs * .9f, gs + sp); two(k.net > .5f, sys.net == 1 ? G_WIFI : sys.net == 2 ? G_ETH : G_NONET, gs, gs + sp, sys.bars); two(k.vol > .5f, G_VOL, gs, gs + sp, sys.vol, sys.mute || !sys.audio); two(sys.bat && k.bat > .5f, G_BAT, gs * 1.1f, gs * 1.1f * 1.25f + sp * .9f, sys.pct / 100.f, sys.chg);
        vector<const Item*> ap; for (auto& i : B->dock.items) if (!i.dying && i.lv && !i.lv->empty() && (i.k != K_START || k.start > .5f)) ap.push_back(&i); float sw = tw + 36, dw0 = std::max(ap.size() * (k.icon + k.gap) + 10, k.height); for (auto& q : right) sw += q.w;
        const float U = S * s * std::clamp((k.align > .5f ? w / 2.f / (dw0 / 2 + sw + k.side + 24) : w / (dw0 + sw + 2 * k.side + 24)) / (S * s), 1.f, 1.6f), f1 = (dt ? 13.5f : 15) * F * U, f2 = 11.5f * F * U, top = hh - (k.margin + k.height) * U, ih = k.height * U; sw *= U; scene.piece(t.px.data(), w, hh, 0, 1 - part, 1, part);
        auto isle = [&](float cx, float iw, auto paint) {
            int pad = (int)std::ceil(18 * U) + 4, gw = (int)std::ceil(iw) + 2 * pad, gh = (int)std::ceil(ih) + 2 * pad, gx = (int)std::lround(cx - iw / 2) - pad, gy = (int)std::lround(top) - pad; Glass g; g.shape(gw, gh, pad, pad, std::round(iw), std::round(ih), ih / 2 * k.round, U);
            for (int j = 0; j < gh; j++) for (int i = 0; i < gw; i++) g.raw[(size_t)j * gw + i] = t.px[(size_t)std::clamp(gy + j, 0, hh - 1) * w + std::clamp(gx + i, 0, w - 1)];
            g.blurRaw(st.blur * U); float D = g.lum * (1 - st.opac * .8f) + st.opac * .8f * (st.neutral ? g.lum : .2126f * st.r + .7152f * st.g + .0722f * st.b) > .57f; g.build(st, D, 1); g.begin(); paint(g, D, g.sx, g.sy + g.sh / 2);
            for (int j = 0; j < gh; j++) for (int i = 0; i < gw; i++) { int X = gx + i, Y = gy + j; if (X < 0 || Y < 0 || X >= w || Y >= hh) continue; uint32_t o = g.out[(size_t)j * gw + i], &b = t.px[(size_t)Y * w + X], ia = 255 - (o >> 24), r = 0xFF000000; for (int q = 0; q < 24; q += 8) r |= std::min((o >> q & 255) + (b >> q & 255) * ia / 255, 255u) << q; b = r; }
        };
        const float R0 = w - k.side * U, L0 = k.side * U, end = R0 - sw - 10 * U;
        float slot = (k.icon + k.gap) * U, dw = std::max(ap.size() * slot + 10 * U, ih), q = 1; if (dw > end - L0) { q = std::max(.45f, (end - L0 - 10 * U) / dw); slot *= q; dw = ap.size() * slot + 10 * U; } float dc = k.align > .5f ? w / 2.f : L0 + dw / 2; if (dc + dw / 2 > end) dc = std::max(end - dw / 2, L0 + dw / 2);
        isle(dc, dw, [&](Glass& g, float D, float x, float cy) { x += 5 * U + slot / 2; for (auto* i : ap) { const Sprite& v = i->lv->front(); int want = std::max(4, (int)std::lround(i->g / cfg.icon * k.icon * U * q)); Sprite z = v.w == v.h ? resample(v.px.data(), v.w, v.h, want) : v; z.mask = v.mask; g.sprite(z, x, cy - 1.5f * U, (float)want / z.w, 1, D); if (i->k == K_APP && i->in.t > .05f) g.dot(x, g.sy + g.sh - std::max(3.2f, (k.height - k.icon) * .26f) * U, i->in.t * U, 3 * U, i->in.t > 12 ? .95f : .6f, D); x += slot; } });
        isle(R0 - sw / 2, sw, [&](Glass& g, float D, float x, float cy) { x += 5 * U; for (auto& i : right) { g.sprite(glyph(i.g, i.d, U, i.v, i.st), x + i.w * U / 2, cy, 1, 1, D); x += i.w * U; } int cw = (int)std::ceil(tw * U) + 6, ch = (int)std::ceil(34 * F * U); Sprite c = TextEngine::blank(cw, ch); TX.draw(c, T, f1, true, 0, 0, cw, (dt ? 18 : 34) * F * U, 1, 1, D > .5f); if (dt) TX.draw(c, E, f2, false, 0, 17 * U * F, cw, 16 * U * F, 1, .92f, D > .5f); g.sprite(c, x + (tw + 26) * U / 2, cy, 1, 1, D); });
        return t;
    }
    // miniatura: o mesmo motor de vidro das ilhas, sobre o papel de parede inteiro, reduzido
    const Sprite& thumb(int id, int w, int hh, float zoom = .56f) {
        auto& t = thumbs[zoom < .5f ? id + 1000 : id]; if (t.w == w && t.h == hh) return t; if (!scene.ok()) { static Sprite none; none.w = w; none.h = hh; none.px.assign((size_t)w * hh, 0xFF000000 | p.card.GetR() << 16 | p.card.GetG() << 8 | p.card.GetB()); return none; } t = Sprite(); t.w = w; t.h = hh; t.px.assign((size_t)w * hh, 0); Cfg k = cfg; if (id < 100) k = presetCfg(cfg, id); else if (!readCfg(ini(), sec(id).c_str(), k, MINE) && id != OWN) return t;
        float s = Z * zoom; Glass g; float ih = k.height * s, iw = (4 * (k.icon + k.gap) + 12) * s; g.shape(w, hh, std::round((w - iw) / 2), std::round(hh - ih - (k.margin + 14) * s), std::round(iw), std::round(ih), ih / 2 * k.round, s * 1.25f);
        { float a = (float)w / hh / ((float)scene.w / scene.h), pw = std::min(1.f, a), ph = std::min(1.f, 1 / a); scene.piece(g.raw.data(), w, hh, (1 - pw) / 2, 1 - ph, pw, ph); }
        Style st = styleOf(k); g.blurRaw(st.blur * s); float D = g.lum * (1 - st.opac * .8f) + st.opac * .8f * (st.neutral ? g.lum : .2126f * st.r + .7152f * st.g + .0722f * st.b) > .57f; g.build(st, D, 1); g.begin();
        static const uint32_t col[] = { 0x4C9DFF, 0xFF6B5E, 0x35C46A, 0xFFB02E }; float cy = g.sy + g.sh / 2, x = g.sx + 6 * s, slot = (k.icon + k.gap) * s;
        for (int i = 0; i < 4; i++) { float q = k.icon * s * (i == 1 ? 1 + (k.zoom - 1) * .55f : .92f), gx = x + slot * (i + .5f); g.dot(gx, cy - (i == 1 ? (q - k.icon * s) / 2 : 0), q, q, 1, D, col[i], true); }
        for (size_t i = 0; i < t.px.size(); i++) { uint32_t o = g.out[i], b = (int)(i / w) < g.y0 || !(o >> 24) ? g.raw[i] : 0, ia = 255 - (o >> 24), r = 0xFF000000; if (!b) b = g.raw[i]; for (int q = 0; q < 24; q += 8) r |= std::min((o >> q & 255) + (b >> q & 255) * ia / 255, 255u) << q; t.px[i] = r; }
        return t;
    }
    static wstring fmt(const Ctl& k, float v) { if (k.unit == 6) return std::to_wstring((int)std::lround(std::min(v, k.hi))) + L" fps"; if (k.unit == 5) { wchar_t b[16]; swprintf(b, 16, L"%d:%02d", (int)v, (int)std::lround((v - (int)v) * 60)); return b; } if (k.unit == 4) { wchar_t b[16]; swprintf(b, 16, L"%.2f s", (double)v); if (LANG != L_EN) for (auto& c : b) if (c == L'.') c = L','; return b; } if (k.unit == 1) return std::to_wstring((int)std::lround(v)) + L" px"; if (k.unit == 2) { wchar_t b[24]; swprintf(b, 24, L"%d%%", (int)std::lround(v * 100)); return b; } float q = k.unit == 3 ? v / k.hi : (k.hi > 1.01f ? v : (v - k.lo) / (k.hi - k.lo)); return std::to_wstring((int)std::lround(q * 100)) + L"%"; }
    // ---- desenho ----
    struct Track { float x, w; }; Track track(const Ctl& k) const { return { k.x + 214, k.w - 214 - 78 }; }
    // texto por cima de tudo, com ClearType; os ja desenhados ficam guardados enquanto a janela esta aberta
    std::map<wstring, Sprite> words;
    void write(const wstring& t, float sz, bool semi, Gdiplus::Color q, float x, float y, float w, float h, int al, int clip) {
        bool dark = q.GetR() * .3f + q.GetG() * .59f + q.GetB() * .11f < 128; int pw = (int)std::ceil(w * Z), ph = (int)std::ceil(h * Z); if (words.size() > 260) words.clear(); wstring key = t + L"|" + std::to_wstring((int)(sz * 10)) + (semi ? L"b" : L"n") + (dark ? L"d" : L"l") + std::to_wstring(pw) + L"," + std::to_wstring(ph) + L"," + std::to_wstring(al);
        auto& s = words[key]; if (!s.ok()) { s = TextEngine::blank(pw + 8, ph + 8); TX.draw(s, t, sz * Z, semi, 4, 4, (float)pw, (float)ph, al, 1, dark); } int X = (int)std::lround(x * Z) - 4, Y = (int)std::lround(y * Z) - 4, col[3] = { q.GetB(), q.GetG(), q.GetR() };
        for (int j = std::max(0, -Y); j < s.h && Y + j < H; j++) { uint32_t* o = back.p + (size_t)(Y + j) * back.w; const uint32_t* v = &s.px[(size_t)j * s.w]; for (int i = std::max(0, clip - X); i < s.w && X + i < W; i++) { if (!(v[i] & 0xFFFFFF)) continue; uint8_t* b = (uint8_t*)(o + X + i); for (int c = 0; c < 3; c++) { int a = v[i] >> (8 * c) & 255; b[c] = (uint8_t)(b[c] + (col[c] - b[c]) * a / 255); } } }
    }
    void paint(HDC dc) {
        using namespace Gdiplus; back.size(W, H); Bitmap bm(W, H, back.w * 4, PixelFormat32bppRGB, (BYTE*)back.p); Graphics g(&bm); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf); g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit); g.Clear(p.side); g.ScaleTransform(Z, Z);
        auto fill = [&](Color q, float x, float y, float w, float h, float r) { GraphicsPath a; roundPath(a, x, y, w, h, r); SolidBrush b(q); g.FillPath(&b, &a); }; auto ring = [&](Color q, float x, float y, float w, float h, float r, float t) { GraphicsPath a; roundPath(a, x, y, w, h, r); Pen n(q, t); g.DrawPath(&n, &a); };
        struct Job { wstring s; float sz; bool semi; Color q; float x, y, w, h; int al; bool body; }; vector<Job> jobs; float ox = 0, oy = 0; bool body = false; auto tx = [&](const wstring& s, float sz, bool semi, Color q, float x, float y, float w, float h, int al = 0) { if (!s.empty()) jobs.push_back({ s, sz, semi, q, ox + x, oy + y, w, h, al, body }); };
        float VW = W / Z, VH = H / Z; fill(p.bg, SW, 0, VW - SW + 20, VH + 20, 12);
        for (int i = 0; i < NT; i++) { float ty = 14 + i * 40.f; bool on = i == tab, hv = hot == -10 - i; if (on || hv) fill(on ? p.card : p.hover, 10, ty, SW - 20, 36, 8); if (on) fill(p.accent, 10, ty + 10, 3, 16, 1.5f); tx(tabName(i), 14, on, on ? p.text : p.dim, 24, ty, SW - 40, 36); if (keys && focus == -10 - i) ring(p.accent, 10, ty, SW - 20, 36, 8, 2); }
        { bool hv = hot == QUIT; float qy = VH - 80; fill(hv ? p.accent : p.card, 10, qy, SW - 20, 36, 8); tx(TL(L"Fechar o LucidIsland"), 13.5f, false, hv ? p.onAccent : p.text, 10, qy, SW - 20, 36, 1); if (keys && focus == QUIT) ring(p.accent, 10, qy, SW - 20, 36, 8, 2); }
        tx(statusT > secs() ? status : L"LucidIsland " + upd::text(upd::mine()), 12, false, p.dim, 24, VH - 36, SW - 34, 24);
        g.SetClip(RectF(SW, 0, VW - SW, VH)); g.TranslateTransform(SW + PAD, 22 - scroll); ox = SW + PAD; oy = 22 - scroll; body = true; int row = -1;
        for (size_t i = 0; i < c.size(); i++) {
            Ctl& k = c[i]; if (k.y + k.h - scroll < -40 || k.y - scroll > VH) continue; bool hv = hot == (int)i || drag == (int)i, inG = row >= 0 && k.y < c[row].y + c[row].h; float x = k.x, y = k.y, w = k.w, h = k.h; if (inG && k.t != GROUP) { x += 16; w -= 32; if (k.y > c[row].y + 6) { SolidBrush b(p.line); g.FillRectangle(&b, x, y, w, 1.f); } }
            if (k.t == TITLE) tx(k.label, 26, true, p.text, x, y, w, 36); else if (k.t == HEAD) tx(k.label, 14, true, p.text, x, y, w, 22); else if (k.t == NOTE) tx(k.id == 77 ? rtNote() : k.id == 78 ? newsNote() : k.label, 13, false, p.dim, x, y, w, 18);
            else if (k.t == GROUP) { row = (int)i; fill(p.card, x, y, w, h, 10); if (!p.dark) ring(p.line, x, y, w, h, 10, 1); }
            else if (k.t == SLIDER || k.t == HUE) {
                tx(k.label, 14, false, p.text, x, y, 180, h); auto t = track(k); float v = std::clamp((cfg.*k.v - k.lo) / (k.hi - k.lo), 0.f, 1.f), cy = y + h / 2, kx = t.x + 8 + v * (t.w - 16);
                if (k.t == HUE) { int n = 60; for (int q = 0; q < n; q++) { COLORREF z = hueColor(q * 360.f / n); SolidBrush b(Color(255, GetRValue(z), GetGValue(z), GetBValue(z))); g.FillRectangle(&b, t.x + 3 + q * (t.w - 6) / n, cy - 4, (t.w - 6) / n + .6f, 8.f); } }
                else { fill(p.track, t.x, cy - 2, t.w, 4, 2); fill(p.accent, t.x, cy - 2, kx - t.x, 4, 2); tx(fmt(k, cfg.*k.v), 13, false, p.dim, x + w - 66, y, 66, h, 2); }
                float r = hv ? 9 : 8; bool own = k.t == HUE && cfg.color > 7.5f; SolidBrush sh(Color(p.dark ? 90 : 40, 0, 0, 0)); g.FillEllipse(&sh, kx - r - .5f, cy - r + 1, 2 * r + 1, 2 * r + 1); COLORREF z = hueColor(cfg.hue); SolidBrush b(k.t == HUE ? Color(255, GetRValue(z), GetGValue(z), GetBValue(z)) : p.dark ? p.accent : Color(255, 255, 255, 255)); g.FillEllipse(&b, kx - r, cy - r, 2 * r, 2 * r); Pen n(k.t == HUE ? Color(255, 255, 255, 255) : p.accent, k.t == HUE ? 3 : 2); if (k.t == HUE || !p.dark) g.DrawEllipse(&n, kx - r, cy - r, 2 * r, 2 * r); if (own) ring(p.accent, t.x - 6, cy - 14, t.w + 12, 28, 14, 2);
            } else if (k.t == TOGGLE) {
                bool n = !k.note.empty(); tx(k.label, 14, false, p.text, x, y + (n ? 10 : 0), w - 60, n ? 20 : h); if (n) tx(k.note, 12, false, p.dim, x, y + 30, w - 64, 18); float bx = x + w - 42, by = y + h / 2 - 11; if (k.on) fill(p.accent, bx, by, 42, 22, 11); else { fill(p.track, bx, by, 42, 22, 11); } SolidBrush b(k.on ? p.onAccent : p.dark ? Color(255, 214, 219, 227) : Color(255, 255, 255, 255)); float r = hv ? 8.5f : 8; g.FillEllipse(&b, (k.on ? bx + 31 : bx + 11) - r, by + 11 - r, 2 * r, 2 * r);
            } else if (k.t == SEG) {
                tx(k.label, 14, false, p.text, x, y, 180, h); float sx = k.x + 214, sw = k.w - 214 - 16, n = (float)k.opts.size(), by = y + h / 2 - 17; fill(p.dark ? p.bg : p.side, sx, by, sw, 34, 8); int q = k.cur(); for (int j = 0; j < (int)n; j++) { float qx = sx + 3 + j * (sw - 6) / n, qw = (sw - 6) / n; if (j == q) fill(p.accent, qx, by + 3, qw, 28, 6); tx(k.opts[j], 13, j == q, j == q ? p.onAccent : p.text, qx, by + 3, qw, 28, 1); }
            } else if (k.t == SWATCH) {
                tx(k.label, 14, false, p.text, x, y, 180, h); for (int j = 0; j < 8; j++) { float qx = k.x + 214 + j * 38, qy = y + h / 2 - 13; COLORREF z = COLORS[j]; if (j) fill(Color(255, GetRValue(z), GetGValue(z), GetBValue(z)), qx, qy, 26, 26, 13); else { SolidBrush a(Color(255, 236, 238, 242)), b(Color(255, 70, 76, 88)); g.FillPie(&a, qx, qy, 26.f, 26.f, 90.f, 180.f); g.FillPie(&b, qx, qy, 26.f, 26.f, 270.f, 180.f); } if (j < 3) ring(p.track, qx, qy, 26, 26, 13, 1); if ((int)cfg.color == j) ring(p.accent, qx - 4, qy - 4, 34, 34, 17, 2); }
            } else if (k.t == BTN) { fill(p.card, x, y, w, h, 8); if (hv) fill(p.hover, x, y, w, h, 8); ring(p.track, x, y, w, h, 8, 1); tx(k.label, 13.5f, false, p.text, x + 6, y, w - 12, h, 1); }
            else if (k.t == PICK) {
                tx(k.label, 14, false, p.text, x, y, 180, h); float px0 = k.x + 214, tw = 96, th = 58, ty = y + (h - th) / 2; const Sprite& t = thumb(k.id, (int)std::lround(tw * Z), (int)std::lround(th * Z), .42f); Bitmap b(t.w, t.h, t.w * 4, PixelFormat32bppRGB, (BYTE*)t.px.data()); GraphicsPath a; roundPath(a, px0, ty, tw, th, 8); TextureBrush q(&b); q.ScaleTransform(1 / Z, 1 / Z); q.TranslateTransform(px0, ty, MatrixOrderAppend); g.FillPath(&q, &a); tx(styleName(k.id), 14, true, p.text, px0 + tw + 16, y, k.w - 214 - tw - 16 - 100, h);
                for (int j = 0; j < 2; j++) { float bx = k.x + k.w - 16 - 72 + j * 38, by = y + h / 2 - 17; fill(p.dark ? p.bg : p.side, bx, by, 34, 34, 8); Pen n(p.text, 1.9f); n.SetStartCap(LineCapRound); n.SetEndCap(LineCapRound); n.SetLineJoin(LineJoinRound); float d = j ? 1.f : -1.f, cx = bx + 17, cy = by + 17; PointF z[] = { { cx - 2.5f * d, cy - 5 }, { cx + 2.5f * d, cy }, { cx - 2.5f * d, cy + 5 } }; g.DrawLines(&n, z, 3); }
            }
            else if (k.t == CARD) {
                float th = h - 30; int tw = (int)std::lround(w * Z), tth = (int)std::lround(th * Z); bool empty = k.id >= 100 && !k.primary; GraphicsPath a; roundPath(a, x, y, w, th, 10);
                if (empty) { SolidBrush b(p.card); g.FillPath(&b, &a); Pen n(p.track, 1.5f); g.DrawPath(&n, &a); Pen q(hv ? p.accent : p.dim, 2); g.DrawLine(&q, x + w / 2 - 8, y + th / 2, x + w / 2 + 8, y + th / 2); g.DrawLine(&q, x + w / 2, y + th / 2 - 8, x + w / 2, y + th / 2 + 8); }
                else if (!scene.ok()) { SolidBrush b(p.card); g.FillPath(&b, &a); } else { const Sprite& t = thumb(k.id, tw, tth); Bitmap b(t.w, t.h, t.w * 4, PixelFormat32bppRGB, (BYTE*)t.px.data()); TextureBrush q(&b); q.ScaleTransform(1 / Z, 1 / Z); q.TranslateTransform(x, y, MatrixOrderAppend); g.FillPath(&q, &a); if (hv) { SolidBrush o(Color(28, 255, 255, 255)); g.FillPath(&o, &a); } if (k.del && hv) { fill(Color(190, 10, 12, 16), x + w - 28, y + 6, 22, 22, 11); Pen n(Color(255, 255, 255, 255), 1.6f); g.DrawLine(&n, x + w - 21, y + 13, x + w - 13, y + 21); g.DrawLine(&n, x + w - 13, y + 13, x + w - 21, y + 21); } }
                if (k.on) ring(p.accent, x - 3, y - 3, w + 6, th + 6, 13, 2.5f); tx(k.label, 13, k.on, k.on ? p.text : p.dim, x + 2, y + th + 5, w - 4, 20);
            }
            if (keys && focus == (int)i) ring(p.accent, k.x + (k.t == CARD ? -5 : 2), y - (k.t == CARD ? 5 : -2), k.w + (k.t == CARD ? 10 : -4), h + (k.t == CARD ? 10 : -4), 10, 2);
        }
        if (tab == 0 && c.size() > 1 && c[1].t == SHOW) {      // por ultimo: os cartoes passam por baixo
            Ctl& k = c[1]; float y = std::max(k.y, scroll - 10), end = stuck(); if (end > 0) { SolidBrush b(p.bg); g.FillRectangle(&b, -PAD + 2.f, scroll - 22, k.w + 2 * PAD - 12, end); jobs.erase(std::remove_if(jobs.begin(), jobs.end(), [&](Job& j) { return j.body && j.y < end; }), jobs.end()); }
            GraphicsPath a; roundPath(a, k.x, y, k.w, k.h, 12); int id = shown(); if (!scene.ok()) { SolidBrush b(p.card); g.FillPath(&b, &a); tx(TL(L"Preparando a pr\u00E9via\u2026"), 13, false, p.dim, k.x, y, k.w, k.h, 1); }
            else { const Sprite& t = big(id, (int)std::lround(k.w * Z), (int)std::lround(k.h * Z)); Bitmap b(t.w, t.h, t.w * 4, PixelFormat32bppRGB, (BYTE*)t.px.data()); TextureBrush q(&b); q.ScaleTransform(1 / Z, 1 / Z); q.TranslateTransform(k.x, y, MatrixOrderAppend); g.FillPath(&q, &a); wstring s = id < 0 ? TL(L"Em uso agora") : styleName(id); if (id == LAST) s = TL(L"\u00DAltimo ajuste"); float lw = TX.width(s, 12.5f * Z, true) / Z + 24; fill(Color(150, 12, 14, 18), k.x + 12, y + 12, lw, 26, 13); tx(s, 12.5f, true, Color(255, 255, 255, 255), k.x + 12, y + 12, lw, 26, 1); }
            ring(p.line, k.x, y, k.w, k.h, 12, 1);
        }
        if (full + 22 > VH + 1) { g.ResetTransform(); g.ScaleTransform(Z, Z); float th = std::max(36.f, VH * VH / (full + 22)), ty = 4 + (VH - 8 - th) * scroll / (full + 22 - VH); fill(p.track, VW - 9, ty, 5, th, 2.5f); }      // ha mais conteudo: a roda do mouse rola
        g.Flush(FlushIntentionSync); GdiFlush(); for (auto& b : jobs) write(b.s, b.sz, b.semi, b.q, b.x, b.y, b.w, b.h, b.al, b.body ? (int)(SW * Z) : 0);
        BitBlt(dc, 0, 0, W, H, back.dc, 0, 0, SRCCOPY);
    }
    // ---- interacao ----
    void redraw() { InvalidateRect(h, 0, FALSE); }
    int hit(float x, float y) const { if (x < SW) { float VH = H / Z; if (x > 10 && x < SW - 10 && y >= VH - 80 && y < VH - 44) return QUIT; int i = (int)std::floor((y - 14) / 40); return i >= 0 && i < NT && x > 10 && x < SW - 10 && y - 14 - i * 40 < 36 ? -10 - i : -1; } if (y < stuck()) return -1; x -= SW + PAD; y += scroll - 22; for (size_t i = 0; i < c.size(); i++) { auto& k = c[i]; if (k.focusable() && x >= k.x && x < k.x + k.w && y >= k.y && y < k.y + k.h) return (int)i; } return -1; }
    void go(int t) { tab = t; scroll = 0; hot = -1; build(); redraw(); }
    void setSlider(Ctl k, float v, bool done) { v = std::clamp(v, k.lo, k.hi); if (k.unit == 1) v = std::round(v); if (k.unit == 6) { v = v > k.hi - 3 ? 500 : std::round(v / 5) * 5; } if (k.unit == 5) v = std::round(v * 2) / 2; cfg.*k.v = v; if (k.t == HUE) { if (cfg.aut > 1.5f) cfg.aut = 0; cfg.color = 8; if (cfg.transp > .66f) cfg.transp = .66f; } apply(k.geo); if (k.demo) demoHover(); if (done) { if (k.unit == 5) autoTick(false); commit(); } redraw(); }
    void at(int i, float mx, bool done) { auto t = track(c[i]); setSlider(c[i], c[i].lo + std::clamp((mx - SW - PAD - t.x - 8) / (t.w - 16), 0.f, 1.f) * (c[i].hi - c[i].lo), done); }
    void press(int i, float mx, float my) {
        if (i == QUIT) { quitting = true; return; } if (i <= -10) { go(-10 - i); return; } if (i < 0) return; Ctl k = c[i]; float x = mx - SW - PAD, yy = my + scroll - 22;
        if (k.t == SLIDER || k.t == HUE) { if (x < k.x + 200) return; drag = i; SetCapture(h); at(i, mx, false); return; }
        if (k.t == SEG) { float sx = k.x + 214, sw = k.w - 230; if (x >= sx && x < sx + sw) k.pick(std::clamp((int)((x - sx) / (sw / k.opts.size())), 0, (int)k.opts.size() - 1)); }
        else if (k.t == PICK) { float bx = k.x + k.w - 16 - 72; if (x >= bx) k.pick(x >= bx + 36 ? 1 : -1); else if (x > k.x + 200) k.pick(1); }
        else if (k.t == SWATCH) { int j = (int)std::floor((x - k.x - 214 + 6) / 38); if (x >= k.x + 208 && j >= 0 && j < 8) color(j); }
        else if (k.t == CARD && k.del && x > k.x + k.w - 30 && yy < k.y + 30) k.del(); else if (k.fn) k.fn();
        build(); redraw();
    }
    void color(int j) { if (cfg.aut > 1.5f) cfg.aut = 0; cfg.color = (float)j; if (j && cfg.transp > .66f) cfg.transp = .66f; apply(false); commit(); }
    void key(WPARAM v) {
        if (v == VK_ESCAPE) { DestroyWindow(h); return; } keys = true; vector<int> o; for (int i = 0; i < NT; i++) o.push_back(-10 - i); for (size_t i = 0; i < c.size(); i++) if (c[i].focusable()) o.push_back((int)i); o.push_back(QUIT); int n = (int)o.size(), at = (int)(std::find(o.begin(), o.end(), focus) - o.begin());
        if (v == VK_TAB) { bool back = GetKeyState(VK_SHIFT) & 0x8000; at = at >= n ? tab : (at + (back ? n - 1 : 1)) % n; focus = o[at]; if (focus >= 0) { float VH = H / Z - 44; if (float up = stuck(); c[focus].y < scroll + up) scroll = c[focus].y - 10 - (tab == 0 && c[focus].y > 270 ? 200 : 0); if (c[focus].y + c[focus].h > scroll + VH) scroll = c[focus].y + c[focus].h - VH + 10; clampScroll(); } }
        else if (at < n) {
            if (focus == QUIT) { if (v == VK_RETURN || v == VK_SPACE) quitting = true; }
            else if (focus <= -10) { int d = v == VK_DOWN ? 1 : v == VK_UP ? -1 : 0; if (d) { int t = std::clamp(tab + d, 0, NT - 1); focus = -10 - t; go(t); } else if (v == VK_RETURN || v == VK_SPACE) go(-10 - focus); }
            else { Ctl k = c[focus]; int d = v == VK_RIGHT || v == VK_UP ? 1 : v == VK_LEFT || v == VK_DOWN ? -1 : 0;
                if ((k.t == SLIDER || k.t == HUE) && d) setSlider(k, std::min(cfg.*k.v, k.hi) + d * (k.unit == 1 ? 1 : k.unit == 6 ? 5 : (k.hi - k.lo) / 40), true); else if (k.t == PICK && d) { k.pick(d); build(); } else if (k.t == SEG && d) { k.pick(std::clamp(k.cur() + d, 0, (int)k.opts.size() - 1)); build(); } else if (k.t == SWATCH && d) { color(std::clamp((int)std::min(cfg.color, 7.f) + d, 0, 7)); build(); } else if ((v == VK_RETURN || v == VK_SPACE) && k.fn) { k.fn(); build(); } }
        }
        redraw();
    }
    void clampScroll() { scroll = std::clamp(scroll, 0.f, std::max(0.f, full + 22 - H / Z)); }
    void file(bool save) {
        HWND own = h; std::thread([own, save] {       // em outra thread para as ilhas continuarem se movendo
            CoInitializeEx(0, COINIT_APARTMENTTHREADED); wchar_t f[1024] = L""; if (save) swprintf(f, 1024, L"%ls.lucid", TL(L"Meu estilo")); wstring flt = wstring(TL(L"Estilo do LucidIsland")) + wstring(L" (*.lucid; *.ilhas)\0*.lucid;*.ilhas\0", 36); OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = own; o.lpstrFilter = flt.c_str(); o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrDefExt = L"lucid"; o.Flags = OFN_NOCHANGEDIR | OFN_HIDEREADONLY | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
            HMODULE dl = LoadLibraryExW(L"comdlg32.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); auto dlg = dl ? (BOOL(WINAPI*)(OPENFILENAMEW*))(void*)GetProcAddress(dl, save ? "GetSaveFileNameW" : "GetOpenFileNameW") : nullptr;     // carregada so quando precisa
            if (dlg && dlg(&o)) PostMessageW(ctrl, WM_APP + 3, save, (LPARAM) new wstring(f)); CoUninitialize();
        }).detach();
    }
    void fileDone(bool save, const wstring& f) {
        if (save) { bool ok = writeCfg(f.c_str(), L"estilo", cfg, MINE); say(ok ? TL(L"Estilo exportado") : TL(L"N\u00E3o foi poss\u00EDvel gravar")); } else if (Cfg n = cfg; readCfg(f.c_str(), L"estilo", n, MINE)) { swap(n); say(TL(L"Estilo importado")); } else say(TL(L"Arquivo sem estilo")); if (h) { build(); redraw(); }
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
    void size() { RECT r; GetClientRect(h, &r); W = std::max(1L, r.right); H = std::max(1L, r.bottom); build(); clampScroll(); redraw(); }
    void open() {
        if (h) { if (IsIconic(h)) ShowWindow(h, SW_RESTORE); SetForegroundWindow(h); return; }
        static bool reg = false; if (!reg) { reg = true; WNDCLASSW k{}; k.lpfnWndProc = proc; k.hInstance = HI; k.lpszClassName = L"IlhasPersonalizar"; k.hIcon = LoadIconW(HI, MAKEINTRESOURCEW(1)); k.hCursor = LoadCursor(0, IDC_ARROW); RegisterClassW(&k); }
        look(); Z = S; DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_THICKFRAME; RECT a{ 0, 0, px(884), px(616) }; AdjustWindowRectExForDpi(&a, st, FALSE, 0, (UINT)(96 * S)); int w = a.right - a.left, hh = a.bottom - a.top, availH = MON.bottom - MON.top - px(cfg.height + 2 * cfg.margin + std::max(0.f, cfg.icon * (cfg.zoom - 1))) - px(16), availW = MON.right - MON.left - px(24); w = std::min(w, availW); hh = std::min(hh, availH);
        h = CreateWindowExW(0, L"IlhasPersonalizar", APP, st, MON.left + (MON.right - MON.left - w) / 2, MON.top + px(8) + (availH - hh) / 2, w, hh, 0, 0, HI, 0); if (!h) return; uiWnd = h; onSaved = [](bool ok) { if (!ok) ui_say(TL(L"N\u00E3o foi poss\u00EDvel gravar os ajustes")); else ui_say(TL(L"Ajustes salvos")); }; palette(); size(); if (takes > 0) SetTimer(h, 7, 500, 0); ShowWindow(h, SW_SHOW); SetForegroundWindow(h); refreshAt = now() + 40;
    }
    void closed() { onSaved = 0; h = uiWnd = 0; back.free(); scene = Scene(); seek++; takes = 0; bigS = Sprite(); bigId = -9; thumbs.clear(); words.clear(); c.clear(); drag = hot = focus = -1; keys = false; saveCfg(); refreshAt = now() + 40; slowAt = 0; }
} ui;
static void openUi() { ui.open(); }
static void ui_say(const wchar_t* s) { if (ui.h) { ui.say(s); ui.redraw(); } }
LRESULT CALLBACK Ui::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Ui& u = ui; float x = GET_X_LPARAM(l) / u.Z, y = GET_Y_LPARAM(l) / u.Z; if (h != u.h && m != WM_NCCREATE) return DefWindowProcW(h, m, w, l);
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT q; HDC d = BeginPaint(h, &q); u.paint(d); EndPaint(h, &q); } return 0;
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: if (w == 7) u.again(); return 0;
    case WM_SIZE: if (w != SIZE_MINIMIZED) u.size(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = POINT{ px(760), px(500) }; return 0;
    case WM_DPICHANGED: { u.Z = HIWORD(w) / 96.f; u.thumbs.clear(); RECT* r = (RECT*)l; SetWindowPos(h, 0, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); u.size(); } return 0;
    case WM_SETTINGCHANGE: if (w == SPI_SETDESKWALLPAPER) { u.look(); if (u.takes > 0) SetTimer(h, 7, 500, 0); } u.palette(); u.redraw(); return 0;
    case WM_MOUSEMOVE: { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); if (u.drag >= 0) { u.at(u.drag, x, false); return 0; } int i = u.hit(x, y); if (i != u.hot) { u.hot = i; u.redraw(); } } return 0;
    case WM_MOUSELEAVE: if (u.hot != -1) { u.hot = -1; u.redraw(); } return 0;
    case WM_LBUTTONDOWN: u.keys = false; u.focus = u.hit(x, y); u.press(u.focus, x, y); return 0;
    case WM_LBUTTONUP: if (u.drag >= 0) { bool hr = u.drag < (int)u.c.size() && u.c[u.drag].unit == 5; u.drag = -1; ReleaseCapture(); if (hr) autoTick(false); commit(); u.build(); u.redraw(); } return 0;
    case WM_CAPTURECHANGED: if (u.drag >= 0) { u.drag = -1; commit(); u.build(); u.redraw(); } return 0;
    case WM_MOUSEWHEEL: u.scroll -= GET_WHEEL_DELTA_WPARAM(w) / 120.f * 56; u.clampScroll(); u.hot = -1; u.redraw(); return 0;
    case WM_KEYDOWN: u.key(w); return 0;
    case WM_ENTERSIZEMOVE: inMove = true; moving = h; boost(); return 0;
    case WM_EXITSIZEMOVE: inMove = false; moving = (HWND)0; boost(); u.redraw(); return 0;
    case WM_ACTIVATE: slowAt = 0; refreshAt = now() + 40; break;
    case WM_DESTROY: u.closed(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
