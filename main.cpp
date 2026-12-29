#include "common.h"
#include "lang.h"
#include "icons.h"
#include "sys.h"
#include "apps.h"
#include "text.h"
#include "bt.h"
#include "mix.h"
#include "dup.h"
#include "tray.h"
#include <cwchar>
#include <commdlg.h>
#include "cfg.h"
#include "update.h"

static const wchar_t *APP = L"LucidIsland", *OLD = L"Ilhas";      // OLD: nome ate a versao 1.9. As janelas e o mutex mantem o nome interno antigo para uma versao nova assumir o lugar da velha
static HINSTANCE HI; static HWND ctrl; static ULONG_PTR gdip;
static upd::State news;
static float S = 1; static RECT MON; static bool testing, live = false, quitting;      // S e MON: escala e area da tela em uso agora (ver Use)
// Cada monitor tem o seu par de ilhas. A tela 0 e sempre a principal; as outras so existem com um segundo monitor ligado.
enum { MAXB = 6 }; static int BI = 0;
struct Scr { bool on = false, asleep = false, shown = false, late = false, reg = false, ink = false, tall = false; RECT mon{}; float S = 1; int hz = 60; HMONITOR hm = 0; HWND aux = 0, game = 0; TextEngine* tx = &texts[0]; wstring last; };
static Scr scr[MAXB];
struct Use { int o; explicit Use(int i) : o(BI) { set(i); } ~Use() { set(o); } static void set(int i); };      // troca a tela em uso e volta ao sair do bloco
template <class F> static void each(F f, bool awake = false) { for (int i = 0; i < MAXB; i++) if (scr[i].on && !(awake && scr[i].asleep)) { Use u(i); f(); } }
static bool several() { for (int i = 1; i < MAXB; i++) if (scr[i].on) return true; return false; }
static int found = 1;      // monitores ligados
static int screenAt(int x, int y) { for (int i = 0; i < MAXB; i++) if (scr[i].on && PtInRect(&scr[i].mon, POINT{ x, y })) return i; return 0; }
static Apps apps; static SysMon mon_; static Bright bright; static Bluetooth bt; static Mixer mixer; static int page = 0; static bool btWait = false; static double btAt = 0; static const int QUICK = -30; static double brightAt = 0; static SysState sys; static Tray tray;
static HWND lastFg = 0; static ULONGLONG refreshAt = 0;
enum Mode { NORMAL, LIGHT, SLEEP }; static std::atomic<Mode> mode{ NORMAL };      // LIGHT: jogo em janela; SLEEP: jogo em tela cheia, tudo parado
static std::atomic<HWND> moving{ (HWND)0 }; static std::atomic<double> boostT{ -99. }, capReq{ 0. }; static double wakeT = 0, slowAt = 0;
static std::atomic<bool> rtGo{ false }, posted{ false }; static bool inMove = false; static float fpsSeen = 0;      // vidro em tempo real: a thread de captura so le estes valores
static inline int px(float d) { return (int)std::lround(d * S); }
static ULONGLONG now() { return GetTickCount64(); }
static double secs() { static LARGE_INTEGER f, z; if (!f.QuadPart) { QueryPerformanceFrequency(&f); QueryPerformanceCounter(&z); } LARGE_INTEGER c; QueryPerformanceCounter(&c); return (double)(c.QuadPart - z.QuadPart) / f.QuadPart; }      // double: em float, depois de um dia ligado o relogio andaria aos saltos

static void wakeAt(double t) { if (t < wakeT) wakeT = t; }
static void boost();
// Modo eficiencia do Windows: nucleos economicos e timer comum. A prioridade continua normal de proposito,
// porque outros programas esperam resposta quando atualizam icones da bandeja.
static void efficiency(bool on) {
    struct { ULONG v, mask, state; } p{ 1, on ? 5u : 0u, on ? 5u : 0u }; static auto f = (BOOL(WINAPI*)(HANDLE, int, void*, DWORD))(void*)GetProcAddress(GetModuleHandleW(L"kernel32"), "SetProcessInformation"); if (f) f(GetCurrentProcess(), 4, &p, sizeof p);
}
static void nap(float s); static int hertz = 60;
static void pace(double t0, int hertz) {   // acompanha o monitor: um desenho por atualizacao de tela, no maximo ~170 por segundo (60 no modo leve)
    int n = std::max(1, mode == LIGHT ? (int)std::lround(hertz / 60.f) : (int)std::ceil(hertz / 170.f)); for (int i = 0; i < n; i++) DwmFlush(); float u = secs() - t0, lo = .85f * n / hertz; if (u < lo) nap(lo - u);      // DwmFlush pode voltar sem esperar
}
static void nap(float s) {   // espera curta e precisa sem acelerar o relogio do sistema inteiro
    static thread_local HANDLE t = CreateWaitableTimerExW(0, 0, 0x2, TIMER_ALL_ACCESS); if (s <= 0) return; LARGE_INTEGER d; d.QuadPart = -(LONGLONG)(s * 1e7); if (t && SetWaitableTimer(t, &d, 0, 0, 0, FALSE)) WaitForSingleObject(t, 100); else Sleep((DWORD)(s * 1000) + 1);
}

// ---------------- configuracao ----------------
static Cfg cfg; static Style style;
static const COLORREF COLORS[] = { 0, RGB(255,255,255), RGB(20,22,28), RGB(10,132,255), RGB(120,94,240), RGB(255,70,130), RGB(255,149,30), RGB(48,200,110) };
// primeira vez com o nome novo: traz os ajustes e as predefinicoes do Ilhas; a pasta antiga fica como copia
static wstring iniPath() { static wstring p; if (p.empty()) { wchar_t b[MAX_PATH]; wchar_t o[MAX_PATH]; ExpandEnvironmentStringsW(L"%APPDATA%\\LucidIsland", b, MAX_PATH); ExpandEnvironmentStringsW(L"%APPDATA%\\Ilhas\\ilhas.ini", o, MAX_PATH); CreateDirectoryW(b, 0); p = wstring(b) + L"\\settings.ini"; CopyFileW(o, p.c_str(), TRUE); } return p; }
static COLORREF hueColor(float h) { float x = std::fmod(h, 360.f) / 60; auto f = [&](float n) { float k = std::fmod(n + x, 6.f); return 1 - .78f * std::clamp(std::min(k, 4 - k), 0.f, 1.f); }; return RGB((int)(f(5) * 255), (int)(f(3) * 255), (int)(f(1) * 255)); }
static COLORREF colorOf(const Cfg& c) { return (int)c.color == 8 ? hueColor(c.hue) : COLORS[(int)c.color]; }
static Style styleOf(const Cfg& c) { Style s; s.blur = c.blur; s.refr = c.refr; s.rim = c.rim; s.shadow = c.shadow; s.opac = .9f * (1 - c.transp); s.neutral = c.color < .5f; COLORREF q = colorOf(c); s.r = GetRValue(q) / 255.f; s.g = GetGValue(q) / 255.f; s.b = GetBValue(q) / 255.f; return s; }
// Cor tirada do papel de parede (estilo automatico 2). Calculada em outra thread, so quando a imagem muda.
struct WallTint { bool ok = false; COLORREF c = 0; wstring path; ULONGLONG stamp = 0; std::atomic<bool> busy{ false }; } wtint;
static Style liveStyle() { Style s = styleOf(cfg); if (cfg.aut > 1.5f && wtint.ok) { s.neutral = false; s.r = GetRValue(wtint.c) / 255.f; s.g = GetGValue(wtint.c) / 255.f; s.b = GetBValue(wtint.c) / 255.f; s.opac = std::max(s.opac, .10f + .58f * cfg.tint); } return s; }
static COLORREF mainColor(const Pix& p) {      // a cor viva que mais aparece; imagem sem cor vira um cinza
    double W[24] = {}, R[24] = {}, G[24] = {}, B[24] = {}, ar = 0, ag = 0, ab = 0, tot = 0; for (uint32_t c : p.px) { double r = (c >> 16 & 255) / 255., g = (c >> 8 & 255) / 255., b = (c & 255) / 255., mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b)), d = mx - mn; ar += r; ag += g; ab += b; tot++; if (d < .06 || mx < .12) continue; double h = mx == r ? std::fmod((g - b) / d + 6, 6.) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4, w = std::pow(d / mx, 1.1) * mx * d; int i = (int)(h * 4) % 24; W[i] += w; R[i] += r * w; G[i] += g * w; B[i] += b * w; }
    if (tot < 1) return RGB(120, 125, 135); int k = 0; double best = 0, all = 0; for (int i = 0; i < 24; i++) { double q = W[i] + .55 * (W[(i + 1) % 24] + W[(i + 23) % 24]); all += W[i]; if (q > best) { best = q; k = i; } } if (all / tot < .012) { double v = std::clamp((ar + ag + ab) / tot / 3, .15, .85) * 255; return RGB((int)v, (int)v, (int)std::min(255., v * 1.03)); }
    double r = R[k] / W[k], g = G[k] / W[k], b = B[k] / W[k], mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b)), sat = (mx - mn) / mx, s2 = std::clamp(sat * 1.15, .42, .82), v = std::clamp(mx, .42, .84); auto f = [&](double x) { return (int)std::lround(255 * v * (1 - s2 * (mx - x) / std::max(mx - mn, 1e-6))); }; return RGB(f(r), f(g), f(b));
}
static void wallCheck(bool force) {
    if (cfg.aut < 1.5f || wtint.busy) return; wchar_t f[MAX_PATH] = L""; SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, f, 0); WIN32_FILE_ATTRIBUTE_DATA d{}; ULONGLONG st = *f && GetFileAttributesExW(f, GetFileExInfoStandard, &d) ? (ULONGLONG)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime : 0; if (!force && wtint.path == f && wtint.stamp == st) return; wtint.path = f; wtint.stamp = st; if (!st) { PostMessageW(ctrl, WM_APP + 11, GetSysColor(COLOR_DESKTOP), 0); return; }
    wtint.busy = true; std::thread([p = wstring(f)] {
        CoInitializeEx(0, COINIT_APARTMENTTHREADED); Pix q; { Com<IShellItem> it; Com<IShellItemImageFactory> fac; HBITMAP b = 0; if (SUCCEEDED(SHCreateItemFromParsingName(p.c_str(), 0, IID_PPV_ARGS(&it))) && SUCCEEDED(it->QueryInterface(IID_PPV_ARGS(&fac))) && SUCCEEDED(fac->GetImage(SIZE{ 128, 128 }, SIIGBF_THUMBNAILONLY, &b)) && b) { q = fromBitmap(b); DeleteObject(b); } }      // a miniatura do Explorador basta; abrir a imagem inteira e o plano B
        wchar_t t[MAX_PATH] = L""; ExpandEnvironmentStringsW(L"%APPDATA%\\Microsoft\\Windows\\Themes\\TranscodedWallpaper", t, MAX_PATH);      // copia que o Windows guarda da imagem em uso
        for (const wchar_t* s : { p.c_str(), (const wchar_t*)t }) if (!q.w) { Gdiplus::Bitmap b(s); if (b.GetLastStatus() == Gdiplus::Ok) { q.w = 96; q.h = 54; q.px.assign(96 * 54, 0); Gdiplus::Bitmap o(96, 54, 96 * 4, PixelFormat32bppPARGB, (BYTE*)q.px.data()); Gdiplus::Graphics g(&o); g.DrawImage(&b, 0, 0, 96, 54); g.Flush(Gdiplus::FlushIntentionSync); } }
        CoUninitialize(); wtint.busy = false; if (q.w) PostMessageW(ctrl, WM_APP + 11, mainColor(q), 0);
    }).detach();
}
static void loadCfg() {
    const wstring p = iniPath(), bak = p + L".bak"; if (readCfg(p.c_str(), L"estilo", cfg, SYSTEM)) CopyFileW(p.c_str(), bak.c_str(), FALSE);      // guarda uma copia do que abriu bem
    else if (readCfg(bak.c_str(), L"estilo", cfg, SYSTEM)) CopyFileW(bak.c_str(), p.c_str(), FALSE); else {       // ajustes da versao anterior
        auto g = [&](const wchar_t* k, int d) { return (float)GetPrivateProfileIntW(L"ilhas", k, d, p.c_str()); }; cfg.blur = std::clamp(g(L"desfoque", 25) / 10, 0.f, 20.f); cfg.refr = std::clamp(g(L"refracao", 100) / 100, 0.f, 2.f); cfg.transp = std::clamp(g(L"transparencia", 84) / 100, 0.f, 1.f);
        cfg.color = std::clamp(g(L"cor", 0), 0.f, 7.f); cfg.start = g(L"iniciar", 1) > 0; cfg.shots = g(L"capturas", 0) > 0; cfg.lite = g(L"leve", 0) > 0;
    }
    wtint.c = GetPrivateProfileIntW(L"papel", L"cor", -1, p.c_str()); wtint.ok = wtint.c != (COLORREF)-1; setLanguage((int)cfg.lang); style = liveStyle();
}
static bool saveCfg() { return writeCfg(iniPath().c_str(), L"estilo", cfg, SYSTEM); }

// ---------------- abrir com o Windows ----------------
static const wchar_t *RUN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", *RUNOK = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
static wstring myPath() { wchar_t e[1024]; GetModuleFileNameW(0, e, 1024); return e; }
static wstring runLine() { return L"\"" + myPath() + L"\" --inicio"; }
static bool autostart() {      // ligado = registrado e nao desativado no Gerenciador de Tarefas
    if (RegGetValueW(HKEY_CURRENT_USER, RUN, APP, RRF_RT_REG_SZ, 0, 0, 0)) return false; BYTE b[32] = { 2 }; DWORD n = sizeof b; return RegGetValueW(HKEY_CURRENT_USER, RUNOK, APP, RRF_RT_REG_BINARY, 0, b, &n) || !(b[0] & 1);
}
static bool setAutostart(bool on) {
    if (!on) { RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, APP); return true; } wstring v = runLine(); RegDeleteKeyValueW(HKEY_CURRENT_USER, RUNOK, APP);
    return !RegSetKeyValueW(HKEY_CURRENT_USER, RUN, APP, REG_SZ, v.c_str(), (DWORD)(v.size() + 1) * 2);
}
static void fixAutostart() {   // o arquivo mudou de pasta: atualiza o caminho sem mexer em ligado/desligado
    if (!RegGetValueW(HKEY_CURRENT_USER, RUN, OLD, RRF_RT_REG_SZ, 0, 0, 0)) {      // registro com o nome antigo: passa para o novo, ligado ou desligado como estava
        BYTE k[32]; DWORD z = sizeof k; bool st = !RegGetValueW(HKEY_CURRENT_USER, RUNOK, OLD, RRF_RT_REG_BINARY, 0, k, &z); wstring v = runLine(); if (!RegSetKeyValueW(HKEY_CURRENT_USER, RUN, APP, REG_SZ, v.c_str(), (DWORD)(v.size() + 1) * 2)) { if (st) RegSetKeyValueW(HKEY_CURRENT_USER, RUNOK, APP, REG_BINARY, k, z); RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, OLD); RegDeleteKeyValueW(HKEY_CURRENT_USER, RUNOK, OLD); }
    }
    wchar_t b[1200] = L""; DWORD n = sizeof b; wstring v = runLine(); if (!RegGetValueW(HKEY_CURRENT_USER, RUN, APP, RRF_RT_REG_SZ, 0, b, &n) && v != b) RegSetKeyValueW(HKEY_CURRENT_USER, RUN, APP, REG_SZ, v.c_str(), (DWORD)(v.size() + 1) * 2);
}

// ---------------- LucidIsland no menu Iniciar ----------------
// Um arquivo solto em Downloads nao existe para o menu Iniciar. Com o atalho, ele aparece na lista e na busca como qualquer app, e o botao direito de la oferece "Fixar em Iniciar" e "Fixar na barra de tarefas".
static const wchar_t* MYID = L"koth.LucidIsland";      // a mesma identidade no atalho e no programa: o Windows junta os dois no mesmo icone
static void startMenu() {      // menu: 1 ainda nao criado, 2 criado, 0 a pessoa apagou o atalho (respeita)
    if (testing) return; wchar_t b[MAX_PATH] = L""; if (FAILED(SHGetFolderPathW(0, CSIDL_PROGRAMS | CSIDL_FLAG_CREATE, 0, 0, b))) return; wstring f = wstring(b) + L"\\LucidIsland.lnk"; bool has = GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES, good = false; if (cfg.menu > 1.5f && !has) cfg.menu = 0; if (cfg.menu < .5f) { saveCfg(); return; }
    if (has) { Com<IShellLinkW> l; Com<IPersistFile> p; wchar_t t[1024] = L""; good = SUCCEEDED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_ALL, IID_PPV_ARGS(&l))) && SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&p))) && SUCCEEDED(p->Load(f.c_str(), STGM_READ)) && SUCCEEDED(l->GetPath(t, 1024, 0, 0)) && !_wcsicmp(t, myPath().c_str()); }      // o arquivo mudou de pasta: refaz
    HRESULT r = good ? S_OK : Apps::makeLink(f, myPath(), MYID, L"LucidIsland", true); if (!good && SUCCEEDED(r)) SHChangeNotify(has ? SHCNE_UPDATEITEM : SHCNE_CREATE, SHCNF_PATHW, f.c_str(), 0); if (SUCCEEDED(r) && cfg.menu < 1.5f) { cfg.menu = 2; saveCfg(); }
#ifdef MUS_LOG
    char q[90]; wsprintfA(q, "menu Iniciar: ja existia %d, criar %08lx", (int)has, r); trayNote(q);
#endif
}

#include "music.h"
// ---------------- papel de parede (usado quando a captura ao vivo nao vale) ----------------
struct Wall { int w = 0, h = 0, top = 0, left = 0; bool stale = true; vector<uint32_t> px; } walls[MAXB];
static wstring wallFile() {      // o Windows aceita uma imagem para cada monitor
    wchar_t f[MAX_PATH] = L""; if (several()) {
        Com<IDesktopWallpaper> d; UINT n = 0; if (SUCCEEDED(CoCreateInstance(__uuidof(DesktopWallpaper), 0, CLSCTX_ALL, IID_PPV_ARGS(&d))) && SUCCEEDED(d->GetMonitorDevicePathCount(&n))) for (UINT i = 0; i < n; i++) {
            wchar_t *id = 0, *p = 0; RECT r{}; wstring s; if (FAILED(d->GetMonitorDevicePathAt(i, &id)) || !id) continue; if (SUCCEEDED(d->GetMonitorRECT(id, &r)) && EqualRect(&r, &MON) && SUCCEEDED(d->GetWallpaper(id, &p)) && p) { s = p; CoTaskMemFree(p); } CoTaskMemFree(id); if (!s.empty()) return s;
        }
    }
    SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, f, 0); return f;
}
static void loadWall() {
    using namespace Gdiplus; Wall& wall = walls[BI]; wall.stale = false; wall.w = MON.right - MON.left; wall.h = px(170); wall.top = MON.bottom - wall.h; wall.left = MON.left; wall.px.assign((size_t)wall.w * wall.h, 0xFF202830);      // so chamada quando alguem precisa: abrir uma foto 4K gasta dezenas de MB
    wchar_t st[8] = L"10"; DWORD n = sizeof st; wstring f = wallFile(); RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"WallpaperStyle", RRF_RT_REG_SZ, 0, st, &n);
    COLORREF bg = GetSysColor(COLOR_DESKTOP); Bitmap dst(wall.w, wall.h, wall.w * 4, PixelFormat32bppRGB, (BYTE*)wall.px.data()); Graphics g(&dst); g.Clear(Color(GetRValue(bg), GetGValue(bg), GetBValue(bg)));
    if (f.empty()) return; Bitmap b(f.c_str()); if (b.GetLastStatus() != Ok) return; int s = _wtoi(st); RECT all = MON; if (s == 22) { all.left = GetSystemMetrics(SM_XVIRTUALSCREEN); all.top = GetSystemMetrics(SM_YVIRTUALSCREEN); all.right = all.left + GetSystemMetrics(SM_CXVIRTUALSCREEN); all.bottom = all.top + GetSystemMetrics(SM_CYVIRTUALSCREEN); }      // 22: uma imagem estendida por todas as telas
    float W = all.right - all.left, H = all.bottom - all.top, iw = b.GetWidth(), ih = b.GetHeight(), k = std::max(W / iw, H / ih), kx = k, ky = k;
    if (s == 2) { kx = W / iw; ky = H / ih; } else if (s == 6) kx = ky = std::min(W / iw, H / ih); else if (s == 0) kx = ky = 1;
    g.SetInterpolationMode(InterpolationModeHighQualityBilinear); g.DrawImage(&b, RectF((W - iw * kx) / 2 + all.left - MON.left, (H - ih * ky) / 2 + all.top - wall.top, iw * kx, ih * ky), 0, 0, iw, ih, UnitPixel); g.Flush(FlushIntentionSync);
}

static void needWall() { if (walls[BI].stale || walls[BI].px.empty()) loadWall(); }
static void staleWalls() { for (auto& w : walls) w.stale = true; }

