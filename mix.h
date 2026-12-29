#pragma once
#include "apps.h"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>
#include <tlhelp32.h>
// Saida de som e volume de cada app. A thread so existe com o painel aberto; fechado ou em jogo, nada disto roda.
struct AudioOut { wstring id, name, maker; int kind = G_SPEAKER; bool cur = false; bool operator==(const AudioOut& o) const { return id == o.id && name == o.name && maker == o.maker && cur == o.cur; } };
struct AppVol { wstring key, name; float vol = 0; bool mute = false; Sprite icon; bool operator==(const AppVol& o) const { return key == o.key && name == o.name && mute == o.mute && std::fabs(vol - o.vol) < .004f; } };
struct MixState { vector<AudioOut> outs; vector<AppVol> apps; bool operator==(const MixState& o) const { return outs == o.outs && apps == o.apps; } };
struct Mixer {
    struct Order { wstring key; float vol; int mute; };
    std::mutex m; MixState st; std::atomic<bool> alive{ false }, open{ false }, again{ false }; HANDLE ev = CreateEventW(0, FALSE, FALSE, 0); HWND to = 0; UINT msg = 0; int iconPx = 22; wstring dev; vector<Order> todo; std::map<wstring, Sprite> pics; std::map<wstring, wstring> names; vector<wstring> seen;
    MixState get() { std::lock_guard<std::mutex> l(m); return st; }
    void wake() { again = true; SetEvent(ev); if (!alive.exchange(true)) std::thread([this] { run(); }).detach(); }
    void show(bool o) { bool was = open.exchange(o); if (o) wake(); else if (was) SetEvent(ev); }
    void use(const wstring& id) { { std::lock_guard<std::mutex> l(m); dev = id; for (auto& o : st.outs) o.cur = o.id == id; } wake(); }
    void volume(const wstring& k, float v) { order({ k, v, 0 }); } void silence(const wstring& k, bool on) { order({ k, -1, on ? 1 : 0 }); }
    void order(Order o) { { std::lock_guard<std::mutex> l(m); for (auto& a : st.apps) if (a.key == o.key) { if (o.vol >= 0) { a.vol = o.vol; a.mute = false; } else a.mute = o.mute; } bool rep = false; for (auto& q : todo) if (q.key == o.key && (q.vol >= 0) == (o.vol >= 0)) { q = o; rep = true; } if (!rep) todo.push_back(o); } wake(); }

