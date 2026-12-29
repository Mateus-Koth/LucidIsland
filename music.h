#pragma once
// O que esta tocando no computador. Spotify, navegadores e outros contam ao Windows, e o Windows conta aqui (Windows.Media.Control).
// Uma thread cuida disso e passa o tempo dormindo: so acorda quando a musica muda, para ou comeca. Com a opcao desligada, nada disto e carregado.
#include <inspectable.h>
#include <hstring.h>
#include <asyncinfo.h>
struct Song { bool on = false, playing = false, next = false, prev = false, toggle = false; wstring title, artist, app; double pos = 0, len = 0, at = 0, rate = 1; int art = 0; std::shared_ptr<Sprite> cover;
    double now(double t) const { return len <= 0 ? 0 : std::clamp(pos + (playing ? (t - at) * rate : 0), 0., len); } };
#ifdef MUS_LOG
static void musNote(const char* what, DWORD v = 0) { wchar_t b[1100]; GetModuleFileNameW(0, b, 1024); if (wchar_t* s = wcsrchr(b, L'\\')) wcscpy(s + 1, L"musica.log"); HANDLE f = CreateFileW(b, FILE_APPEND_DATA, FILE_SHARE_READ, 0, OPEN_ALWAYS, 0, 0); if (f == INVALID_HANDLE_VALUE) return; if (GetFileSize(f, 0) < 60000) { char l[200]; SYSTEMTIME t; GetLocalTime(&t); int n = wsprintfA(l, "%02d:%02d:%02d %s %08lx\r\n", t.wHour, t.wMinute, t.wSecond, what, v); DWORD w; WriteFile(f, l, n, &w, 0); } CloseHandle(f); }      // so na copia de teste; nunca anota o nome da musica
#else
static void musNote(const char*, DWORD = 0) {}
#endif
// ---- interfaces do Windows, na ordem exata do Windows.Media.Control ----
#define M(n, ...) virtual HRESULT STDMETHODCALLTYPE n(__VA_ARGS__) = 0;
struct MusAsync : IInspectable { M(put_Completed, IUnknown*) M(get_Completed, IUnknown**) M(GetResults, void*) };
struct MusTime : IInspectable { M(Start, INT64*) M(End, INT64*) M(MinSeek, INT64*) M(MaxSeek, INT64*) M(Position, INT64*) M(Updated, INT64*) };
struct MusCtl : IInspectable { M(Play, boolean*) M(Pause, boolean*) M(Stop, boolean*) M(Record, boolean*) M(Forward, boolean*) M(Rewind, boolean*) M(Next, boolean*) M(Previous, boolean*) M(Up, boolean*) M(Down, boolean*) M(Toggle, boolean*) M(Shuffle, boolean*) M(Repeat, boolean*) M(Rate, boolean*) M(Seek, boolean*) };
struct MusInfo : IInspectable { M(Controls, MusCtl**) M(Status, INT32*) M(Type, IUnknown**) M(Repeat, IUnknown**) M(Rate, IUnknown**) M(Shuffle, IUnknown**) };
struct MusRef : IInspectable { M(OpenReadAsync, MusAsync**) };
struct MusProps : IInspectable { M(Title, HSTRING*) M(Subtitle, HSTRING*) M(AlbumArtist, HSTRING*) M(Artist, HSTRING*) M(Album, HSTRING*) M(Track, INT32*) M(Genres, IUnknown**) M(Tracks, INT32*) M(Type, IUnknown**) M(Thumbnail, MusRef**) };
struct MusSession : IInspectable {
    M(App, HSTRING*) M(Properties, MusAsync**) M(Timeline, MusTime**) M(Info, MusInfo**) M(Play, MusAsync**) M(Pause, MusAsync**) M(Stop, MusAsync**) M(Record, MusAsync**) M(Forward, MusAsync**) M(Rewind, MusAsync**) M(Next, MusAsync**) M(Previous, MusAsync**) M(Up, MusAsync**) M(Down, MusAsync**) M(Toggle, MusAsync**)
    M(SetRepeat, INT32, MusAsync**) M(SetRate, double, MusAsync**) M(SetShuffle, boolean, MusAsync**) M(SetPosition, INT64, MusAsync**) M(addTimeline, IUnknown*, INT64*) M(delTimeline, INT64) M(addPlayback, IUnknown*, INT64*) M(delPlayback, INT64) M(addMedia, IUnknown*, INT64*) M(delMedia, INT64)
};
struct MusList : IInspectable { M(GetAt, UINT32, MusSession**) M(Size, UINT32*) };
struct MusManager : IInspectable { M(Current, MusSession**) M(All, MusList**) M(addCurrent, IUnknown*, INT64*) M(delCurrent, INT64) M(addSessions, IUnknown*, INT64*) M(delSessions, INT64) };
struct MusStatics : IInspectable { M(RequestAsync, MusAsync**) };
#undef M
static const IID MUS_STATICS = { 0x2050c4ee, 0x11a0, 0x57de, { 0xae, 0xd7, 0xc9, 0x7c, 0x70, 0x33, 0x82, 0x45 } }, MUS_CURRENT = { 0x228bd0ed, 0x1fa2, 0x5e9b, { 0xa6, 0xec, 0x42, 0x56, 0x61, 0x73, 0x10, 0x3b } }, MUS_SESSIONS = { 0x2e2a8630, 0xdc8c, 0x530a, { 0x97, 0x46, 0xbc, 0x98, 0x4d, 0x4b, 0x02, 0x9e } }, MUS_PLAYBACK = { 0x2bdf1426, 0xd41f, 0x5896, { 0x89, 0x7f, 0xef, 0xc0, 0xb0, 0xfa, 0x73, 0x92 } }, MUS_MEDIA = { 0x0f2ce2b7, 0xafa7, 0x5ed0, { 0x8c, 0xb6, 0x8c, 0x40, 0xcf, 0x9b, 0x3a, 0x5f } };
static std::atomic<int> musHeard{ 0 };      // quantos avisos ja chegaram: enquanto for zero, a thread confere sozinha de tempos em tempos
struct MusEvent final : IUnknown {      // aviso do Windows: so marca o que mudou e acorda a thread. Invoke tem que ser a quarta funcao virtual, logo depois das tres do IUnknown: nada de destrutor virtual aqui
    LONG refs = 1; IID iid; HANDLE ev; std::atomic<bool>& flag; MusEvent(const IID& i, HANDLE e, std::atomic<bool>& f) : iid(i), ev(e), flag(f) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** p) override { static const IID AGILE = { 0x94ea2b94, 0xe9cc, 0x49e0, { 0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90 } }; if (r == IID_IUnknown || r == iid || r == AGILE) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs); } ULONG STDMETHODCALLTYPE Release() override { LONG n = InterlockedDecrement(&refs); if (!n) delete this; return n; }
    virtual HRESULT STDMETHODCALLTYPE Invoke(IUnknown*, IUnknown*) { if (!musHeard++) musNote("primeiro aviso chegou"); flag = true; SetEvent(ev); return S_OK; }
};
struct MusRt {      // funcoes do WinRT, carregadas so quando a opcao esta ligada
    HMODULE c = LoadLibraryExW(L"combase.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), h = LoadLibraryExW(L"shcore.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32);
    template <class F> static F fn(HMODULE m, const char* n) { return m ? (F)(void*)GetProcAddress(m, n) : nullptr; }
    HRESULT(WINAPI* init)(int) = fn<decltype(init)>(c, "RoInitialize"); void(WINAPI* uninit)() = fn<decltype(uninit)>(c, "RoUninitialize"); HRESULT(WINAPI* factory)(HSTRING, REFIID, void**) = fn<decltype(factory)>(c, "RoGetActivationFactory");
    HRESULT(WINAPI* make)(const wchar_t*, UINT32, HSTRING*) = fn<decltype(make)>(c, "WindowsCreateString"); const wchar_t*(WINAPI* raw)(HSTRING, UINT32*) = fn<decltype(raw)>(c, "WindowsGetStringRawBuffer"); HRESULT(WINAPI* del)(HSTRING) = fn<decltype(del)>(c, "WindowsDeleteString");
    HRESULT(WINAPI* stream)(IUnknown*, REFIID, void**) = fn<decltype(stream)>(h, "CreateStreamOverRandomAccessStream"); bool ok() const { return init && uninit && factory && make && raw && del && stream; }
    wstring take(HSTRING s) const { UINT32 n = 0; const wchar_t* p = raw(s, &n); wstring r(p ? p : L"", p ? n : 0); del(s); return r; }
};
// ---- de onde vem ----
// O Windows so diz "e o navegador", nunca o site. O YouTube se entrega por tres sinais: o nome da janela, o nome do site quando a pagina nao manda artista, e a capa, sempre de 320 x 180 (o Opera reduz para 150 de largura).
struct Source {
    enum { UNKNOWN, YOUTUBE, OTHER };
    static wstring flat(const wstring& t) { wstring o; for (wchar_t c : lower(t)) { if (c == 0x200b || c == 0x200e || c == 0x200f || c == 0xfeff || (c >= 0x202a && c <= 0x202e)) continue; if (c == 0xa0 || c < 33) c = L' '; if (c != L' ' || (!o.empty() && o.back() != L' ')) o += c; } while (!o.empty() && o.back() == L' ') o.pop_back(); return o; }
    static bool browser(const wstring& app) {
        wstring a = lower(app); for (auto n : { L"chrome", L"msedge", L"microsoftedge", L"firefox", L"opera", L"brave", L"vivaldi", L"chromium", L"_crx_", L"thorium", L"librewolf", L"waterfox", L"zen.exe", L"floorp", L"yandex", L"comet", L"thebrowsercompany" }) if (a.find(n) != wstring::npos) return true;
        return a.size() == 16 && a.find_first_not_of(L"0123456789abcdef") == wstring::npos;      // o Firefox instalado se apresenta com um codigo
    }
    static wstring name(wstring w) { if (!w.empty() && w[0] == L'(') { size_t e = w.find(L") "); if (e != wstring::npos && e < 7 && w.find_first_not_of(L"0123456789+", 1) == e) w.erase(0, e + 2); } return w; }      // "(3) Titulo": tira o contador de avisos
    static int find(const Song& s, int w, int h, bool last) {      // last: a capa ja e a desta musica, e nao a da anterior
        wstring t = flat(s.title), a = flat(s.artist); bool web = browser(s.app), art = web && ((w == 320 && h == 180) || (w == 150 && h >= 83 && h <= 85)); if (a.find(L"music.youtube.com") != wstring::npos) return OTHER; if (web && a.find(L"youtube.com") != wstring::npos) return YOUTUBE; if (lower(s.app).find(L"spotify") != wstring::npos) return OTHER;
        struct Look { wstring t; bool yt = false, tune = false, some = false, any = false; } k; k.t = t;
        EnumWindows([](HWND x, LPARAM p) -> BOOL { auto& k = *(Look*)p; wchar_t c[40], b[600]; if (!IsWindowVisible(x) || !GetClassNameW(x, c, 40) || (wcsncmp(c, L"Chrome_WidgetWin_", 17) && wcscmp(c, L"MozillaWindowClass")) || !GetWindowTextW(x, b, 600)) return TRUE;
            wstring n = name(flat(b)), y = L" - youtube"; auto cut = [&](size_t e) { return n.compare(e, 6, L" music") != 0; }; size_t e = n.find(y); if (e != wstring::npos && cut(e + y.size())) k.any = true; if (n.find(L"youtube music") != wstring::npos) k.tune = true; if (k.t.empty()) return TRUE;
            if (n.compare(0, k.t.size(), k.t)) { if (!n.compare(0, 10, L"youtube - ") && !n.compare(10, k.t.size(), k.t)) k.yt = true; return TRUE; }
            if (!n.compare(k.t.size(), y.size(), y)) { if (cut(k.t.size() + y.size())) k.yt = true; } else k.some = true; return TRUE; }, (LPARAM)&k);
        if (k.yt) return YOUTUBE; if (!web) return OTHER; if (k.tune) return OTHER; if (art) return YOUTUBE; if (k.some || (last && w && w == h)) return OTHER; return last && k.any && !w ? YOUTUBE : UNKNOWN;
    }
};
struct Music {
    enum { TOGGLE = 1, NEXT, PREV }; std::mutex m; Song st; HANDLE ev = CreateEventW(0, FALSE, FALSE, 0); std::atomic<bool> noYt{ false }, want{ false }, alive{ false }, open{ false }, swap{ false }, play{ false }, media{ false }; std::atomic<int> cmd{ 0 }; HWND to = 0; UINT msg = 0;
    Song get() { std::lock_guard<std::mutex> l(m); return st; }
    void wake() { SetEvent(ev); if (want && !alive.exchange(true)) std::thread([this] { run(); }).detach(); }
    void show(bool on) { if (want.exchange(on) != on) wake(); }
    void watch(bool on) { if (open.exchange(on) != on && on) { play = true; wake(); } }      // tocador aberto: acompanha a posicao
    void filter(bool on) { if (noYt.exchange(on) != on && alive) { swap = true; SetEvent(ev); } }      // esconder o que vem do YouTube
    void order(int c) { cmd = c; wake(); }
    void tell(const Song& s) { bool ch; { std::lock_guard<std::mutex> l(m); ch = s.on != st.on || s.playing != st.playing || s.title != st.title || s.artist != st.artist || s.app != st.app || s.next != st.next || s.prev != st.prev || s.toggle != st.toggle || s.art != st.art || std::fabs(s.now(secs()) - st.now(secs())) > 1.5 || s.len != st.len; if (ch) st = s; } if (ch) PostMessageW(to, msg, 0, 0); }
    static bool done(MusAsync* a, DWORD ms = 4000) {      // espera a resposta (sempre fora da thread que desenha)
        Com<IAsyncInfo> i; if (!a || FAILED(a->QueryInterface(IID_PPV_ARGS(&i))) || !i.p) return false; for (ULONGLONG t = GetTickCount64();; Sleep(4)) { AsyncStatus s = (AsyncStatus)0; if (FAILED(i->get_Status(&s))) return false; if ((int)s) return (int)s == 1; if (GetTickCount64() - t > ms) return false; }
    }
    struct Art { uint64_t key = 0; int w = 0, h = 0; std::shared_ptr<Sprite> pic; };
    static std::shared_ptr<Sprite> picture(const MusRt& rt, MusRef* r, bool spotify, int& W, int& H, Art& old) {      // a capa, quadrada, em 192 px
        Com<MusAsync> a; Com<IUnknown> s; Com<IStream> f; if (!r || FAILED(r->OpenReadAsync(&a)) || !done(a) || FAILED(a->GetResults((void**)&s)) || !s.p || FAILED(rt.stream(s, IID_PPV_ARGS(&f))) || !f.p) return nullptr;
        uint64_t key = 0; Com<IStream> mem; STATSTG z{}; if (SUCCEEDED(f->Stat(&z, STATFLAG_NONAME)) && z.cbSize.QuadPart > 0 && z.cbSize.QuadPart < 16 << 20) {      // o app manda a mesma capa varias vezes por musica: se os bytes sao os mesmos, aproveita a que ja esta pronta
            vector<BYTE> d((size_t)z.cbSize.QuadPart); ULONG n = 0, g = 0; while (n < d.size() && SUCCEEDED(f->Read(d.data() + n, (ULONG)d.size() - n, &g)) && g) n += g; if (n == d.size()) { key = 14695981039346656037ull ^ n ^ (spotify ? 1 : 0); size_t i = 0; for (; i + 8 <= n; i += 8) { uint64_t v; memcpy(&v, &d[i], 8); key = (key ^ v) * 1099511628211ull; key ^= key >> 29; } for (; i < n; i++) key = (key ^ d[i]) * 1099511628211ull; }
            if (key && key == old.key && old.pic) { W = old.w; H = old.h; return old.pic; } if (key) mem.p = SHCreateMemStream(d.data(), n); if (!mem.p) { LARGE_INTEGER s0{}; f->Seek(s0, STREAM_SEEK_SET, 0); }
        }
        Gdiplus::Bitmap b(mem.p ? mem.p : f.p); float w = b.GetWidth(), h = b.GetHeight(), q = std::min(w, h); W = (int)w; H = (int)h; if (b.GetLastStatus() != Gdiplus::Ok || q < 8) return nullptr; float x = (w - q) / 2, y = (h - q) / 2; Gdiplus::Color e; if (spotify && w == 300 && h == 300 && b.GetPixel(6, 150, &e) == Gdiplus::Ok && e.GetA() < 16) { x = 33; y = 0; q = 234; }      // o Spotify manda a capa dentro de uma moldura transparente
        auto o = std::make_shared<Sprite>(); o->w = o->h = 192; o->px.assign(192 * 192, 0); { Gdiplus::Bitmap d(192, 192, 192 * 4, PixelFormat32bppPARGB, (BYTE*)o->px.data()); Gdiplus::Graphics g(&d); g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf); g.Clear(Gdiplus::Color(255, 40, 42, 50)); g.DrawImage(&b, Gdiplus::RectF(0, 0, 192, 192), x, y, q, q, Gdiplus::UnitPixel); g.Flush(Gdiplus::FlushIntentionSync); } old = { key, W, H, o }; return o;
    }