// ---------------- superficie de vidro = janela em camadas ----------------
struct Dib {
    HDC dc = 0; HBITMAP b = 0; HGDIOBJ old = 0; uint32_t* p = 0; int w = 0, h = 0;
    void size(int W, int H) {
        if (dc && W <= w && H <= h && W * 3 > w) return; free(); w = W + 64; h = H; BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB };
        dc = CreateCompatibleDC(0); b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&p, 0, 0); old = SelectObject(dc, b);
    }
    void free() { if (dc) { SelectObject(dc, old); DeleteObject(b); DeleteDC(dc); dc = 0; w = h = 0; } }
};
static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
// Olha o que esta atras do vidro em uma thread propria. Copiar a tela pode esperar a placa de video por alguns
// milissegundos; feito aqui, a animacao nunca para. Quem desenha so recebe o resultado, e so quando algo mudou.
__attribute__((optimize("O3"))) static bool differs(const uint32_t* s, const uint32_t* o, int n) { uint32_t d = 0; for (int i = 0; i < n; i++) d |= (s[i] ^ o[i]) & 0xFFFFFF; return d; }      // o alfa varia conforme a captura e nao importa
__attribute__((optimize("O3"))) static void opaque(uint32_t* o, const uint32_t* s, int n) { for (int i = 0; i < n; i++) o[i] = s[i] | 0xFF000000; }
struct Feed {
    std::mutex m; RECT rc{}; bool on = false; int w = 0, h = 0, a0 = 0, a1 = 0, b0 = 0, b1 = 0; vector<uint32_t> px; uint32_t epoch = 0; std::atomic<uint32_t> gen{ 0 }, gs[2]{}; double capT = -9, chT = -9, runT = -9;
    double due(double t) const {       // rapido enquanto muda, espacando ate 1 vez a cada 2 s quando esta parado
        if (mode == SLEEP) return 1e9; if (mode == LIGHT) return capT < capReq ? capReq + .12 : 1e9; float q = t - std::max(chT, boostT.load());
        if (HWND d = moving) { RECT a, x; if (GetWindowRect(d, &a) && IntersectRect(&x, &a, &rc)) return capT + .031f; if (t - chT > .5f) return std::max(t + .03, capT + .1); }       // janela arrastada: enquanto esta longe das ilhas, so olha a posicao dela
        if (t - chT < .5f) return capT + (t - runT > 2 ? .066f : .031f); return capT + (q < 2 ? .1f : q < 8 || rtGo ? .3f : q < 40 ? 1.f : 2.f);
    }
    static bool shot(Dib& d, const RECT& r) {
        int W = r.right - r.left, H = r.bottom - r.top; d.size(W, H);
        if (testing) { int o = _wtoi(_wgetenv(L"ILHAS_TESTE")) == 3 ? (int)(secs() * 90) : 0; const Wall& wall = walls[screenAt((r.left + r.right) / 2, (r.top + r.bottom) / 2)]; for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) d.p[(size_t)j * d.w + i] = wall.px[(size_t)std::clamp((int)r.top + j - wall.top, 0, wall.h - 1) * wall.w + (std::max(0, (int)r.left - wall.left + i) + o) % wall.w]; return true; }
        HDC s = GetDC(0); BOOL ok = BitBlt(d.dc, 0, 0, W, H, s, r.left, r.top, SRCCOPY); ReleaseDC(0, s); GdiFlush(); return ok;
    }
    void put(Dib& d, double t, bool first) { put(d.p, d.w, t, first); }
    void put(const uint32_t* src, int step, double t, bool first) {       // com m travado; cada ilha so se redesenha se o pedaco dela mudou
        bool ca = first, cb = first; for (int j = 0; j < h; j++) { const uint32_t* s = src + (size_t)j * step; uint32_t* o = &px[(size_t)j * w]; if (!ca && a1 > a0) ca = differs(s + a0, o + a0, a1 - a0); if (!cb && b1 > b0) cb = differs(s + b0, o + b0, b1 - b0); opaque(o, s, w); }
        bool ch = ca || cb; if (ca) gs[0]++; if (cb) gs[1]++; capT = t; if (ch) { if (!first) { if (t - chT > .5f) runT = t; chT = t; } gen++; }
    }
    void aim(const RECT& r) {       // area nova: a primeira imagem vem na hora
        std::lock_guard<std::mutex> l(m); if (on && EqualRect(&r, &rc)) return; rc = r; w = r.right - r.left; h = r.bottom - r.top; if (w <= 0 || h <= 0) { on = false; w = h = 0; return; } on = true; epoch++; px.resize((size_t)w * h); a0 = b0 = b1 = 0; a1 = w; static Dib d; if (shot(d, r)) put(d, secs(), true);
    }
    void watch(int x0, int x1, int y0, int y1) { std::lock_guard<std::mutex> l(m); a0 = std::clamp(x0, 0, w); a1 = std::clamp(x1, 0, w); b0 = std::clamp(y0, 0, w); b1 = std::clamp(y1, 0, w); }    // so estes trechos importam
    void stop() { std::lock_guard<std::mutex> l(m); on = false; epoch++; rc = RECT{}; w = h = 0; px.clear(); px.shrink_to_fit(); }
    void copy(int x, int y, int W, int y0, int H, uint32_t* out) {
        std::lock_guard<std::mutex> l(m); if (!w || !h) return; for (int j = y0; j < H; j++) { const uint32_t* s = &px[(size_t)std::clamp(y + j - (int)rc.top, 0, h - 1) * w]; uint32_t* o = out + (size_t)j * W; int a = x - rc.left; if (a >= 0 && a + W <= w) memcpy(o, s + a, W * 4); else for (int i = 0; i < W; i++) o[i] = s[std::clamp(a + i, 0, w - 1)]; }
    }
};
struct Watcher {      // um por tela
    Feed bar, note, pane, view, song; HANDLE ev = CreateEventW(0, FALSE, FALSE, 0); std::atomic<bool> up{ false };
    HANDLE tick = CreateWaitableTimerExW(0, 0, 0x2, TIMER_ALL_ACCESS); std::atomic<HMONITOR> hm{ (HMONITOR)0 }; std::atomic<int> hz{ 60 }; std::atomic<float> gap{ 1 / 60.f }; std::atomic<bool> moved{ false };
    Dup dup; double lastCap = 0, hotT = -99; bool viaGpu = false;
    void rest(float s) { if (s < .05f && s > 0) { HANDLE t = tick; LARGE_INTEGER q; q.QuadPart = -(LONGLONG)(s * 1e7); if (t && SetWaitableTimer(t, &q, 0, 0, 0, FALSE)) { HANDLE w[] = { ev, t }; WaitForMultipleObjects(2, w, FALSE, 100); return; } } WaitForSingleObject(ev, s > 1e8f ? INFINITE : (DWORD)std::max(1.f, s * 1000 + .5f)); }
    static void tell() { if (!posted.exchange(true)) PostMessageW(ctrl, WM_APP + 12, 0, 0); }
    static bool same(const uint32_t* a, int as, const Dib& b, int w, int h) { int n = 0, k = 0; for (int y = 1; y < h; y += 3) for (int x = 1; x < w; x += 3) { uint32_t p = a[(size_t)y * as + x], q = b.p[(size_t)y * b.w + x]; int m = 0; for (int c = 0; c < 24; c += 8) m = std::max(m, std::abs((int)(p >> c & 255) - (int)(q >> c & 255))); n++; k += m > 28; } return k * 66 < n; }
    void real(Dib& d) {       // um quadro do modo tempo real
        float gap = this->gap; bool top = gap <= 1.15f / hz; if (moved.exchange(false)) { dup.close(); dup.bad = false; } if (!testing) dup.open(hm, secs());
        if (dup.d) {
            float w = lastCap + gap - secs(); if (!top && w > 0) nap(w); if (dup.next(60) < 1) return; lastCap = secs();
            for (Feed* f : { &bar, &note, &pane, &view, &song }) {
                RECT r; uint32_t e; { std::lock_guard<std::mutex> l(f->m); if (!f->on) continue; r = f->rc; e = f->epoch; } if (!dup.touches(r) && dup.trial < 0) continue; uint32_t g = f->gen;
                if (dup.trial >= 0) {      // primeiros quadros: confere com a captura comum antes de confiar (HDR ou driver estranho mudariam as cores)
                    if (!f->shot(d, r)) continue; bool eq = false; dup.read(r, [&](const uint32_t* p, int s) { eq = same(p, s, d, r.right - r.left, r.bottom - r.top); }); { std::lock_guard<std::mutex> l(f->m); if (f->on && f->epoch == e) f->put(d, secs(), false); } if (eq) dup.trial = -1; else if (++dup.trial > 40) { dup.bad = true; dup.close(); if (f->gen != g) tell(); return; }
                } else dup.read(r, [&](const uint32_t* p, int s) { std::lock_guard<std::mutex> l(f->m); if (f->on && f->epoch == e) f->put(p, s, secs(), false); });
                if (f->gen != g) tell();
            }
            dup.done(); viaGpu = dup.trial < 0; return;
        }
        viaGpu = false; if (top) DwmFlush(); float w = lastCap + gap * (top ? .9f : 1) - secs(); if (w > 0) nap(w); lastCap = secs();
        for (Feed* f : { &bar, &note, &pane, &view, &song }) { RECT r; uint32_t e; { std::lock_guard<std::mutex> l(f->m); if (!f->on) continue; r = f->rc; e = f->epoch; } bool ok = f->shot(d, r); uint32_t g = f->gen; { std::lock_guard<std::mutex> l(f->m); if (!f->on || f->epoch != e) continue; if (ok) f->put(d, secs(), false); else f->capT = secs(); } if (f->gen != g) tell(); }
    }
    void run() {
        Dib d; for (;;) {
            if (rtGo) {
                double t = secs(), ch = boostT; bool near_ = false, any = false; HWND w = moving; RECT a{}; if (w) { GetWindowRect(w, &a); InflateRect(&a, 60, 60); } for (Feed* f : { &bar, &note, &pane, &view, &song }) { std::lock_guard<std::mutex> l(f->m); if (!f->on) continue; any = true; ch = std::max(ch, f->chT); RECT x; if (w && IntersectRect(&x, &a, &f->rc)) near_ = true; }
                if (any && (near_ || t - ch < 1.5f)) { hotT = t; real(d); continue; } if (any && w) { rest(std::max(.008f, gap.load())); continue; }      // arrastando longe das ilhas: so olha onde a janela esta
                if (dup.d && t - hotT > 20) dup.drop();
            } else if (dup.dev) dup.close();
            double next = 1e9; for (Feed* f : { &bar, &note, &pane, &view, &song }) {
                RECT r; uint32_t e; { std::lock_guard<std::mutex> l(f->m); if (!f->on) continue; r = f->rc; e = f->epoch; double q = f->due(secs()); if (q > secs() + .0005f) { next = std::min(next, q); continue; } }
                bool ok = f->shot(d, r); std::lock_guard<std::mutex> l(f->m); if (!f->on || f->epoch != e) { next = 0; continue; } uint32_t g = f->gen; if (ok) f->put(d, secs(), false); else f->capT = secs(); if (f->gen != g) tell(); next = std::min(next, f->due(secs()));
            }
            if (dup.d && !(next < secs() + 5)) next = secs() + 5; rest(next > 1e8f ? next : std::max(.001, next - secs()));
        }
    }
    void poke() { if (live && !up.exchange(true)) std::thread([this] { run(); }).detach(); SetEvent(ev); }
};
static Watcher eyes[MAXB];
static void boost() { boostT = capReq = secs(); for (int i = 0; i < MAXB; i++) if (scr[i].on && !scr[i].asleep) eyes[i].poke(); }      // algo mexeu na tela: volta a olhar o fundo com frequencia
struct Surface {
    Feed* feed = 0; uint32_t seen = 0; int seg = 0; bool fed = false; int upW = 0, upH = 0;
    HWND h = 0; Glass g; Dib cap, scr; int x = 0, y = 0; Spring dark; std::vector<std::pair<int, int>> part; bool dirty = true, rim = false, frozen = false, excluded = false; float needBlur = -1; vector<uint32_t> strip;
    void create(DWORD ex) {
        h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | ex, L"IlhasVidro", APP, WS_POPUP, 0, 0, 10, 10, 0, 0, HI, this); SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)this); affinity(); dark.k = 90; dark.c = 19;
    }
    RECT snapR{}; void snap(RECT r) {       // fotografa uma area de uma vez, antes de a janela aparecer
        int MW = r.right - r.left, hh = r.bottom - r.top; snapR = r; strip.resize((size_t)MW * hh); cap.size(MW, hh); HDC s = GetDC(0); BitBlt(cap.dc, 0, 0, MW, hh, s, r.left, r.top, SRCCOPY); ReleaseDC(0, s); GdiFlush();
        for (int j = 0; j < hh; j++) memcpy(&strip[(size_t)j * MW], cap.p + (size_t)j * cap.w, MW * 4);
    }
    void affinity() { excluded = live && cfg.shots < .5f && (testing || SetWindowDisplayAffinity(h, 0x11 /*WDA_EXCLUDEFROMCAPTURE*/)); if (!excluded && feed) feed->stop(); if (!excluded) SetWindowDisplayAffinity(h, 0); }
    bool grab(bool force) {   // copia o que esta atras da janela; true se mudou
        int W = g.W, H = g.H, y0 = g.y0; bool ch = force;
        if (excluded && feed) { seen = feed->gs[seg]; feed->copy(x, y, W, y0, H, g.raw.data()); return true; }
        if (frozen && !strip.empty()) {
            int MW = snapR.right - snapR.left, MH = snapR.bottom - snapR.top; for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) g.raw[(size_t)j * W + i] = strip[(size_t)std::clamp(y + j - (int)snapR.top, 0, MH - 1) * MW + std::clamp(x + i - (int)snapR.left, 0, MW - 1)]; return true;
        }
        if (frozen) {
            cap.size(W, H); HDC s = GetDC(0); BOOL ok = BitBlt(cap.dc, 0, y0, W, H - y0, s, x, y + y0, SRCCOPY); ReleaseDC(0, s); if (!ok) return false; GdiFlush();
            for (int j = y0; j < H; j++) { uint32_t *a = cap.p + (size_t)j * cap.w, *b = &g.raw[(size_t)j * W]; if (ch || memcmp(a, b, W * 4)) { ch = true; memcpy(b, a, W * 4); } }
        } else {
            if (!force) return false; needWall(); const Wall& wall = walls[BI];
            for (int j = y0; j < H; j++) { int yy = std::clamp(y + j - wall.top, 0, wall.h - 1); for (int i = 0; i < W; i++) g.raw[(size_t)j * W + i] = wall.px[(size_t)yy * wall.w + std::clamp(x + i - wall.left, 0, wall.w - 1)]; }
        }
        return ch;
    }
    // prepara o fundo; true se a base foi refeita
    bool update(double, const Style& st, bool moved, float ex = 1, bool wide = true) {
        bool nw = excluded && feed && feed->gs[seg] != seen; fed |= nw; if (moved || nw) { if ((!frozen || needBlur < 0) && grab(true)) needBlur = -1; }       // sem captura ao vivo, o painel usa uma foto so
        if (needBlur != st.blur) { g.blurRaw(st.blur * S, wide); needBlur = st.blur; dirty = true; } else if (!g.blurred(st.blur * S)) g.blurRaw(st.blur * S);
        float L = g.lum * (1 - st.opac * .8f) + st.opac * .8f * (st.neutral ? g.lum : .2126f * st.r + .7152f * st.g + .0722f * st.b);
        float want = dark.t > .5f ? (L > .49f) : (L > .57f); if (want != dark.t) dark.t = want;
        if (dirty) g.build(st, dark.x, ex); else if (rim) g.build(st, dark.x, ex, 0, 1 << 30, true); else if (part.empty()) return false; else for (auto& p : part) g.build(st, dark.x, ex, p.first, p.second);     // largura mudou: refaz so as pontas
        dirty = rim = false; part.clear(); return true;
    }
    void release() { g.release(); cap.free(); scr.free(); strip.clear(); strip.shrink_to_fit(); needBlur = -1; dirty = true; upW = 0; }
    void present(float a, const RECT* only = 0) {      // only: so este pedaco mudou (px na janela)
        scr.size(g.W, g.H); bool same = upW == g.W && upH == g.H; if (!same) only = 0; RECT c{ 0, 0, g.W, g.H }; if (only) c = *only; else { Area q = g.sent(); if (same) c = { q.l, q.t, q.r, q.b }; } for (int j = c.top; j < c.bottom; j++) memcpy(scr.p + (size_t)j * scr.w + c.left, &g.out[(size_t)j * g.W + c.left], (c.right - c.left) * 4);
        const Wall& wall = walls[BI]; if (testing) for (int j = c.top; j < c.bottom; j++) for (int i = c.left; i < c.right; i++) { uint32_t &o = scr.p[(size_t)j * scr.w + i], b = g.raw[(size_t)j * g.W + i], ia = 255 - (o >> 24), r = 0xFF000000; if (ia == 255) continue; if (j < g.y0) b = wall.px[(size_t)std::clamp(y + j - wall.top, 0, wall.h - 1) * wall.w + std::clamp(x + i - wall.left, 0, wall.w - 1)]; for (int q = 0; q < 24; q += 8) r |= std::min((o >> q & 255) + (b >> q & 255) * ia / 255, 255u) << q; o = r; }
        POINT d{ x, y }, z{}; SIZE sz{ g.W, g.H }; BLENDFUNCTION b{ AC_SRC_OVER, 0, (BYTE)(std::clamp(a, 0.f, 1.f) * 255), AC_SRC_ALPHA };
        upW = g.W; upH = g.H;      // manda para o Windows so o pedaco que mudou
        UPDATELAYEREDWINDOWINFO u{ sizeof u, 0, &d, &sz, scr.dc, &z, 0, &b, ULW_ALPHA, same ? &c : 0 }; if (!UpdateLayeredWindowIndirect(h, &u)) UpdateLayeredWindow(h, 0, &d, &sz, scr.dc, &z, 0, &b, ULW_ALPHA);
    }
};

// Confere se a janela realmente some da propria captura; se nao, usa o papel de parede como fundo.
static bool captureTest() {
    HWND h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"IlhasVidro", L"", WS_POPUP, 0, 0, 6, 6, 0, 0, HI, 0); if (!h) return false;
    int x = MON.left + 1, y = MON.bottom - 7; auto see = [&] { HDC s = GetDC(0); Dib c; c.size(6, 6); BitBlt(c.dc, 0, 0, 6, 6, s, x, y, SRCCOPY); ReleaseDC(0, s); GdiFlush(); uint32_t p = c.p[3 * c.w + 3] & 0xFFFFFF; c.free(); return p; };
    uint32_t before = see(); Dib d; d.size(6, 6); std::fill(d.p, d.p + d.w * d.h, 0xFFFF00FFu); POINT p{ x, y }, z{}; SIZE q{ 6, 6 }; BLENDFUNCTION b{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    bool ok = SetWindowDisplayAffinity(h, 0x11); UpdateLayeredWindow(h, 0, &p, &q, d.dc, &z, 0, &b, ULW_ALPHA); ShowWindow(h, SW_SHOWNOACTIVATE); for (int i = 0; i < 3; i++) DwmFlush(); Sleep(20);
    uint32_t after = see(); DestroyWindow(h); d.free(); return ok && after != 0xFF00FF && !(after == 0 && before != 0);
}

// ---------------- dica (nome do app) ----------------
struct Tip {
    Surface s; Spring X, W, A; Sprite txt; bool ink = false; wstring cur; float bottom = 0; bool on = false, vis = false; double since = 0; wstring want; float wantX = 0; const void* who = 0; int mon = 0; double until = 0;      // until: o aviso de versao nova some sozinho
    void calm() { if (until > 0) { until = 0; solid(false); } }
    void kill() { calm(); on = false; A.set(0); if (vis) { vis = false; ShowWindow(s.h, SW_HIDE); s.feed->stop(); s.release(); } }
    void ask(const wstring& t, float x, double t0) { calm(); if (t.empty()) { hide(); return; } if (mon != BI) { kill(); mon = BI; } if (!on) since = t0; on = true; want = t; wantX = x; }
    void hide() { calm(); on = false; A.t = 0; }
    void solid(bool c) { LONG_PTR e = GetWindowLongPtrW(s.h, GWL_EXSTYLE), n = c ? e & ~WS_EX_TRANSPARENT : e | WS_EX_TRANSPARENT; if (n != e) SetWindowLongPtrW(s.h, GWL_EXSTYLE, n); }      // so o aviso aceita clique; o nome dos icones deixa o mouse passar
    void now_() { since = -9; }
    bool busy() { if (on && !vis) wakeAt(since + .385f); if (!vis) return false; return X.busy() || W.busy() || A.busy() || s.dark.busy() || s.dirty || (on && want != cur); }
    void frame(double t, float dt) {
        if (on && (vis || t - since > .38f)) {
            if (want != cur || !txt.ok()) {
                cur = want; ink = s.dark.t > .5f; int w = std::min((int)TX.width(cur, 13 * S, true) + 2, px(340)), h = px(22); txt = TextEngine::blank(w, h); TX.draw(txt, cur, 13 * S, true, 0, 0, w, h, 1, 1, ink); W.t = w + px(24); s.dirty = true;
            }
            X.t = wantX; if (!vis) { X.set(wantX); W.set(W.t); A.set(0); vis = true; s.feed = &eyes[BI].note; s.frozen = !s.excluded; if (s.frozen) s.snap(RECT{ MON.left, (LONG)bottom - px(40), MON.right, (LONG)bottom + px(10) }); eyes[BI].poke(); s.needBlur = -1; s.g.W = 0; A.t = 1; ShowWindow(s.h, SW_SHOWNOACTIVATE); } A.t = 1;
        }
        if (!vis) return;
        bool an = X.step(dt) | W.step(dt) | A.step(dt) | s.dark.step(dt); if (A.t == 0 && A.x < .02f) { vis = false; ShowWindow(s.h, SW_HIDE); s.feed->stop(); s.release(); return; }
        int pad = px(8), w = (int)std::lround(W.x), h = px(30), nx = (int)std::lround(std::clamp(X.x - w / 2.f, MON.left + 6.f, MON.right - 6.f - w)) - pad, ny = (int)bottom - h - pad; bool mv = nx != s.x || ny != s.y || s.g.W != w + 2 * pad;
if (s.frozen && mv) s.needBlur = -1;
        if (s.excluded) { s.feed->aim(RECT{ MON.left, ny, MON.right, ny + h + 2 * pad }); if (mv) s.feed->watch(nx - MON.left, nx - MON.left + w + 2 * pad, 0, 0); }
        s.x = nx; s.y = ny; if (s.g.W != w + 2 * pad) { s.g.shape(w + 2 * pad, h + 2 * pad, pad, pad, w, h, h / 2.f * std::max(cfg.round, .35f), S); s.dirty = true; }
        Style st = style; st.blur = std::max(st.blur, 9.f); st.opac = std::max(st.opac, .38f); if (s.dark.busy()) s.dirty = true;
        bool up = s.update(t, st, mv); if (ink != (s.dark.t > .5f)) { txt = Sprite(); wakeAt(t); s.dirty = true; return; }      // letra clara e escura pedem ajustes diferentes
        if (up || an) { s.g.begin(); s.g.sprite(txt, s.g.W / 2.f, s.g.H / 2.f, 1, std::clamp(1 - std::fabs(W.t - W.x) / (60 * S), 0.f, 1.f), s.dark.x); s.present(A.x); }
    }
} tip;

