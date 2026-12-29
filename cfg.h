#pragma once
// Tudo o que da para personalizar. Os campos marcados como "estilo" entram nos estilos prontos, salvos e exportados.
struct Cfg {
    float transp = .84f, blur = 2.5f, refr = 1, rim = 1, shadow = 1, color = 0, hue = 210;                 // vidro
    float round = 1, height = 48, margin = 8, side = 12, gap = 16, icon = 28;                             // forma (dip)
    float zoom = 1.8f, reach = 1, speed = 1, lens = 1, light = 1, names = 1;                              // mouse
    float align = 1, start = 1, chev = 1, net = 1, vol = 1, bat = 1, date = 1, logo = 1, shots = 0, lite = 0;       // itens e sistema
    float lang = 0;                            // idioma: 0 o do Windows, 1 portugues, 2 ingles, 3 frances
    float rt = 0, rtFps = 500, rtBat = 1, rtBack = 0;      // vidro em tempo real: ligado, quadros por segundo (500 = o maximo da tela) e so na tomada
    float peek = 1, peekSize = 1, peekWait = .35f, outs = 1, mix = 1;                                    // previa das janelas e painel de som
    float cal = 1, week = 0, mons = 1, monApps = 0;      // calendario proprio, primeiro dia da semana (0 regiao, 1 domingo, 2 segunda), outros monitores (0 nada, 1 tudo, 2 so apps, 3 so a hora) e apps de cada tela (0 todos, 1 so os dela)
    float drag = 1, mus = 1, musAt = 0, musBars = 1, musDrop = 1, noYt = 1, sun = 1, menu = 1;      // arrastar para mudar a ordem; musica: ligada, onde fica (0 ilha propria, 1 na da direita), barrinhas e como a ilha nasce (0 so aparece, 1 a gota estica e solta, 2 salta e cai)
    float upd = 1;                             // avisar quando sair versao nova
    float aut = 0, autoBy = 0, dayAt = 7, nightAt = 18.5f, dayP = 200, nightP = 5, tint = .6f, autoLast = -1;   // estilo automatico: 0 desligado, 1 dia e noite, 2 papel de parede
};
enum { SYSTEM, MINE, LOOK };      // LOOK: aparencia (estilos prontos); MINE: tambem entra nas predefinicoes da pessoa; SYSTEM: so neste computador
struct Field { const wchar_t* k; float Cfg::*p; float lo, hi; int scope; };
static const Field FIELDS[] = {
    { L"transparencia", &Cfg::transp, 0, 1, LOOK }, { L"desfoque", &Cfg::blur, 0, 20, LOOK }, { L"refracao", &Cfg::refr, 0, 2, LOOK }, { L"brilho", &Cfg::rim, 0, 2, LOOK }, { L"sombra", &Cfg::shadow, 0, 2, LOOK },
    { L"cor", &Cfg::color, 0, 8, LOOK }, { L"matiz", &Cfg::hue, 0, 360, LOOK }, { L"arredondamento", &Cfg::round, 0, 1, LOOK }, { L"altura", &Cfg::height, 40, 72, LOOK }, { L"margem", &Cfg::margin, 0, 24, LOOK },
    { L"lateral", &Cfg::side, 4, 80, LOOK }, { L"espaco", &Cfg::gap, 6, 30, LOOK }, { L"icone", &Cfg::icon, 18, 44, LOOK }, { L"ampliacao", &Cfg::zoom, 1, 3, LOOK }, { L"alcance", &Cfg::reach, .3f, 2, LOOK },
    { L"velocidade", &Cfg::speed, .5f, 2, LOOK }, { L"lente", &Cfg::lens, 0, 1, LOOK }, { L"luz", &Cfg::light, 0, 1, LOOK }, { L"nomes", &Cfg::names, 0, 1, MINE }, { L"posicao", &Cfg::align, 0, 1, MINE },
    { L"iniciar", &Cfg::start, 0, 1, MINE }, { L"seta", &Cfg::chev, 0, 1, MINE }, { L"rede", &Cfg::net, 0, 1, MINE }, { L"volume", &Cfg::vol, 0, 1, MINE }, { L"bateria", &Cfg::bat, 0, 1, MINE }, { L"data", &Cfg::date, 0, 1, MINE }, { L"logotipo", &Cfg::logo, 0, 1, MINE },
    { L"capturas", &Cfg::shots, 0, 1, SYSTEM }, { L"leve", &Cfg::lite, 0, 1, SYSTEM }, { L"idioma", &Cfg::lang, 0, 3, SYSTEM }, { L"tempo_real", &Cfg::rt, 0, 1, SYSTEM }, { L"tempo_real_fps", &Cfg::rtFps, 30, 500, SYSTEM }, { L"tempo_real_tomada", &Cfg::rtBat, 0, 1, SYSTEM }, { L"tempo_real_volta", &Cfg::rtBack, 0, 1, SYSTEM },
    { L"previa", &Cfg::peek, 0, 1, SYSTEM }, { L"previa_tamanho", &Cfg::peekSize, .7f, 1.6f, SYSTEM }, { L"previa_espera", &Cfg::peekWait, .1f, 1, SYSTEM }, { L"som_saida", &Cfg::outs, 0, 1, SYSTEM }, { L"som_apps", &Cfg::mix, 0, 1, SYSTEM },
    { L"calendario", &Cfg::cal, 0, 1, SYSTEM }, { L"semana", &Cfg::week, 0, 2, SYSTEM }, { L"monitores", &Cfg::mons, 0, 3, SYSTEM }, { L"monitores_apps", &Cfg::monApps, 0, 1, SYSTEM },
    { L"arrastar", &Cfg::drag, 0, 1, SYSTEM }, { L"musica", &Cfg::mus, 0, 1, SYSTEM }, { L"musica_onde", &Cfg::musAt, 0, 1, SYSTEM }, { L"musica_barras", &Cfg::musBars, 0, 1, SYSTEM }, { L"musica_gota", &Cfg::musDrop, 0, 2, SYSTEM }, { L"musica_sem_youtube", &Cfg::noYt, 0, 1, SYSTEM }, { L"painel_brilho", &Cfg::sun, 0, 1, SYSTEM }, { L"atalho_iniciar", &Cfg::menu, 0, 2, SYSTEM }, { L"atualizar", &Cfg::upd, 0, 1, SYSTEM },
    { L"auto", &Cfg::aut, 0, 2, SYSTEM }, { L"auto_por", &Cfg::autoBy, 0, 1, SYSTEM }, { L"auto_dia", &Cfg::dayAt, 0, 23.5f, SYSTEM }, { L"auto_noite", &Cfg::nightAt, 0, 23.5f, SYSTEM }, { L"auto_estilo_dia", &Cfg::dayP, 0, 200, SYSTEM }, { L"auto_estilo_noite", &Cfg::nightP, 0, 200, SYSTEM }, { L"auto_cor", &Cfg::tint, 0, 1, SYSTEM }, { L"auto_ultimo", &Cfg::autoLast, -1, 1, SYSTEM } };
