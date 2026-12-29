#pragma once
#include "common.h"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <iphlpapi.h>
#include <netlistmgr.h>
#include <wbemidl.h>
// Le rede, volume e bateria em uma thread separada para nunca travar a barra.
struct SysState {
    int net = 0, bars = 0, quality = -1; wstring netName;      // net: 0 sem rede, 1 Wi-Fi, 2 cabo
    bool audio = false, mute = false; float vol = 0;
    bool bat = false, chg = false; int pct = 0;
    bool operator==(const SysState& o) const { return net == o.net && bars == o.bars && quality == o.quality && netName == o.netName && audio == o.audio && mute == o.mute && std::fabs(vol - o.vol) < .004f && bat == o.bat && chg == o.chg && pct == o.pct; }
};
struct VolCb : IAudioEndpointVolumeCallback {      // o Windows avisa quando o volume muda
    HANDLE ev = 0; HRESULT WINAPI QueryInterface(REFIID r, void** p) override { if (r == __uuidof(IUnknown) || r == __uuidof(IAudioEndpointVolumeCallback)) { *p = this; return S_OK; } *p = 0; return E_NOINTERFACE; }
    ULONG WINAPI AddRef() override { return 2; } ULONG WINAPI Release() override { return 1; } HRESULT WINAPI OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override { SetEvent(ev); return S_OK; }
};
struct DevCb : IMMNotificationClient {              // troca de fone, caixa, HDMI
    HANDLE ev = 0; std::atomic<bool>* flag = 0; HRESULT WINAPI QueryInterface(REFIID r, void** p) override { if (r == __uuidof(IUnknown) || r == __uuidof(IMMNotificationClient)) { *p = this; return S_OK; } *p = 0; return E_NOINTERFACE; }
    ULONG WINAPI AddRef() override { return 2; } ULONG WINAPI Release() override { return 1; }
    HRESULT WINAPI OnDefaultDeviceChanged(EDataFlow f, ERole, LPCWSTR) override { if (f == eRender) { *flag = true; SetEvent(ev); } return S_OK; }
    HRESULT WINAPI OnDeviceAdded(LPCWSTR) override { return S_OK; } HRESULT WINAPI OnDeviceRemoved(LPCWSTR) override { return S_OK; } HRESULT WINAPI OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; } HRESULT WINAPI OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};