// ---------------- painel (menu, bandeja, ajustes) ----------------
enum PT { P_ROW, P_HEAD, P_SEP, P_TOGGLE, P_CELL, P_TILE, P_DEV, P_SLIDER, P_BACK, P_DATE, P_NOW, P_MONTH, P_ARROW, P_DOW, P_DAY, P_MON };      // de P_DATE em diante: calendario
struct PI { PT t; wstring text, sub; float v = 0; std::function<void(float)> set; std::function<void()> fn; std::function<void(bool)> cell; bool on = false; Sprite icon; int chip = 0, bat = -1; std::function<void()> flip; float x = 0, y = 0, w = 0, h = 0; };
static void clearOver();      // some na hora com a dica e a previa, para a foto do fundo sair limpa
static const int CALEND = -31; static void calStep(int d);
struct Panel {
    Surface s; std::function<vector<PI>()> make; vector<PI> it; Sprite mask, col, txt; bool ink = false; float width = 0, anchor = 0; int key = 0; bool open = false, vis = false, keep = false; Spring A, px_, py_, pw_, ph_, pa_, pr_; int mon = 0; std::function<void(int)> nav; int hot = -1, drag = -1; float bottom = 0; Light L{ 0, 0, 0 }; Spring la; bool redraw = false, stale = false; std::function<void()> pend; double pendAt = 0;      // stale: o conteudo mudou; pinta uma vez por quadro, e nao a cada passo do mouse
    struct Sheet { Sprite mask, col, txt, on; int w = 0, h = 0, y = 0; } days, was; Spring sl; int dir = 0;      // folha do mes: desliza e troca com a anterior
    void kill() { open = vis = false; pend = nullptr; nav = nullptr; A.set(0); hot = drag = -1; ShowWindow(s.h, SW_HIDE); s.release(); s.feed->stop(); mask = col = txt = Sprite(); days = was = Sheet(); }
    void show(int k, float ax, float w, std::function<vector<PI>()> f) {
        tip.hide();      // a etiqueta do icone da bandeja nao pode ficar por cima do menu dele
        if (vis && !s.excluded) { close(); pend = [=, b = BI] { if (!scr[b].on || scr[b].asleep) return; Use u(b); show(k, ax, w, f); }; return; }     // sem captura ao vivo: espera o painel anterior sumir para fotografar o fundo limpo
        if (s.feed != &eyes[BI].pane) { s.feed->stop(); s.feed = &eyes[BI].pane; } mon = BI; nav = k == CALEND ? calStep : nullptr; days = was = Sheet(); sl.set(0);
        keep = true; key = k; anchor = ax; width = w; make = f; hot = drag = -1; pa_.set(0); la.set(0); A.k = 420; A.c = 37; A.set(0); A.t = 1; open = redraw = true; s.frozen = !s.excluded; s.needBlur = -1; s.g.W = 0; if (s.frozen) clearOver(); layout();
        s.update(secs(), look(), true, 1); vis = true; draw(); s.present(0); ShowWindow(s.h, SW_SHOW); SetForegroundWindow(s.h); keep = false;
    }
    void close() { if (!open) return; open = false; A.t = 0; A.k = 420; A.c = 40; tip.hide(); }
    void dismiss() { close(); if (GetForegroundWindow() == s.h && IsWindow(lastFg)) SetForegroundWindow(lastFg); }     // devolve o foco para a janela (ou jogo) de antes
    void turn() { hot = -1; pa_.t = 0; drag = -1; refresh(); }      // troca de pagina dentro do mesmo painel
    Style look() { Style t = style; t.blur = std::max(t.blur, 11.f); t.opac = std::max(t.opac, .50f); return t; }
    void refresh() { if (open && drag < 0) { Use u(mon); size_t n = it.size(); layout(); redraw = true; if (it.size() != n) { hot = -1; pa_.t = 0; } } }
    void flip(int d) { was = std::move(days); days = Sheet(); dir = d; sl.k = 260; sl.c = 29; sl.set(1); sl.t = 0; refresh(); }      // vira a folha: d = 1 proximo mes, -1 anterior, 0 so troca
    void layout() {
        it = make(); float y = 8, W = width; int cx = 0, dc = 0, mc = 0;
        for (size_t i = 0; i < it.size(); i++) {
            auto& p = it[i]; if (p.t != P_CELL && cx) { y += 42; cx = 0; }
            if (p.t == P_DAY) { p.w = (W - 17) / 7; p.h = 36; p.x = 8.5f + dc % 7 * p.w; p.y = y + dc / 7 * 36; if (++dc == 42) y += 216; continue; }
            if (p.t == P_MON) { p.w = (W - 17) / 3; p.h = 59.5f; p.x = 8.5f + mc % 3 * p.w; p.y = y + mc / 3 * 59.5f; if (++mc == 12) y += 238; continue; }
            if (p.t == P_ARROW) { p.w = p.h = 34; p.x = W - 9 - 34 * (2 - p.chip); p.y = y - 35; continue; } if (p.t == P_NOW) { p.w = p.v; p.h = 30; p.x = W - 14 - p.w; p.y = y - 45; continue; }
            if (p.t == P_CELL) { p.w = 40; p.h = 40; p.x = 9 + cx * 42; p.y = y + 1; if (++cx == (int)((W - 14) / 42)) { cx = 0; y += 42; } continue; }
            p.x = 7; p.w = W - 14; p.y = y; p.h = p.t == P_ROW ? 33 : p.t == P_HEAD ? 28 : p.t == P_SEP ? 11 : p.t == P_TILE ? 52 : p.t == P_DEV ? 44 : p.t == P_SLIDER ? p.text.empty() ? 44 : 54 : p.t == P_BACK ? 40 : p.t == P_DATE ? 60 : p.t == P_MONTH ? 36 : p.t == P_DOW ? 22 : 35; y += p.h; if (p.t == P_MONTH) p.w -= 74;
        }
        if (cx) y += 42; y += 8; int w = px(W), h = px(y), pad = px(14), nx = (int)std::clamp(anchor - w / 2.f, MON.left + 12 * S, MON.right - 12 * S - w) - pad, ny = (int)bottom - h - pad;
        if (s.g.W != w + 2 * pad || s.g.H != h + 2 * pad || s.x != nx || s.y != ny) { s.x = nx; s.y = ny; s.g.shape(w + 2 * pad, h + 2 * pad, pad, pad, w, h, std::min((9 + 12 * cfg.round) * S, h / 2.f), S); s.dirty = true; s.needBlur = -1; if (s.excluded) { s.feed->aim(RECT{ nx, ny, nx + s.g.W, ny + s.g.H }); eyes[BI].poke(); } else if (!vis) s.snap(RECT{ nx, MON.top, nx + s.g.W, MON.bottom }); if (vis || !s.frozen) s.grab(true); }
        paint(w, h);
    }
    void paint(int w, int h, int row = -1) {      // row: so esta linha mudou (a barra que esta sendo arrastada); o resto do painel ja esta pronto
        using namespace Gdiplus; stale = false; auto fits = [&](const Sprite& q) { return q.w == w && q.h == h; }; const bool band = row >= 0 && row < (int)it.size() && fits(mask) && fits(col) && fits(txt) && ink == (s.dark.t > .5f); const int y0 = band ? std::max(0, px(it[row].y)) : 0, y1 = band ? std::min(h, px(it[row].y + it[row].h)) : h;
        Canvas m(w, y1 - y0, S), c(w, y1 - y0, S, false); for (Canvas* q : { &m, &c }) { q->g->ScaleTransform(S, S); if (y0) q->g->TranslateTransform(0, -y0 / S); } auto W = [](float a) { return std::make_unique<SolidBrush>(Canvas::wh(a)); }; if (band) std::fill(txt.px.begin() + (size_t)y0 * w, txt.px.begin() + (size_t)y1 * w, 0); else txt = TextEngine::blank(w, h); ink = s.dark.t > .5f;
        auto text = [&](const wstring& t, float z, bool semi, RectF b, int al, float a) { TX.draw(txt, t, z * S, semi, b.X * S, b.Y * S, b.Width * S, b.Height * S, al, a, ink); };
        auto toggle = [&](PI& p) { float x = p.x + p.w - 47, y = p.y + p.h / 2 - 10.5f; GraphicsPath t; roundPath(t, x, y, 37, 21, 10.5f); if (p.on) { SolidBrush b(Color(255, 48, 199, 90)); c.g->FillPath(&b, &t); } else m.g->FillPath(W(.24f).get(), &t); SolidBrush k(Color(255, 255, 255, 255)); c.g->FillEllipse(&k, p.on ? x + 18 : x + 2, y + 2, 17.f, 17.f); };
        for (auto& p : it) {
            if (band && &p != &it[row]) continue; float lx = p.x + 11;
            if (p.t == P_HEAD) text(p.text, 12, true, RectF(lx, p.y + 2, p.w - 20, p.h), 0, .74f);
            else if (p.t == P_SEP) m.g->FillRectangle(W(.16f).get(), lx, p.y + p.h / 2 - .5f, p.w - 22, 1.f);
            else if (p.t == P_ROW || p.t == P_TOGGLE) { text(p.text, 13, false, RectF(lx, p.y, p.w - (p.t == P_TOGGLE ? 66 : p.sub.empty() ? 22 : 130), p.h - 1), 0, 1); if (p.t == P_ROW && !p.sub.empty()) text(p.sub, 12.5f, false, RectF(p.x + p.w - 131, p.y, 120, p.h - 1), 2, .72f); if (p.t == P_ROW && p.chip > 2) { Pen n(Canvas::wh(.6f), 1.7f); n.SetStartCap(LineCapRound); n.SetEndCap(LineCapRound); n.SetLineJoin(LineJoinRound); float cx = p.x + p.w - 16.5f, cy = p.y + p.h / 2 - .5f, d = p.chip == 3 ? 1.f : -1.f; PointF q[] = { { cx - 4.5f, cy - 2.3f * d }, { cx, cy + 2.3f * d }, { cx + 4.5f, cy - 2.3f * d } }; m.g->DrawLines(&n, q, 3); } }
            else if (p.t == P_BACK) { text(p.text, 14, true, RectF(lx + 20, p.y, p.w - 50, p.h - 1), 0, 1); Pen n(Canvas::wh(.85f), 1.9f); n.SetStartCap(LineCapRound); n.SetEndCap(LineCapRound); n.SetLineJoin(LineJoinRound); float my = p.y + p.h / 2 - .5f; PointF q[] = { { lx + 8, my - 5 }, { lx + 3, my }, { lx + 8, my + 5 } }; m.g->DrawLines(&n, q, 3); }
            if (p.t == P_TILE || p.t == P_DEV) {
                float tx = p.x + (p.chip ? 50 : 46), mid = p.y + p.h / 2, right = p.x + p.w - 12; if (p.chip) { float q = p.t == P_DEV ? 14.5f : 16; if (p.chip == 2) { SolidBrush b(Color(255, 10, 132, 255)); c.g->FillEllipse(&b, p.x + 25 - q, mid - q, 2 * q, 2 * q); } else m.g->FillEllipse(W(.17f).get(), p.x + 25 - q, mid - q, 2 * q, 2 * q); }
                float tw = p.w - (p.chip ? 50 : 46) - (p.flip ? 62 : p.bat >= 0 ? 78 : 30); text(p.text, p.t == P_DEV ? 13 : 13.5f, p.t == P_TILE, RectF(tx, mid - 18, tw, 19), 0, 1); text(p.sub, 12, false, RectF(tx, mid + 1, tw, 17), 0, .76f);
                if (p.bat >= 0) {      // bateria do aparelho
                    text(std::to_wstring(p.bat) + L"%", 12, false, RectF(right - 36, p.y, 36, p.h), 2, .86f); float bx = right - 62, by = mid - 5; GraphicsPath o, f; roundPath(o, bx, by, 19, 10, 3); Pen n(Canvas::wh(.55f), 1.2f); m.g->DrawPath(&n, &o); m.g->FillRectangle(W(.55f).get(), bx + 20.3f, by + 3.2f, 1.5f, 3.6f); float L = std::max(2.f, 15.4f * p.bat / 100); roundPath(f, bx + 1.8f, by + 1.8f, L, 6.4f, 1.6f);
                    if (p.bat <= 20) { SolidBrush b(Color(255, 255, 69, 58)); c.g->FillPath(&b, &f); } else { SolidBrush b(Color(255, 48, 199, 90)); c.g->FillPath(&b, &f); }
                } else if (p.flip) toggle(p); else if (p.t == P_TILE) { Pen n(Canvas::wh(.6f), 1.7f); n.SetStartCap(LineCapRound); n.SetEndCap(LineCapRound); n.SetLineJoin(LineJoinRound); PointF q[] = { { right - 7, mid - 4.5f }, { right - 2.5f, mid }, { right - 7, mid + 4.5f } }; m.g->DrawLines(&n, q, 3); }
            }
            if (p.t == P_SLIDER) {
                float x = p.x + 48, w2 = p.w - 48 - 54, y = p.text.empty() ? p.y + p.h / 2 : p.y + 37, kx = x + 9 + p.v * (w2 - 18); text(std::to_wstring((int)std::lround(p.v * 100)) + L"%", 12, false, RectF(p.x + p.w - 50, y - 12, 38, 24), 2, .86f); if (!p.text.empty()) text(p.text, 12.5f, false, RectF(x + 1, p.y + 5, w2, 19), 0, p.on ? .6f : 1);
                GraphicsPath a, b; roundPath(a, x, y - 2.5f, w2, 5, 2.5f); m.g->FillPath(W(.24f).get(), &a); roundPath(b, x, y - 2.5f, kx - x, 5, 2.5f); m.g->FillPath(W(.9f).get(), &b); SolidBrush sh(Color(55, 0, 0, 0)), k(Color(255, 255, 255, 255)); c.g->FillEllipse(&sh, kx - 9.7f, y - 8.4f, 19.4f, 19.4f); c.g->FillEllipse(&k, kx - 9, y - 9, 18.f, 18.f);
            }
            if (p.t == P_TOGGLE) toggle(p);
            if (p.t == P_DATE) { text(p.text, 18, true, RectF(lx, p.y + 6, p.w - 22 - p.v, 26), 0, 1); text(p.sub, 12.5f, false, RectF(lx, p.y + 31, p.w - 22 - p.v, 18), 0, .76f); }
            if (p.t == P_NOW) { GraphicsPath q; roundPath(q, p.x, p.y, p.w, p.h, std::min(15.f, 5 + 10 * cfg.round)); m.g->FillPath(W(.17f).get(), &q); text(p.text, 12.5f, true, RectF(p.x, p.y, p.w, p.h - 1), 1, 1); }
            if (p.t == P_MONTH) text(p.text, 14, true, RectF(lx, p.y, p.w - 12, p.h - 1), 0, 1);
            if (p.t == P_ARROW) { Pen n(Canvas::wh(.85f), 1.9f); n.SetStartCap(LineCapRound); n.SetEndCap(LineCapRound); n.SetLineJoin(LineJoinRound); float d = p.chip ? 1.f : -1.f, mx = p.x + p.w / 2, my = p.y + p.h / 2; PointF q[] = { { mx - 2.5f * d, my - 5 }, { mx + 2.5f * d, my }, { mx - 2.5f * d, my + 5 } }; m.g->DrawLines(&n, q, 3); }
            if (p.t == P_DOW) { float cw = (width - 17) / 7; size_t a = 0; for (int i = 0; i < 7; i++) { size_t b = p.text.find(L'\n', a); text(p.text.substr(a, b - a), 11.5f, false, RectF(8.5f + i * cw, p.y, cw, p.h - 2), 1, .62f); a = b + 1; } }
        }
        if (band) { Sprite a = m.done(), b = c.done(); std::copy(a.px.begin(), a.px.end(), mask.px.begin() + (size_t)y0 * w); std::copy(b.px.begin(), b.px.end(), col.px.begin() + (size_t)y0 * w); return; } mask = m.done(); col = c.done(); sheet(w);
    }
    void sheet(int w) {      // os dias (ou os meses) ficam em uma folha separada, para poder deslizar
        using namespace Gdiplus; const PI *a = 0, *z = 0; for (auto& p : it) if (p.t == P_DAY || p.t == P_MON) { if (!a) a = &p; z = &p; } if (!a) { if (days.w) days = was = Sheet(); return; }
        Sheet d; d.w = w; d.y = px(a->y); d.h = px(z->y + z->h) - d.y; Canvas m(w, d.h, S), c(w, d.h, S, false); for (Canvas* q : { &m, &c }) q->g->ScaleTransform(S, S); d.txt = TextEngine::blank(w, d.h); d.on = TextEngine::blank(w, d.h); float o = d.y / S;
        for (auto& p : it) if (p.t == P_DAY || p.t == P_MON) {
            float R = p.t == P_DAY ? 16.5f : 15, x = p.x + p.w / 2, y = p.y + p.h / 2 - o, hw = p.t == P_DAY ? R : p.w / 2 - 5; GraphicsPath q; roundPath(q, x - hw, y - R, 2 * hw, 2 * R, R); if (p.on) { SolidBrush b(Color(255, 10, 132, 255)); c.g->FillPath(&b, &q); } else if (p.chip) { SolidBrush b(Canvas::wh(.20f)); m.g->FillPath(&b, &q); }
            TX.draw(p.on ? d.on : d.txt, p.text, 13 * S, p.on || p.chip, p.x * S, (p.y - o) * S, p.w * S, (p.h - 1) * S, 1, p.v, p.on ? false : ink);
        }
        d.mask = m.done(); d.col = c.done(); days = std::move(d);
    }
    void draw() {
        auto& g = s.g; float D = s.dark.x; g.begin(); g.light({ L.x, L.y, la.x }, D); g.pill({ px_.x, py_.x, pw_.x, ph_.x, pa_.x, pr_.x }, D); float cx = g.W / 2.f, cy = g.H / 2.f; g.sprite(col, cx, cy, 1, 1, D); g.sprite(mask, cx, cy, 1, 1, D); g.sprite(txt, cx, cy, 1, 1, D);
        auto page = [&](const Sheet& q, float off, float a) { if (!q.w || a < .01f) return; float x = g.sx + q.w / 2.f + std::round(off), y = g.sy + q.y + q.h / 2.f; g.sprite(q.col, x, y, 1, a, D); g.sprite(q.mask, x, y, 1, a, D); g.sprite(q.txt, x, y, 1, a, D); g.sprite(q.on, x, y, 1, a, 0); };
        if (!was.w) page(days, 0, 1); else { float q = std::clamp(sl.x, 0.f, 1.f), w = days.w; if (!dir) { page(was, 0, q); page(days, 0, 1 - q); } else { g.c0 = (int)(g.sx + 5 * S); g.c1 = (int)(g.sx + g.sw - 5 * S); g.soft = px(16); page(was, -dir * (1 - sl.x) * w, 1); page(days, dir * sl.x * w, 1); g.c0 = g.soft = 0; g.c1 = 1 << 30; } }
        for (size_t i = 0; i < it.size(); i++) if (it[i].icon.ok()) g.sprite(it[i].icon, g.sx + (it[i].x + (it[i].t == P_CELL ? it[i].w / 2 : 25)) * S, g.sy + (it[i].y + it[i].h / 2) * S, 1, 1, D);
    }
    void frame(double t, float dt) {
        if (!vis) { if (pend && t >= pendAt) { auto f = pend; pend = nullptr; f(); } return; } bool an = A.step(dt); an |= px_.step(dt) | py_.step(dt) | pw_.step(dt) | ph_.step(dt) | pa_.step(dt) | pr_.step(dt) | la.step(dt) | sl.step(dt) | s.dark.step(dt); if (was.w && !sl.busy()) { was = Sheet(); redraw = true; }
        if (!open && A.x < .03f) { vis = false; pendAt = t + .06f; ShowWindow(s.h, SW_HIDE); s.feed->stop(); s.release(); mask = col = txt = Sprite(); days = was = Sheet(); return; } if (open && A.busy()) s.rim = true; if (s.dark.busy()) s.dirty = true;
        if (stale || ink != (s.dark.t > .5f)) { paint((int)s.g.sw, (int)s.g.sh, drag); redraw = true; }
        if (s.update(t, look(), false, 1 + 2.2f * (1 - std::clamp(A.x, 0.f, 1.f))) || an || redraw) { redraw = false; draw(); s.present(A.x); }     // o vidro "se forma" ao abrir
    }
    bool busy() { if (!vis) { if (pend) wakeAt(pendAt + .005f); return false; } return A.busy() || px_.busy() || py_.busy() || pw_.busy() || ph_.busy() || pa_.busy() || pr_.busy() || la.busy() || sl.busy() || s.dark.busy() || s.dirty || redraw; }
    int at(int mx, int my) { float x = (mx - s.g.sx) / S, y = (my - s.g.sy) / S; for (int i = (int)it.size() - 1; i >= 0; i--) { auto& p = it[i]; if (x >= p.x && x < p.x + p.w && y >= p.y && y < p.y + p.h) return (int)i; } return -1; }
    void move(int mx, int my) {
        L.x = mx; L.y = my; la.t = cfg.light > .5f; if (la.t > 0 && !la.busy()) redraw = true; if (drag >= 0) { slide(mx); return; } int i = at(mx, my); if (i >= 0 && it[i].t != P_ROW && it[i].t != P_CELL && it[i].t != P_TOGGLE && it[i].t != P_TILE && it[i].t != P_DEV && it[i].t != P_BACK && it[i].t < P_NOW) i = -1; if (i >= 0 && it[i].t == P_DOW) i = -1; if (i == hot) return; hot = i; if (i < 0) { pa_.t = 0; tip.hide(); return; }
        auto& p = it[i]; float x = s.g.sx + (p.x + p.w / 2) * S, y = s.g.sy + (p.y + p.h / 2) * S; bool snap = pa_.x < .05f; px_.t = x; py_.t = y; pw_.t = p.w * S; ph_.t = (p.h - 1) * S; pr_.t = (6 + 12 * cfg.round) * S; if (p.t == P_DAY) pw_.t = ph_.t = 33 * S; if (p.t == P_MON) { pw_.t = (p.w - 10) * S; ph_.t = 30 * S; } if (p.t == P_NOW) ph_.t = p.h * S; if (p.t >= P_DAY || p.t == P_ARROW) pr_.t = ph_.t / 2; pr_.k = 420; pr_.c = 36; if (snap) { px_.set(x); py_.set(y); pw_.set(pw_.t); ph_.set(ph_.t); pr_.set(pr_.t); } pa_.t = 1;
        if (p.t == P_CELL) { tip.bottom = s.y + s.g.sy - 6 * S; tip.ask(p.text, s.x + x, secs()); }
    }
    void leave() { hot = -1; pa_.t = 0; la.t = 0; tip.hide(); }
    void slide(int mx) { auto& p = it[drag]; p.v = std::clamp(((mx - s.g.sx) / S - p.x - 48 - 9) / (p.w - 48 - 54 - 18), 0.f, 1.f); p.set(p.v); stale = redraw = true; }
    void up() { if (drag >= 0) { drag = -1; ReleaseCapture(); refresh(); PostMessageW(ctrl, WM_APP + 1, 0, 0); } }
    void down(int mx, int my, bool right);
} panel;

