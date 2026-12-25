#pragma once
#include "icons.h"
#include <setupapi.h>
#include <devpropdef.h>
#include <bluetoothapis.h>
#include <mmdeviceapi.h>
#include <devicetopology.h>
// Bluetooth: ligar/desligar, aparelhos pareados, bateria e conexao de fones. Tudo em uma thread que so existe
// enquanto o painel precisa dela; com o painel fechado ou em jogo, nada disto roda.
struct BtDev { wstring name; GUID box{}; int kind = G_DEVICE; bool on = false, audio = false; int bat = -1; unsigned long long addr = 0; bool operator==(const BtDev& o) const { return name == o.name && kind == o.kind && on == o.on && audio == o.audio && bat == o.bat; } };
struct BtState { int radio = -1; vector<BtDev> devs; bool operator==(const BtState& o) const { return radio == o.radio && devs == o.devs; } };      // radio: -1 sem Bluetooth, 0 desligado, 1 ligado
struct GuidLess { bool operator()(const GUID& a, const GUID& b) const { return memcmp(&a, &b, 16) < 0; } };
struct Bluetooth {
    std::mutex m; BtState st; std::atomic<bool> alive{ false }, open{ false }, again{ false }; std::atomic<int> want{ -1 }; HANDLE ev = CreateEventW(0, FALSE, FALSE, 0); HWND to = 0; UINT msg = 0; GUID target{}; int ask = 0; float busyT = 0; GUID busy{}; std::map<GUID, int, GuidLess> kinds;
    BtState get() { std::lock_guard<std::mutex> l(m); return st; }
    void wake() { again = true; SetEvent(ev); if (!alive.exchange(true)) std::thread([this] { run(); }).detach(); }
    void show(bool o) { bool was = open.exchange(o); if (o) wake(); else if (was) SetEvent(ev); }
    void power(bool on) { want = on ? 1 : 0; { std::lock_guard<std::mutex> l(m); st.radio = on; if (!on) for (auto& d : st.devs) { d.on = false; d.bat = -1; } } wake(); }
    void link(const BtDev& d) { { std::lock_guard<std::mutex> l(m); target = busy = d.box; ask = d.on ? 2 : 1; busyT = (float)(GetTickCount64() % 100000000) / 1000; } wake(); }