struct SysMon {
    HANDLE ev = CreateEventW(0, FALSE, FALSE, 0); std::atomic<bool> paused{ false }, devCh{ true }, netCh{ true }; VolCb vcb; DevCb dcb;
    void poke() { SetEvent(ev); }
    void pause(bool p) { paused = p; if (!p) { netCh = true; poke(); } }
    static void WINAPI onNet(void* c, void*, int) { auto* m = (SysMon*)c; m->netCh = true; m->poke(); }
    std::mutex m; SysState st; std::atomic<bool> quit{ false }; std::atomic<int> dv{ 0 }, setv{ -1 }; std::atomic<bool> tog{ false }; HWND to = 0; UINT msg = 0; std::thread th;
    SysState get() { std::lock_guard<std::mutex> l(m); return st; }
    static bool wlan(int& quality) {    // so estado e RSSI: nao exige permissao de localizacao
        struct Info { GUID g; WCHAR d[256]; int state; }; struct List { DWORD n, idx; Info i[1]; };
        static HMODULE lib = LoadLibraryExW(L"wlanapi.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!lib) return false;
        static auto open = (DWORD(WINAPI*)(DWORD, void*, DWORD*, HANDLE*))(void*)GetProcAddress(lib, "WlanOpenHandle");
        static auto en = (DWORD(WINAPI*)(HANDLE, void*, List**))(void*)GetProcAddress(lib, "WlanEnumInterfaces");
        static auto qr = (DWORD(WINAPI*)(HANDLE, const GUID*, DWORD, void*, DWORD*, void**, DWORD*))(void*)GetProcAddress(lib, "WlanQueryInterface");
        static auto fr = (void(WINAPI*)(void*))(void*)GetProcAddress(lib, "WlanFreeMemory");
        if (!open || !en || !qr || !fr) return false;
        static HANDLE h = 0; DWORD ver; if (!h && open(2, 0, &ver, &h)) { h = 0; return false; }
        List* L = 0; if (en(h, 0, &L) || !L) { h = 0; return false; }
        bool on = false; quality = -1;
        for (DWORD i = 0; i < L->n; i++) if (L->i[i].state == 1) {
            on = true; DWORD sz = 0; void* d = 0;
            if (!qr(h, &L->i[i].g, 0x10000102, 0, &sz, &d, 0) && d) { if (sz >= 4) { int rssi = *(int*)d; if (rssi < 0) quality = std::clamp(2 * (rssi + 100), 0, 100); } fr(d); }
            break;
        }
        fr(L); return on;
    }
    static void signal(SysState& s, int q) { s.quality = q; s.bars = q < 0 || q > 65 ? 3 : q > 35 ? 2 : 1; }
    static void net(SysState& s) {
        s.net = 0; s.netName.clear(); s.bars = 0; s.quality = -1; int q = -1; bool w = wlan(q);
        DWORD idx = 0; MIB_IFROW r{}; bool cable = false;
        if (!GetBestInterface(0x08080808, &idx)) { r.dwIndex = idx; if (!GetIfEntry(&r)) { if (r.dwType == 71) w = true; else if (r.dwType == 6) cable = true; else cable = !w; } }
        if (cable) s.net = 2; else if (w) { s.net = 1; signal(s, q); }
        if (s.net) {
            Com<INetworkListManager> nl; static const CLSID C = { 0xDCB00C01, 0x570F, 0x4A9B, { 0x8D, 0x69, 0x19, 0x9F, 0xDB, 0xA5, 0x72, 0x3B } };
            if (SUCCEEDED(CoCreateInstance(C, 0, CLSCTX_ALL, IID_PPV_ARGS(&nl)))) {
                Com<IEnumNetworks> e; if (SUCCEEDED(nl->GetNetworks(NLM_ENUM_NETWORK_CONNECTED, &e)) && e.p) { Com<INetwork> n; ULONG g; if (e->Next(1, &n, &g) == S_OK) { BSTR b = 0; if (SUCCEEDED(n->GetName(&b)) && b) { s.netName = b; SysFreeString(b); } } }
            }
        }
    }
    void run() {
        CoInitializeEx(0, COINIT_MULTITHREADED); { Com<IAudioEndpointVolume> v; Com<IMMDeviceEnumerator> e; SysState s; ULONGLONG netAt = 0; int fresh = 0; vcb.ev = dcb.ev = ev; dcb.flag = &devCh;
        if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, IID_PPV_ARGS(&e)))) e->RegisterEndpointNotificationCallback(&dcb);
        HANDLE nh = 0; HMODULE ip = GetModuleHandleW(L"iphlpapi"); auto reg = (DWORD(WINAPI*)(USHORT, void*, void*, BOOLEAN, HANDLE*))(void*)GetProcAddress(ip, "NotifyIpInterfaceChange"); auto unreg = (DWORD(WINAPI*)(HANDLE))(void*)GetProcAddress(ip, "CancelMibChangeNotify2"); if (reg) reg(0, (void*)onNet, this, FALSE, &nh);
        while (!quit) {
            if (paused) { WaitForSingleObject(ev, INFINITE); continue; }       // jogando: esta thread nao faz nada
            if (devCh.exchange(false)) {
                if (v.p) v->UnregisterControlChangeNotify(&vcb); Com<IMMDevice> d; Com<IAudioEndpointVolume> n; if (e.p && SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eConsole, &d))) d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)&n);
                v = n; if (v.p) v->RegisterControlChangeNotify(&vcb);
            }
            SYSTEM_POWER_STATUS p{}; s.bat = GetSystemPowerStatus(&p) && !(p.BatteryFlag & 128) && p.BatteryFlag != 255 && p.BatteryLifePercent <= 100; s.pct = s.bat ? p.BatteryLifePercent : 0; s.chg = p.ACLineStatus == 1;
            ULONGLONG t = GetTickCount64(); if (netCh.exchange(false)) { fresh = 3; netAt = 0; } if (t >= netAt) { net(s); netAt = t + (fresh > 0 ? 15000 : 180000); if (fresh > 0) fresh--; } else if (s.net == 1) { int q = -1; if (wlan(q)) signal(s, q); else netAt = 0; }      // a rede avisa quando muda, e ai olhamos tres vezes (o nome demora a chegar); no resto do tempo basta a forca do Wi-Fi
            s.audio = v.p != 0; bool lost = false;
            if (v.p) {
                BOOL mu = 0; float f = 0; int d = dv.exchange(0);
                if (d) { v->GetMasterVolumeLevelScalar(&f); v->SetMasterVolumeLevelScalar(std::clamp(f + d * .02f, 0.f, 1.f), 0); if (d > 0) v->SetMute(FALSE, 0); }
                if (int q = setv.exchange(-1); q >= 0) { v->SetMasterVolumeLevelScalar(q / 1000.f, 0); v->SetMute(FALSE, 0); }
                if (tog.exchange(false)) { v->GetMute(&mu); v->SetMute(!mu, 0); }
                if (FAILED(v->GetMasterVolumeLevelScalar(&f)) || FAILED(v->GetMute(&mu))) { v = Com<IAudioEndpointVolume>(); lost = true; devCh = true; } else { s.vol = f; s.mute = mu; }
            } else { dv = 0; tog = false; }
            if (const wchar_t* t = _wgetenv(L"ILHAS_TESTE")) if (*t) { s.net = 1; s.bars = 3; s.quality = 82; s.netName = L"Casa"; s.audio = true; s.vol = .7f; s.bat = true; s.pct = 76; s.chg = false; }
            bool ch; { std::lock_guard<std::mutex> l(m); ch = !(s == st); st = s; } if (ch) PostMessageW(to, msg, 0, 0);
            WaitForSingleObject(ev, lost ? 1000 : s.bat || s.net == 1 || fresh > 0 ? 15000 : 60000); if (!quit && !paused) Sleep(15);     // junta avisos seguidos em um so
        }
        if (nh && unreg) unreg(nh); if (v.p) v->UnregisterControlChangeNotify(&vcb); if (e.p) e->UnregisterEndpointNotificationCallback(&dcb); } CoUninitialize();
    }
    void start(HWND h, UINT ms) { to = h; msg = ms; th = std::thread([this] { run(); }); }
    void stop() { quit = true; poke(); if (th.joinable()) th.join(); }
};
// Brilho da tela interna (notebooks), pelo mesmo caminho que o Windows usa. A thread nasce quando o painel
// precisa dela e termina depois de alguns segundos sem uso; em telas sem controle, pct fica -1.
// Quais telas ligadas agora sao a do proprio notebook. O brilho do Windows so vale para ela; um monitor externo nao obedece, mesmo quando o Windows aceita o pedido.
struct Panels {
    struct One { wstring gdi, id; bool inner; }; vector<One> v; bool ok = false;      // gdi: \\\\.\\DISPLAY1; id: DISPLAY\\ABC1234\\5&...
    static wstring flat(wstring p) { size_t a = p.find(L"DISPLAY#"); if (a == wstring::npos) a = p.find(L"display#"); if (a != wstring::npos) p.erase(0, a); size_t e = p.find(L"#{"); if (e != wstring::npos) p.resize(e); for (auto& c : p) if (c == L'#') c = L'\\'; CharLowerBuffW(&p[0], (DWORD)p.size()); return p; }
    void look() {
        v.clear(); ok = false; UINT32 np = 0, nm = 0; if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm) || !np) return; vector<DISPLAYCONFIG_PATH_INFO> p(np); vector<DISPLAYCONFIG_MODE_INFO> m(nm); if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p.data(), &nm, m.data(), 0)) return;
        for (UINT32 i = 0; i < np; i++) {
            DISPLAYCONFIG_SOURCE_DEVICE_NAME s{}; s.header = { DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof s, p[i].sourceInfo.adapterId, p[i].sourceInfo.id }; DISPLAYCONFIG_TARGET_DEVICE_NAME t{}; t.header = { DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof t, p[i].targetInfo.adapterId, p[i].targetInfo.id };
            if (DisplayConfigGetDeviceInfo(&s.header) || DisplayConfigGetDeviceInfo(&t.header)) continue; DWORD k = (DWORD)t.outputTechnology; v.push_back({ s.viewGdiDeviceName, flat(t.monitorDevicePath), k == 0x80000000u || k == 11 || k == 13 || k == 6 }); }      // interna, eDP, UDI embutida ou LVDS
        ok = !v.empty();
    }
};
struct Bright {
    std::atomic<int> pct{ -1 }, want{ -1 }; std::atomic<bool> alive{ false }, ask{ false }; HANDLE ev = CreateEventW(0, FALSE, FALSE, 0); HWND to = 0; UINT msg = 0; std::mutex m; vector<wstring> where; bool all = true; std::atomic<int> deaf{ 0 };      // where: telas em que a barra de brilho faz sentido; deaf: quantas vezes o ajuste nao fez efeito
    void refresh() { ask = true; wake(); } void set(int p) { pct = want = std::clamp(p, 0, 100); wake(); }
    void wake() { SetEvent(ev); if (!alive.exchange(true)) std::thread([this] { run(); }).detach(); }
    bool here(HMONITOR h) { if (pct < 0) return false; std::lock_guard<std::mutex> l(m); if (all) return true; MONITORINFOEXW i; i.cbSize = sizeof i; return GetMonitorInfoW(h, &i) && std::any_of(where.begin(), where.end(), [&](const wstring& w) { return !_wcsicmp(w.c_str(), i.szDevice); }); }
    struct Lamp { wstring name, path; int now; };
    static vector<Lamp> read(IWbemServices* s, const wchar_t* cls) {      // todas as telas que o Windows diz controlar
        vector<Lamp> r; Com<IEnumWbemClassObject> e; BSTR l = SysAllocString(L"WQL"), q = SysAllocString((wstring(L"SELECT * FROM ") + cls + L" WHERE Active=TRUE").c_str());
        if (SUCCEEDED(s->ExecQuery(l, q, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, 0, &e)) && e.p) for (int i = 0; i < 8; i++) {
            Com<IWbemClassObject> o; ULONG n = 0; if (e->Next(3000, 1, &o, &n) != S_OK || !n) break; Lamp a; a.now = -1; VARIANT v; VariantInit(&v); if (SUCCEEDED(o->Get(L"InstanceName", 0, &v, 0, 0)) && v.vt == VT_BSTR) a.name = Panels::flat(v.bstrVal); VariantClear(&v); if (SUCCEEDED(o->Get(L"__PATH", 0, &v, 0, 0)) && v.vt == VT_BSTR) a.path = v.bstrVal; VariantClear(&v);
            if (SUCCEEDED(o->Get(L"CurrentBrightness", 0, &v, 0, 0)) && SUCCEEDED(VariantChangeType(&v, &v, 0, VT_I4))) a.now = v.lVal; VariantClear(&v); r.push_back(a); }
        SysFreeString(l); SysFreeString(q); return r;
    }
    static bool same(const wstring& lamp, const wstring& id) { return !id.empty() && lamp.size() >= id.size() && !lamp.compare(0, id.size(), id); }      // o Windows acrescenta "_0" no fim
    int look(IWbemServices* s) {      // brilho atual da tela do notebook, ou -1 se ela nao existe, esta fechada ou nao obedece
        auto v = read(s, L"WmiMonitorBrightness"); Panels p; p.look(); int now = -1; vector<wstring> w; for (auto& o : p.v) { bool hit = false; for (auto& l : v) if (same(l.name, o.id)) { hit = true; if (now < 0) now = l.now; } if (!hit && o.inner && v.size() == 1) { hit = true; if (now < 0) now = v[0].now; } if (hit) w.push_back(o.gdi); }
        if (!p.ok && !v.empty()) now = v[0].now; { std::lock_guard<std::mutex> l(m); all = !p.ok; where = w; }
#ifdef MUS_LOG
        std::string n = "telas:"; for (auto& o : p.v) n += o.inner ? " interna" : " externa"; trayNote(n + ", com brilho: " + std::to_string(v.size()) + ", desta lista: " + std::to_string(w.size()) + ", valor " + std::to_string(now) + ", sem efeito " + std::to_string((int)deaf));
#endif
        return deaf >= 2 ? -1 : now;
    }
    void write(IWbemServices* s, int p) {
        auto old = read(s, L"WmiMonitorBrightness"); auto v = read(s, L"WmiMonitorBrightnessMethods"); BSTR c = SysAllocString(L"WmiMonitorBrightnessMethods"), n = SysAllocString(L"WmiSetBrightness"); Com<IWbemClassObject> k, sig, in;
        if (!v.empty() && SUCCEEDED(s->GetObject(c, 0, 0, &k, 0)) && SUCCEEDED(k->GetMethod(n, 0, &sig, 0)) && sig.p && SUCCEEDED(sig->SpawnInstance(0, &in))) {
            VARIANT a; a.vt = VT_I4; a.lVal = 0; in->Put(L"Timeout", 0, &a, 0); a.vt = VT_UI1; a.bVal = (BYTE)p; in->Put(L"Brightness", 0, &a, 0); for (auto& l : v) { BSTR q = SysAllocString(l.path.c_str()); s->ExecMethod(q, n, 0, 0, in, 0, 0); SysFreeString(q); }      // notebook com duas placas de video pode listar a mesma tela duas vezes
        }
        SysFreeString(c); SysFreeString(n); if (want >= 0) return;      // ainda arrastando: confere so no fim
        bool far_ = false; for (auto& l : old) far_ |= l.now >= 0 && std::abs(l.now - p) >= 8; if (!far_) return; bool moved = false; for (int i = 0; i < 4 && !moved && want < 0; i++) { Sleep(250); for (auto& l : read(s, L"WmiMonitorBrightness")) for (auto& o : old) if (l.name == o.name && (std::abs(l.now - p) <= 6 || l.now != o.now)) moved = true; }
        if (want >= 0) return; deaf = moved ? 0 : deaf + 1; if (deaf >= 2) ask = true;      // pediu duas vezes e o valor nao saiu do lugar: a barra some
    }
    void run() {
        CoInitializeEx(0, COINIT_MULTITHREADED);
        { Com<IWbemLocator> loc; Com<IWbemServices> s; BSTR ns = SysAllocString(L"ROOT\\WMI"); static const CLSID C = { 0x4590F811, 0x1D3A, 0x11D0, { 0x89, 0x1F, 0x00, 0xAA, 0x00, 0x4B, 0x2E, 0x24 } }; static const IID I = { 0xDC12A687, 0x737F, 0x11CF, { 0x88, 0x4D, 0x00, 0xAA, 0x00, 0x4B, 0x2E, 0x24 } };
          bool ok = SUCCEEDED(CoCreateInstance(C, 0, CLSCTX_INPROC_SERVER, I, (void**)&loc)) && SUCCEEDED(loc->ConnectServer(ns, 0, 0, 0, 0, 0, 0, &s)) && s.p; SysFreeString(ns);
          if (ok) CoSetProxyBlanket(s, 10 /*NTLM*/, 0, 0, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, 0, EOAC_NONE);
          do { int p; while ((p = want.exchange(-1)) >= 0 && ok) write(s, p); if (ask.exchange(false) && ok) { int r = look(s); if (want < 0) { pct = r; PostMessageW(to, msg, 0, 0); } } } while (WaitForSingleObject(ev, 15000) == WAIT_OBJECT_0); }
        CoUninitialize(); alive = false; if (want >= 0 || ask) wake();
    }
};