// ---------------- ilhas ----------------
enum Kind { K_START, K_APP, K_CHEV, K_NET, K_VOL, K_BAT, K_CLOCK, K_SONG };
struct Item { Kind k; std::shared_ptr<App> app; float w = 44, g = 28; Spring pos, sc, ap, pr, in; float dx = 0; Levels lv; wstring tip; bool dying = false, fresh = true; int id() const { return k * 100000 + (app ? app->uid : 0); } bool big() const { return k == K_APP || k == K_START; } };
static HWND uiWnd = 0;
// "So os da tela": cada par de ilhas mostra apenas as janelas do monitor dele
static bool split() { return cfg.monApps > .5f && cfg.mons > .5f && cfg.mons < 2.5f && several(); }
static vector<HWND> here(const App& a) { if (!split()) return a.wins; vector<HWND> v; for (HWND h : a.wins) { HMONITOR m = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST); int k = 0; for (int i = 0; i < MAXB; i++) if (scr[i].on && scr[i].hm == m) k = i; if (k == BI) v.push_back(h); } return v; }
#include "peek.h"
static void clearOver() { if (!tip.vis && !peek.vis) return; peek.kill(); tip.kill(); if (!testing) DwmFlush(); else Sleep(30); }
static void watchBar(); static void songHover(float x); static void songAway(); static void songBeats(Glass& g, float cx, float cy, float z, float a, float D); static void syncApps(); static void syncStat(); static void saveOrder();
#include "gota.h"
static float songW(); static bool songGone(); static RECT songR{};      // largura da ilha da musica; area do fundo vigiada durante a gota
struct Island {
    Surface s; bool off = false; vector<Item> items; Spring width, bx, bw, ba, la; Light L{ 0, 0, 0 }; bool sysIsle = false, inside = false, dirty = true, demo = false; int hot = -1, down = -1; float center = 0, slotK = 1, MX = 0, limL = 0, limR = 0, over = 0; int wx = 0, wW = 0;
    float ease(float d) const { return std::exp(-d * d * 1.1f); }
    std::shared_ptr<App> grab; float gx = 0, downX = 0; vector<wstring> before;      // icone sendo arrastado, onde o mouse o pegou e a ordem de antes (para desistir)
    float itemX(const Item& i) const { if (grab && i.app == grab && !i.dying) { float h = i.w * S * slotK / 2; return std::clamp(MX + gx - s.x, s.g.sx + h, s.g.sx + s.g.sw - h); } return center - s.x + i.pos.x + i.dx; }                      // onde o item esta desenhado (px na janela)
    float restX(const Item& i) const { return center + (sysIsle ? 0 : 0) + i.pos.x; }               // onde fica em repouso (px na tela)
    void layout() {
        float in = 5 * S, sum = 0; for (auto& i : items) if (!i.dying) sum += i.w * S * slotK; float W = std::max(sum + 2 * in, cfg.height * S), x = sysIsle ? -W + in : -W / 2 + in; if (width.x == 0) width.set(W); width.t = W;
        for (auto& i : items) { float w = i.w * S * slotK; if (i.dying) continue; i.pos.t = x + w / 2; if (i.fresh) { i.pos.set(i.pos.t); i.sc.set(1); i.pr.set(1); i.pr.k = 520; i.pr.c = 21; i.ap.k = 320; i.ap.c = 24; i.ap.t = 1; i.fresh = false; } i.ap.t = i.lv && !i.lv->empty() ? 1 : 0; x += w; }
        for (auto& i : items) tune(i.sc, 330, 30); tune(bx, 420, 34); tune(bw, 420, 34); tune(ba, 300, 30); dirty = true;
    }
    static void tune(Spring& q, float k, float c) { q.k = k * cfg.speed * cfg.speed; q.c = c * cfg.speed; }
    int at() const { for (size_t i = 0; i < items.size(); i++) if (!items[i].dying && std::fabs(MX - restX(items[i])) <= items[i].w * S * slotK / 2) return (int)i; return -1; }
    void aim() {   // alvo de cada mola conforme o mouse
        float Z = cfg.zoom - 1; if (grab) { hot = -1; for (size_t n = 0; n < items.size(); n++) if (items[n].app == grab && !items[n].dying) hot = (int)n; if (hot < 0) { grab = nullptr; ReleaseCapture(); } else { for (auto& i : items) { i.sc.t = i.app == grab ? 1 + std::min(Z, .8f) * .45f : 1; i.pr.t = 1; } bx.t = itemX(items[hot]); bw.t = 46 * S * slotK * cfg.icon / 28; bx.set(bx.t); ba.t = cfg.lens > .5f; la.t = cfg.light > .5f; return; } }
        for (size_t n = 0; n < items.size(); n++) { auto& i = items[n]; float t = 1, w = i.w * S * slotK; if (inside && !panel.open) { float d = (MX - restX(i)) / w; t += i.big() ? Z * ease(d / cfg.reach) : i.k == K_CLOCK ? ((int)n == hot ? std::min(Z, 1.f) * .08f : 0) : Z * .8f * ease(d / std::min(cfg.reach, 1.f) * 1.35f); } i.sc.t = t; i.pr.t = down == (int)n ? .86f : 1; }
        if (hot >= 0 && hot < (int)items.size() && cfg.lens > .5f) { auto& h = items[hot]; float x = itemX(h), w = std::max((h.w * slotK - 2) * S + grow(h), 30 * S); if (ba.x < .05f) { bx.set(x); bw.set(w); } bx.t = x; bw.t = w; ba.t = 1; } else ba.t = 0;
        la.t = inside && cfg.light > .5f ? 1 : 0;
    }
    float grow(const Item& i) const { return i.k == K_CLOCK ? 0 : std::max(i.g * S * slotK * (i.sc.x - 1) * i.ap.x, 0.f); }      // quanto o item ampliado empurra os vizinhos
    void spread(float& gl, float& gr) {   // o ponto embaixo do mouse nao sai do lugar; quem cresce empurra para os dois lados
        float E = 0, an = 0; for (auto& i : items) { float e = grow(i), w = i.w * S * slotK; E += e; an += e * std::clamp((MX - (restX(i) - w / 2)) / w, 0.f, 1.f); }
        gl = an; gr = E - an; if (gr > limR) { gl += gr - limR; gr = limR; } if (gl > limL) { gr = std::min(limR, gr + gl - limL); gl = limL; }
        float c = -gl; for (auto& i : items) { float e = grow(i); i.dx = c + e / 2; c += e; }
    }
    bool peekFor() {      // app aberto: miniaturas no lugar do nome
        if (sysIsle || cfg.peek < .5f || hot < 0 || panel.open || demo || items[hot].k != K_APP || here(*items[hot].app).empty()) { if (!sysIsle || hot >= 0) peek.away(); return false; } auto& i = items[hot]; if (tip.who == this) tip.hide(); peek.ask(i.app, restX(i), s.y + s.g.sy - over - 8 * S, secs()); return true;
    }
    void tipFor() { if (sysIsle) { bool q = hot >= 0 && items[hot].k == K_SONG && !panel.open && !demo; if (q) { if (tip.who == this) tip.hide(); songHover(s.x + itemX(items[hot])); return; } songAway(); } if (peekFor()) return; if (hot < 0 || panel.open || demo || cfg.names < .5f) { if (!panel.open && tip.who == this) tip.hide(); return; } auto& i = items[hot]; tip.who = this; tip.bottom = s.y + s.g.sy - (i.big() ? over : 0) - 7 * S; tip.ask(i.tip, s.x + itemX(i), secs()); }
    // ---- arrastar para mudar a ordem ----
    vector<wstring> seen() const { vector<wstring> v; for (auto& i : items) if (i.k == K_APP && !i.dying) v.push_back(Apps::keyOf(*i.app)); return v; }
    void pick() { Item& i = items[down]; gx = std::clamp(s.x + itemX(i) - downX, -i.w * S * slotK / 2, i.w * S * slotK / 2); grab = i.app; before = apps.order; if (before.empty()) for (auto& a : apps.list) before.push_back(Apps::keyOf(*a)); down = -1; tip.hide(); peek.kill(); SetCapture(s.h); aim(); }
    void drag() {      // passou do meio do vizinho: troca de lugar com ele, e as molas abrem o espaco
        float c = MX + gx; vector<Item*> v; int at_ = -1; for (auto& i : items) if (i.k == K_APP && !i.dying) { if (i.app == grab) at_ = (int)v.size(); v.push_back(&i); } if (at_ < 0) { aim(); return; } int to = at_; while (to > 0 && c < center + v[to - 1]->pos.t + v[to - 1]->w * S * slotK * .1f) to--; if (to == at_) while (to + 1 < (int)v.size() && c > center + v[to + 1]->pos.t - v[to + 1]->w * S * slotK * .1f) to++;
        if (to != at_) { vector<wstring> k = seen(); wstring q = k[at_]; k.erase(k.begin() + at_); k.insert(k.begin() + to, q); apps.arrange(k); syncApps(); } aim(); dirty = true;
    }
    void drop(bool keep) {
        if (!grab) return; for (auto& i : items) if (i.app == grab) { float x = itemX(i); i.dx = 0; i.pos.x = x - center + s.x; i.pos.v = 0; } auto g = grab; grab = nullptr; if (GetCapture() == s.h) ReleaseCapture(); if (!keep) { apps.order = before; apps.sort(); } syncApps(); if (keep) saveOrder(); POINT p; GetCursorPos(&p); RECT r{ s.x, s.y, s.x + s.g.W, s.y + s.g.H }; inside = PtInRect(&r, p); hot = inside ? at() : -1; aim(); dirty = true;
    }
    void move(int mx, int my) { L.x = mx; L.y = my; MX = s.x + mx; if (grab) { drag(); return; } if (!sysIsle && cfg.drag > .5f && down >= 0 && down < (int)items.size() && items[down].k == K_APP && (GetKeyState(VK_LBUTTON) & 0x8000) && std::fabs(MX - downX) > 7 * S) { pick(); drag(); return; } inside = true; demo = false; hot = my <= s.g.sy + s.g.sh + 6 * S ? at() : -1; aim(); dirty = true; tipFor(); }
    void leave() { if (grab) return; inside = demo = false; hot = down = -1; aim(); dirty = true; if (sysIsle) songAway(); if (!panel.open && tip.who == this) tip.hide(); if (!sysIsle) peek.away(); }     // a outra ilha pode ja ter assumido a dica
    void show(bool on) {    // demonstra o hover enquanto se ajusta na janela
        if (!on) { if (demo) leave(); return; } if ((inside && !demo) || items.empty()) return; size_t n = std::min<size_t>(items.size() - 1, 2); demo = inside = true; hot = (int)n; MX = restX(items[n]); L.x = MX - s.x; L.y = s.g.sy + s.g.sh / 2; aim(); dirty = true;
    }
    void frame(double t, float dt) {
        if (off) return; const bool pour = sysIsle && !BI && gota.on && (gota.step(dt), gota.on); bool an = width.step(dt) | bx.step(dt) | bw.step(dt) | ba.step(dt) | la.step(dt) | s.dark.step(dt); bool rm = false;
        for (auto& i : items) { an |= i.pos.step(dt) | i.sc.step(dt) | i.ap.step(dt) | i.pr.step(dt) | i.in.step(dt); if (i.dying && i.ap.x < .04f) rm = true; }
        if (rm) { items.erase(std::remove_if(items.begin(), items.end(), [](Item& i) { return i.dying && i.ap.x < .04f; }), items.end()); hot = down = -1; an = true; }
        int w = (int)std::lround(width.x); if (!sysIsle && w & 1) w++; int h = px(cfg.height), mb = px(cfg.margin), pb = std::min(px(8), mb), rl = (int)(sysIsle ? center - w : center - w / 2);
        float ic = 0; for (auto& i : items) if (i.big()) ic = std::max(ic, i.g * S * slotK); over = ic > 0 ? std::max(0.f, topOf(ic, h / 2.f, cfg.zoom)) : 0; int pt = std::max(px(9), (int)over + px(4));
        // a janela ja nasce com a largura maxima do hover: assim o fundo nao precisa ser copiado de novo a cada quadro
        float mg = 0; for (auto& i : items) if (i.k != K_CLOCK) mg = std::max(mg, i.g * S * slotK); mg = mg * (cfg.zoom - 1) * (1.75f * cfg.reach + .4f); int ml = px(15) + (int)std::min(mg, limL), mr = std::min(px(15) + (int)std::min(mg, limR), std::max(0, (int)MON.right - rl - w)); if (pour) { ml = std::max(ml, (int)gota.left(songW(), 10 * S, (float)h)); pt = std::max(pt, (int)gota.up((float)h)); }      // com a gota, a janela cabe o caminho todo dela
        int W = w + ml + mr, H = h + pt + pb, nx = rl - ml, ny = MON.bottom - mb - h - pt; bool mv = nx != s.x || ny != s.y || W != s.g.W || H != s.g.H; float gl = 0, gr = 0, r = h / 2.f * cfg.round; int ox = s.x; if (ox != nx) { bx.x += ox - nx; bx.t += ox - nx; L.x += ox - nx; } L.y += s.y - ny; s.x = nx; s.y = ny;
        spread(gl, gr); float sx = ml - gl, sw = w + gl + gr; if (s.excluded) { eyes[BI].bar.aim(RECT{ MON.left, MON.bottom - mb - h - px(10), MON.right, MON.bottom }); if (mv) watchBar(); }
        Feed* eye = pour && s.excluded ? &eyes[0].song : &eyes[BI].bar; if (eye != s.feed) { s.feed = eye; mv = true; } if (pour && s.excluded) { songR = RECT{ nx, ny, MON.right, MON.bottom }; eye->aim(songR); eye->watch(0, 1 << 20, 0, 1 << 20); eyes[0].poke(); }
        if (pour) {      // blob[0] e a propria ilha, que cede um pouco; as outras saem dela
            bool nw = s.g.blob.empty() || mv; float cy = pt + h / 2.f; auto& b = s.g.blob; gota.pose(songW(), (float)h, 10 * S, cfg.round); b.clear(); float sr = std::max(std::min(r, h / 2.f), .5f); b.push_back({ sx + (sw + gota.give) / 2, cy, sw - gota.give, h + gota.squash, std::min(sr, (h + gota.squash) / 2) }); for (int i = 0; i < gota.n; i++) { Blob q = gota.bits[i]; q.x += sx; q.y += cy; b.push_back(q); } if (songGone()) { Blob q = gota.ex; q.x += sx; q.y += cy; b.push_back(q); } s.g.glue = gota.glue;
            if (nw) s.g.shape(W, H, sx, pt, sw, h, r, S); else { s.g.sx = sx; s.g.sw = sw; s.g.cols(0, W); } s.dirty = true;
        } else if (!s.g.blob.empty()) { s.g.blob.clear(); s.g.shape(W, H, sx, pt, sw, h, r, S); s.dirty = mv = true; }
        else if (mv || std::fabs(s.g.sr - std::max(r, .5f)) > .3f || s.g.sh != h) { s.g.shape(W, H, sx, pt, sw, h, r, S); s.dirty = true; mv = true; } else if (std::fabs(sx - s.g.sx) > .02f || std::fabs(sw - s.g.sw) > .02f) { for (auto& p : s.g.reshape(sx, sw)) s.part.push_back(p); }
        if (s.dark.busy()) s.dirty = true; if (an && inside) { aim(); if (tip.on && hot >= 0 && tip.who == this) tip.wantX = s.x + itemX(items[hot]); if (!sysIsle && hot >= 0 && peek.on && items[hot].app == peek.want) peek.wantX = restX(items[hot]); }      // o centro fixo do icone, e nao o ampliado, que anda com o mouse: assim a previa nao se mexe e as miniaturas nao piscam
        if (!s.update(t, style, mv, 1, inside || an || pour) && !an && !dirty) return; dirty = false; draw(); s.present(1);
    }
    bool busy() {
        if (off) return false; if (width.busy() || bx.busy() || bw.busy() || ba.busy() || la.busy() || s.dark.busy() || dirty || s.dirty) return true;
        for (auto& q : items) if (q.pos.busy() || q.sc.busy() || q.ap.busy() || q.pr.busy() || q.in.busy()) return true; return false;
    }
    float topOf(float ic, float cy, float z) const { return ic * z + (z - 1) * 3 * S - (cy + ic / 2 - 1.5f * S); }     // quanto o icone ampliado passa do topo da ilha
    void draw() {
        auto& g = s.g; float D = s.dark.x, cy = g.sy + g.sh / 2; g.begin(); g.light({ L.x, L.y, la.x }, D); g.pill({ bx.x, cy, bw.x, g.sh - 10 * S, ba.x, std::max(g.sr - 5 * S, 3 * S) }, D);
        auto paint = [&](Item& i) {
            if (!i.lv || i.lv->empty()) return; float x = itemX(i), k = i.sc.x * i.pr.x * i.ap.x * (i.k == K_CLOCK ? 1 : slotK), a = std::clamp(i.ap.x * 1.4f - .4f, 0.f, 1.f), ic = i.g * S * slotK, z = i.sc.x;
            float y = i.big() ? cy - 1.5f * S - ic * (z - 1) / 2 - (z - 1) * 3 * S : i.k == K_CLOCK ? cy : cy - ic * (z - 1) * .12f;      // cresce para cima, apoiado na base
            auto& v = *i.lv; float want = v[0].w * k; size_t q = 0; while (q + 1 < v.size() && v[q].w < want - .6f) q++; float f = want / v[q].w; if (std::fabs(want - v[q].w) < .6f) f = 1; g.sprite(v[q], x, y, f, a, D);
        };
        for (int i = 0; i < (int)items.size(); i++) if (i != hot) paint(items[i]); if (hot >= 0 && hot < (int)items.size()) paint(items[hot]);     // o maior fica por cima
        for (auto& i : items) if (i.k == K_APP && i.in.x > .05f) { bool fl = i.app->flash; g.dot(itemX(i), g.sy + g.sh - std::max(3.2f, (cfg.height - cfg.icon) * .26f) * S, std::max(i.in.x, 1.f) * S, 3 * S, std::clamp(i.in.x / 4, 0.f, 1.f) * (fl ? 1 : i.in.t > 12 ? .95f : .6f) * i.ap.x, D, 0xFF9F0A, fl); }
        for (auto& i : items) if (i.k == K_CHEV && i.in.x > .05f) { float o = i.g * S * slotK * i.sc.x * i.ap.x * .46f, w = 7.5f * S * i.in.x; g.dot(itemX(i) + o, cy - o, w, w, i.ap.x, D, 0x0A84FF, true); }      // ha versao nova
        for (auto& i : items) if (i.k == K_SONG && cfg.musBars > .5f && i.lv) { float z = i.sc.x * i.pr.x * slotK; songBeats(g, itemX(i) + 18 * S * z, cy, z * .84f, i.ap.x, D); }
    }
    void click(int i, bool right, bool mid);
};
struct Bar { Island dock, stat; Levels grid; float gk = 0; } bars[MAXB]; static Bar* B = &bars[0];      // B: as ilhas da tela em uso agora
void Use::set(int i) { BI = i; B = &bars[i]; S = scr[i].S; MON = scr[i].mon; txp = scr[i].tx; }
#include "player.h"
static float songW() { return player.mw() * S; } static bool songGone() { return player.away_(); }
static void songBeats(Glass& g, float cx, float cy, float z, float a, float D) { player.beats(g, cx, cy, z, a, D, secs()); }
static float topY() { return MON.bottom - px(cfg.margin) - px(cfg.height) - 9 * S; }      // logo acima das ilhas
static void watchBar() { auto a = [](Island& i) { return i.s.x - (int)MON.left; }; eyes[BI].bar.watch(a(B->dock), a(B->dock) + B->dock.s.g.W, a(B->stat), a(B->stat) + B->stat.s.g.W); eyes[BI].poke(); }

static void place() {   // centraliza os apps; se encostar na ilha da direita, desloca e depois encolhe
    Island &D = B->dock, &T = B->stat; float L0 = MON.left + cfg.side * S, R0 = MON.right - cfg.side * S, sysL = T.off ? R0 : R0 - T.width.t - 10 * S; if (BI == 0 && !T.off) { player.tight = false; float d = 0; for (auto& i : D.items) if (!i.dying) d += i.w * S; float h = d / 2 + 5 * S, c = cfg.align > .5f ? (MON.left + MON.right) / 2.f : L0 + h; if (player.room() > 0 && c + h > sysL - player.room()) player.tight = true; } const float song = T.off ? 0 : player.room(); sysL -= song; T.center = std::floor(R0); T.limR = std::max(cfg.side - 4, 0.f) * S; if (D.off) { T.limL = std::max(R0 - T.width.t - MON.left - 4 * S, 0.f); return; }
    D.slotK = 1; D.layout(); if (D.width.t > sysL - L0) { D.slotK = std::max(.45f, (sysL - L0 - 10 * S) / D.width.t); D.layout(); }
    float hw = D.width.t / 2, c = cfg.align > .5f ? (MON.left + MON.right) / 2.f : L0 + hw; if (c + hw > sysL) c = sysL - hw; D.center = std::floor(std::max(c, L0 + hw));
    float gap = T.off ? MON.right - (D.center + hw) - 4 * S : R0 - T.width.t - song - (D.center + hw) - 6 * S; D.limR = std::max(gap, 0.f); D.limL = std::max(D.center - hw - MON.left - 4 * S, 0.f); T.limL = std::max(gap, 0.f);
}
static void syncAppsHere() {
    if (B->dock.off) { place(); return; } auto& v = B->dock.items; vector<Item> n; float slot = cfg.icon + cfg.gap; float key = cfg.icon * 1000 + cfg.zoom * 10 + S + cfg.logo * 1e5f; if (B->gk != key) { B->gk = key; B->grid = cfg.logo > .5f ? logoLevels(cfg.icon * .74f, S, cfg.zoom) : nullptr; if (!B->grid) B->grid = glyphLevels(G_GRID, cfg.icon * .74f, S, cfg.zoom); }
    if (cfg.start > .5f) { Item* e = 0; for (auto& i : v) if (i.k == K_START && !i.dying) e = &i; if (e) n.push_back(*e); else { Item s; s.k = K_START; n.push_back(s); } auto& i = n.back(); i.tip = TL(L"Iniciar"); i.lv = B->grid; i.w = slot; i.g = cfg.icon * .74f; }
    for (auto& a : apps.list) { vector<HWND> w = here(*a); if (w.empty() && !a->pinned) continue; Item* e = 0; for (auto& i : v) if (i.app == a && !i.dying) e = &i; if (e) n.push_back(*e); else { Item i; i.k = K_APP; i.app = a; n.push_back(i); } auto& i = n.back(); i.lv = apps.levels(*a, px(cfg.icon)); i.w = slot; i.g = cfg.icon;
        bool act = std::find(w.begin(), w.end(), lastFg) != w.end() && !IsIconic(lastFg); if (act) a->flash = false; i.in.t = w.empty() ? 0 : act ? 16 : w.size() > 1 ? 9 : 4;
        i.tip = w.size() == 1 ? winText(w[0]) : a->name; if (w.size() > 1) i.tip += L"  \u00B7  " + std::to_wstring(w.size()) + TL(L" janelas"); }
    for (size_t q = 0; q < v.size(); q++) { auto& i = v[q]; bool gone = true; for (auto& k : n) if (k.k == i.k && k.app == i.app) gone = false; if (gone) { i.dying = true; i.ap.t = 0; n.insert(n.begin() + std::min(q, n.size()), i); } }
    peek.stale = true; v = n; place(); B->dock.hot = B->dock.inside ? B->dock.at() : -1; B->dock.aim();
}
static void syncApps() { each(syncAppsHere); }
static void syncIfChanged() {
    each([] { wstring q; for (auto& a : apps.list) { vector<HWND> w = here(*a); bool act = std::find(w.begin(), w.end(), lastFg) != w.end() && !IsIconic(lastFg); q += std::to_wstring(a->uid) + L"|" + std::to_wstring(w.size()) + (act ? L"a" : a->flash ? L"f" : L"-") + (w.size() == 1 ? winText(w[0]) : L"") + L"\n"; }
        if (q != scr[BI].last) { scr[BI].last = q; syncAppsHere(); } });
}
static wstring newsTitle() { return TL(L"Vers\u00E3o ") + upd::text(news.ver) + TL(L" dispon\u00EDvel"); }
static wstring fmtTime() { wchar_t b[64]; GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, 0, 0, b, 64); return b; }
static wstring fmtDate(const wchar_t* f) { wchar_t b[128]; GetDateFormatEx(localeName(), f ? 0 : DATE_LONGDATE, 0, f, b, 128, 0); wstring s = b; if (f) s.erase(std::remove(s.begin(), s.end(), L'.'), s.end()); return s; }
static void syncStatHere() {
    if (B->stat.off) { place(); return; } const bool slim = BI && cfg.mons > 2.5f; bool& statInk = scr[BI].ink;      // slim: so a hora
    wstring T = fmtTime(), D = fmtDate(LANG == L_EN ? L"ddd, MMM d" : LANG == L_FR ? L"ddd d MMM" : L"ddd, d MMM"); auto& v = B->stat.items; vector<Item> n; float gs = std::clamp(cfg.icon * .68f, 15.f, cfg.height * .56f), Z = 1 + (cfg.zoom - 1) * .8f, sp = cfg.gap * .94f, F = std::clamp(cfg.height / 48, .84f, 1.3f);
    auto add = [&](Kind k, float w, float g, Levels l, wstring t) { Item i; i.k = k; for (auto& o : v) if (o.k == k && !o.dying) i = o; i.w = w; i.g = g; i.lv = l; i.tip = t; n.push_back(i); };
    auto two = [&](Kind k, Glyph g, float d, float w, float val, int st, wstring t) { add(k, w, d, glyphLevels(g, d, S, Z, val, st), t); };
    if (!BI && !Player::own() && player.ready()) {      // musica dentro da ilha da direita: a capa e, ao lado, o lugar das barrinhas
        static Levels lv; static int art = -1; static float key = 0; float g = cfg.musBars > .5f ? 52 : 26, k = S * 1000 + g + Z * 7; if (!lv || art != player.song.art || key != k) { art = player.song.art; key = k; auto c = player.song.cover ? player.song.cover : Player::blank_(); lv = std::make_shared<vector<Sprite>>(); for (float z : steps(Z)) { Sprite q = Player::round(*c, std::max(8, px(26 * z)), 7 * S * z), o; if (g < 30) { lv->push_back(q); continue; } o.w = px(g * z); o.h = q.h; o.px.assign((size_t)o.w * o.h, 0); for (int y = 0; y < q.h; y++) memcpy(&o.px[(size_t)y * o.w], &q.px[(size_t)y * q.w], q.w * 4); lv->push_back(o); } }
        add(K_SONG, g + sp * .8f, g, lv, L"");
    }
    if (!slim && (cfg.chev > .5f || news.show(cfg.upd > .5f))) two(K_CHEV, G_CHEVRON, gs * .9f, gs + sp, 0, 0, news.show(cfg.upd > .5f) ? newsTitle() : TL(L"\u00CDcones ocultos")); if (!n.empty()) n.back().in.t = news.show(cfg.upd > .5f);
    wstring nn = sys.netName.empty() ? (sys.net == 1 ? L"Wi-Fi" : TL(L"Rede")) : sys.netName; if (sys.net == 1 && sys.quality >= 0) nn += L"  \u00B7  " + std::to_wstring(sys.quality) + L"%";
    if (!slim && cfg.net > .5f) two(K_NET, sys.net == 1 ? G_WIFI : sys.net == 2 ? G_ETH : G_NONET, gs, gs + sp, sys.bars, 0, sys.net ? nn : TL(L"Sem conex\u00E3o"));
    if (!slim && cfg.vol > .5f) two(K_VOL, G_VOL, gs, gs + sp, sys.vol, sys.mute || !sys.audio, !sys.audio ? TL(L"Sem dispositivo de som") : sys.mute ? TL(L"Volume: mudo") : TL(L"Volume: ") + std::to_wstring((int)std::lround(sys.vol * 100)) + L"%");
    if (!slim && sys.bat && cfg.bat > .5f) two(K_BAT, G_BAT, gs * 1.1f, gs * 1.1f * 1.25f + sp * .9f, sys.pct / 100.f, sys.chg, TL(L"Bateria: ") + std::to_wstring(sys.pct) + L"%" + (sys.chg ? TL(L", na tomada") : L""));
    bool dt = cfg.date > .5f; statInk = B->stat.s.dark.t > .5f; float f1 = (dt ? 13.5f : 15) * F * S, f2 = 11.5f * F * S, tw = std::max(TX.width(T, f1, true), dt ? TX.width(D, f2, false) : 0.f) / S; int cw = px(tw) + 6, ch = px(34 * F); Sprite c = TextEngine::blank(cw, ch);
    TX.draw(c, T, f1, true, 0, 0, cw, (dt ? 18 : 34) * F * S, 1, 1, statInk); if (dt) TX.draw(c, D, f2, false, 0, 17 * S * F, cw, 16 * S * F, 1, .92f, statInk); add(K_CLOCK, tw + 26, 0, std::make_shared<vector<Sprite>>(1, std::move(c)), fmtDate(0));
    v = n; B->stat.layout(); place(); B->stat.hot = B->stat.inside ? B->stat.at() : -1; B->stat.aim(); if (B->stat.inside && B->stat.hot >= 0 && tip.vis && !panel.open) tip.want = v[B->stat.hot].tip;
}
static void syncStat() { each(syncStatHere); }

