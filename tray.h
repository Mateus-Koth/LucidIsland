#pragma once
#include "icons.h"
// A barra do Windows fica escondida, entao os icones da bandeja (que so existem dentro dela)
// sao recebidos aqui: uma janela invisivel com a mesma classe recebe os avisos dos programas,
// guarda uma copia e repassa tudo para a barra original.
#pragma pack(push, 1)
struct NID32 {
    DWORD cb, hwnd, uid, flags, cbmsg, hicon; WCHAR tip[128]; DWORD state, mask; WCHAR info[256]; DWORD ver; WCHAR title[64]; DWORD iflags; GUID guid; DWORD hballoon;
};
struct TrayMsg { DWORD magic, msg; NID32 nid; };
#pragma pack(pop)
struct TrayIcon { HWND h; UINT uid, cb = 0, ver = 0; GUID guid{}; bool hasGuid = false, hidden = false; wstring tip; Sprite s; ULONGLONG lastL = 0; bool ghost = false, eject = false; };
// Alguns programas (o assistente do Opera, por exemplo) nao registram o icone de novo quando a gente pede. O Windows guarda o desenho e o nome de cada um,
// entao ele aparece aqui mesmo assim; o clique usa o aviso que o programa ja usou antes (tray.ini) ou, se nunca foi visto, abre um menu curto para reconectar o icone.
struct TrayNoteReg { UINT uid = 0; GUID guid{}; bool hasGuid = false; wstring tip; vector<BYTE> png; };
struct TrayGhost { HWND h = 0; wstring file; TrayNoteReg n; bool eject = false; };
static const GUID GUID_EJECT = { 0x7820AE78, 0x23E3, 0x4229, { 0x82, 0xC1, 0xE4, 0x1C, 0xB6, 0x7D, 0x5B, 0x9C } };      // remover hardware com seguranca, um icone do proprio Windows
struct Tray {
    HWND host = 0, notify = 0; vector<TrayIcon> icons; int px = 20; std::function<void()> changed; std::function<void(TrayIcon&)> owner; std::mutex gm; vector<TrayGhost> found; std::map<DWORD, int> probed; int ejectTry = 0; ULONGLONG ejectAt = 0; bool ejectLate = false; UINT msgFound = RegisterWindowMessageW(L"LucidIslandBandeja");
    static HWND real() {     // a barra de verdade, do explorer.exe
        HWND h = 0; while ((h = FindWindowExW(0, h, L"Shell_TrayWnd", 0))) { DWORD p; GetWindowThreadProcessId(h, &p); if (p != GetCurrentProcessId()) return h; } return 0;
    }
    static Tray*& self() { static Tray* t; return t; }
    int find(const NID32& n) {
        for (size_t i = 0; i < icons.size(); i++) { auto& a = icons[i]; if ((n.flags & NIF_GUID) && a.hasGuid ? !memcmp(&a.guid, &n.guid, 16) : a.h == (HWND)(LONG_PTR)(LONG)n.hwnd && a.uid == n.uid) return (int)i; }
        return -1;
    }
    // ---- memoria: qual aviso cada programa espera receber no clique ----
    static const wchar_t* memo() { static wchar_t b[MAX_PATH]; if (!*b) ExpandEnvironmentStringsW(L"%APPDATA%\\LucidIsland\\tray.ini", b, MAX_PATH); return b; }
    static bool safe(const wstring& e) { return !e.empty() && std::all_of(e.begin(), e.end(), [](wchar_t c) { return c > 31 && c < 127 && c != L'=' && c != L'[' && c != L';'; }); }
    static void learn(const TrayIcon& t) {
        DWORD p = 0; GetWindowThreadProcessId(t.h, &p); if (!p || p == GetCurrentProcessId()) return; wstring e = fileOf(exeOf(p)); if (!safe(e) || e == L"explorer.exe") return; wstring k = e + L"|" + std::to_wstring(t.uid), v = std::to_wstring(t.cb) + L"," + std::to_wstring(t.ver); wchar_t o[60]; GetPrivateProfileStringW(L"icons", k.c_str(), L"", o, 60, memo()); if (v != o) WritePrivateProfileStringW(L"icons", k.c_str(), v.c_str(), memo());
    }
    static bool recall(const wstring& e, UINT uid, UINT& cb, UINT& ver) {      // o mesmo icone ou, se o numero dele mudou, qualquer outro do mesmo programa, desde que todos concordem
        if (!safe(e)) return false; auto read = [&](const wchar_t* v) { wchar_t* q; UINT a = wcstoul(v, &q, 10); if (!a || *q != L',') return false; cb = a; ver = wcstoul(q + 1, 0, 10); return true; }; wchar_t o[60]; GetPrivateProfileStringW(L"icons", (e + L"|" + std::to_wstring(uid)).c_str(), L"", o, 60, memo()); if (read(o)) return true;
        vector<wchar_t> b(32000); GetPrivateProfileSectionW(L"icons", b.data(), 32000, memo()); wstring got; for (wchar_t* l = b.data(); *l; l += wcslen(l) + 1) { wstring s = l; size_t q = s.find(L'='); if (q == wstring::npos || s.compare(0, e.size() + 1, e + L"|")) continue; if (!got.empty() && got != s.substr(q + 1)) return false; got = s.substr(q + 1); } return !got.empty() && read(got.c_str());
    }
    // ---- icones que existem na barra do Windows e nao chegaram aqui ----
    static HRESULT there(HWND h, const TrayNoteReg& n) {
#ifdef TRAY_TEST
        wchar_t c[20] = L""; GetClassNameW(h, c, 20); return !wcscmp(c, L"tt") && n.uid == 1 ? S_OK : E_FAIL;
#else
        NOTIFYICONIDENTIFIER i{}; i.cbSize = sizeof i; if (n.hasGuid) i.guidItem = n.guid; else { i.hWnd = h; i.uID = n.uid; } RECT r; return Shell_NotifyIconGetRect(&i, &r);
#endif
    }
    static vector<TrayNoteReg> notes(const wstring& file) {
        vector<TrayNoteReg> v; HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\NotifyIconSettings", 0, KEY_READ, &k)) return v; wchar_t n[128], p[1024]; DWORD c = 128;
        for (DWORD i = 0; i < 4000 && v.size() < 12 && !RegEnumKeyExW(k, i, n, &c, 0, 0, 0, 0); i++, c = 128) {
            DWORD z = sizeof p, u = 0; if (RegGetValueW(k, n, L"ExecutablePath", RRF_RT_REG_SZ, 0, p, &z) || fileOf(p) != file) continue; TrayNoteReg t; z = sizeof u; if (!RegGetValueW(k, n, L"UID", RRF_RT_REG_DWORD, 0, &u, &z)) t.uid = u; z = sizeof p; if (!RegGetValueW(k, n, L"IconGuid", RRF_RT_REG_SZ, 0, p, &z)) t.hasGuid = SUCCEEDED(CLSIDFromString(p, &t.guid));
            z = sizeof p; if (!RegGetValueW(k, n, L"InitialTooltip", RRF_RT_REG_SZ, 0, p, &z)) t.tip = p; z = 0; if (!RegGetValueW(k, n, L"IconSnapshot", RRF_RT_REG_BINARY, 0, 0, &z) && z > 8 && z < 400000) { t.png.resize(z); if (RegGetValueW(k, n, L"IconSnapshot", RRF_RT_REG_BINARY, 0, t.png.data(), &z)) t.png.clear(); else t.png.resize(z); }
            auto same = std::find_if(v.begin(), v.end(), [&](TrayNoteReg& o) { return o.hasGuid == t.hasGuid && (t.hasGuid ? !memcmp(&o.guid, &t.guid, 16) : o.uid == t.uid); }); if (same == v.end()) v.push_back(t); else if (same->png.empty()) *same = t;
        } RegCloseKey(k); return v;
    }
    void adopt() {
        vector<TrayGhost> v; { std::lock_guard<std::mutex> l(gm); v.swap(found); } bool any = false;
        for (auto& f : v) {
            if (!IsWindow(f.h) || std::any_of(icons.begin(), icons.end(), [&](TrayIcon& a) { return f.n.hasGuid && a.hasGuid ? !memcmp(&a.guid, &f.n.guid, 16) : a.h == f.h && a.uid == f.n.uid && !f.n.hasGuid; })) continue;
            TrayIcon t; t.h = f.h; t.uid = f.n.uid; t.guid = f.n.guid; t.hasGuid = f.n.hasGuid; t.tip = f.n.tip; t.ghost = true; t.eject = f.eject; if (!f.eject) recall(f.file, t.uid, t.cb, t.ver); Pix p = fromPng(f.n.png);
            if (!p.w) { wchar_t d[MAX_PATH]; ExpandEnvironmentStringsW(L"%SystemRoot%\\System32\\hotplug.dll", d, MAX_PATH); DWORD pid = 0; GetWindowThreadProcessId(t.h, &pid); wstring e = f.eject ? wstring(d) : exeOf(pid); HICON ic = 0; UINT id; if (PrivateExtractIconsW(e.c_str(), 0, 48, 48, &ic, &id, 1, 0) == 1 && ic) { p = fromIcon(ic); DestroyIcon(ic); } } if (!p.w) p = fromIcon(LoadIconW(0, IDI_APPLICATION));
            if (!p.w) continue; t.s = resample(p.px.data(), p.w, p.h, px); if (t.tip.empty()) t.tip = f.file.substr(0, f.file.find_last_of(L'.')); icons.push_back(t); any = true;
#ifdef MUS_LOG
            trayNote("recuperado: " + plain(f.file) + " uid " + std::to_string(t.uid) + " desenho " + std::to_string(f.n.png.size()) + " bytes, clique " + (t.cb ? "conhecido" : "ainda nao conhecido"));
#endif
        } if (any && changed) changed();
    }
    bool take(const COPYDATASTRUCT* c) {
        TrayMsg m{}; if (c->cbData < 8 + 24) return false; memcpy(&m, c->lpData, std::min<size_t>(c->cbData, sizeof m)); const NID32& n = m.nid;
        if (m.magic != 0x34753423) return false; int i = find(n);
        if (m.msg == NIM_DELETE) { if (i >= 0) icons.erase(icons.begin() + i); if (changed) changed(); return true; }
        if (m.msg == NIM_SETVERSION) { if (i >= 0 && icons[i].ver != n.ver) { icons[i].ver = n.ver; learn(icons[i]); } return true; }
        if (m.msg != NIM_ADD && m.msg != NIM_MODIFY) return false;
        if (n.flags & NIF_GUID) { DWORD g = n.guid.Data1; if (g == 0x7820AE73 || g == 0x7820AE74 || g == 0x7820AE75) return false; }  // volume, rede, bateria: ja temos
        if (i < 0) {
            if (!(n.flags & (NIF_ICON | NIF_MESSAGE))) return false;
            TrayIcon t; t.h = (HWND)(LONG_PTR)(LONG)n.hwnd; t.uid = n.uid; if (n.flags & NIF_GUID) { t.guid = n.guid; t.hasGuid = true; } icons.push_back(t); i = (int)icons.size() - 1;
        }
        auto& t = icons[i]; if (n.hwnd) t.h = (HWND)(LONG_PTR)(LONG)n.hwnd;
        if ((n.flags & NIF_MESSAGE) && n.cbmsg) { t.ghost = t.eject = false; if (t.cb != n.cbmsg) { t.cb = n.cbmsg; learn(t); } } if (n.flags & NIF_TIP) { wchar_t b[129]; memcpy(b, n.tip, 256); b[128] = 0; t.tip = b; }
        if (n.flags & NIF_STATE) if (n.mask & NIS_HIDDEN) t.hidden = n.state & NIS_HIDDEN;
        if (n.flags & NIF_ICON) { Pix p = fromIcon((HICON)(LONG_PTR)(LONG)n.hicon); if (!p.w && !t.s.ok()) { DWORD pid; GetWindowThreadProcessId(t.h, &pid); HICON ic = 0; UINT id; if (PrivateExtractIconsW(exeOf(pid).c_str(), 0, 48, 48, &ic, &id, 1, 0) == 1 && ic) { p = fromIcon(ic); DestroyIcon(ic); } else p = fromIcon(LoadIconW(0, IDI_APPLICATION)); }
            if (p.w || !t.s.ok()) t.s = p.w ? resample(p.px.data(), p.w, p.h, px) : Sprite(); }
        if (changed) changed(); return true;
    }
    void own(HWND h, UINT uid, UINT cb, HICON ic, const wchar_t* tip) {      // o icone do proprio app entra direto na lista
        TrayIcon* t = 0; for (auto& i : icons) if (i.h == h && i.uid == uid) t = &i; if (!t) { TrayIcon n; n.h = h; n.uid = uid; icons.push_back(n); t = &icons.back(); }
        t->cb = cb; t->tip = tip; Pix p = fromIcon(ic); if (p.w) t->s = resample(p.px.data(), p.w, p.h, px); if (changed) changed();
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        Tray* t = self(); if (t && m == t->msgFound) { t->adopt(); return 0; }
        if (t && m == WM_COPYDATA && l) {
            auto* c = (COPYDATASTRUCT*)l; bool ours = c->dwData == 1 && t->take(c); HWND r = real(); DWORD_PTR res = 0;
            if (r) SendMessageTimeoutW(r, m, w, l, SMTO_ABORTIFHUNG, 1500, &res); return ours && !res ? 1 : (LRESULT)res;
        }
        if (m == WM_COMMAND || m == WM_SYSCOMMAND || (m >= WM_USER && m < 0xC000)) { if (HWND r = real()) { if (InSendMessage()) { DWORD_PTR res = 0; SendMessageTimeoutW(r, m, w, l, SMTO_ABORTIFHUNG, 1500, &res); return res; } PostMessageW(r, m, w, l); } return 0; }
        return DefWindowProcW(h, m, w, l);
    }
    void start(HINSTANCE hi) {
        self() = this; for (auto c : { L"Shell_TrayWnd", L"TrayNotifyWnd" }) { WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = hi; wc.lpszClassName = c; RegisterClassW(&wc); }
        RECT rc{}; if (HWND r = real()) GetWindowRect(r, &rc);
        host = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"Shell_TrayWnd", L"", WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, 0, 0, hi, 0);
        notify = CreateWindowExW(0, L"TrayNotifyWnd", 0, WS_CHILD, 0, 0, 1, 1, host, 0, hi, 0);
        ChangeWindowMessageFilterEx(host, WM_COPYDATA, MSGFLT_ALLOW, 0); front();
        SendNotifyMessageW(HWND_BROADCAST, RegisterWindowMessageW(L"TaskbarCreated"), 0, 0);   // pede que os programas registrem os icones de novo
    }
    // Um programa que abre no instante em que a barra do Windows esta na frente registra o icone so nela, e aqui ele nao aparece.
    // Entao, de tempos em tempos e ao abrir a bandeja, pede de novo o icone so de quem esta aberto e faltando.
    std::atomic<bool> busy{ false }; std::map<DWORD, std::pair<int, ULONGLONG>> asked; std::map<DWORD, wstring> names;      // asked: quantas vezes e quando cada programa foi chamado (so o ajudante usa)
    static wstring fileOf(wstring p) { size_t q = p.find_last_of(L"\\/"); if (q != wstring::npos) p = p.substr(q + 1); if (!p.empty()) CharLowerBuffW(&p[0], (DWORD)p.size()); return p; }
    static vector<wstring> known() {      // o Windows 11 anota quais programas ja mostraram icone na bandeja; so o nome do arquivo importa, porque a pasta muda a cada atualizacao
        static vector<wstring> v; static ULONGLONG when = 0; HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\NotifyIconSettings", 0, KEY_READ, &k)) { v.clear(); when = 0; return v; } FILETIME f{}, a; RegQueryInfoKeyW(k, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, &f); GetSystemTimeAsFileTime(&a); ULONGLONG w = (ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime, now = (ULONGLONG)a.dwHighDateTime << 32 | a.dwLowDateTime;
        if (w && w == when) { RegCloseKey(k); return v; } v.clear(); when = now > w + 100000000 ? w : 0;      // nada novo desde a ultima leitura (so o ajudante chama isto, um de cada vez); mudou ha menos de dez segundos: le de novo na proxima
        wchar_t n[128], p[1024]; DWORD c = 128; for (DWORD i = 0; i < 4000 && !RegEnumKeyExW(k, i, n, &c, 0, 0, 0, 0); i++, c = 128) { DWORD z = sizeof p; if (!RegGetValueW(k, n, L"ExecutablePath", RRF_RT_REG_SZ, 0, p, &z)) v.push_back(fileOf(p)); } RegCloseKey(k); return v;
    }
    void chase() {
        if (busy.exchange(true)) return; front(); vector<DWORD> have{ GetCurrentProcessId() }; DWORD p; for (auto& i : icons) if (GetWindowThreadProcessId(i.h, &p)) have.push_back(p); if (HWND r = real()) if (GetWindowThreadProcessId(r, &p)) have.push_back(p);
        bool eject = std::none_of(icons.begin(), icons.end(), [](TrayIcon& i) { return i.hasGuid && i.guid.Data1 == GUID_EJECT.Data1; });
#ifdef MUS_LOG
        std::string on; for (auto& i : icons) if (IsWindow(i.h) && GetWindowThreadProcessId(i.h, &p)) on += " " + plain(fileOf(exeOf(p))) + (i.hidden ? "(escondido pelo programa)" : i.s.ok() ? "" : "(sem desenho)");
        std::thread([this, have, on, eject] {
#else
        std::thread([this, have, eject] {
#endif
            static const UINT ask = RegisterWindowMessageW(L"TaskbarCreated"); std::map<DWORD, vector<HWND>> w; auto put = [&](HWND h) { DWORD p = 0; if (GetWindowThreadProcessId(h, &p) && std::find(have.begin(), have.end(), p) == have.end()) w[p].push_back(h); };
            EnumWindows([](HWND h, LPARAM l) -> BOOL { (*(decltype(put)*)l)(h); return TRUE; }, (LPARAM)&put); int n = 0; for (HWND h = 0; n < 20000 && (h = FindWindowExW(HWND_MESSAGE, h, 0, 0)); n++) put(h);
            for (auto i = asked.begin(); i != asked.end();) if (w.count(i->first)) ++i; else i = asked.erase(i); for (auto i = names.begin(); i != names.end();) if (w.count(i->first)) ++i; else i = names.erase(i); auto nameOf = [&](DWORD p) -> const wstring& { auto& s = names[p]; if (s.empty()) s = fileOf(exeOf(p)); return s; }; auto list = known(); ULONGLONG t = GetTickCount64();
            vector<TrayGhost> got;
            if (eject && ejectTry < 60) {      // o icone de remover hardware mora dentro do explorer: desliga e liga o servico dele, e ele se registra de novo, agora aqui. Logo depois de ligar o PC a placa ou o disco pode ainda nao estar pronto, entao tenta mais uma vez um minuto depois
                if (!ejectAt) ejectAt = t; const bool late = ejectTry >= 2 && !ejectLate && t - ejectAt > 60000;
                HWND s = FindWindowW(L"SystemTray_Main", 0); DWORD_PTR on = 0, r = 0; bool ok = s && SendMessageTimeoutW(s, WM_USER + 221, 2, 0, SMTO_ABORTIFHUNG, 2000, &on) && on; TrayNoteReg n; n.guid = GUID_EJECT; n.hasGuid = true; HRESULT h = there(s, n);
#ifdef MUS_LOG
                char b[90]; wsprintfA(b, "remover hardware: janela %d, servico %d, na barra do Windows %08lx", s != 0, (int)on, h); trayNote(b);
#endif
                if (ok && (ejectTry < 2 || late)) { ejectLate |= late; SendMessageTimeoutW(s, WM_USER + 220, 2, 0, SMTO_ABORTIFHUNG, 3000, &r); SendMessageTimeoutW(s, WM_USER + 220, 2, 1, SMTO_ABORTIFHUNG, 3000, &r); } else if (h == S_OK) { for (auto& o : notes(L"explorer.exe")) if (o.hasGuid && !memcmp(&o.guid, &GUID_EJECT, 16)) n = o; if (n.tip.empty()) n.tip = TL(L"Remover hardware com seguran\u00E7a"); TrayGhost g; g.h = s; g.file = L"explorer.exe"; g.n = n; g.eject = true; got.push_back(g); } ejectTry++;
            }
            for (auto i = probed.begin(); i != probed.end();) if (w.count(i->first)) ++i; else i = probed.erase(i);
            for (auto& q : w) {      // pediu e nao veio: o icone existe na barra do Windows?
                auto a = asked.find(q.first); if (a == asked.end() || !a->second.first || t - a->second.second < 1500 || probed[q.first] >= 3) continue; const wstring& f = nameOf(q.first); if (std::find(list.begin(), list.end(), f) == list.end()) continue; probed[q.first]++;
                for (auto& n : notes(f)) { size_t k = 0; for (HWND h : q.second) { if (k++ > 60) break; if (there(h, n) == S_OK) { TrayGhost g; g.h = h; g.file = f; g.n = n; got.push_back(g); break; } } }
            }
            if (!got.empty()) { { std::lock_guard<std::mutex> l(gm); for (auto& g : got) found.push_back(g); } PostMessageW(host, msgFound, 0, 0); }
            for (auto& q : w) { auto& a = asked[q.first]; if (a.first >= (list.empty() ? 2 : probed.count(q.first) && probed[q.first] >= 3 ? 4 : 6) || (a.first && t - a.second < 4000)) continue; if (!list.empty() && std::find(list.begin(), list.end(), nameOf(q.first)) == list.end()) continue; a = { a.first + 1, t }; front(SWP_ASYNCWINDOWPOS); for (HWND h : q.second) SendNotifyMessageW(h, ask, 0, 0); }
#ifdef MUS_LOG
            std::string miss; for (auto& q : w) { const wstring& f = nameOf(q.first); if (std::find(list.begin(), list.end(), f) != list.end()) miss += " " + plain(f) + "(pedido " + std::to_string(asked[q.first].first) + "x)"; } trayNote("na bandeja:" + on + " | faltando:" + miss);
#endif
            busy = false;
        }).detach();
    }
    void front(UINT how = 0) { if (host && FindWindowW(L"Shell_TrayWnd", 0) != host) SetWindowPos(host, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | how); }
    void stop() { if (host) DestroyWindow(host); host = 0; }
    vector<TrayIcon*> visible() { icons.erase(std::remove_if(icons.begin(), icons.end(), [](TrayIcon& t) { return !IsWindow(t.h); }), icons.end()); vector<TrayIcon*> v; for (auto& i : icons) if (!i.hidden && i.s.ok()) v.push_back(&i); return v; }
    static void send(TrayIcon& t, UINT m) {
        POINT p; GetCursorPos(&p); DWORD pid; GetWindowThreadProcessId(t.h, &pid); AllowSetForegroundWindow(pid);
        if (t.ver >= 4) SendNotifyMessageW(t.h, t.cb, MAKEWPARAM(p.x, p.y), MAKELPARAM(m, t.uid)); else SendNotifyMessageW(t.h, t.cb, t.uid, m);
    }
    static void click(TrayIcon& t, bool right) {
        if (t.eject || !t.cb) { if (self()->owner) self()->owner(t); return; }
        if (right) { send(t, WM_RBUTTONDOWN); send(t, WM_RBUTTONUP); if (t.ver >= 3) send(t, WM_CONTEXTMENU); return; }
        ULONGLONG n = GetTickCount64(); bool dbl = n - t.lastL < GetDoubleClickTime(); t.lastL = dbl ? 0 : n;
        send(t, dbl ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN); send(t, WM_LBUTTONUP); if (t.ver >= 3 && !dbl) send(t, WM_USER + 0);
    }
};
