#pragma once
#include "icons.h"
struct Win { wstring aumid, exe; ULONGLONG born = 0; bool sure = false; };
struct App {
    wstring aumid, exe, name, key, lnk; Com<IShellItem> pin; bool pinned = false; vector<HWND> wins; bool flash = false;
    Sprite src; vector<std::pair<int, Levels>> cut; int uid = 0;      // cut: o icone ja reduzido para o tamanho de cada tela
};
struct IconDone { std::shared_ptr<App> a; Sprite src; wstring name; };
struct Apps {
    vector<std::shared_ptr<App>> list; std::map<HWND, Win> cache; int nextId = 1; int iconPx = 28, srcPx = 0; float zoom = 1.8f; int need() const { return std::clamp((int)std::ceil(iconPx * zoom), 48, 256); } HWND mine = 0;

    static wstring aumidOfWindow(HWND h) {
        static auto f = (HRESULT(WINAPI*)(HWND, REFIID, void**))(void*)GetProcAddress(GetModuleHandleW(L"shell32"), "SHGetPropertyStoreForWindow");
        Com<IPropertyStore> s; wstring r; if (!f || FAILED(f(h, IID_PPV_ARGS(&s))) || !s.p) return r;
        PROPVARIANT v; PropVariantInit(&v); if (SUCCEEDED(s->GetValue(PK_AUMID, &v)) && v.vt == VT_LPWSTR && v.pwszVal) r = v.pwszVal; PropVariantClear(&v); return r;
    }
    static wstring aumidOfProcess(DWORD pid) {
        static auto f = (LONG(WINAPI*)(HANDLE, UINT32*, PWSTR))(void*)GetProcAddress(GetModuleHandleW(L"kernel32"), "GetApplicationUserModelId");
        wstring r; HANDLE p = f ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : 0;
        if (p) { wchar_t b[256]; UINT32 n = 256; if (!f(p, &n, b)) r = b; CloseHandle(p); } return r;
    }
    static wstring fileDesc(const wstring& exe) {
        DWORD z, n = GetFileVersionInfoSizeW(exe.c_str(), &z); if (n) {
            vector<BYTE> b(n); struct { WORD l, c; }* t; UINT k;
            if (GetFileVersionInfoW(exe.c_str(), 0, n, b.data()) && VerQueryValueW(b.data(), L"\\VarFileInfo\\Translation", (void**)&t, &k) && k >= 4) {
                wchar_t q[80]; wsprintfW(q, L"\\StringFileInfo\\%04x%04x\\FileDescription", t->l, t->c); wchar_t* s;
                if (VerQueryValueW(b.data(), q, (void**)&s, &k) && k > 1 && *s) return s;
            }
        }
        return stem(exe);
    }
    static bool isTaskWindow(HWND h) {
        if (!IsWindowVisible(h)) return false;
        LONG ex = GetWindowLongW(h, GWL_EXSTYLE); if ((ex & WS_EX_TOOLWINDOW) && !(ex & WS_EX_APPWINDOW)) return false;
        if ((ex & WS_EX_NOACTIVATE) && !(ex & WS_EX_APPWINDOW)) return false;
        if (GetWindow(h, GW_OWNER) && !(ex & WS_EX_APPWINDOW)) return false;
        if (!GetWindowTextLengthW(h)) return false;
        int cl = 0; DwmGetWindowAttribute(h, 14, &cl, sizeof cl); if (cl) return false;
        wstring c = winClass(h); return c != L"Progman" && c != L"WorkerW" && c != L"Windows.UI.Core.CoreWindow";
    }
    const Win& info(HWND h) {
        Win& w = cache[h]; ULONGLONG now = GetTickCount64(); if (w.sure) return w; if (!w.born) w.born = now;
        DWORD pid = 0; GetWindowThreadProcessId(h, &pid); if (w.exe.empty()) w.exe = exeOf(pid);
        w.aumid = aumidOfWindow(h); if (w.aumid.empty()) w.aumid = aumidOfProcess(pid);
        w.sure = now - w.born > 5000; return w;           // alguns apps definem a identidade logo depois de abrir
    }
    static bool match(const App& a, const Win& w) {
        if (!a.aumid.empty() && !w.aumid.empty()) {
            const wstring &p = a.aumid, &q = w.aumid; if (!_wcsicmp(p.c_str(), q.c_str())) return true;
            size_t n = std::min(p.size(), q.size()); const wstring& lg = p.size() > q.size() ? p : q;     // "Chrome" e "Chrome.UserData.Perfil" sao o mesmo app;
            if (_wcsnicmp(p.c_str(), q.c_str(), n) || lg.size() == n || lg[n] != L'.' || lg.find(L"_crx_") != wstring::npos) return false;   // apps web instalados, nao
        } else if (a.aumid.empty() != w.aumid.empty() && !a.pinned) return false;
        return !a.exe.empty() && !_wcsicmp(a.exe.c_str(), w.exe.c_str());
    }
    void loadIcon(App& a, HWND h) {
        Pix p; Com<IShellItem> it;
        if (!a.aumid.empty() && SUCCEEDED(SHCreateItemFromParsingName((L"shell:AppsFolder\\" + a.aumid).c_str(), 0, IID_PPV_ARGS(&it)))) {
            p = fromItem(it, 256); wchar_t* n = 0; if (a.name.empty() && SUCCEEDED(it->GetDisplayName(SIGDN_NORMALDISPLAY, &n))) { a.name = n; CoTaskMemFree(n); }
        }
        if (!p.w && a.pin.p) p = fromItem(a.pin, 256);
        if (!p.w && !a.exe.empty() && SUCCEEDED(SHCreateItemFromParsingName(a.exe.c_str(), 0, IID_PPV_ARGS(&it)))) p = fromItem(it, 256);
        if (!p.w && !a.exe.empty()) { HICON ic = 0; UINT id; if (PrivateExtractIconsW(a.exe.c_str(), 0, 256, 256, &ic, &id, 1, 0) == 1 && ic) { p = fromIcon(ic); DestroyIcon(ic); } }
        if (!p.w && h) { DWORD_PTR r = 0; SendMessageTimeoutW(h, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 80, &r); if (!r) r = GetClassLongPtrW(h, GCLP_HICON); p = fromIcon((HICON)r); }
        if (!p.w) p = fromIcon(LoadIconW(0, IDI_APPLICATION));
        if (p.w) { a.src = resample(p.px.data(), p.w, p.h, srcPx ? srcPx : need()); a.cut.clear(); }
        if (a.name.empty() && !a.exe.empty()) a.name = fileDesc(a.exe);
    }
    // Buscar o icone pode levar dezenas de milissegundos: vai para outra thread e o app entra na barra quando chega.
    void loadLater(std::shared_ptr<App> a, HWND h) {
        HWND to = mine; int px = iconPx, sp = srcPx ? srcPx : need(); std::thread([a, h, to, px, sp, id = a->aumid, ex = a->exe] {
            CoInitializeEx(0, COINIT_APARTMENTTHREADED); auto* d = new IconDone{ a }; { App t; t.aumid = id; t.exe = ex; Apps l; l.iconPx = px; l.srcPx = sp; l.zoom = 1; l.loadIcon(t, h); d->src = std::move(t.src); d->name = t.name; } CoUninitialize(); if (!PostMessageW(to, WM_APP + 7, 0, (LPARAM)d)) delete d;
        }).detach();
    }
    // ---- apps fixados no Windows ----
    void addPin(IShellItem* it, vector<std::shared_ptr<App>>& out, bool mine = false) {
        auto a = std::make_shared<App>(); a->pinned = true; a->pin.p = it; it->AddRef(); wchar_t* s = 0; wstring path;
        if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &s))) { path = s; CoTaskMemFree(s); s = 0; }
        if (SUCCEEDED(it->GetDisplayName(SIGDN_NORMALDISPLAY, &s))) { a->name = s; CoTaskMemFree(s); s = 0; if (ends(a->name, L".lnk") || ends(a->name, L".exe")) a->name.resize(a->name.size() - 4); }
        Com<IShellItem2> i2; if (SUCCEEDED(it->QueryInterface(IID_PPV_ARGS(&i2))) && SUCCEEDED(i2->GetString(PK_AUMID, &s)) && s) { a->aumid = s; CoTaskMemFree(s); s = 0; }
        if (ends(path, L".lnk")) {
            Com<IShellLinkW> l; Com<IPersistFile> f; wchar_t t[1024] = L"";
            if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_ALL, IID_PPV_ARGS(&l))) && SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&f))) && SUCCEEDED(f->Load(path.c_str(), STGM_READ))) {
                if (SUCCEEDED(l->GetPath(t, 1024, 0, 0)) && *t) { wchar_t e[1024]; ExpandEnvironmentStringsW(t, e, 1024); a->exe = e; }
                Com<IPropertyStore> ps; if (a->aumid.empty() && SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&ps)))) { PROPVARIANT v; PropVariantInit(&v); if (SUCCEEDED(ps->GetValue(PK_AUMID, &v)) && v.vt == VT_LPWSTR) a->aumid = v.pwszVal; PropVariantClear(&v); }
            }
        } else if (ends(path, L".exe")) a->exe = path;
        else if (a->aumid.empty() && SUCCEEDED(it->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &s))) { if (wcschr(s, L'!')) a->aumid = s; CoTaskMemFree(s); }
        if (a->exe.empty() && a->aumid.empty()) return;
        for (auto& o : out) if ((!a->aumid.empty() && !_wcsicmp(o->aumid.c_str(), a->aumid.c_str())) || (a->aumid.empty() && o->aumid.empty() && !_wcsicmp(o->exe.c_str(), a->exe.c_str())) || (mine && !a->exe.empty() && (a->aumid.empty() || o->aumid.empty()) && !_wcsicmp(o->exe.c_str(), a->exe.c_str()))) return;      // mine: ja fixado pelo Windows, nao repete
        out.push_back(a);
    }
    vector<std::shared_ptr<App>> readPins() {
        vector<std::shared_ptr<App>> out; DWORD n = 0; const wchar_t* K = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Taskband";
        if (!RegGetValueW(HKEY_CURRENT_USER, K, L"FavoritesResolve", RRF_RT_REG_BINARY, 0, 0, &n) && n) {
            vector<BYTE> b(n); static const BYTE sig[20] = { 0x4C, 0, 0, 0, 1, 0x14, 2, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46 };
            if (!RegGetValueW(HKEY_CURRENT_USER, K, L"FavoritesResolve", RRF_RT_REG_BINARY, 0, b.data(), &n))
                for (size_t i = 0; i + 76 < n; i++) if (!memcmp(&b[i], sig, 20)) {       // cada fixado e um atalho gravado em sequencia
                    Com<IStream> st; st.p = SHCreateMemStream(&b[i], n - i); Com<IShellLinkW> l; Com<IPersistStream> ps; PIDLIST_ABSOLUTE id = 0; Com<IShellItem> it;
                    if (st.p && SUCCEEDED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_ALL, IID_PPV_ARGS(&l))) && SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&ps))) && SUCCEEDED(ps->Load(st)) && SUCCEEDED(l->GetIDList(&id)) && id) {
                        if (SUCCEEDED(SHCreateItemFromIDList(id, IID_PPV_ARGS(&it)))) addPin(it, out); CoTaskMemFree(id);
                    }
                    i += 75;
                }
        }
        if (out.empty()) {
            wchar_t d[MAX_PATH]; ExpandEnvironmentStringsW(L"%APPDATA%\\Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar\\", d, MAX_PATH);
            WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((wstring(d) + L"*.lnk").c_str(), &f);
            if (h != INVALID_HANDLE_VALUE) { do { Com<IShellItem> it; if (SUCCEEDED(SHCreateItemFromParsingName((wstring(d) + f.cFileName).c_str(), 0, IID_PPV_ARGS(&it)))) addPin(it, out); } while (FindNextFileW(h, &f)); FindClose(h); }
        }
        wstring d = pinDir(); WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"*.lnk").c_str(), &f);      // os que a pessoa fixou por aqui vem depois dos do Windows
        if (h != INVALID_HANDLE_VALUE) { do { Com<IShellItem> it; size_t n0 = out.size(); if (SUCCEEDED(SHCreateItemFromParsingName((d + f.cFileName).c_str(), 0, IID_PPV_ARGS(&it)))) addPin(it, out, true); if (out.size() > n0) out.back()->lnk = d + f.cFileName; } while (FindNextFileW(h, &f)); FindClose(h); }
        return out;
    }
    // ---- fixados pela propria pessoa, no LucidIsland: atalhos comuns em uma pasta ----
    // (o Windows 11 nao deixa um programa fixar outro na barra dele)
    static const wstring& pinDir() { static wstring d; if (d.empty()) { wchar_t b[MAX_PATH]; ExpandEnvironmentStringsW(L"%APPDATA%\\LucidIsland\\pins\\", b, MAX_PATH); d = b; } return d; }
    static HRESULT makeLink(const wstring& file, const wstring& exe, const wstring& aumid, const wstring& note = L"", bool plain = false) {      // plain: aponta para o arquivo, mesmo com identidade
        Com<IShellLinkW> l; Com<IPersistFile> f; Com<IShellItem> it; PIDLIST_ABSOLUTE id = 0; HRESULT h = CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)); if (FAILED(h)) return h;
        bool shop = !plain && !aumid.empty() && SUCCEEDED(SHCreateItemFromParsingName((L"shell:AppsFolder\\" + aumid).c_str(), 0, IID_PPV_ARGS(&it))) && SUCCEEDED(SHGetIDListFromObject(it, &id)) && id && SUCCEEDED(l->SetIDList(id)); if (id) CoTaskMemFree(id);      // apps da loja e apps web so abrem certo pela pasta de aplicativos
        if (!shop) { if (exe.empty()) return E_INVALIDARG; if (FAILED(h = l->SetPath(exe.c_str()))) return h; l->SetWorkingDirectory(exe.substr(0, exe.find_last_of(L'\\')).c_str()); if (plain) l->SetIconLocation(exe.c_str(), 0); } if (!note.empty()) l->SetDescription(note.c_str());
        if (!aumid.empty()) { Com<IPropertyStore> p; PROPVARIANT v; PropVariantInit(&v); v.vt = VT_LPWSTR; v.pwszVal = (wchar_t*)aumid.c_str(); if (SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&p))) && SUCCEEDED(p->SetValue(PK_AUMID, v))) p->Commit(); }
        if (FAILED(h = l->QueryInterface(IID_PPV_ARGS(&f)))) return h; return f->Save(file.c_str(), TRUE);
    }
    static bool fix(App& a) {
        wstring d = pinDir(), n; CreateDirectoryW(d.substr(0, d.size() - 1).c_str(), 0); for (wchar_t c : a.name.empty() ? stem(a.exe) : a.name) n += c < 32 || wcschr(L"\\/:*?\"<>|", c) ? L' ' : c; n = n.substr(0, 60); while (!n.empty() && (n.back() == L' ' || n.back() == L'.')) n.pop_back(); if (n.empty()) n = L"App";
        wstring f = d + n + L".lnk"; for (int i = 2; GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES && i < 50; i++) f = d + n + L" " + std::to_wstring(i) + L".lnk"; if (FAILED(makeLink(f, a.exe, a.aumid))) return false; a.lnk = f; a.pinned = true; if (FAILED(SHCreateItemFromParsingName(f.c_str(), 0, IID_PPV_ARGS(&a.pin)))) a.pin = Com<IShellItem>(); return true;
    }
    static void unfix(App& a) { DeleteFileW(a.lnk.c_str()); a.lnk.clear(); a.pinned = false; a.pin = Com<IShellItem>(); }
    // ---- ordem escolhida pela pessoa, arrastando; vazia = a ordem do Windows ----
    vector<wstring> order; static wstring keyOf(const App& a) { return lower(a.aumid.empty() ? a.exe : a.aumid); }
    void sort() { if (order.empty()) return; auto at = [&](const std::shared_ptr<App>& a) { return std::find(order.begin(), order.end(), keyOf(*a)) - order.begin(); }; std::stable_sort(list.begin(), list.end(), [&](auto& a, auto& b) { return at(a) < at(b); }); }
    void arrange(const vector<wstring>& seen) {      // seen: os que aparecem na ilha, ja na ordem nova; quem esta fechado continua ao lado do mesmo vizinho
        if (order.empty()) for (auto& a : list) order.push_back(keyOf(*a)); vector<wstring> n = seen; for (size_t i = 0; i < order.size(); i++) { if (std::find(n.begin(), n.end(), order[i]) != n.end()) continue; size_t p = 0; for (size_t j = i; j-- > 0;) { auto f = std::find(n.begin(), n.end(), order[j]); if (f != n.end()) { p = f - n.begin() + 1; break; } } n.insert(n.begin() + p, order[i]); }
        if (n.size() > 80) n.resize(80); order = n; sort();
    }
    void setPins() {
        auto pins = readPins(); vector<std::shared_ptr<App>> n;
        for (auto& p : pins) {
            std::shared_ptr<App> keep; for (auto& o : list) if (o->pinned && o->aumid == p->aumid && o->exe == p->exe) keep = o;
            if (!keep) { keep = p; keep->uid = nextId++; loadIcon(*keep, 0); } keep->lnk = p->lnk; n.push_back(keep);
        }
        list = n; refresh();
    }
    void resize(int px, float z) { if (px == iconPx && z == zoom) return; iconPx = px; zoom = z; recut(); }
    void recut() { for (auto& a : list) a->cut.clear(); }
    Levels levels(App& a, int px) { for (auto& c : a.cut) if (c.first == px) return c.second; if (!a.src.ok()) return nullptr; auto l = iconLevels(a.src, px, zoom); a.cut.emplace_back(px, l); return l; }
    void sharpen() { if (need() > srcPx) { srcPx = need(); reloadIcons(); } }      // so relê os icones quando ficam maiores do que a copia guardada
    void reloadIcons() { for (auto& a : list) loadIcon(*a, a->wins.empty() ? 0 : a->wins[0]); }
    bool refresh() {     // true se algo mudou
        vector<HWND> all; EnumWindows([](HWND h, LPARAM l) -> BOOL { if (isTaskWindow(h)) ((vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&all);
        for (auto i = cache.begin(); i != cache.end();) i = IsWindow(i->first) ? std::next(i) : cache.erase(i);
        bool ch = false; std::map<App*, vector<HWND>> now; vector<std::shared_ptr<App>> n = list;
        for (HWND h : all) {
            const Win& w = info(h); App* f = 0;
            for (auto& a : n) if (std::find(a->wins.begin(), a->wins.end(), h) != a->wins.end() && match(*a, w)) f = a.get();
            if (!f) for (auto& a : n) if (match(*a, w)) { f = a.get(); break; }
            if (!f) { auto a = std::make_shared<App>(); a->aumid = w.aumid; a->exe = w.exe; a->uid = nextId++; a->name = winText(h); loadLater(a, h); n.push_back(a); f = a.get(); }
            now[f].push_back(h);
        }
        vector<std::shared_ptr<App>> keep;
        for (auto& a : n) {
            auto& v = now[a.get()]; vector<HWND> ord; for (HWND h : a->wins) if (std::find(v.begin(), v.end(), h) != v.end()) ord.push_back(h);
            for (HWND h : v) if (std::find(ord.begin(), ord.end(), h) == ord.end()) ord.push_back(h);
            if (ord != a->wins) { a->wins = ord; ch = true; } if (a->pinned || !ord.empty()) keep.push_back(a);
        }
        if (keep.size() != list.size()) ch = true; list = keep; sort(); return ch;
    }
    static void show(HWND h) {
        if (IsIconic(h)) ShowWindowAsync(h, SW_RESTORE); HWND p = GetLastActivePopup(h); SetForegroundWindow(p && IsWindowVisible(p) ? p : h);
    }
    static void launch(const App& a) {
        wstring f; wchar_t* s = 0;
        if (a.pin.p && SUCCEEDED(a.pin->GetDisplayName(SIGDN_FILESYSPATH, &s))) { f = s; CoTaskMemFree(s); }
        if (f.empty() && !a.aumid.empty() && (a.pin.p || a.aumid.find(L'!') != wstring::npos || a.exe.empty())) f = L"shell:AppsFolder\\" + a.aumid;
        if (f.empty()) f = a.exe; if (f.empty()) return;
        AllowSetForegroundWindow(ASFW_ANY);
        std::thread([f] { CoInitializeEx(0, COINIT_APARTMENTTHREADED); ShellExecuteW(0, 0, f.c_str(), 0, 0, SW_SHOWNORMAL); CoUninitialize(); }).detach();
    }
};