// ---------------- barra original ----------------
static ULONGLONG frontAt = 0, chaseAt = 0;      // conferir de novo se a nossa bandeja esta na frente; procurar icones que faltam
static HWND realBar = 0; static vector<HWND> sideBars;      // a barra do Windows e as que ele abre nos outros monitores
static void reserveHere() {      // reserva o espaco das ilhas para as janelas maximizadas nao passarem por baixo
    if (testing || scr[BI].asleep) return; APPBARDATA a{}; a.cbSize = sizeof a; a.hWnd = scr[BI].aux; a.uCallbackMessage = WM_APP + 9; if (!scr[BI].reg) scr[BI].reg = SHAppBarMessage(ABM_NEW, &a);
    a.uEdge = ABE_BOTTOM; a.rc = MON; int want = MON.bottom - px(cfg.height + 2 * cfg.margin); a.rc.top = want; SHAppBarMessage(ABM_QUERYPOS, &a); a.rc.top = std::min((LONG)want, a.rc.bottom - 1); SHAppBarMessage(ABM_SETPOS, &a);
}
static void reserve() { each(reserveHere); }
static vector<HWINEVENTHOOK> showHooks; static vector<DWORD> hookTids;
static bool isSide(HWND h) { return std::find(sideBars.begin(), sideBars.end(), h) != sideBars.end(); }
static void CALLBACK onShow(HWINEVENTHOOK, DWORD e, HWND h, LONG o, LONG, DWORD, DWORD) { if (e != EVENT_OBJECT_SHOW) { tray.front(); return; } if (h && o == OBJID_WINDOW && (h == realBar || isSide(h))) ShowWindowAsync(h, SW_HIDE); }
static void CALLBACK onEvent(HWINEVENTHOOK, DWORD e, HWND h, LONG, LONG, DWORD, DWORD) {
    if (e == EVENT_SYSTEM_MOVESIZESTART) moving = h; if (e == EVENT_SYSTEM_MOVESIZEEND) { moving = (HWND)0; if (split() && !refreshAt) refreshAt = now() + 60; } if (mode != SLEEP) boost(); if (e == EVENT_SYSTEM_FOREGROUND) { moving = (HWND)0; slowAt = 0; if (!testing) { tray.front(); frontAt = now() + 250; } if (!refreshAt) refreshAt = now() + 40; }
}
static vector<HWND> windowsSide() { vector<HWND> v; HWND h = 0; while ((h = FindWindowExW(0, h, L"Shell_SecondaryTrayWnd", 0))) v.push_back(h); return v; }
static void hideReal() {
    if (testing) return;
    HWND r = Tray::real(); if (r != realBar) { realBar = r; for (auto& q : scr) q.reg = false; if (r) reserve(); }     // o explorer reiniciou
    vector<HWND> side; for (HWND h : windowsSide()) { HMONITOR m = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST); bool ours = false; for (int i = 1; i < MAXB; i++) ours |= scr[i].on && scr[i].hm == m; if (ours) side.push_back(h); else if (isSide(h)) ShowWindowAsync(h, SW_SHOWNA); } sideBars = side;      // a opcao foi desligada: a barra do Windows volta naquele monitor
    vector<DWORD> tids; DWORD pid = 0; if (r) tids.push_back(GetWindowThreadProcessId(r, &pid)); for (HWND h : side) { DWORD t = GetWindowThreadProcessId(h, 0); if (std::find(tids.begin(), tids.end(), t) == tids.end()) tids.push_back(t); }
    if (tids != hookTids) { for (auto h : showHooks) if (h) UnhookWinEvent(h); showHooks.clear(); hookTids = tids; for (DWORD t : tids) { auto hook = [&](DWORD q) { HWINEVENTHOOK k = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_REORDER, 0, onShow, pid, q, WINEVENT_OUTOFCONTEXT); if (k) showHooks.push_back(k); return k != 0; }; if (!hook(t)) { hook(0); break; } } }      // se o filtro por thread for recusado, ouve o explorer inteiro
    if (r && IsWindowVisible(r)) ShowWindowAsync(r, SW_HIDE); for (HWND h : side) if (IsWindowVisible(h)) ShowWindowAsync(h, SW_HIDE); tray.front();
}
static void restoreBar() { vector<HWND> v = windowsSide(); if (HWND r = Tray::real()) v.push_back(r); for (HWND h : v) { ShowWindow(h, SW_SHOWNA); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); } }
static void keys(std::initializer_list<WORD> k) {
    vector<INPUT> v; auto add = [&](WORD c, DWORD f) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = c; i.ki.dwFlags = f | (c == VK_LWIN ? KEYEVENTF_EXTENDEDKEY : 0); v.push_back(i); };
    for (WORD c : k) add(c, 0); for (auto i = k.end(); i != k.begin();) add(*--i, KEYEVENTF_KEYUP); SendInput((UINT)v.size(), v.data(), sizeof(INPUT));
}
static void restyle() { each([] { B->dock.s.dirty = B->stat.s.dirty = true; }); panel.s.dirty = tip.s.dirty = true; }
static void run(const wchar_t* f) { wstring s = f; std::thread([s] { CoInitializeEx(0, COINIT_APARTMENTTHREADED); ShellExecuteW(0, 0, s.c_str(), 0, 0, SW_SHOWNORMAL); CoUninitialize(); }).detach(); }

// ---------------- aplicar mudancas ----------------
static double demoT = 0; static void openUi();
static void applyShots() { staleWalls(); peek.kill(); peek.reset(); for (Surface* s : { &tip.s, &panel.s, &peek.s, &player.s }) { s->affinity(); s->needBlur = -1; } each([] { for (Surface* s : { &B->dock.s, &B->stat.s }) if (s->h) { s->affinity(); s->needBlur = -1; s->g.W = 0; } }); }
static float maxScale() { float k = 1; for (auto& q : scr) if (q.on) k = std::max(k, q.S); return k; } static int iconMax() { return (int)std::lround(cfg.icon * maxScale()); }      // tamanho na tela de maior escala
static void apply(bool geometry) {      // vale na hora, enquanto o controle e arrastado
    style = liveStyle(); if (geometry) { apps.resize(iconMax(), cfg.zoom); syncStat(); syncApps(); } restyle(); each([] { B->dock.s.needBlur = B->stat.s.needBlur = -1; B->dock.dirty = B->stat.dirty = true; }); boost();
}
static void (*onSaved)(bool) = 0;
static void setAuto(int); static void keepOwn();
static void commit() { keepOwn(); if (apps.need() > apps.srcPx) { apps.sharpen(); syncApps(); } reserve(); bool ok = saveCfg(); if (onSaved) onSaved(ok); slowAt = 0; }     // ao soltar: grava e reserva o espaco certo na tela
static void setLang(int i); static void setRt(bool on); static void setLite(bool on); static void rtSync(); static void setAuto(int m); static void autoTick(bool force); static void keepOwn(); static void openSound();
// ordem dos apps no arquivo de ajustes; letras fora do ASCII vao em codigo, porque o arquivo nao guarda todas
static void saveOrder() { wstring s; int n = 0; for (auto& k : apps.order) { s += std::to_wstring(n++) + L"="; for (wchar_t c : k) if (c > 126 || c == L'%' || c < 32) { wchar_t b[8]; swprintf(b, 8, L"%%%04X", (unsigned)c); s += b; } else s += c; s += L'\0'; } s += L'\0'; WritePrivateProfileSectionW(L"ordem", n ? s.c_str() : nullptr, iniPath().c_str()); }
static void loadOrder() { for (int i = 0; i < 80; i++) { wchar_t b[1200] = L""; GetPrivateProfileStringW(L"ordem", std::to_wstring(i).c_str(), L"", b, 1200, iniPath().c_str()); if (!*b) break; wstring s; for (wchar_t* p = b; *p; p++) if (*p == L'%' && wcslen(p) >= 5) { wchar_t h[5] = { p[1], p[2], p[3], p[4], 0 }; s += (wchar_t)wcstoul(h, 0, 16); p += 4; } else s += *p; apps.order.push_back(s); } }
static void musicSync() { music.filter(cfg.noYt > .5f); music.show(cfg.mus > .5f); if (cfg.mus < .5f) { player.song = Song(); player.kill(); } }
static void demoHover() { demoT = secs() + 1.6f; }
// ---------------- versao nova ----------------
static void newsSync(bool all = true);
static int awake() { int k = panel.mon; if (!scr[k].on || scr[k].asleep) for (k = 0; k < MAXB - 1 && (!scr[k].on || scr[k].asleep);) k++; return k; }      // a tela em que a pessoa estava, se nao estiver com um jogo
static void newsSay(const wstring& t, float secs_) {      // aviso pequeno, de vidro, em cima da seta; nao tira o foco de nada
    if (panel.open || mode == SLEEP) return; Use u(awake()); if (B->stat.off) return; float x = B->stat.center - 100 * S; for (auto& i : B->stat.items) if (i.k == K_CHEV) x = B->stat.restX(i); tip.who = &news; tip.bottom = B->stat.s.y + B->stat.s.g.sy - 7 * S; tip.ask(t, x, secs()); tip.now_(); tip.solid(true); tip.until = secs() + secs_;
}
static wstring newsStep() { return news.act == upd::State::SWAP ? wstring(TL(L"Reabrindo\u2026")) : news.pct ? TL(L"Baixando\u2026 ") + std::to_wstring(news.pct) + L"%" : wstring(TL(L"Baixando\u2026")); }
static void newsPage() { panel.close(); run((wstring(upd::REPO) + L"latest").c_str()); }
static void newsLook(bool asked) { if (news.act != upd::State::IDLE) return; news.said = 0; news.asked |= asked; if (news.spawn(L"--procurar " + std::to_wstring((ULONGLONG)(ULONG_PTR)ctrl))) news.act = upd::State::LOOK; else { news.said = 2; news.next = secs() + 3600; } newsSync(false); }
static void newsGo() {      // clicou em atualizar
    if (!news.ver || news.act >= upd::State::LOAD) return; news.failed = false; news.pct = 0; if (news.spawn(L"--atualizar " + std::to_wstring((ULONGLONG)(ULONG_PTR)ctrl) + L" " + std::to_wstring(GetCurrentProcessId()) + L" " + std::to_wstring(news.ver))) news.act = upd::State::LOAD; else news.failed = true; if (tip.on && tip.who == &news) newsSay(news.failed ? wstring(TL(L"N\u00E3o deu para atualizar")) : newsStep(), 20); newsSync();
}
static void newsClick() { if (news.act >= upd::State::LOAD) return; if (news.failed) newsPage(); else newsGo(); }
static void newsRow(vector<PI>& v) {
    if (!news.show(cfg.upd > .5f)) return; PI p; p.t = P_TILE; p.chip = 2; p.icon = glyph(G_DOWN, 17, S); p.icon.mask = false; p.fn = newsClick; bool run_ = news.act >= upd::State::LOAD;
    p.text = run_ ? wstring(TL(L"Atualizando para a ")) + upd::text(news.ver) : news.failed ? wstring(TL(L"N\u00E3o deu para atualizar")) : newsTitle(); p.sub = run_ ? newsStep() : news.failed ? TL(L"Abrir a p\u00E1gina do download") : TL(L"Clique para atualizar"); v.push_back(p); PI s; s.t = P_SEP; v.push_back(s);
}
static vector<PI> settings() {      // so o que se usa no dia a dia; idioma, inicio com o Windows, previas e estilo automatico ficam na janela de personalizacao
    vector<PI> v; auto add = [&](PT t, const wchar_t* s, std::function<void()> f = {}, bool on = false) { PI p; p.t = t; p.text = s; p.fn = f; p.on = on; v.push_back(p); };
    newsRow(v); add(P_ROW, TL(L"Personalizar\u2026"), [] { panel.close(); openUi(); }); add(P_SEP, L"");
    if (live) add(P_TOGGLE, TL(L"Vidro em tempo real"), [] { setRt(cfg.rt < .5f); }, cfg.rt > .5f);
    add(P_TOGGLE, TL(L"Modo leve (jogos em janela)"), [] { setLite(cfg.lite < .5f); }, cfg.lite > .5f);
    if (sys.audio) add(P_ROW, TL(L"Sa\u00EDda de som e volumes\u2026"), [] { panel.close(); openSound(); });
    add(P_SEP, L""); add(P_ROW, TL(L"Gerenciador de Tarefas"), [] { panel.close(); run(L"taskmgr.exe"); }); add(P_ROW, TL(L"Fechar o LucidIsland"), [] { panel.close(); quitting = true; }); return v;
}
void Panel::down(int mx, int my, bool right) {
    int i = at(mx, my); if (i < 0) return; PI p = it[i]; if (p.t == P_SLIDER) { if (right) return; if ((mx - s.g.sx) / S - p.x < 42) { if (p.fn) p.fn(); } else { drag = i; SetCapture(s.h); slide(mx); } return; } if (p.flip && !right && (mx - s.g.sx) / S - p.x > p.w - 58) { p.flip(); refresh(); return; } if (p.cell) p.cell(right); else if (p.fn) { p.fn(); if (open && p.t == P_TOGGLE) refresh(); }
}
// ---------------- icone do proprio app na bandeja ----------------
static void ownIcon(bool on) {
    NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = ctrl; n.uID = 1; n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP; n.uCallbackMessage = WM_APP + 4; static HICON ic = (HICON)LoadImageW(HI, MAKEINTRESOURCEW(1), IMAGE_ICON, 48, 48, 0); n.hIcon = ic; lstrcpyW(n.szTip, APP);
    if (on) tray.own(ctrl, 1, n.uCallbackMessage, ic, n.szTip); Shell_NotifyIconW(on ? NIM_ADD : NIM_DELETE, &n);
}
static void trayMenu() {      // abre sobre a seta da bandeja, na tela em que a pessoa estava
    Use u(awake()); float x = B->stat.center - 145 * S; for (auto& i : B->stat.items) if (i.k == K_CHEV) x = B->stat.restX(i); panel.bottom = topY(); panel.show(-9, x, 290, settings);
}
// ---------------- painel rapido: rede, volume, brilho e bateria ----------------
static bool btMore = false, testSun = true;      // btMore: a lista de aparelhos disponiveis esta aberta
static vector<PI> quick() {     // desenhado pelo proprio Ilhas, por isso abre na hora
    vector<PI> v; auto add = [&](PT t, wstring s, wstring sub, Sprite ic, std::function<void()> f) { PI p; p.t = t; p.text = s; p.sub = sub; p.icon = std::move(ic); p.fn = f; v.push_back(p); return &v.back(); }; auto go = [](const wchar_t* u) { return [u] { panel.close(); run(u); }; };
    auto chip = [](PI& p, bool on) { p.chip = on ? 2 : 1; if (on) p.icon.mask = false; };      // circulo azul com desenho branco quando ativo
    int n = sys.net; add(P_TILE, n ? sys.netName.empty() ? (n == 1 ? L"Wi-Fi" : TL(L"Rede")) : sys.netName : TL(L"Sem conex\u00E3o"), n == 1 ? (sys.quality >= 0 ? TL(L"Wi-Fi conectado, sinal ") + std::to_wstring(sys.quality) + L"%" : TL(L"Wi-Fi conectado")) : n == 2 ? TL(L"Cabo conectado") : TL(L"Ver redes dispon\u00EDveis"), glyph(n == 1 ? G_WIFI : n == 2 ? G_ETH : G_NONET, 19, S, sys.bars), go(n == 2 ? L"ms-settings:network-ethernet" : L"ms-availablenetworks:")); chip(v.back(), n > 0);
    BtState b = bt.get(); btWait = false; if (b.radio >= 0) {
        int on = 0; for (auto& d : b.devs) on += d.on; PI* p = add(P_TILE, L"Bluetooth", !b.radio ? TL(L"Desligado") : on > 1 ? std::to_wstring(on) + TL(L" aparelhos conectados") : on ? TL(L"1 aparelho conectado") : b.devs.empty() ? TL(L"Nenhum aparelho pareado") : TL(L"Nenhum aparelho conectado"), btGlyph(19, S), go(L"ms-settings:bluetooth")); chip(*p, b.radio > 0); p->on = b.radio > 0; p->flip = [r = b.radio] { bt.power(!r); };
        int off = 0, shown = 0; for (int pass = 0; b.radio && pass < 2; pass++) {      // primeiro so os conectados (e quem esta conectando); os outros ficam atras da setinha
            if (pass) { if (!off) break; PI* q = add(P_ROW, btMore ? TL(L"Ocultar os outros aparelhos") : (off > 1 ? std::to_wstring(off) + TL(L" aparelhos dispon\u00EDveis") : TL(L"1 aparelho dispon\u00EDvel")), L"", Sprite(), [] { btMore = !btMore; panel.refresh(); }); q->chip = btMore ? 4 : 3; if (!btMore) break; shown = 0; }
            for (auto& d0 : b.devs) { BtDev d = d0; bool ln = bt.linking(d.box), first = d.on || ln; if (!pass && !first) off++; if (first == !!pass) continue; if (++shown > 6) continue; btWait |= ln; p = add(P_DEV, d.name, ln ? d.on ? TL(L"Desconectando\u2026") : TL(L"Conectando\u2026") : d.on ? TL(L"Conectado") : d.audio ? TL(L"Clique para conectar") : TL(L"N\u00E3o conectado"), glyph((Glyph)d.kind, 17, S), d.audio ? std::function<void()>([d] { bt.link(d); btAt = 0; panel.refresh(); }) : go(L"ms-settings:bluetooth")); chip(*p, d.on); p->bat = d.bat; }
            if (pass && shown > 6) add(P_ROW, TL(L"Ver todos os aparelhos (") + std::to_wstring(b.devs.size()) + L")", L"", Sprite(), go(L"ms-settings:bluetooth"));
        }
    }
    if (sys.audio) { PI* p = add(P_SLIDER, L"", L"", glyph(G_VOL, 21, S, sys.vol, sys.mute), [] { mon_.tog = true; mon_.poke(); }); p->v = sys.mute ? 0 : sys.vol; p->set = [](float f) { sys.vol = f; sys.mute = false; mon_.setv = (int)std::lround(f * 1000); mon_.poke(); }; }
    MixState mx = cfg.outs > .5f || cfg.mix > .5f ? mixer.get() : MixState(); if (sys.audio && (cfg.outs > .5f || cfg.mix > .5f)) { const AudioOut* c = 0; for (auto& o : mx.outs) if (o.cur) c = &o; add(P_TILE, cfg.outs > .5f ? TL(L"Sa\u00EDda de som") : TL(L"Volume dos apps"), c ? c->maker.empty() ? c->name : c->name + L", " + c->maker : TL(L"Escolher e ajustar"), glyph((Glyph)(c ? c->kind : G_SPEAKER), 18, S), [] { page = 1; panel.turn(); }); chip(v.back(), true); }
    if (cfg.sun > .5f && bright.pct >= 0 && (testing ? testSun : bright.here(scr[BI].hm))) { PI* p = add(P_SLIDER, L"", L"", glyph(G_SUN, 21, S), {}); p->v = bright.pct / 100.f; p->set = [](float f) { bright.set((int)std::lround(f * 100)); }; }
    if (sys.bat) { SYSTEM_POWER_STATUS q{}; GetSystemPowerStatus(&q); wstring s = TL(L"Na bateria"); if (sys.chg) s = sys.pct >= 99 ? TL(L"Carregada, na tomada") : TL(L"Carregando"); else if (q.BatteryLifeTime != (DWORD)-1 && q.BatteryLifeTime >= 60) { int m = q.BatteryLifeTime / 60; s = TL(L"Cerca de ") + (m >= 60 ? std::to_wstring(m / 60) + L" h " + (m % 60 ? std::to_wstring(m % 60) + L" min" : L"") : std::to_wstring(m) + L" min"); }
        add(P_TILE, TL(L"Bateria em ") + std::to_wstring(sys.pct) + L"%", s, glyph(G_BAT, 21, S, sys.pct / 100.f, sys.chg), go(L"ms-settings:powersleep")); }
    add(P_SEP, L"", L"", Sprite(), {}); if (b.radio < 0) add(P_ROW, TL(L"Bluetooth e dispositivos"), L"", Sprite(), go(L"ms-settings:bluetooth")); add(P_ROW, TL(L"Painel completo do Windows"), L"", Sprite(), [] { panel.close(); keys({ VK_LWIN, 'A' }); }); return v;
}
static vector<PI> sound() {      // segunda pagina do painel rapido
    vector<PI> v; auto add = [&](PT t, wstring s, wstring sub, Sprite ic, std::function<void()> f) { PI p; p.t = t; p.text = s; p.sub = sub; p.icon = std::move(ic); p.fn = f; v.push_back(p); return &v.back(); }; add(P_BACK, TL(L"Som"), L"", Sprite(), [] { page = 0; panel.turn(); }); MixState q = mixer.get();
    if (sys.audio) { PI* p = add(P_SLIDER, L"", L"", glyph(G_VOL, 21, S, sys.vol, sys.mute), [] { mon_.tog = true; mon_.poke(); }); p->v = sys.mute ? 0 : sys.vol; p->set = [](float f) { sys.vol = f; sys.mute = false; mon_.setv = (int)std::lround(f * 1000); mon_.poke(); }; }
    if (cfg.outs > .5f) { add(P_HEAD, TL(L"Tocar em"), L"", Sprite(), {}); int k = 0; for (auto& o : q.outs) { if (k++ == 6) break; PI* p = add(P_DEV, o.name, o.maker.empty() ? o.cur ? TL(L"Em uso") : TL(L"Clique para usar") : o.maker, glyph((Glyph)o.kind, 17, S), [id = o.id, c = o.cur] { if (!c) { mixer.use(id); panel.refresh(); } }); p->chip = o.cur ? 2 : 1; if (o.cur) p->icon.mask = false; } if (q.outs.empty()) add(P_ROW, TL(L"Nenhuma sa\u00EDda encontrada"), L"", Sprite(), {}); }
    if (cfg.mix > .5f) { add(P_HEAD, TL(L"Volume de cada app"), L"", Sprite(), {}); int k = 0; for (auto& a : q.apps) { if (k++ == 6) break; PI* p = add(P_SLIDER, a.mute ? a.name + TL(L" (mudo)") : a.name, L"", a.icon.ok() ? a.icon : glyph(G_VOL, 20, S, 1, 0), [k = a.key, m = a.mute] { mixer.silence(k, !m); panel.refresh(); }); p->v = a.mute ? 0 : a.vol; p->on = a.mute; p->set = [k = a.key](float f) { mixer.volume(k, f); }; } if (q.apps.empty()) add(P_ROW, TL(L"Nenhum app usando o som"), L"", Sprite(), {}); }
    add(P_SEP, L"", L"", Sprite(), {}); add(P_ROW, TL(L"Configura\u00E7\u00F5es de som do Windows"), L"", Sprite(), [] { panel.close(); run(L"ms-settings:sound"); }); return v;
}
// ---------------- calendario ----------------
static struct Cal { int y = 0, m = 0, sel = 0; bool year = false; } cal;      // mes na tela, dia escolhido (dias desde 1970) e se mostra os 12 meses
static int dayNo(int y, int m, int d) { y -= m <= 2; int e = (y >= 0 ? y : y - 399) / 400, o = y - e * 400, q = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; return e * 146097 + o * 365 + o / 4 - o / 100 + q - 719468; }
static SYSTEMTIME dayOf(int z) { SYSTEMTIME t{}; t.wDayOfWeek = (WORD)(((z + 4) % 7 + 7) % 7); z += 719468; int e = (z >= 0 ? z : z - 146096) / 146097, d = z - e * 146097, y = (d - d / 1460 + d / 36524 - d / 146096) / 365, q = d - (365 * y + y / 4 - y / 100), p = (5 * q + 2) / 153; t.wDay = (WORD)(q - (153 * p + 2) / 5 + 1); t.wMonth = (WORD)(p + (p < 10 ? 3 : -9)); t.wYear = (WORD)(y + e * 400 + (t.wMonth <= 2)); return t; }
static int today() { SYSTEMTIME t; GetLocalTime(&t); return dayNo(t.wYear, t.wMonth, t.wDay); }
static int weekStart() { if (cfg.week > .5f) return cfg.week < 1.5f ? 0 : 1; wchar_t b[8] = L"6"; GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK, b, 8); return ((b[0] - L'0') + 1) % 7; }      // 0 = domingo
static wstring dayText(int z, const wchar_t* f) { SYSTEMTIME t = dayOf(z); wchar_t b[96] = L""; GetDateFormatEx(localeName(), 0, &t, f, b, 96, 0); return b; }
static wstring capital(wstring s) { if (!s.empty()) CharUpperBuffW(&s[0], 1); return s; }
static void calGo(int y, int m, int dir) { while (m < 1) { m += 12; y--; } while (m > 12) { m -= 12; y++; } if (y < 1700 || y > 2900 || (y == cal.y && m == cal.m && dir)) return; cal.y = y; cal.m = m; panel.flip(dir); }
static void calStep(int d) { if (cal.year) calGo(cal.y + d, cal.m, d); else calGo(cal.y, cal.m + d, d); }
static void calToday() { SYSTEMTIME t = dayOf(today()); int d = t.wYear * 12 + t.wMonth - cal.y * 12 - cal.m; cal.sel = today(); bool y = cal.year; cal.year = false; if (d || y) { cal.y = t.wYear; cal.m = t.wMonth; panel.flip(d > 0 ? 1 : d < 0 ? -1 : 0); } else panel.refresh(); }
static vector<PI> calendar() {
    vector<PI> v; auto add = [&](PT t, wstring s, wstring sub, std::function<void()> f) { PI p; p.t = t; p.text = s; p.sub = sub; p.fn = f; v.push_back(p); return &v.back(); }; int now_ = today(), d = cal.sel - now_; SYSTEMTIME nt = dayOf(now_); bool away = d || cal.year || cal.y != nt.wYear || cal.m != nt.wMonth;
    wstring rel = !d ? TL(L"hoje") : d == 1 ? TL(L"amanh\u00E3") : d == -1 ? TL(L"ontem") : d > 0 ? TL(L"daqui a {} dias", d) : TL(L"h\u00E1 {} dias", -d); const wchar_t* full = LANG == L_EN ? L"MMMM d, yyyy" : LANG == L_FR ? L"d MMMM yyyy" : L"d 'de' MMMM 'de' yyyy";
    float nw = std::ceil(TX.width(TL(L"Hoje"), 12.5f * S, true) / S) + 26; add(P_DATE, capital(dayText(cal.sel, full)), capital(dayText(cal.sel, L"dddd")) + L"  \u00B7  " + rel, {})->v = away ? nw : 0; if (away) add(P_NOW, TL(L"Hoje"), L"", calToday)->v = nw;
    int first = dayNo(cal.y, cal.m, 1); add(P_MONTH, cal.year ? std::to_wstring(cal.y) : capital(dayText(first, LANG == L_PT ? L"MMMM 'de' yyyy" : L"MMMM yyyy")), L"", [] { cal.year = !cal.year; panel.flip(0); }); for (int i = 0; i < 2; i++) add(P_ARROW, L"", L"", [i] { calStep(i ? 1 : -1); })->chip = i;
    if (cal.year) for (int m = 1; m <= 12; m++) { PI* p = add(P_MON, capital(dayText(dayNo(cal.y, m, 1), L"MMMM")), L"", [m] { cal.year = false; cal.m = m; panel.flip(0); }); p->v = 1; p->on = cal.y == nt.wYear && m == nt.wMonth; p->chip = m == cal.m; }
    else {
        int ws = weekStart(), z = first - ((dayOf(first).wDayOfWeek - ws) + 7) % 7; wstring names; for (int i = 0; i < 7; i++) { wstring q = dayText(z + i, L"ddd"); q.erase(std::remove(q.begin(), q.end(), L'.'), q.end()); names += q + (i < 6 ? L"\n" : L""); } add(P_DOW, names, L"", {});
        for (int i = 0; i < 42; i++) { SYSTEMTIME t = dayOf(z + i); bool in = t.wMonth == cal.m; PI* p = add(P_DAY, std::to_wstring(t.wDay), L"", [q = z + i, in, y = (int)t.wYear, m = (int)t.wMonth, back = i < 15] { cal.sel = q; if (in) panel.refresh(); else calGo(y, m, back ? -1 : 1); }); p->v = in ? 1 : .38f; p->on = z + i == now_; p->chip = z + i == cal.sel; }
    }
    add(P_SEP, L"", L"", {}); add(P_ROW, TL(L"Notifica\u00E7\u00F5es do Windows"), L"", [] { panel.close(); keys({ VK_LWIN, 'N' }); }); add(P_ROW, TL(L"Ajustar data e hora"), L"", [] { panel.close(); run(L"ms-settings:dateandtime"); }); return v;
}
static void openCal(float x) { cal.sel = today(); SYSTEMTIME t = dayOf(cal.sel); cal.y = t.wYear; cal.m = t.wMonth; cal.year = false; panel.show(CALEND, x, 318, calendar); }
static float trayWidth() { size_t c = tray.visible().size(); float w = c ? 14 + 42.f * std::min<size_t>(c, 5) + 2 : 200; return news.show(cfg.upd > .5f) ? std::max(w, 268.f) : w; }
// ---------------- icone recuperado do registro do Windows ----------------
// Ainda nao se sabe como avisar o programa do clique. Entao aparece um menu curto: reabrir so o ajudante dono do icone (ai ele se registra aqui, com clique e tudo, e fica memorizado) ou abrir o app principal.
static App* trayApp(const wstring& exe) {      // o app da mesma pasta: opera.exe para o ajudante dele
    wstring e = lower(exe); auto dir = [](const wstring& f) { size_t q = f.find_last_of(L'\\'); return q == wstring::npos ? wstring() : f.substr(0, q); }; wstring d = dir(e), up = dir(d); bool opera = Tray::fileOf(e) == L"browser_assistant.exe"; App* best = 0;
    for (auto& a : apps.list) { wstring f = lower(a->exe), g = dir(f); if (g.empty() || f == e) continue; bool same = g == d || g == up || (opera && Tray::fileOf(f) == L"opera.exe" && !f.compare(0, up.size() + 1, up + L"\\")); if (same && (!best || (best->wins.empty() && !a->wins.empty()))) best = a.get(); } return best;
}
static bool helperOnly(DWORD pid) {      // sem nenhuma janela na tela: fechar e abrir de novo nao faz ninguem perder nada
    struct Q { DWORD p; bool win; } q{ pid, false }; EnumWindows([](HWND h, LPARAM l) -> BOOL { auto& q = *(Q*)l; DWORD p = 0; GetWindowThreadProcessId(h, &p); RECT r; if (p == q.p && IsWindowVisible(h) && GetWindowRect(h, &r) && r.right - r.left > 40 && r.bottom - r.top > 40) q.win = true; return !q.win; }, (LPARAM)&q); return !q.win;
}
static void reopenHelper(HWND h) {
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid); if (!pid || !helperOnly(pid)) return; tray.front();
    std::thread([pid] {
        wstring exe = exeOf(pid), cmd; HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid); if (!p || exe.empty()) { if (p) CloseHandle(p); return; }
        typedef LONG(NTAPI * Ask)(HANDLE, int, void*, ULONG, ULONG*); Ask ask = (Ask)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess"); vector<BYTE> b(66000); ULONG n = 0; struct Str { USHORT len, max; wchar_t* s; }; if (ask && ask(p, 60, b.data(), (ULONG)b.size(), &n) >= 0) { Str* s = (Str*)b.data(); if (s->s && s->len) cmd.assign(s->s, s->len / 2); } if (cmd.empty()) cmd = L"\"" + exe + L"\"";
        vector<HANDLE> all{ p }; vector<DWORD> ids(4096); DWORD got = 0; if (EnumProcesses(ids.data(), (DWORD)(ids.size() * 4), &got)) for (DWORD i = 0; i < got / 4; i++) if (ids[i] != pid && ids[i] && lower(exeOf(ids[i])) == lower(exe)) if (HANDLE o = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, ids[i])) all.push_back(o);
        for (HANDLE o : all) TerminateProcess(o, 0); for (HANDLE o : all) { WaitForSingleObject(o, 2000); CloseHandle(o); } Sleep(300); tray.front(SWP_ASYNCWINDOWPOS);
        STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{}; wstring dir = exe.substr(0, exe.find_last_of(L'\\')); bool ok = CreateProcessW(exe.c_str(), &cmd[0], 0, 0, FALSE, 0, 0, dir.c_str(), &si, &pi); if (ok) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
        for (int i = 0; ok && i < 400; i++) { tray.front(SWP_ASYNCWINDOWPOS); Sleep(20); }      // 8 s: quem registra um icone procura a primeira barra da lista, e tem que ser a nossa