    static wstring prop(IPropertyStore* s, const PROPERTYKEY& k) { PROPVARIANT v; PropVariantInit(&v); wstring r; if (SUCCEEDED(s->GetValue(k, &v)) && v.vt == VT_LPWSTR && v.pwszVal) r = v.pwszVal; PropVariantClear(&v); return r; }
    static bool setDefault(const wstring& id) {      // a mesma interface que a tela de som do Windows usa (IPolicyConfig)
        static const CLSID C = { 0x870af99c, 0x171d, 0x4f9e, { 0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9 } }; static const IID I = { 0xf8679f50, 0x850a, 0x41cf, { 0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8 } }; Com<IUnknown> p; if (FAILED(CoCreateInstance(C, 0, CLSCTX_ALL, I, (void**)&p)) || !p.p) return false;
        typedef HRESULT(WINAPI * F)(IUnknown*, LPCWSTR, ERole); F f = (*(F**)p.p)[13]; bool ok = true; for (ERole r : { eConsole, eMultimedia, eCommunications }) ok &= SUCCEEDED(f(p, id.c_str(), r)); return ok;
    }
    static wstring snapName(DWORD pid) { wstring r; HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (h == INVALID_HANDLE_VALUE) return r; PROCESSENTRY32W p{}; p.dwSize = sizeof p; for (BOOL k = Process32FirstW(h, &p); k; k = Process32NextW(h, &p)) if (p.th32ProcessID == pid) { r = p.szExeFile; break; } CloseHandle(h); return r; }      // jogo protegido que nao deixa abrir o processo
    void outputs(IMMDeviceEnumerator* e, MixState& o) {
        static const PROPERTYKEY DESC = { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 2 }, FULL = { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14 }, FACE = { { 0x026e516e, 0xb814, 0x414b, { 0x83, 0xcd, 0x85, 0x6d, 0x6f, 0xef, 0x48, 0x22 } }, 2 }, FORM = { { 0x1da5d803, 0xd492, 0x4edd, { 0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e } }, 0 };
        Com<IMMDeviceCollection> c; Com<IMMDevice> d; UINT n = 0; wstring cur; LPWSTR s = 0; if (SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eConsole, &d)) && SUCCEEDED(d->GetId(&s)) && s) { cur = s; CoTaskMemFree(s); } if (FAILED(e->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &c))) return; c->GetCount(&n);
        for (UINT i = 0; i < n && i < 12; i++) {
            Com<IMMDevice> q; Com<IPropertyStore> p; s = 0; if (FAILED(c->Item(i, &q)) || FAILED(q->GetId(&s)) || !s) continue; AudioOut v; v.id = s; CoTaskMemFree(s); v.cur = v.id == cur; if (SUCCEEDED(q->OpenPropertyStore(STGM_READ, &p))) { v.name = prop(p, DESC); v.maker = prop(p, FACE); if (v.name.empty()) v.name = prop(p, FULL); PROPVARIANT f; PropVariantInit(&f); if (SUCCEEDED(p->GetValue(FORM, &f)) && f.vt == VT_UI4) v.kind = f.ulVal == 3 || f.ulVal == 5 ? G_HEAD : f.ulVal == 9 ? G_SCREEN : G_SPEAKER; PropVariantClear(&f); }
            if (v.maker == v.name) v.maker.clear(); if (v.name.empty()) v.name = TL(L"Sa\u00EDda de som"); o.outs.push_back(v);
        }
    }
    void sessions(IMMDeviceEnumerator* e, MixState& o, const vector<Order>& todo) {
        Com<IMMDevice> d; Com<IAudioSessionManager2> g; Com<IAudioSessionEnumerator> l; int n = 0; if (FAILED(e->GetDefaultAudioEndpoint(eRender, eConsole, &d)) || FAILED(d->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, 0, (void**)&g)) || FAILED(g->GetSessionEnumerator(&l)) || FAILED(l->GetCount(&n))) return;
        for (int i = 0; i < n; i++) {
            Com<IAudioSessionControl> c; Com<IAudioSessionControl2> c2; Com<ISimpleAudioVolume> v; AudioSessionState st; if (FAILED(l->GetSession(i, &c)) || FAILED(c->GetState(&st)) || st == AudioSessionStateExpired || FAILED(c->QueryInterface(__uuidof(IAudioSessionControl2), (void**)&c2)) || FAILED(c->QueryInterface(__uuidof(ISimpleAudioVolume), (void**)&v))) continue;
            AppVol a; DWORD pid = 0; c2->GetProcessId(&pid); wstring exe; if (c2->IsSystemSoundsSession() == S_OK || !pid) { a.key = L"sistema"; a.name = TL(L"Sons do sistema"); } else { exe = exeOf(pid); if (exe.empty()) exe = snapName(pid); if (exe.empty()) continue; a.key = lower(exe); }
            for (auto& t : todo) if (t.key == a.key) { if (t.vol >= 0) { v->SetMasterVolume(t.vol, 0); v->SetMute(FALSE, 0); } else v->SetMute(t.mute != 0, 0); } BOOL mu = 0; v->GetMasterVolume(&a.vol); v->GetMute(&mu); a.mute = mu; bool dup = false; for (auto& q : o.apps) if (q.key == a.key) { q.vol = std::max(q.vol, a.vol); q.mute &= a.mute; dup = true; } if (dup) continue;
            if (!exe.empty()) { auto k = pics.find(a.key); if (k == pics.end()) { App t; t.exe = exe; Apps x; x.iconPx = iconPx; x.srcPx = iconPx; x.zoom = 1; x.loadIcon(t, 0); names[a.key] = t.name.empty() ? stem(exe) : t.name; k = pics.emplace(a.key, std::move(t.src)).first; } a.icon = k->second; a.name = names[a.key]; }
            if (std::find(seen.begin(), seen.end(), a.key) == seen.end()) seen.push_back(a.key); o.apps.push_back(std::move(a));
        }
        std::sort(o.apps.begin(), o.apps.end(), [&](const AppVol& a, const AppVol& b) { bool x = a.key == L"sistema", y = b.key == L"sistema"; return x != y ? y : std::find(seen.begin(), seen.end(), a.key) < std::find(seen.begin(), seen.end(), b.key); });      // a ordem nao pula enquanto o painel esta aberto
    }
    void run() {
        CoInitializeEx(0, COINIT_MULTITHREADED); { Com<IMMDeviceEnumerator> e; bool ok = SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, IID_PPV_ARGS(&e)));
        for (;;) {
            again = false; wstring id; vector<Order> q; { std::lock_guard<std::mutex> l(m); id.swap(dev); q.swap(todo); } if (!id.empty()) setDefault(id); MixState n; if (ok) { outputs(e, n); sessions(e, n, q); } bool ch; { std::lock_guard<std::mutex> l(m); ch = !(n == st) && todo.empty() && dev.empty(); if (ch) st = std::move(n); } if (ch) PostMessageW(to, msg, 0, 0);
            if (again) { Sleep(12); continue; } if (WaitForSingleObject(ev, open ? 1200 : 6000) == WAIT_TIMEOUT && !open) break;
        } } seen.clear(); CoUninitialize(); alive = false; if (again || open) wake();
    }
};
