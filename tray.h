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
struct TrayIcon { HWND h; UINT uid, cb = 0, ver = 0; GUID guid{}; bool hasGuid = false, hidden = false; wstring tip; Sprite s; ULONGLONG lastL = 0; };
struct Tray {
    HWND host = 0, notify = 0; vector<TrayIcon> icons; int px = 20; std::function<void()> changed;
    static HWND real() {     // a barra de verdade, do explorer.exe
        HWND h = 0; while ((h = FindWindowExW(0, h, L"Shell_TrayWnd", 0))) { DWORD p; GetWindowThreadProcessId(h, &p); if (p != GetCurrentProcessId()) return h; } return 0;
    }
    static Tray*& self() { static Tray* t; return t; }
    int find(const NID32& n) {
        for (size_t i = 0; i < icons.size(); i++) { auto& a = icons[i]; if ((n.flags & NIF_GUID) && a.hasGuid ? !memcmp(&a.guid, &n.guid, 16) : a.h == (HWND)(LONG_PTR)(LONG)n.hwnd && a.uid == n.uid) return (int)i; }
        return -1;
    }
    bool take(const COPYDATASTRUCT* c) {
        TrayMsg m{}; if (c->cbData < 8 + 24) return false; memcpy(&m, c->lpData, std::min<size_t>(c->cbData, sizeof m)); const NID32& n = m.nid;
        if (m.magic != 0x34753423) return false; int i = find(n);
        if (m.msg == NIM_DELETE) { if (i >= 0) icons.erase(icons.begin() + i); if (changed) changed(); return true; }
        if (m.msg == NIM_SETVERSION) { if (i >= 0) icons[i].ver = n.ver; return true; }
        if (m.msg != NIM_ADD && m.msg != NIM_MODIFY) return false;
        if (n.flags & NIF_GUID) { DWORD g = n.guid.Data1; if (g == 0x7820AE73 || g == 0x7820AE74 || g == 0x7820AE75) return false; }  // volume, rede, bateria: ja temos
        if (i < 0) {
            if (!(n.flags & (NIF_ICON | NIF_MESSAGE))) return false;
            TrayIcon t; t.h = (HWND)(LONG_PTR)(LONG)n.hwnd; t.uid = n.uid; if (n.flags & NIF_GUID) { t.guid = n.guid; t.hasGuid = true; } icons.push_back(t); i = (int)icons.size() - 1;
        }
        auto& t = icons[i]; if (n.hwnd) t.h = (HWND)(LONG_PTR)(LONG)n.hwnd;
        if (n.flags & NIF_MESSAGE) t.cb = n.cbmsg; if (n.flags & NIF_TIP) { wchar_t b[129]; memcpy(b, n.tip, 256); b[128] = 0; t.tip = b; }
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
        Tray* t = self();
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
    std::atomic<bool> busy{ false }; std::map<DWORD, std::pair<int, ULONGLONG>> asked;      // asked: quantas vezes e quando cada programa foi chamado (so o ajudante usa)
    static wstring fileOf(wstring p) { size_t q = p.find_last_of(L"\\/"); if (q != wstring::npos) p = p.substr(q + 1); if (!p.empty()) CharLowerBuffW(&p[0], (DWORD)p.size()); return p; }
    static vector<wstring> known() {      // o Windows 11 anota quais programas ja mostraram icone na bandeja; so o nome do arquivo importa, porque a pasta muda a cada atualizacao
        vector<wstring> v; HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\NotifyIconSettings", 0, KEY_READ, &k)) return v;
        wchar_t n[128], p[1024]; DWORD c = 128; for (DWORD i = 0; i < 4000 && !RegEnumKeyExW(k, i, n, &c, 0, 0, 0, 0); i++, c = 128) { DWORD z = sizeof p; if (!RegGetValueW(k, n, L"ExecutablePath", RRF_RT_REG_SZ, 0, p, &z)) v.push_back(fileOf(p)); } RegCloseKey(k); return v;
    }
    void chase() {
        if (busy.exchange(true)) return; vector<DWORD> have{ GetCurrentProcessId() }; DWORD p; for (auto& i : icons) if (GetWindowThreadProcessId(i.h, &p)) have.push_back(p); if (HWND r = real()) if (GetWindowThreadProcessId(r, &p)) have.push_back(p);
        std::thread([this, have] {
            static const UINT ask = RegisterWindowMessageW(L"TaskbarCreated"); std::map<DWORD, vector<HWND>> w; auto put = [&](HWND h) { DWORD p = 0; if (GetWindowThreadProcessId(h, &p) && std::find(have.begin(), have.end(), p) == have.end()) w[p].push_back(h); };
            EnumWindows([](HWND h, LPARAM l) -> BOOL { (*(decltype(put)*)l)(h); return TRUE; }, (LPARAM)&put); int n = 0; for (HWND h = 0; n < 20000 && (h = FindWindowExW(HWND_MESSAGE, h, 0, 0)); n++) put(h);
            for (auto i = asked.begin(); i != asked.end();) if (w.count(i->first)) ++i; else i = asked.erase(i); auto list = known(); ULONGLONG t = GetTickCount64();
            for (auto& q : w) { auto& a = asked[q.first]; if (a.first >= (list.empty() ? 2 : 6) || (a.first && t - a.second < 4000)) continue; if (!list.empty() && std::find(list.begin(), list.end(), fileOf(exeOf(q.first))) == list.end()) continue; a = { a.first + 1, t }; for (HWND h : q.second) SendNotifyMessageW(h, ask, 0, 0); }
            busy = false;
        }).detach();
    }
    void front() { if (host && FindWindowW(L"Shell_TrayWnd", 0) != host) SetWindowPos(host, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
    void stop() { if (host) DestroyWindow(host); host = 0; }
    vector<TrayIcon*> visible() { icons.erase(std::remove_if(icons.begin(), icons.end(), [](TrayIcon& t) { return !IsWindow(t.h); }), icons.end()); vector<TrayIcon*> v; for (auto& i : icons) if (!i.hidden && i.s.ok()) v.push_back(&i); return v; }
    static void send(TrayIcon& t, UINT m) {
        POINT p; GetCursorPos(&p); DWORD pid; GetWindowThreadProcessId(t.h, &pid); AllowSetForegroundWindow(pid);
        if (t.ver >= 4) SendNotifyMessageW(t.h, t.cb, MAKEWPARAM(p.x, p.y), MAKELPARAM(m, t.uid)); else SendNotifyMessageW(t.h, t.cb, t.uid, m);
    }
    static void click(TrayIcon& t, bool right) {
        if (right) { send(t, WM_RBUTTONDOWN); send(t, WM_RBUTTONUP); if (t.ver >= 3) send(t, WM_CONTEXTMENU); return; }
        ULONGLONG n = GetTickCount64(); bool dbl = n - t.lastL < GetDoubleClickTime(); t.lastL = dbl ? 0 : n;
        send(t, dbl ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN); send(t, WM_LBUTTONUP); if (t.ver >= 3 && !dbl) send(t, WM_USER + 0);
    }
};