#ifdef MUS_LOG
        trayNote("reabriu " + plain(Tray::fileOf(exe)) + (ok ? " (certo, " : " (falhou, ") + std::to_string(all.size()) + " processos)");
#endif
    }).detach();
}
static void trayOwner(TrayIcon& t) {
    auto go = [](wstring f, wstring a) { panel.close(); AllowSetForegroundWindow(ASFW_ANY); std::thread([f, a] { CoInitializeEx(0, COINIT_APARTMENTTHREADED); ShellExecuteW(0, 0, f.c_str(), a.empty() ? 0 : a.c_str(), 0, SW_SHOWNORMAL); CoUninitialize(); }).detach(); };
    if (t.eject) { go(L"rundll32.exe", L"shell32.dll,Control_RunDLL hotplug.dll"); return; }
    HWND h = t.h; Sprite ic = t.s; wstring tip = t.tip.substr(0, t.tip.find_first_of(L"\r\n")); float x = panel.anchor; for (auto& i : B->stat.items) if (i.k == K_CHEV) x = B->stat.restX(i); panel.bottom = topY();
    panel.show(-8, x, 316, [h, ic, tip, go] {
        vector<PI> v; PI hd; hd.t = P_HEAD; hd.text = tip; v.push_back(hd); DWORD pid = 0; GetWindowThreadProcessId(h, &pid); wstring exe = exeOf(pid);
        if (pid && helperOnly(pid)) { PI p; p.t = P_TILE; p.text = TL(L"Ativar este \u00EDcone"); p.sub = TL(L"Reabre s\u00F3 este ajudante, uma \u00FAnica vez"); p.icon = ic; p.fn = [h] { panel.close(); reopenHelper(h); }; v.push_back(p); }
        App* a = trayApp(exe); PI o; o.t = P_ROW; o.text = TL(L"Abrir ") + (a ? a->name : stem(exe)); o.fn = [exe, go] { App* a = trayApp(exe); if (a && !a->wins.empty()) { Apps::show(a->wins[0]); panel.close(); } else if (a) { panel.close(); Apps::launch(*a); } else go(exe, L""); }; v.push_back(o); return v;
    });
}
static vector<PI> trayItems() {
    vector<PI> v; newsRow(v); auto all = tray.visible(); std::stable_partition(all.begin(), all.end(), [](TrayIcon* t) { return t->h == ctrl; }); for (TrayIcon* t : all) { PI p; p.t = P_CELL; p.icon = tray.px == px(20) || !t->s.ok() ? t->s : resample(t->s.px.data(), t->s.w, t->s.h, px(20)); p.text = t->tip.substr(0, t->tip.find_first_of(L"\r\n")); HWND h = t->h; UINT id = t->uid; GUID gd = t->guid; p.cell = [h, id, gd](bool r) { for (auto& i : tray.icons) if (i.h == h && i.uid == id && !memcmp(&i.guid, &gd, 16)) { Tray::click(i, r); break; } }; v.push_back(p); }
    if (all.empty()) { PI p; p.t = P_HEAD; p.text = TL(L"Nenhum \u00EDcone na bandeja"); v.push_back(p); } return v;
}
static void uiSync();      // a janela de ajustes, se aberta, mostra o estado novo
static std::function<vector<PI>()> windowList(std::shared_ptr<App> a, bool menu) {
    return [a, menu] {
        vector<PI> v; auto row = [&](wstring s, std::function<void()> f) { PI p; p.t = P_ROW; p.text = s; p.fn = f; v.push_back(p); }; PI hd; hd.t = P_HEAD; hd.text = a->name; v.push_back(hd);
        vector<HWND> w = here(*a); for (HWND h : w) row(winText(h), [h] { panel.open = true; Apps::show(h); panel.close(); });
        if (menu) {
            if (!w.empty()) { PI s; s.t = P_SEP; v.push_back(s); } row(w.empty() ? TL(L"Abrir") : TL(L"Nova janela"), [a] { panel.close(); Apps::launch(*a); });
            if (!w.empty()) row(w.size() > 1 ? TL(L"Fechar todas as janelas") : TL(L"Fechar janela"), [w] { for (HWND h : w) PostMessageW(h, WM_SYSCOMMAND, SC_CLOSE, 0); panel.close(); });
            if (!a->pinned || !a->lnk.empty()) { PI s; s.t = P_SEP; v.push_back(s); row(a->pinned ? TL(L"Desafixar da barra de tarefas") : TL(L"Fixar na barra de tarefas"), [a] { panel.close(); if (a->pinned) Apps::unfix(*a); else Apps::fix(*a); apps.refresh(); syncApps(); uiSync(); }); }
        }
        return v;
    };
}
void Island::click(int n, bool right, bool mid) {
    { auto a = !sysIsle && n >= 0 ? items[n].app : nullptr; if (a && !right && !mid && cfg.peek > .5f && here(*a).size() > 1 && !(GetKeyState(VK_SHIFT) & 0x8000)) { panel.close(); peek.now_(a, restX(items[n]), s.y + s.g.sy - over - 8 * S); return; } peek.hide(); peek.block = a; }      // varias janelas: o clique mostra as miniaturas na hora
    tip.hide(); float ax = n >= 0 ? s.x + itemX(items[n]) : s.x + L.x; panel.bottom = topY(); int key = n >= 0 ? items[n].id() : 1; bool qk = n >= 0 && !right && !mid && (items[n].k == K_NET || items[n].k == K_VOL || items[n].k == K_BAT); if (right) key = -key - 1; if (qk) key = QUICK; if (n >= 0 && !right && items[n].k == K_CLOCK) key = CALEND; if (panel.open) { bool same = panel.key == key && panel.mon == BI; if (same) { panel.dismiss(); return; } panel.close(); }
    if (n < 0) { if (right) panel.show(key, ax, 290, settings); return; } Item& i = items[n];
    if (i.k == K_APP) {
        auto a = i.app; if (right) { panel.show(key, ax, 260, windowList(a, true)); return; } vector<HWND> w = here(*a); if (w.empty() && !a->wins.empty() && !mid) { Apps::show(a->wins[0]); return; } if (mid || w.empty() || (GetKeyState(VK_SHIFT) & 0x8000)) { Apps::launch(*a); return; }      // aberto so em outra tela: vai ate la
        if (w.size() > 1) { panel.show(key, ax, 280, windowList(a, false)); return; } HWND h = w[0]; if (h == lastFg && !IsIconic(h)) PostMessageW(h, WM_SYSCOMMAND, SC_MINIMIZE, 0); else Apps::show(h); return;
    }
    if (right) { panel.show(key, ax, 290, settings); return; }
    switch (i.k) {
    case K_START: keys({ VK_LWIN }); break;
    case K_CHEV: { if (!testing) tray.chase(); panel.show(key, ax, trayWidth(), trayItems); } break;
    case K_VOL: if (mid) { mon_.tog = true; mon_.poke(); break; } [[fallthrough]];
    case K_NET: case K_BAT: page = 0; btMore = false; mixer.iconPx = px(22); panel.show(QUICK, ax, 318, [] { return page ? sound() : quick(); }); bt.show(true); if (cfg.outs > .5f || cfg.mix > .5f) mixer.show(true); brightAt = secs() + .3f; break;     // primeiro aparece, depois confere o brilho atual
    case K_SONG: if (mid) music.order(Music::TOGGLE); else { player.ask(ax); player.openAt = 0; } break;
    case K_CLOCK: if (cfg.cal > .5f) openCal(ax); else keys({ VK_LWIN, 'N' }); break;
    default: break;
    }
}