struct Preset { const wchar_t* name; void (*f)(Cfg&); };
static const Preset PRESETS[] = {
    { L"Vidro l\u00EDquido", [](Cfg&) {} },
    { L"Retangular", [](Cfg& c) { c.round = .42f; } },
    { L"Dock grande", [](Cfg& c) { c.height = 62; c.icon = 38; c.round = .55f; c.zoom = 2; } },
    { L"Cristal", [](Cfg& c) { c.transp = .97f; c.blur = .5f; c.refr = 1.6f; c.rim = 1.5f; c.round = .7f; } },
    { L"Fosco", [](Cfg& c) { c.transp = .52f; c.blur = 14; c.refr = .6f; c.rim = .8f; c.round = .5f; } },
    { L"Noite", [](Cfg& c) { c.color = 2; c.transp = .38f; c.blur = 10; c.rim = .7f; c.round = .42f; } },
    { L"Aurora", [](Cfg& c) { c.color = 4; c.transp = .55f; c.blur = 7; c.round = .75f; c.rim = 1.3f; } },
    { L"Compacto", [](Cfg& c) { c.height = 40; c.icon = 22; c.gap = 12; c.margin = 5; c.round = .32f; c.zoom = 2.2f; } } };
static Cfg presetCfg(const Cfg& now, int i) { Cfg d, c = now; for (auto& f : FIELDS) if (f.scope == LOOK) c.*f.p = d.*f.p; PRESETS[i].f(c); return c; }
static bool same(const Cfg& a, const Cfg& b, int scope) { for (auto& f : FIELDS) if (f.scope >= scope && std::fabs(a.*f.p - b.*f.p) > (f.hi - f.lo) * .004f) return false; return true; }
static bool writeCfg(const wchar_t* file, const wchar_t* sec, const Cfg& c, int scope) {      // a secao inteira em uma gravacao so
    wstring s; for (auto& f : FIELDS) if (f.scope >= scope) { wchar_t b[64]; swprintf(b, 64, L"%ls=%.4g", f.k, (double)(c.*f.p)); s += b; s += L'\0'; } s += L'\0'; bool ok = WritePrivateProfileSectionW(sec, s.c_str(), file); WritePrivateProfileStringW(0, 0, 0, file); return ok;
}
static bool readCfg(const wchar_t* file, const wchar_t* sec, Cfg& c, int scope) {   // valores de fora sao sempre limitados a faixa valida
    bool any = false; for (auto& f : FIELDS) if (f.scope >= scope) { wchar_t b[32] = L""; GetPrivateProfileStringW(sec, f.k, L"", b, 32, file); wchar_t* e; double v = wcstod(b, &e); if (e != b && std::isfinite(v)) { c.*f.p = std::clamp((float)v, f.lo, f.hi); any = true; } } c.color = std::round(c.color); return any;
}