    // ---- chave do radio (API oficial Windows.Devices.Radios, chamada direto pelas tabelas da interface) ----
    template <class... A> static HRESULT call(IUnknown* o, int slot, A... a) { return (*(HRESULT(WINAPI***)(IUnknown*, A...))o)[slot](o, a...); }
    static bool finish(IUnknown* op) { static const IID A = { 0x36, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; Com<IUnknown> i; if (!op || FAILED(op->QueryInterface(A, (void**)&i))) return false; int s = 0; for (int n = 0; n < 1200; n++) { if (FAILED(call(i, 7, &s)) || s) break; Sleep(5); } return s == 1; }
    static int radio(int set) {      // devolve 1 ligado, 0 desligado, -1 nao ha
        static HMODULE cb = LoadLibraryExW(L"combase.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!cb) return -1; auto mk = (HRESULT(WINAPI*)(LPCWSTR, UINT32, void**))(void*)GetProcAddress(cb, "WindowsCreateString"); auto rm = (HRESULT(WINAPI*)(void*))(void*)GetProcAddress(cb, "WindowsDeleteString"); auto fac = (HRESULT(WINAPI*)(void*, REFIID, void**))(void*)GetProcAddress(cb, "RoGetActivationFactory"); if (!mk || !rm || !fac) return -1;
        static const IID S = { 0x5fb6a12e, 0x67cb, 0x46ae, { 0xaa, 0xe9, 0x65, 0x91, 0x9f, 0x86, 0xef, 0xf4 } }; const wchar_t* n = L"Windows.Devices.Radios.Radio"; void* h = 0; mk(n, (UINT32)wcslen(n), &h); Com<IUnknown> f; HRESULT r = fac(h, S, (void**)&f); rm(h); if (FAILED(r) || !f.p) return -1;
        if (set >= 0) { Com<IUnknown> op; if (SUCCEEDED(call(f, 9, (IUnknown**)&op))) finish(op); }       // RequestAccessAsync
        Com<IUnknown> op, list; if (FAILED(call(f, 6, (IUnknown**)&op)) || !finish(op) || FAILED(call(op, 8, (IUnknown**)&list)) || !list.p) return -1; unsigned c = 0; call(list, 7, &c); int res = -1;
        for (unsigned i = 0; i < c && i < 16; i++) { Com<IUnknown> d; int k = 0, s = 0; if (FAILED(call(list, 6, i, (IUnknown**)&d)) || !d.p || FAILED(call(d, 11, &k)) || k != 3) continue; if (set >= 0) { Com<IUnknown> o2; if (SUCCEEDED(call(d, 6, set ? 1 : 2, (IUnknown**)&o2))) finish(o2); } if (SUCCEEDED(call(d, 9, &s))) res = std::max(res, s == 1 ? 1 : 0); }
        return res;
    }
    // ---- aparelhos ----
    static wstring low(const wstring& s) { return lower(s); }
    static int byName(const wstring& n0) {
        wstring n = low(n0); auto h = [&](std::initializer_list<const wchar_t*> l) { for (auto x : l) if (n.find(x) != wstring::npos) return true; return false; };
        if (h({ L"controller", L"xbox", L"dualsense", L"dualshock", L"gamepad", L"joy-con", L"controle", L"8bitdo", L"ipega" })) return G_PAD; if (h({ L"mouse", L"mx master", L"mx anywhere", L"trackball" })) return G_MOUSE; if (h({ L"keyboard", L"teclado", L"keychron", L"mx keys", L"redragon k" })) return G_KEY; if (h({ L"watch", L"band", L"amazfit" })) return G_WATCH;
        if (h({ L"buds", L"airpod", L"headset", L"headphone", L"fone", L"earbud", L"wh-", L"wf-", L"tune", L"hyperx", L"earphone" })) return G_HEAD; if (h({ L"speaker", L"caixa", L"soundcore", L"boom", L"jbl go", L"flip", L"charge", L"soundbar", L"echo" })) return G_SPEAKER; if (h({ L"iphone", L"phone", L"galaxy", L"redmi", L"xiaomi", L"moto ", L"poco" })) return G_PHONE; return G_DEVICE;
    }
    static int byClass(ULONG c) { int ma = c >> 8 & 31, mi = c >> 2 & 63; if (ma == 2) return G_PHONE; if (ma == 4) return mi == 5 || mi == 7 || mi == 8 || mi == 10 ? G_SPEAKER : G_HEAD; if (ma == 5) { int p = mi & 15; if (p == 1 || p == 2) return G_PAD; int q = mi >> 4; return q & 1 ? G_KEY : q == 2 ? G_MOUSE : G_DEVICE; } if (ma == 7) return G_WATCH; return G_DEVICE; }
    static bool prop(HDEVINFO s, SP_DEVINFO_DATA& d, const DEVPROPKEY& k, void* o, DWORD n, DWORD want) { typedef BOOL(WINAPI * F)(HDEVINFO, PSP_DEVINFO_DATA, const DEVPROPKEY*, DEVPROPTYPE*, PBYTE, DWORD, PDWORD, DWORD); static F f = (F)(void*)GetProcAddress(GetModuleHandleW(L"setupapi"), "SetupDiGetDevicePropertyW"); DEVPROPTYPE t = 0; DWORD got = 0; return f && f(s, &d, &k, &t, (PBYTE)o, n, &got, 0) && t == want; }
    static std::vector<GUID> audioBoxes() {       // quais aparelhos tem saida de som (e podem ser conectados daqui)
        std::vector<GUID> v; Com<IMMDeviceEnumerator> e; Com<IMMDeviceCollection> c; UINT n = 0; if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, IID_PPV_ARGS(&e))) || FAILED(e->EnumAudioEndpoints(eRender, DEVICE_STATEMASK_ALL, &c))) return v; c->GetCount(&n);
        for (UINT i = 0; i < n; i++) { Com<IMMDevice> d; GUID g; if (SUCCEEDED(c->Item(i, &d)) && boxOf(d, g)) v.push_back(g); } return v;
    }
    static bool boxOf(IMMDevice* d, GUID& g) { static const PROPERTYKEY K = { { 0x8c7ed206, 0x3f8a, 0x4827, { 0xb3, 0xab, 0xae, 0x9e, 0x1f, 0xae, 0xfc, 0x6c } }, 2 }; Com<IPropertyStore> s; PROPVARIANT v; PropVariantInit(&v); bool ok = SUCCEEDED(d->OpenPropertyStore(STGM_READ, &s)) && SUCCEEDED(s->GetValue(K, &v)) && v.vt == VT_CLSID && v.puuid; if (ok) g = *v.puuid; PropVariantClear(&v); return ok; }
    static void audioLink(const GUID& box, bool on) {      // pede ao driver de som para conectar ou desconectar (KSPROPSETID_BtAudio)
        Com<IMMDeviceEnumerator> e; Com<IMMDeviceCollection> c; UINT n = 0; if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, IID_PPV_ARGS(&e))) || FAILED(e->EnumAudioEndpoints(eAll, DEVICE_STATEMASK_ALL, &c))) return; c->GetCount(&n);
        for (UINT i = 0; i < n; i++) {
            Com<IMMDevice> d, f; GUID g; if (FAILED(c->Item(i, &d)) || !boxOf(d, g) || memcmp(&g, &box, 16)) continue; Com<IDeviceTopology> t, t2; Com<IConnector> a, b; Com<IPart> p; LPWSTR id = 0; Com<IKsControl> ks;
            if (FAILED(d->Activate(__uuidof(IDeviceTopology), CLSCTX_ALL, 0, (void**)&t)) || FAILED(t->GetConnector(0, &a)) || FAILED(a->GetConnectedTo(&b)) || FAILED(b->QueryInterface(__uuidof(IPart), (void**)&p)) || FAILED(p->GetTopologyObjects(&t2)) || FAILED(t2->GetDeviceId(&id)) || !id) continue;
            HRESULT r = e->GetDevice(id, &f); CoTaskMemFree(id); static const IID KS = { 0x28F54685, 0x06FD, 0x11D2, { 0xB2, 0x7A, 0x00, 0xA0, 0xC9, 0x22, 0x31, 0x96 } }; if (FAILED(r) || FAILED(f->Activate(KS, CLSCTX_ALL, 0, (void**)&ks)) || !ks.p) continue;
            struct { GUID set; ULONG id, flags; } q = { { 0x7fa06c40, 0xb8f6, 0x4c7e, { 0x85, 0x56, 0xe8, 0xc3, 0x3a, 0x12, 0xe5, 0x4d } }, on ? 0u : 1u, 1 /*GET*/ }; ULONG got = 0; ks->KsProperty((PKSPROPERTY)&q, sizeof q, 0, 0, &got);
        }
    }
    void scan(BtState& o) {
        static const DEVPROPKEY NAME = { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14 }, BOX = { { 0x8c7ed206, 0x3f8a, 0x4827, { 0xb3, 0xab, 0xae, 0x9e, 0x1f, 0xae, 0xfc, 0x6c } }, 2 }, CONN = { { 0x83da6326, 0x97a6, 0x4088, { 0x94, 0x53, 0xa1, 0x92, 0x3f, 0x57, 0x3b, 0x29 } }, 15 }, BATT = { { 0x104ea319, 0x6ee2, 0x4701, { 0xbd, 0x47, 0x8d, 0xdb, 0xf4, 0x25, 0xbb, 0xe5 } }, 2 };
        static const GUID CM = { 0x4d36e96f, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } }, CK = { 0x4d36e96b, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } }, CX = { 0xd61ca365, 0x5af4, 0x4486, { 0x99, 0x8b, 0x9d, 0xb7, 0x34, 0xc6, 0xca, 0x3e } }, CX2 = { 0x05f5cfe2, 0x4733, 0x4950, { 0xa6, 0xbb, 0x07, 0xaa, 0xd0, 0x1a, 0x3a, 0x84 } };
        o.devs.clear(); if (o.radio != 1) return; std::map<unsigned long long, std::pair<ULONG, bool>> cls;      // classe e conexao dos aparelhos comuns, pela API de Bluetooth
        if (HMODULE bp = LoadLibraryExW(L"bthprops.cpl", 0, LOAD_LIBRARY_SEARCH_SYSTEM32)) { auto ff = (HBLUETOOTH_DEVICE_FIND(WINAPI*)(const BLUETOOTH_DEVICE_SEARCH_PARAMS*, BLUETOOTH_DEVICE_INFO*))(void*)GetProcAddress(bp, "BluetoothFindFirstDevice"); auto fn = (BOOL(WINAPI*)(HBLUETOOTH_DEVICE_FIND, BLUETOOTH_DEVICE_INFO*))(void*)GetProcAddress(bp, "BluetoothFindNextDevice"); auto fc = (BOOL(WINAPI*)(HBLUETOOTH_DEVICE_FIND))(void*)GetProcAddress(bp, "BluetoothFindDeviceClose");
            BLUETOOTH_DEVICE_SEARCH_PARAMS p{}; p.dwSize = sizeof p; p.fReturnAuthenticated = p.fReturnRemembered = p.fReturnConnected = TRUE; BLUETOOTH_DEVICE_INFO i{}; i.dwSize = sizeof i; if (ff && fn && fc) if (HBLUETOOTH_DEVICE_FIND h = ff(&p, &i)) { do cls[i.Address.ullLong] = { i.ulClassofDevice, i.fConnected != 0 }; while (fn(h, &i)); fc(h); } FreeLibrary(bp); }
        struct Raw { GUID box, cl; int bat; }; vector<Raw> all; HDEVINFO s = SetupDiGetClassDevsW(0, 0, 0, DIGCF_ALLCLASSES | DIGCF_PRESENT); if (s == INVALID_HANDLE_VALUE) return; SP_DEVINFO_DATA d{}; d.cbSize = sizeof d;
        for (DWORD i = 0; SetupDiEnumDeviceInfo(s, i, &d); i++) {
            Raw r{}; r.bat = -1; r.cl = d.ClassGuid; if (!prop(s, d, BOX, &r.box, 16, 0xD /*GUID*/)) continue; BYTE b = 0; if (prop(s, d, BATT, &b, 1, 3 /*BYTE*/) && b <= 100) r.bat = b; all.push_back(r); wchar_t id[400] = L""; if (!SetupDiGetDeviceInstanceIdW(s, &d, id, 400, 0)) continue;
            bool c1 = !_wcsnicmp(id, L"BTHENUM\\DEV_", 12), le = !_wcsnicmp(id, L"BTHLE\\DEV_", 10); if (!c1 && !le) continue; BtDev v; v.box = r.box; v.addr = wcstoull(id + (c1 ? 12 : 10), 0, 16); wchar_t nm[260] = L""; if (!prop(s, d, NAME, nm, sizeof nm - 2, 0x12 /*STRING*/) || !*nm) continue; v.name = nm;
            signed char on = 0; bool known = prop(s, d, CONN, &on, 1, 0x11 /*BOOLEAN*/); auto it = cls.find(v.addr); v.on = (known && on) || (it != cls.end() && it->second.second); if (it != cls.end()) v.kind = byClass(it->second.first);
            BtDev* same = 0; for (auto& q : o.devs) if (q.addr == v.addr || !memcmp(&q.box, &v.box, 16)) same = &q; if (same) { same->on |= v.on; if (same->kind == G_DEVICE) same->kind = v.kind; } else o.devs.push_back(v);
        }
        SetupDiDestroyDeviceInfoList(s); auto snd = audioBoxes();
        for (auto& v : o.devs) {
            for (auto& g : snd) if (!memcmp(&g, &v.box, 16)) v.audio = true; int k = -1; for (auto& r : all) if (!memcmp(&r.box, &v.box, 16)) { v.bat = std::max(v.bat, r.bat); if (r.cl == CX || r.cl == CX2) k = G_PAD; else if (r.cl == CK && k != G_PAD) k = G_KEY; else if (r.cl == CM && k < 0) k = G_MOUSE; } if (!v.on) v.bat = -1;
            if (v.kind == G_DEVICE) { int n = byName(v.name); v.kind = n != G_DEVICE ? n : k >= 0 ? k : v.audio ? G_HEAD : G_DEVICE; } auto c = kinds.find(v.box); if (v.kind != G_DEVICE) kinds[v.box] = v.kind; else if (c != kinds.end()) v.kind = c->second;      // desligado, lembra o tipo de antes
        }
        std::stable_sort(o.devs.begin(), o.devs.end(), [](const BtDev& a, const BtDev& b) { return a.on != b.on ? a.on : a.name < b.name; });
    }
    void run() {
        CoInitializeEx(0, COINIT_MULTITHREADED);
        for (;;) {
            again = false; int w = want.exchange(-1); BtState n; n.radio = radio(w); if (w >= 0 && w == 1) Sleep(600); GUID g; int a; { std::lock_guard<std::mutex> l(m); g = target; a = ask; ask = 0; } if (a) audioLink(g, a == 1); if (want >= 0) continue;
            scan(n); bool ch; { std::lock_guard<std::mutex> l(m); ch = !(n == st); if (ch) { for (auto& q : n.devs) for (auto& o : st.devs) if (!memcmp(&q.box, &o.box, 16) && !memcmp(&q.box, &busy, 16) && q.on != o.on) busy = GUID{}; } st = n; } if (ch) PostMessageW(to, msg, 0, 0);
            if (again) continue; if (WaitForSingleObject(ev, open ? 2000 : 10000) == WAIT_TIMEOUT && !open) break;      // com o painel aberto, confere a cada 2 s
        }
        CoUninitialize(); alive = false; if (again || open) wake();
    }
    bool linking(const GUID& b) { std::lock_guard<std::mutex> l(m); float t = (float)(GetTickCount64() % 100000000) / 1000; return !memcmp(&b, &busy, 16) && t - busyT < 9; }
};