static bool nightNow(); static void setMons(int m);
static void setRt(bool); static void rtSync(); static wstring rtNote(); static void setLang(int i);
static wstring newsButton() { return news.act == upd::State::LOOK ? wstring(TL(L"Procurando\u2026")) : news.act >= upd::State::LOAD ? newsStep() : news.ver ? TL(L"Atualizar para a ") + upd::text(news.ver) : wstring(TL(L"Procurar agora")); }
static wstring newsNote() { return news.failed ? TL(L"N\u00E3o deu para atualizar. Tente de novo.") : news.said == 1 ? TL(L"Voc\u00EA j\u00E1 tem a vers\u00E3o mais nova.") : news.said == 2 ? TL(L"Sem resposta do GitHub agora.") : L""; }
static double bornAgo() { static double t0 = 0; if (!t0) { FILETIME c, e, k, u, n; GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u); GetSystemTimeAsFileTime(&n); t0 = secs() - (((ULONGLONG)n.dwHighDateTime << 32 | n.dwLowDateTime) - ((ULONGLONG)c.dwHighDateTime << 32 | c.dwLowDateTime)) / 1e7; } return secs() - t0; }      // ha quantos segundos o app abriu
#include "scene.h"
#include "ui.h"
static void sceneDone(int n, Scene* s) { ui.got(n, s); }
static void uiSync() { if (ui.h) { ui.build(); ui.redraw(); } }
static void newsSync(bool all) {      // mostra o estado novo onde ele aparece
    if (all) { bool on = news.show(cfg.upd > .5f), had = false; each([&] { for (auto& i : B->stat.items) had |= i.k == K_CHEV && i.in.t > .5f; }); if (on != had) syncStat(); if (panel.open && panel.key != QUICK && panel.key != CALEND) { if (panel.key == K_CHEV * 100000) panel.width = trayWidth(); panel.refresh(); } }
    if (ui.h && ui.tab == Ui::NT - 1) { ui.build(); ui.redraw(); }
}
static void newsTold(int what, int v) {      // recado do processo separado
    typedef upd::State N; bool on = cfg.upd > .5f, mineTip = tip.on && tip.who == &news; if (what == upd::NOANSWER || what == upd::LATEST) { if (news.act != N::LOOK) return; news.act = N::IDLE; news.next = secs() + 3600; }
    if (what == upd::NOANSWER) news.said = 2;
    if (what == upd::LATEST) { int had = news.ver; news.day = N::today(); news.ver = v > upd::mine() ? v : 0; news.said = news.ver ? 0 : 1; if (news.ver != had) news.failed = false; news.fresh |= news.ver && news.ver != had && on; news.save(iniPath().c_str()); }
    if (what == upd::PERCENT && news.act == N::LOAD) { news.pct = std::clamp(v, 0, 100); if (mineTip) newsSay(newsStep(), 20); }
    if (what == upd::READY && news.act == N::LOAD) { news.act = N::SWAP; slowAt = 0; if (mineTip) newsSay(newsStep(), 20); }
    if (what == upd::FAIL && news.act >= N::LOAD) { news.act = N::IDLE; news.failed = true; newsSay(TL(L"N\u00E3o deu para atualizar"), 8); }
    newsSync();
}
#ifdef UPD_TEST
static const bool newsTest = true;
#else
static const bool newsTest = false;
#endif
static double newsNoteAt = 0;      // logo depois de trocar de versao: conta que deu certo (ou que nao deu)
static void newsTick(double t) {      // de carona no relogio de 2,5 s, com o app em uso normal
    typedef upd::State N; if (news.lost()) newsTold(news.act == N::LOOK ? upd::NOANSWER : upd::FAIL, 0); if (mode == SLEEP) return; if (news.act == N::SWAP) { static double at = 0; if (!at) at = t + .5; if (t >= at) { if (news.proc && WaitForSingleObject(news.proc, 0) == WAIT_OBJECT_0) { at = 0; newsTold(upd::FAIL, 0); } else quitting = true; } return; }
    news.clean(t); if (newsNoteAt > 0 && t >= newsNoteAt && mode == NORMAL) { newsNoteAt = 0; newsSay(news.failed ? wstring(TL(L"N\u00E3o deu para atualizar")) : TL(L"Atualizado para a vers\u00E3o ") + upd::text(upd::mine()), 8); }
    if (news.fresh && mode == NORMAL && !panel.open) { news.fresh = false; newsSay(newsTitle() + L"  \u00B7  " + TL(L"clique para atualizar"), 12); }
    if (cfg.upd > .5f && news.act == N::IDLE && t >= news.next && news.day != N::today() && mode == NORMAL && !(testing && !newsTest)) newsLook(false);
}
// ---------------- vidro em tempo real ----------------
static void rtSync() {      // a opcao so vale com o app em uso normal: jogo, bateria (se pedido) e modo leve desligam sozinhos
    for (int i = 0; i < MAXB; i++) eyes[i].gap = 1 / std::max(std::min(cfg.rtFps, (float)scr[i].hz), 24.f); bool go = live && cfg.rt > .5f && cfg.shots < .5f && mode == NORMAL && !(cfg.rtBat > .5f && sys.bat && !sys.chg); if (go != rtGo) { rtGo = go; for (int i = 0; i < MAXB; i++) if (scr[i].on) eyes[i].poke(); }
}
static void setRt(bool on) {
    if (on == (cfg.rt > .5f)) return; cfg.rt = on; if (!on) { cfg.lite = cfg.rtBack; cfg.rtBack = 0; } else { cfg.rtBack = cfg.lite; cfg.lite = 0;      // ao desligar, volta para o modo leve se era ele que estava em uso
        if (cfg.shots > .5f) { cfg.shots = 0; applyShots(); } } slowAt = 0; rtSync(); saveCfg(); if (ui.h) { ui.build(); ui.redraw(); }
}
static void setLang(int i) { cfg.lang = (float)i; setLanguage(i); saveCfg(); syncStat(); syncApps(); ownIcon(true); if (ui.h) { ui.build(); ui.redraw(); } }
static void setLite(bool on) { cfg.lite = on; if (on) cfg.rt = 0; slowAt = 0; rtSync(); saveCfg(); if (ui.h) { ui.build(); ui.redraw(); } }
static void meter(double t) {      // quantos quadros a barra realmente desenhou enquanto o fundo mudava
    static double t0 = 0, tl = -9; static int n = 0; if (t - tl > .15f) { t0 = t; n = 0; } else n++; tl = t; if (t - t0 > .5f) { fpsSeen = n / (t - t0); t0 = t; n = 0; if (ui.h && ui.tab == Ui::NT - 1) ui.redraw(); }
}
static wstring rtNote() {
    if (!live) return TL(L"Este computador n\u00E3o deixa o app ver o fundo em tempo real."); if (cfg.lite > .5f) return TL(L"Com o Modo leve, o vidro fica parado e gasta o m\u00EDnimo."); if (cfg.rt < .5f) return TL(L"Desligado, a barra acompanha o fundo a uns 30 quadros por segundo e gasta quase nada."); if (cfg.rtBat > .5f && sys.bat && !sys.chg) return TL(L"Na bateria agora: o tempo real volta quando ligar na tomada.");
    if (fpsSeen < 1) return TL(L"Arraste uma janela por tr\u00E1s da barra para medir."); return TL(L"\u00DAltima medi\u00E7\u00E3o: ") + std::to_wstring((int)std::lround(fpsSeen)) + TL(L" quadros por segundo") + (eyes[0].viaGpu ? L"." : TL(L" (captura comum)."));
}
static void moveFrame() {      // arrastar a propria janela do app prende o laco principal; o desenho segue por aqui
    static double l = 0; double t = secs(); float dt = std::min(t - l, .05); l = t; bool fed = false; each([&] { B->dock.frame(t, dt); B->stat.frame(t, dt); fed |= B->dock.s.fed || B->stat.s.fed; B->dock.s.fed = B->stat.s.fed = false; }, true); if (fed) meter(t);
}
// ---------------- estilo automatico ----------------
static bool nightNow() {
    if (cfg.autoBy > .5f) { DWORD lt = 1, n = 4; RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, 0, &lt, &n); return !lt; }
    SYSTEMTIME t; GetLocalTime(&t); float h = t.wHour + t.wMinute / 60.f; return cfg.dayAt < cfg.nightAt ? h < cfg.dayAt || h >= cfg.nightAt : h >= cfg.nightAt && h < cfg.dayAt;
}
static int autoId() { return (int)(cfg.autoLast > .5f ? cfg.nightP : cfg.dayP); }
static bool autoStyle(int id, Cfg& n) { n = cfg; if (id < 8) { n = presetCfg(cfg, id); return true; } return readCfg(Ui::ini(), Ui::sec(id).c_str(), n, LOOK); }
static void keepOwn() {       // o ajuste da pessoa mora em [meu]; as mudancas feitas enquanto ele esta em uso vao para la
    if (cfg.aut < .5f || cfg.aut > 1.5f || autoId() != Ui::OWN) return; writeCfg(Ui::ini(), Ui::sec(Ui::OWN).c_str(), cfg, LOOK); ui.thumbs.erase(Ui::OWN); ui.thumbs.erase(Ui::OWN + 1000);
}
static void autoTick(bool force) {      // so troca na virada; o que a pessoa ajustar no meio fica ate a proxima
    if (cfg.aut < .5f || cfg.aut > 1.5f) return; int p = nightNow(); if (!force && p == (int)cfg.autoLast) return; cfg.autoLast = (float)p; Cfg n; if (!autoStyle(autoId(), n) && !autoStyle(Ui::OWN, n)) { saveCfg(); return; }
    if (same(cfg, n, LOOK)) saveCfg(); else ui.swap(n, false); if (ui.h) { ui.build(); ui.redraw(); }
}
static void setAuto(int m) {
    int was = (int)std::lround(cfg.aut); if (m == was) return; if (was == 1) { Cfg n; if (autoStyle(autoId(), n) && same(cfg, n, LOOK) && autoStyle(Ui::OWN, n)) { cfg.aut = 0; ui.swap(n, false); } }      // ao sair, volta o estilo da pessoa
    if (m == 1) { writeCfg(Ui::ini(), Ui::sec(Ui::OWN).c_str(), cfg, LOOK); ui.thumbs.erase(Ui::OWN); ui.thumbs.erase(Ui::OWN + 1000); cfg.aut = 1; autoTick(true); } cfg.aut = (float)m; if (m == 2) wallCheck(true); apply(false); commit(); if (ui.h) { ui.build(); ui.redraw(); }
}
static void openSound() { float x = B->stat.center - 159 * S; for (auto& i : B->stat.items) if (i.k == K_VOL) x = B->stat.restX(i); panel.bottom = topY(); page = 1; mixer.iconPx = px(22); mixer.show(true); auto f = [x, b = BI] { if (!scr[b].on || scr[b].asleep) return; Use u(b); panel.show(QUICK, x, 318, [] { return page ? sound() : quick(); }); mixer.show(true); }; if (panel.vis) { panel.pend = f; panel.close(); } else f(); }
// ---------------- janelas ----------------
void Peek::click(int mx, int my, bool mid) {
    bool x; int i = at(mx, my, x); if (i < 0) return; if (i == n) { auto a = app; float ax = X.x; hide(); panel.bottom = topY(); panel.show(-40, ax, 280, windowList(a, false)); return; }
    HWND h = wins[i]; if (x || mid) { PostMessageW(h, WM_SYSCOMMAND, SC_CLOSE, 0); refreshAt = now() + 250; return; } Apps::show(h); block = app; auto b = block; hide(); block = b;
}
static bool relayout = true, wallDirty = true; static double layoutAt = 0;
static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Surface* s = (Surface*)GetWindowLongPtrW(h, GWLP_USERDATA); Island* is = 0; bool pn = s == &panel.s, pk = s == &peek.s, tp = s == &tip.s, mu = s == &player.s; int k = tp ? tip.mon : pn ? panel.mon : pk ? peek.mon : 0; if (s) for (int i = 0; i < MAXB; i++) for (Island* q : { &bars[i].dock, &bars[i].stat }) if (s == &q->s) { is = q; k = i; } Use u(k); int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
    switch (m) {
    case WM_MOUSEACTIVATE: if (is || pk || tp || mu) return MA_NOACTIVATE; break;
    case WM_SETCURSOR: SetCursor(LoadCursor(0, tp || (mu && player.hot >= 0) ? IDC_HAND : IDC_ARROW)); return 1;
    case WM_MOUSEMOVE: { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); if (tp && tip.until > 0) tip.until = std::max(tip.until, secs() + 4); if (is) is->move(x, y); if (pn && panel.open) panel.move(x, y); if (pk && peek.vis) peek.move(x, y); if (mu && player.vis) player.move(x, y); } return 0;
    case WM_MOUSELEAVE: if (is) is->leave(); if (pn && panel.drag < 0) panel.leave(); if (pk && peek.vis) peek.leave(); if (mu && player.vis) player.leave(); return 0;
    case WM_LBUTTONDOWN: case WM_MBUTTONDOWN: case WM_RBUTTONDOWN: case WM_LBUTTONDBLCLK: if (is) { is->move(x, y); is->down = is->hot; is->downX = is->MX; is->aim(); } if (pn && panel.open && m != WM_MBUTTONDOWN && m != WM_RBUTTONDOWN) panel.down(x, y, false); return 0;
    case WM_LBUTTONUP: case WM_MBUTTONUP: case WM_RBUTTONUP: if (is && is->grab) { if (m == WM_LBUTTONUP) is->drop(true); return 0; } if (mu && player.vis && m != WM_RBUTTONUP) { player.click(x, y, m == WM_MBUTTONUP); return 0; } if (tp && tip.until > 0 && m == WM_LBUTTONUP) { if (news.ver) newsClick(); else newsPage(); return 0; } if (pk && peek.vis && m != WM_RBUTTONUP) peek.click(x, y, m == WM_MBUTTONUP); if (is) { int d = is->down, n = is->hot; is->down = -1; is->aim(); if (d == n) is->click(n, m == WM_RBUTTONUP, m == WM_MBUTTONUP); } if (pn) { if (m == WM_RBUTTONUP) { int i = panel.at(x, y); if (i >= 0 && panel.it[i].t == P_CELL) panel.down(x, y, true); } panel.up(); } return 0;
    case WM_CAPTURECHANGED: if (is && is->grab) is->drop(true); if (pn && panel.drag >= 0) { panel.drag = -1; panel.refresh(); } return 0;
    case WM_MOUSEWHEEL: if (pn && panel.open && panel.nav) { static int acc = 0; acc += GET_WHEEL_DELTA_WPARAM(w); if (std::abs(acc) >= 120) { panel.nav(acc > 0 ? -1 : 1); acc = 0; } return 0; } if (is == &B->stat) { POINT p{ x, y }; ScreenToClient(h, &p); B->stat.MX = B->stat.s.x + p.x; int i = B->stat.at(); if (i >= 0 && B->stat.items[i].k == K_VOL) { mon_.dv += GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1 : -1; mon_.poke(); tip.now_(); } } return 0;
    case WM_ACTIVATE: if (pn && LOWORD(w) == WA_INACTIVE) { if (!panel.keep) panel.close(); } else if (pn) SetFocus(h); return 0;
    case WM_KEYDOWN: if (pn && w == VK_ESCAPE) panel.dismiss(); if (pn && panel.open && panel.nav) { if (w == VK_LEFT || w == VK_PRIOR) panel.nav(-1); if (w == VK_RIGHT || w == VK_NEXT) panel.nav(1); if (w == VK_HOME) calToday(); } return 0;
    case WM_APP + 9: slowAt = 0; return 0;      // aviso da area reservada nos outros monitores
    case WM_DPICHANGED: if (!s) { relayout = true; layoutAt = secs() + .4f; } return 0;
    case WM_CLOSE: return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static UINT msgHook, msgBar, msgShow;