#ifndef MUS_OPEN
#define MUS_OPEN(rt, man) openReal(rt, man)
#endif
    static bool openReal(const MusRt& rt, Com<MusManager>& man) {
        HSTRING n = 0; static const wchar_t C[] = L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager"; if (FAILED(rt.make(C, (UINT32)wcslen(C), &n))) return false; Com<MusStatics> f; HRESULT h = rt.factory(n, MUS_STATICS, (void**)&f); rt.del(n); musNote("fabrica", h); if (FAILED(h) || !f.p) return false;
        Com<MusAsync> a; h = f->RequestAsync(&a); musNote("pedido", h); if (FAILED(h) || !done(a)) { musNote("pedido sem resposta"); return false; } h = a->GetResults((void**)&man); musNote("gerente", h); return SUCCEEDED(h) && man.p;
    }
    void run() {
        MusRt rt; if (!rt.ok()) { musNote("sem WinRT"); return; } rt.init(1);      // alive continua ligado: nao adianta tentar de novo
        for (int n = 0; want && n < 15; n++) { Com<MusManager> man; if (MUS_OPEN(rt, man)) { follow(rt, man); break; } WaitForSingleObject(ev, 20000); }      // logo depois de ligar o PC o servico pode demorar
        rt.uninit(); tell(Song()); alive = false; if (want) wake();
    }
    void follow(const MusRt& rt, MusManager* man) {
        INT64 t0 = 0, t1 = 0, t2 = 0, t3 = 0; Com<MusEvent> e0, e1, e2, e3; e3.p = new MusEvent(MUS_SESSIONS, ev, swap); e0.p = new MusEvent(MUS_CURRENT, ev, swap); e1.p = new MusEvent(MUS_PLAYBACK, ev, play); e2.p = new MusEvent(MUS_MEDIA, ev, media); HRESULT h = man->addCurrent(e0, &t0); musNote("aviso de troca", h); h = man->addSessions(e3, &t3); musNote("aviso de apps", h);
        Com<MusSession> ses; Song s; wstring cur; int tries = 0, arts = 0, site = 0, was = 0, W = 0, H = 0; INT32 state = 0; bool alt = false; ULONGLONG again = 0; Art art; swap = true;
        auto drop = [&] { if (ses.p) { if (t1) ses->delPlayback(t1); if (t2) ses->delMedia(t2); } t1 = t2 = 0; ses = Com<MusSession>(); };
        auto take = [&](const Com<MusSession>& c) {      // passa a seguir este app
            drop(); s = Song(); tries = site = was = W = H = 0; again = 0; ses = c; if (!ses.p) { musNote("nada tocando"); return; } HRESULT a = ses->addPlayback(e1, &t1), b = ses->addMedia(e2, &t2); musNote("sessao", a ? a : b); HSTRING q = 0; if (SUCCEEDED(ses->App(&q))) s.app = rt.take(q); musNote("e navegador", Source::browser(s.app)); play = media = true;
        };
        auto other = [&](Com<MusSession>& o) {      // o YouTube esta escondido: tem outro app tocando ao mesmo tempo?
            Com<MusList> l; UINT32 n = 0; if (FAILED(man->All(&l)) || !l.p || FAILED(l->Size(&n))) return false; for (UINT32 i = 0; i < n && i < 16; i++) { Com<MusSession> c; Com<MusInfo> f; HSTRING q = 0; INT32 k = 0; if (SUCCEEDED(l->GetAt(i, &c)) && c.p && SUCCEEDED(c->App(&q)) && rt.take(q) != cur && SUCCEEDED(c->Info(&f)) && f.p && SUCCEEDED(f->Status(&k)) && k == 4) { o = c; return true; } } return false;
        };
        while (want) {
            if (swap.exchange(false)) { Com<MusSession> c; if (FAILED(man->Current(&c))) c = Com<MusSession>(); take(c); cur = s.app; alt = false; }
            if (int c = cmd.exchange(0)) if (ses.p) { Com<MusAsync> a; h = c == NEXT ? ses->Next(&a) : c == PREV ? ses->Previous(&a) : ses->Toggle(&a); musNote("botao", h); play = true; if (c != TOGGLE) { tries = 0; again = GetTickCount64() + 350; } }
            if (again && GetTickCount64() >= again) { again = 0; media = true; } if (ses.p) {
                if (play.exchange(false) || open) {
                    Com<MusInfo> i; Com<MusCtl> c; Com<MusTime> t; INT32 k = 0; h = ses->Info(&i); if (SUCCEEDED(h) && i.p) { i->Status(&k); state = k; s.playing = k == 4; if (SUCCEEDED(i->Controls(&c)) && c.p) { boolean a = 0, b = 0, d = 0; c->Next(&a); c->Previous(&b); c->Toggle(&d); s.next = a; s.prev = b; s.toggle = d; } } else musNote("estado", h);
                    INT64 a = 0, b = 0, p = 0, u = 0; if (SUCCEEDED(ses->Timeline(&t)) && t.p && SUCCEEDED(t->Position(&p)) && SUCCEEDED(t->End(&b))) { t->Start(&a); t->Updated(&u); FILETIME f; GetSystemTimeAsFileTime(&f); INT64 n = (INT64)f.dwHighDateTime << 32 | f.dwLowDateTime; double old = u > 0 && n > u ? (n - u) / 1e7 : 0; if (old > 36000) old = 0; s.pos = (p - a) / 1e7; s.len = (b - a) / 1e7; s.at = secs() - (s.playing ? old : 0); } s.on = k == 4 || k == 5 || k == 2 || k == 1;
                }
                if (media.exchange(false)) {
                    musNote("lendo a musica", tries);
                    Com<MusAsync> a; Com<MusProps> p; h = ses->Properties(&a); if (SUCCEEDED(h) && done(a) && SUCCEEDED(h = a->GetResults((void**)&p)) && p.p) {
                        HSTRING q = 0; wstring o = s.title + L"\n" + s.artist; if (SUCCEEDED(p->Title(&q))) s.title = rt.take(q); if (SUCCEEDED(p->Artist(&q))) s.artist = rt.take(q); if (s.artist.empty() && SUCCEEDED(p->AlbumArtist(&q))) s.artist = rt.take(q); if (o != s.title + L"\n" + s.artist) { tries = W = H = 0; if (site) was = site; site = 0; }
                        Com<MusRef> r; p->Thumbnail(&r); auto pic = picture(rt, r, lower(s.app).find(L"spotify") != wstring::npos, W, H, art); musNote("capa", W << 16 | H); bool fresh = pic && pic != s.cover && (!s.cover || pic->px != s.cover->px); if (fresh) { s.cover = pic; s.art = ++arts; } else if (!pic && s.cover && !tries) { s.cover = nullptr; s.art = ++arts; } if (!pic) musNote("capa ainda nao veio");
                        if (fresh && tries) tries = 3; if (tries < 3) { tries++; again = GetTickCount64() + (tries == 1 ? 400 : 1500); } else again = 0;      // muitos apps mandam o nome antes e a capa um pouco depois
                    } else musNote("dados da musica", h);
                }
            }
            if (alt && (state == 5 || state == 3 || state == 0)) { swap = true; continue; }      // o segundo app parou: volta para o que o Windows aponta
            bool hold = false, hide = false; if (noYt && ses.p) {
                int r = Source::find(s, W, H, tries > 1 || !again), old = site; if (r) site = r; else if (!site && !again) site = was ? was : Source::OTHER; if (site != old) musNote("origem", site);
                hold = !site; hide = site == Source::YOUTUBE || (s.title.empty() && Source::browser(s.app)); Com<MusSession> two; if (hide && !alt && other(two)) { musNote("outro app tocando"); take(two); alt = true; continue; }
            }
            if (!hold) tell(hide ? Song() : s);      // em duvida, espera um instante em vez de piscar o video na ilha
            DWORD wait = open ? 2000 : !musHeard ? (s.on ? 3000 : 6000) : s.on ? 15000 : INFINITE; if (again) { ULONGLONG n = GetTickCount64(); wait = std::min(wait, again > n ? (DWORD)(again - n) : 1); }
            if (WaitForSingleObject(ev, wait) == WAIT_TIMEOUT && !again) {      // garantia: confere se trocou de app, de musica ou se fechou sem avisar
                Com<MusSession> c; HSTRING q = 0; bool has = SUCCEEDED(man->Current(&c)) && c.p; wstring app = has && SUCCEEDED(c->App(&q)) ? rt.take(q) : L"";
                if (has != !!ses.p || app != cur) { musNote(has ? "achou sem aviso" : "fechou sem aviso"); swap = true; }
                else if (has) { play = true; Com<MusAsync> a; Com<MusProps> p; if (!musHeard && SUCCEEDED(ses->Properties(&a)) && done(a) && SUCCEEDED(a->GetResults((void**)&p)) && p.p && SUCCEEDED(p->Title(&q)) && rt.take(q) != s.title) { musNote("trocou sem aviso"); media = true; } }
            }
        }
        drop(); if (t0) man->delCurrent(t0); if (t3) man->delSessions(t3);
    }
};