static void setTexts(bool again);
static LRESULT CALLBACK ctrlProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (msgHook && m == msgHook) { int c = (int)w & 0x7FFF; if (c == 6 && (w & 0x8000)) { for (auto& a : apps.list) if (std::find(a->wins.begin(), a->wins.end(), (HWND)l) != a->wins.end() && (HWND)l != lastFg) a->flash = true; } if (c == 1 && !testing) { tray.front(); frontAt = now() + 250; if (!chaseAt) chaseAt = now() + 6000; } if (!refreshAt) refreshAt = now() + (c == 6 ? 500 : 30); return 0; }     // titulo mudando sem parar: no maximo 2 por segundo
    if (msgBar && m == msgBar) { hideReal(); ownIcon(true); return 0; }
    if (msgShow && m == msgShow) { openUi(); return 0; }
    switch (m) {
    case WM_APP + 14: player.sync(); return 0;
    case WM_APP + 16: sceneDone((int)w, (Scene*)l); return 0;
    case upd::MSG: newsTold((int)w, (int)l); return 0;
    case WM_APP + 3: { std::unique_ptr<wstring> f((wstring*)l); ui.fileDone(w != 0, *f); } return 0;
    case WM_APP + 4: if (l == WM_LBUTTONUP || l == WM_RBUTTONUP) PostMessageW(h, WM_APP + 5, 0, 0); return 0;
    case WM_APP + 5: if (mode != SLEEP) trayMenu(); return 0;
    case WM_APP + 1: if (panel.drag < 0) { sys = mon_.get(); syncStat(); rtSync(); if (panel.key == QUICK) panel.refresh(); } return 0;
    case WM_APP + 7: { std::unique_ptr<IconDone> d((IconDone*)l); d->a->src = std::move(d->src); d->a->cut.clear(); if (!d->name.empty()) d->a->name = d->name; syncApps(); } return 0;
    case WM_APP + 12: posted = false; if (inMove && mode != SLEEP) moveFrame(); return 0;
    case WM_APP + 11: wtint.c = (COLORREF)w; wtint.ok = true; WritePrivateProfileStringW(L"papel", L"cor", std::to_wstring((int)w).c_str(), iniPath().c_str()); if (cfg.aut > 1.5f) { apply(false); if (ui.h) ui.redraw(); } return 0;
    case WM_APP + 8: case WM_APP + 6: case WM_APP + 10: if (panel.key == QUICK) panel.refresh(); return 0;
    case WM_DISPLAYCHANGE: case WM_DPICHANGED: relayout = true; layoutAt = secs() + .4f; slowAt = 0; return 0;     // espera assentar: jogos trocam a resolucao ao abrir
    case WM_POWERBROADCAST: if (w == PBT_APMRESUMEAUTOMATIC) mon_.netCh = true; mon_.poke(); return TRUE;
    case WM_APP + 9: if (w == ABN_FULLSCREENAPP) slowAt = 0; return 0;
    case WM_SETTINGCHANGE: if (w == SPI_SETDESKWALLPAPER) { wallDirty = true; wallCheck(false); } if (l && !wcscmp((LPCWSTR)l, L"ImmersiveColorSet")) slowAt = 0; if (w == SPI_SETFONTSMOOTHING || w == SPI_SETFONTSMOOTHINGTYPE || w == SPI_SETFONTSMOOTHINGCONTRAST) { setTexts(true); syncStat(); } if (l && !wcscmp((LPCWSTR)l, L"intl")) syncStat(); return 0;
    case WM_ENDSESSION: if (w) { saveCfg(); restoreBar(); } return 0; case WM_CLOSE: quitting = true; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static bool covers(HWND f, HMONITOR m) {     // janela sem moldura ocupando o monitor inteiro
    if (!f || !IsWindowVisible(f) || IsIconic(f)) return false; RECT r; GetWindowRect(f, &r); MONITORINFO i{ sizeof i }; if (!GetMonitorInfoW(m, &i)) return false;
    if (IsZoomed(f) && (GetWindowLongW(f, GWL_STYLE) & WS_CAPTION) == WS_CAPTION) return false; int cl = 0; DwmGetWindowAttribute(f, 14, &cl, sizeof cl); if (cl) return false;
    return r.left <= i.rcMonitor.left && r.top <= i.rcMonitor.top && r.right >= i.rcMonitor.right && r.bottom >= i.rcMonitor.bottom;
}
static bool isGame(HWND f) {      // jogos que o proprio Windows reconheceu (Game Bar) ou instalados por lojas de jogos
    static std::map<wstring, bool> known; static vector<wstring> list; static ULONGLONG at = 0; DWORD pid = 0; GetWindowThreadProcessId(f, &pid); wstring e = exeOf(pid); if (e.empty()) return false; e = lower(e);
    if (!at || now() - at > 300000) {
        at = now(); known.clear(); list.clear(); HKEY k; if (!RegOpenKeyExW(HKEY_CURRENT_USER, L"System\\GameConfigStore\\Children", 0, KEY_READ, &k)) { wchar_t n[128]; for (DWORD i = 0; !RegEnumKeyW(k, i, n, 128); i++) { wchar_t v[1024]; DWORD z = sizeof v; if (!RegGetValueW(k, n, L"MatchedExeFullPath", RRF_RT_REG_SZ, 0, v, &z)) list.push_back(lower(v)); } RegCloseKey(k); }
    }
    auto it = known.find(e); if (it != known.end()) return it->second; bool g = std::find(list.begin(), list.end(), e) != list.end(); for (auto p : { L"\\steamapps\\common\\", L"\\epic games\\", L"\\riot games\\", L"\\xboxgames\\", L"\\gog galaxy\\games\\" }) if (e.find(p) != wstring::npos && e.find(L"launcher") == wstring::npos && e.find(L"riot client") == wstring::npos) g = true;
    return known[e] = g;
}
static bool want[MAXB];      // telas que devem dormir: tem algo em tela cheia nelas
static Mode detect() {
    HWND f = GetForegroundWindow(); DWORD p = 0; if (f) GetWindowThreadProcessId(f, &p); bool own = p == GetCurrentProcessId(), tool = own && f != uiWnd; wstring c = f ? winClass(f) : L""; bool shell = !f;
    for (auto n : { L"Progman", L"WorkerW", L"XamlExplorerHostIslandWindow", L"MultitaskingViewFrame", L"ForegroundStaging", L"Windows.UI.Core.CoreWindow", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"#32769" }) if (c == n) shell = true;
    POINT q{}; GetCursorPos(&q); HMONITOR at = shell ? MonitorFromPoint(q, MONITOR_DEFAULTTONEAREST) : MonitorFromWindow(f, MONITOR_DEFAULTTONEAREST); bool any = false, all = true;
    for (int i = 0; i < MAXB; i++) {
        Scr& z = scr[i]; want[i] = false; if (!z.on) continue; if (z.game && !IsWindow(z.game)) z.game = 0;
        if (tool) want[i] = z.asleep;      // painel do proprio app: nada muda
        else if (!own && !shell && covers(f, z.hm)) { z.game = f; want[i] = true; }
        else want[i] = z.game && z.game != f && at != z.hm && covers(z.game, z.hm);      // foco em outro monitor (Discord, navegador) com o jogo ainda nesta tela: continua dormindo
        any |= want[i]; all &= want[i];
    }
    if (all) return SLEEP; if (tool) return mode == SLEEP ? LIGHT : mode.load(); if (any || cfg.lite > .5f) return LIGHT; if (shell || own) return NORMAL; return covers(f, at) || isGame(f) ? LIGHT : NORMAL;
}
// ---------------- telas ----------------
static float scaleOf(HMONITOR m) {
    static auto f = (HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*))(void*)GetProcAddress(LoadLibraryExW(L"shcore.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), "GetDpiForMonitor"); UINT x = 0, y = 0; if (!f || FAILED(f(m, 0, &x, &y)) || !x) x = GetDpiForWindow(ctrl); float s = std::max(x, 96u) / 96.f;
    if (const wchar_t* e = _wgetenv(L"ILHAS_ESCALA")) { s = (float)_wtof(e); const wchar_t* c = wcschr(e, L';'); if (c && m != MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY)) s = (float)_wtof(c + 1); } return s;
}
static void setTexts(bool again) {      // telas com a mesma nitidez dividem o mesmo motor de texto
    for (int i = 0; i < MAXB; i++) { Scr& q = scr[i]; if (!q.on) continue; auto kind = [](const Scr& a) { return (a.S < 1.45f) * 2 + a.tall; }; TextEngine* t = &texts[i]; for (int j = 0; j < i; j++) if (scr[j].on && kind(scr[j]) == kind(q)) { t = scr[j].tx; break; } bool nw = t == &texts[i] && (again || q.tx != t || !t->f || t->snap != (q.S < 1.45f) || t->tall != q.tall); q.tx = t; if (nw) t->setup(q.S, q.hm, q.tall); }
    Use::set(BI);
}
static void closeBar(int i) {
    Scr& q = scr[i]; if (!q.on) return; if (panel.mon == i) { panel.kill(); panel.mon = 0; } if (tip.mon == i) { tip.kill(); tip.mon = 0; } if (peek.mon == i) { peek.kill(); peek.mon = 0; } if (!i) player.kill();
    for (Island* d : { &bars[i].dock, &bars[i].stat }) { d->s.release(); if (d->s.h) DestroyWindow(d->s.h); } eyes[i].bar.stop(); if (q.reg) { APPBARDATA b{}; b.cbSize = sizeof b; b.hWnd = q.aux; SHAppBarMessage(ABM_REMOVE, &b); } if (i && q.aux) DestroyWindow(q.aux); bars[i] = Bar(); walls[i] = Wall(); q = Scr(); eyes[i].poke();
}
static bool openBar(int i, HMONITOR m, const MONITORINFOEXW& mi) {      // true se a tela mudou de lugar, de tamanho ou de escala
    Scr& q = scr[i]; DEVMODEW dm{}; dm.dmSize = sizeof dm; int hz = EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1 ? std::clamp((int)dm.dmDisplayFrequency, 30, 500) : 60; float s = scaleOf(m); q.hz = hz; q.hm = m; eyes[i].hm = m; eyes[i].hz = hz; RECT r = mi.rcMonitor;
    if (q.on && q.asleep) { q.late = true; return false; } if (q.on && q.S == s && EqualRect(&r, &q.mon)) return false;      // o jogo trocou a resolucao e ja voltou: nada a refazer
    bool nw = !q.on; q.on = true; q.S = s; q.mon = r; q.tall = r.bottom - r.top > r.right - r.left; eyes[i].moved = true; walls[i].stale = true; if (nw) q.aux = i ? CreateWindowExW(WS_EX_TOOLWINDOW, L"IlhasVidro", L"", WS_POPUP, r.left, r.top, 1, 1, 0, 0, HI, 0) : ctrl; SetWindowPos(q.aux, 0, r.left, r.top, 1, 1, SWP_NOACTIVATE | SWP_NOZORDER); setTexts(false); Use u(i);
    Bar& b = bars[i]; if (nw) { b.dock.s.feed = b.stat.s.feed = &eyes[i].bar; b.dock.off = i && cfg.mons > 2.5f; b.stat.off = i && cfg.mons > 1.5f && cfg.mons < 2.5f; b.stat.sysIsle = true; b.stat.s.seg = 1; if (!b.dock.off) b.dock.s.create(WS_EX_NOACTIVATE); if (!b.stat.off) b.stat.s.create(WS_EX_NOACTIVATE); }
    if (testing) loadWall(); if (panel.mon == i) panel.close(); if (peek.mon == i) peek.kill(); if (!i) player.kill(); b.dock.grab = nullptr; b.dock.items.clear(); b.stat.items.clear(); b.dock.width.set(0); b.stat.width.set(0); b.dock.s.g.W = b.stat.s.g.W = 0; q.last.clear(); return true;
}
static bool doLayout() {
    struct Found { HMONITOR m; MONITORINFOEXW i; }; vector<Found> v; EnumDisplayMonitors(0, 0, [](HMONITOR m, HDC, RECT*, LPARAM l) -> BOOL { Found f; f.m = m; f.i.cbSize = sizeof f.i; if (GetMonitorInfoW(m, (MONITORINFO*)&f.i)) ((vector<Found>*)l)->push_back(f); return TRUE; }, (LPARAM)&v); if (v.empty()) return false;
    std::sort(v.begin(), v.end(), [](const Found& a, const Found& b) { auto k = [](const Found& f) { return std::make_tuple(!(f.i.dwFlags & MONITORINFOF_PRIMARY), f.i.rcMonitor.left, f.i.rcMonitor.top); }; return k(a) < k(b); }); found = (int)v.size(); int n = cfg.mons > .5f ? std::min(found, (int)MAXB) : 1; bool ch = false; float o = maxScale();
    for (int i = MAXB - 1; i >= n; i--) if (scr[i].on) { closeBar(i); ch = true; } for (int i = 0; i < n; i++) ch |= openBar(i, v[i].m, v[i].i); Use::set(0); hertz = 0; for (auto& q : scr) if (q.on) hertz = std::max(hertz, q.hz); rtSync(); if (!ch) return false;
    apps.iconPx = iconMax(); apps.zoom = cfg.zoom; if (o != maxScale() || !tray.px) { tray.px = (int)std::lround(20 * maxScale()); for (auto& i : tray.icons) if (i.s.ok()) i.s = resample(i.s.px.data(), i.s.w, i.s.h, tray.px); } if (!apps.list.empty() && apps.need() > apps.srcPx) apps.sharpen(); apps.recut();
    reserve(); syncStat(); syncApps(); if (ui.h) { ui.build(); ui.redraw(); } return true;
}
static void setMons(int m) {      // muda na hora: fecha as ilhas dos outros monitores e abre de novo do jeito escolhido
    if (m == (int)cfg.mons) return; cfg.mons = (float)m; for (int i = 1; i < MAXB; i++) closeBar(i); doLayout(); syncApps(); hideReal(); slowAt = 0; saveCfg();
}
static bool* calmReset = 0;
static void sleepBar(int i, bool on) {      // jogo em tela cheia neste monitor: as ilhas dele somem e devolvem a memoria; as dos outros continuam
    Scr& q = scr[i]; if (!q.on || q.asleep == on) return; Use u(i); q.asleep = on; if (!on) { if (q.late) { q.late = false; relayout = true; layoutAt = secs() + .1f; } B->dock.dirty = B->stat.dirty = true; if (!relayout) { syncStatHere(); syncAppsHere(); } return; }
    q.shown = false; if (panel.mon == i) panel.kill(); if (tip.mon == i) tip.kill(); if (peek.mon == i) peek.kill(); if (!i) player.kill(); if (B->dock.grab) B->dock.drop(true); for (Island* d : { &B->dock, &B->stat }) { d->inside = false; d->hot = d->down = -1; d->aim(); if (d->s.h) ShowWindow(d->s.h, SW_HIDE); d->s.release(); } eyes[i].bar.stop();
}
static void setMode(Mode m) {
    for (int i = 0; i < MAXB; i++) if (want[i]) sleepBar(i, true);
    if (m != mode) {
        Mode o = mode; mode = m; if (m == SLEEP) { bt.show(false); mixer.show(false); mon_.pause(true); efficiency(true); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
        else if (o == SLEEP) { efficiency(false); if (calmReset) *calmReset = false; mon_.pause(false); if (!relayout) apps.refresh(); }
    } else { bool same = true; for (int i = 0; i < MAXB; i++) same &= !scr[i].on || scr[i].asleep == want[i]; if (same) return; }
    for (int i = 0; i < MAXB; i++) if (!want[i]) sleepBar(i, false); boost();
}
static int watchdog(DWORD pid) {   // processo vigia: se o app for encerrado a forca, devolve a barra do Windows
    HANDLE go = OpenEventW(SYNCHRONIZE, FALSE, upd::goName(pid).c_str()), p = OpenProcess(SYNCHRONIZE, FALSE, pid); if (p) { WaitForSingleObject(p, INFINITE); CloseHandle(p); } const bool swap = go && WaitForSingleObject(go, 0) == WAIT_OBJECT_0;
    for (int i = 0, ok = 0; i < 24 && ok < 6; i++) { if (FindWindowW(L"IlhasControle", 0)) return 0; HWND r = Tray::real(); bool up = r && IsWindowVisible(r); for (HWND h : windowsSide()) up &= (bool)IsWindowVisible(h); if (up) ok++; else { ok = 0; restoreBar(); } Sleep(250); }     // confirma que ela voltou e ficou; para se outro Ilhas ja abriu
    if (swap) upd::rescue(pid); return 0;
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR cmd, int) {
    HI = hi; if (!wcsncmp(cmd, L"--vigia ", 8)) return watchdog(_wtoi(cmd + 8));
    if (!wcsncmp(cmd, L"--procurar ", 11)) return upd::look((HWND)(ULONG_PTR)_wcstoui64(cmd + 11, 0, 10));
    if (!wcsncmp(cmd, L"--atualizar ", 12)) { wchar_t* e; HWND h = (HWND)(ULONG_PTR)_wcstoui64(cmd + 12, &e, 10); DWORD p = wcstoul(e, &e, 10); return upd::apply(h, p, wcstol(e, 0, 10)); }
    const wchar_t* te = _wgetenv(L"ILHAS_TESTE"); testing = te && *te; msgShow = RegisterWindowMessageW(L"IlhasMostrarAjustes");
    const bool swapped = wcsstr(cmd, L"--atualizado") != 0, undone = wcsstr(cmd, L"--falhou") != 0; bool quiet = wcsstr(cmd, L"--inicio") != 0 || swapped || undone; HANDLE mx = CreateMutexW(0, TRUE, L"Local\\IlhasUnica");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {      // ja aberto: mostra a janela dele; se for outro arquivo (outra versao), assume o lugar
        HWND o = FindWindowW(L"IlhasControle", 0); DWORD pid = 0; if (o) GetWindowThreadProcessId(o, &pid);
        if (o && lower(exeOf(pid)) == lower(myPath())) { if (!quiet) { AllowSetForegroundWindow(pid); PostMessageW(o, msgShow, 0, 0); } return 0; }
        if (o) PostMessageW(o, WM_CLOSE, 0, 0); DWORD q = WaitForSingleObject(mx, 8000); if (q != WAIT_OBJECT_0 && q != WAIT_ABANDONED) return 0;
    }
    CoInitializeEx(0, COINIT_APARTMENTTHREADED); SetCurrentProcessExplicitAppUserModelID(MYID); Gdiplus::GdiplusStartupInput gi; Gdiplus::GdiplusStartup(&gdip, &gi, 0); loadCfg(); loadOrder(); news.load(iniPath().c_str()); news.failed = undone && news.ver; news.next = secs() + (newsTest ? 4 : 60); news.sweepAt = secs() + 15; if (swapped || news.failed) newsNoteAt = secs() + 1.5; if (!testing) { fixAutostart(); startMenu(); }
    WNDCLASSW a{}; a.lpfnWndProc = ctrlProc; a.hInstance = hi; a.lpszClassName = L"IlhasControle"; RegisterClassW(&a); a.lpfnWndProc = wndProc; a.lpszClassName = L"IlhasVidro"; RegisterClassW(&a);
    ctrl = CreateWindowExW(WS_EX_TOOLWINDOW, L"IlhasControle", APP, WS_POPUP, 0, 0, 1, 1, 0, 0, hi, 0); apps.mine = ctrl;
    { MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &mi); MON = scr[0].mon = mi.rcMonitor; } live = testing ? _wtoi(te) >= 2 : captureTest(); tip.s.feed = &eyes[0].note; panel.s.feed = &eyes[0].pane; peek.s.feed = &eyes[0].view; a.lpfnWndProc = thumbProc; a.lpszClassName = L"IlhasPrevia"; RegisterClassW(&a);
    tip.s.create(WS_EX_NOACTIVATE | WS_EX_TRANSPARENT); panel.s.create(0); peek.s.create(WS_EX_NOACTIVATE); player.s.feed = &eyes[0].song; player.s.create(WS_EX_NOACTIVATE); panel.A.k = 210; panel.A.c = 25;
    news.go = CreateEventW(0, TRUE, FALSE, upd::goName(GetCurrentProcessId()).c_str());
    if (!testing) { wchar_t e[MAX_PATH]; GetModuleFileNameW(0, e, MAX_PATH); wstring c = L"\"" + wstring(e) + L"\" --vigia " + std::to_wstring(GetCurrentProcessId()); STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{}; if (CreateProcessW(0, &c[0], 0, 0, FALSE, 0, 0, 0, &si, &pi)) { CloseHandle(pi.hProcess); CloseHandle(pi.hThread); } }
    lastFg = GetForegroundWindow(); doLayout(); relayout = false; apps.srcPx = apps.need(); apps.setPins(); wallDirty = false; syncApps();
    realBar = Tray::real(); tray.owner = trayOwner; tray.changed = [] { if (panel.open && panel.make && panel.key == K_CHEV * 100000) { panel.width = trayWidth(); panel.refresh(); } }; tray.start(hi);
    msgHook = RegisterWindowMessageW(L"SHELLHOOK"); msgBar = RegisterWindowMessageW(L"TaskbarCreated"); RegisterShellHookWindow(ctrl); hideReal(); ownIcon(true); mon_.start(ctrl, WM_APP + 1); bright.to = ctrl; bright.msg = WM_APP + 6; bt.to = ctrl; bt.msg = WM_APP + 8; mixer.to = ctrl; mixer.msg = WM_APP + 10; music.to = ctrl; music.msg = WM_APP + 14; musicSync(); if (testing) { mixer.alive = true; auto o = [](const wchar_t* n, const wchar_t* k, int g, bool c) { AudioOut q; q.id = n; q.name = n; q.maker = k; q.kind = g; q.cur = c; mixer.st.outs.push_back(q); }; o(L"Alto-falantes", L"Realtek Audio", G_SPEAKER, true); o(L"Fones de ouvido", L"Fone Bluetooth", G_HEAD, false); o(L"TV", L"NVIDIA High Definition Audio", G_SCREEN, false); auto a = [](const wchar_t* n, const wchar_t* e, float v) { AppVol q; q.key = q.name = n; q.vol = v; App t; t.exe = e; Apps x; x.iconPx = x.srcPx = px(22); x.zoom = 1; x.loadIcon(t, 0); q.icon = t.src; mixer.st.apps.push_back(q); }; a(L"Navegador", L"C:\\windows\\system32\\winecfg.exe", .8f); a(L"Jogo", L"C:\\windows\\system32\\winemine.exe", .45f); AppVol z; z.key = L"sistema"; z.name = TL(L"Sons do sistema"); z.vol = 1; mixer.st.apps.push_back(z); } if (testing) { bright.pct = 65; bt.alive = true; bt.st.radio = 1; auto d = [](const wchar_t* n, int k, bool on, bool au, int b) { BtDev q; q.name = n; q.kind = k; q.on = on; q.audio = au; q.bat = b; q.box.Data1 = k + 1; bt.st.devs.push_back(q); }; d(L"Fone de ouvido", G_HEAD, true, true, 80); d(L"Mouse sem fio", G_MOUSE, true, false, 15); d(L"Controle", G_PAD, false, false, -1); d(L"Caixa de som da sala", G_SPEAKER, false, true, -1); d(L"Teclado", G_KEY, false, false, -1); } else { if (cfg.sun > .5f) bright.refresh(); bt.wake(); }
    HKEY tk = 0; HANDLE ev = CreateEventW(0, TRUE, FALSE, 0); auto watch = [&] { if (tk) RegNotifyChangeKeyValue(tk, FALSE, REG_NOTIFY_CHANGE_LAST_SET, ev, TRUE); }; RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Taskband", 0, KEY_NOTIFY, &tk); watch();
    vector<HWINEVENTHOOK> hooks; for (auto e : { EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MOVESIZEEND, EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND }) hooks.push_back(SetWinEventHook(e, e, 0, onEvent, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS));
    if (!quiet) openUi(); bool wasOpen = false, calm = false; double lastAct = secs(), trimAt = secs() + 12; calmReset = &calm;
    double last = secs(); ULONGLONG pinAt = 0, fullAt = 0; int lastMin = -1; MSG m;
    while (!quitting) {
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) quitting = true; TranslateMessage(&m); DispatchMessageW(&m); } if (quitting) break;
        double t = secs(); float dt = std::min(t - last, .05); last = t; ULONGLONG n = now(); wakeT = t + 30;
        if (t >= slowAt) {      // rede de seguranca; no dia a dia quem acorda o app sao os avisos do Windows
            HWND f = GetForegroundWindow(); DWORD p = 0; if (f) GetWindowThreadProcessId(f, &p); if (f != lastFg && (p != GetCurrentProcessId() || f == uiWnd)) { lastFg = f; if (!refreshAt) refreshAt = n; }
            setMode(detect()); newsTick(t); rtSync(); slowAt = t + (mode == SLEEP ? 4.f : 2.5f); if (news.act == upd::State::SWAP && mode != SLEEP) slowAt = t + .3; hideReal();
            if (!testing && mode != SLEEP) { static int k = 0; static const float at[] = { 4, 10, 20, 40, 75, 120, 240 }; bool go = chaseAt && n >= chaseAt; if (k < 7 && t >= at[k]) { while (k < 7 && t >= at[k]) k++; go = true; } if (go) { chaseAt = 0; tray.chase(); } }      // ao ligar o PC os outros programas vao abrindo aos poucos
            if (mode != SLEEP) {
                for (int i = 0; i < MAXB; i++) if (scr[i].on && !relayout && scaleOf(scr[i].hm) != scr[i].S && !scr[i].asleep) { relayout = true; layoutAt = t + .4f; }      // escala mudada so em um dos monitores
                autoTick(false); static double wallT = 0; if (cfg.aut > 1.5f && t >= wallT) { wallT = t + 20; wallCheck(false); }
                { static HWND topFg = 0; bool ch = topFg != lastFg; if (!panel.vis) topFg = lastFg; each([&] { if (!scr[BI].shown || (ch && !panel.vis)) for (HWND h : { B->dock.s.h, B->stat.s.h }) if (h) SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER); }, true); if (ch && player.vis) SetWindowPos(player.s.h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER); }
                SYSTEMTIME st; GetLocalTime(&st); if (st.wMinute != lastMin) { lastMin = st.wMinute; syncStat(); if (panel.key == CALEND) panel.refresh(); }
            }
        }
        wakeAt(slowAt);
        if (mode == SLEEP) { refreshAt = 0; frontAt = 0; MsgWaitForMultipleObjectsEx(0, 0, (DWORD)std::max(1., (wakeT - secs()) * 1000), QS_ALLINPUT, MWMO_INPUTAVAILABLE); continue; }     // jogando: so espera o jogo sair da tela
        if (relayout) { if (t >= layoutAt) { relayout = false; bright.deaf = 0; if (!testing && bright.pct >= 0 && cfg.sun > .5f) bright.refresh(); if (!doLayout()) { reserve(); syncStat(); apps.refresh(); syncApps(); } } else wakeAt(layoutAt); } if (wallDirty) { wallDirty = false; staleWalls(); each([] { B->dock.s.g.W = B->stat.s.g.W = 0; B->dock.dirty = B->stat.dirty = true; }); player.s.g.W = 0; player.redraw = true; }
        if (frontAt && n >= frontAt) { frontAt = 0; tray.front(); }
        if ((refreshAt && n >= refreshAt) || n >= fullAt) { refreshAt = 0; fullAt = n + 12000; HWND f = GetForegroundWindow(); DWORD p = 0; if (f) GetWindowThreadProcessId(f, &p); if (p != GetCurrentProcessId() || f == uiWnd) lastFg = f; apps.refresh(); syncIfChanged(); }
        if (WaitForSingleObject(ev, 0) == WAIT_OBJECT_0) { ResetEvent(ev); watch(); pinAt = n + 700; } if (pinAt && n >= pinAt) { pinAt = 0; apps.setPins(); syncApps(); }
        if (panel.open && (GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000) {   // clique fora fecha o painel mesmo se ele nao tiver o foco
            POINT p; GetCursorPos(&p); HWND w = WindowFromPoint(p); bool isle = false; each([&] { isle |= w == B->dock.s.h || w == B->stat.s.h; }); if (w != panel.s.h && !isle && panel.drag < 0) panel.close();
        }
        if (panel.open && (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) panel.dismiss(); each([] { if (B->dock.grab && (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) B->dock.drop(false); }, true);
        each([&] { if (demoT > t) { B->dock.show(true); wakeAt(demoT); } else if (B->dock.demo) B->dock.show(false); }, true); if (panel.open != wasOpen) { wasOpen = panel.open; if (panel.open) peek.hide(); if (!panel.open || panel.key != QUICK) { bt.show(false); mixer.show(false); } each([] { B->dock.aim(); B->stat.aim(); B->dock.dirty = B->stat.dirty = true; }, true); }
        if (tip.until > 0) { if (t >= tip.until) tip.hide(); else wakeAt(tip.until); }
        if (ui.h && ui.statusT > 0) { if (t > ui.statusT) { ui.statusT = 0; ui.redraw(); } else wakeAt(ui.statusT + .02f); }
        each([] { if (scr[BI].ink != (B->stat.s.dark.t > .5f)) syncStatHere(); }, true); if (btWait && panel.open && panel.key == QUICK) { if (t >= btAt) { btAt = t + 1.5f; panel.refresh(); } wakeAt(btAt); }
        if (brightAt > 0) { if (t >= brightAt) { brightAt = 0; if (!testing && cfg.sun > .5f) bright.refresh(); } else wakeAt(brightAt); }
        int hz = 0; bool act = false, fed = false; auto count = [&](bool busy, int i) { if (busy) { act = true; hz = std::max(hz, scr[i].hz); } };
        { Use u(panel.mon); panel.frame(t, dt); } each([&] { B->dock.frame(t, dt); B->stat.frame(t, dt); fed |= B->dock.s.fed || B->stat.s.fed; B->dock.s.fed = B->stat.s.fed = false; }, true); { Use u(tip.mon); tip.frame(t, dt); } { Use u(peek.mon); peek.frame(t, dt); } { Use u(0); player.frame(t, dt); if (player.dance() && !Player::own()) { if (t >= player.beatAt) { player.beatAt = t + .0625; auto& q = B->stat; if (q.inside || q.busy() || !scr[0].shown) q.dirty = true; else for (auto& i : q.items) if (i.k == K_SONG && !i.dying) player.patch(q.s, q.itemX(i) + 18 * S * q.slotK, q.s.g.sy + q.s.g.sh / 2, .84f * q.slotK, 1, t); } wakeAt(player.beatAt); } }
        if (fed) { meter(t); if (rtGo) lastAct = t; } if (rtGo && moving.load()) lastAct = t; if (calm && t - lastAct < 1) { calm = false; efficiency(false); }      // em tempo real nao fica nos nucleos economicos
        each([] { if (scr[BI].shown) return; scr[BI].shown = true; for (HWND h : { B->dock.s.h, B->stat.s.h }) if (h) ShowWindow(h, SW_SHOWNOACTIVATE); }, true);      // aparece ja desenhada, sem piscar
        each([&] { count(B->dock.busy() | B->stat.busy(), BI); }, true); count(tip.busy(), tip.mon); count(panel.busy(), panel.mon); count(peek.busy(), peek.mon); { Use u(0); count(player.busy(), 0); } if (panel.open) wakeAt(t + .1f); auto until = [&](ULONGLONG a) { if (a) wakeAt(t + (a > n ? (float)(a - n) / 1000 : 0)); }; until(refreshAt); until(pinAt); until(fullAt); until(frontAt);
        if (act) { if (calm) { calm = false; efficiency(false); } lastAct = t; pace(t, hz); }
        else {
            if (!calm) { if (t - lastAct > 2) { calm = true; efficiency(true); } else wakeAt(lastAct + 2.05f); }      // sem nada se mexendo, passa para os nucleos economicos
            if (trimAt > 0) { if (t >= trimAt && !ui.h) { trimAt = 0; SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); } else if (!ui.h) wakeAt(trimAt); }     // devolve a memoria usada so para abrir
            float w = wakeT - secs(); SYSTEMTIME st; GetLocalTime(&st); w = std::min(w, 60.02f - st.wSecond - st.wMilliseconds / 1000.f); if (w <= 60.02f && st.wMinute != lastMin) { slowAt = 0; w = 0; } if (w > 0) MsgWaitForMultipleObjectsEx(1, &ev, (DWORD)std::max(1.f, w * 1000), QS_ALLINPUT, MWMO_INPUTAVAILABLE); }
    }
    if (news.act == upd::State::SWAP) { SetEvent(news.go); saveCfg(); }      // a partir daqui a troca acontece, mesmo que o fechamento de errado
    for (auto h : hooks) if (h) UnhookWinEvent(h); for (auto h : showHooks) if (h) UnhookWinEvent(h);
    if (news.act != upd::State::SWAP) each([] { ShowWindow(B->dock.s.h, SW_HIDE); ShowWindow(B->stat.s.h, SW_HIDE); ShowWindow(player.s.h, SW_HIDE); });      // trocando de versao: as ilhas ficam na tela ate o ultimo instante
    ownIcon(false); DeregisterShellHookWindow(ctrl); mon_.stop(); for (auto& q : scr) if (q.reg) { APPBARDATA b{}; b.cbSize = sizeof b; b.hWnd = q.aux; SHAppBarMessage(ABM_REMOVE, &b); } tray.stop(); if (!testing) restoreBar(); saveCfg(); CloseHandle(mx); TerminateProcess(GetCurrentProcess(), 0);      // tudo ja foi salvo e devolvido: sai na hora, sem depender dos drivers de video e som para terminar
    return 0;
}
