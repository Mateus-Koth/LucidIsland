#pragma once
// O papel de parede que a pessoa realmente ve, reduzido, para mostrar os estilos na janela de ajustes. Existe so enquanto ela esta aberta.
// Ordem: 1) a propria tela, se a area de trabalho estiver a vista; 2) a janela do papel de parede animado; 3) a imagem do projeto do Wallpaper Engine; 4) o arquivo do Windows.
struct Scene {
    enum { WIDE = 1280 }; int w = 0, h = 0; vector<uint32_t> px; const char* from = "nada";
    bool ok() const { return w > 0; }
    static bool flat(const vector<uint32_t>& v) {      // tela toda igual (captura que falhou volta preta)
        if (v.empty()) return true; int lo = 255, hi = 0; size_t st = std::max<size_t>(1, v.size() / 4000); for (size_t i = 0; i < v.size(); i += st) { int l = ((v[i] >> 16 & 255) * 3 + (v[i] >> 8 & 255) * 6 + (v[i] & 255)) / 10; lo = std::min(lo, l); hi = std::max(hi, l); } return hi - lo < 10;
    }
    void size(const RECT& m) { w = std::min<int>(WIDE, m.right - m.left); h = std::max<int>(1, (int)((long long)w * (m.bottom - m.top) / std::max<LONG>(1, m.right - m.left))); }
    bool shrink(HDC s, int x, int y, const RECT& m) {      // copia a area do monitor, ja reduzida
        size(m); Dib d; d.size(w, h); SetStretchBltMode(d.dc, HALFTONE); SetBrushOrgEx(d.dc, 0, 0, 0); BOOL r = StretchBlt(d.dc, 0, 0, w, h, s, x, y, m.right - m.left, m.bottom - m.top, SRCCOPY); GdiFlush(); if (r) { px.resize((size_t)w * h); for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px[(size_t)j * w + i] = d.p[(size_t)j * d.w + i] | 0xFF000000; } d.free(); if (!r || flat(px)) { w = h = 0; px.clear(); return false; } return true;
    }
    // 1) so na thread da interface. 1 = foto tirada, 0 = ha janelas na frente, -1 = a barra do Windows ainda esta na tela (tente daqui a pouco)
    int screen(const RECT& m, bool hidden, bool young) {      // hidden: as ilhas nao saem na captura; young: o app acabou de abrir e a barra ainda pode estar sumindo
        if (!hidden) return 0; struct Top { RECT r; bool desk; }; struct Q { vector<Top> v; RECT m; bool bar = false; } q; q.m = m;
        EnumWindows([](HWND h, LPARAM l) -> BOOL {      // de cima para baixo
            auto& q = *(Q*)l; Top t; RECT x; DWORD p = 0; int cl = 0; if (!IsWindowVisible(h) || IsIconic(h) || !GetWindowRect(h, &t.r) || !IntersectRect(&x, &t.r, &q.m)) return TRUE; GetWindowThreadProcessId(h, &p); if (p == GetCurrentProcessId()) return TRUE; DwmGetWindowAttribute(h, 14, &cl, sizeof cl); if (cl) return TRUE;
            LONG ex = GetWindowLongW(h, GWL_EXSTYLE); wstring c = winClass(h); if (c == L"Shell_TrayWnd" || c == L"Shell_SecondaryTrayWnd") { q.bar = true; return TRUE; } if ((ex & WS_EX_TRANSPARENT) && (ex & WS_EX_LAYERED)) return TRUE; t.desk = c == L"Progman" || c == L"WorkerW"; q.v.push_back(t); return TRUE; }, (LPARAM)&q);
        int see = 0, all = 0; for (int j = 0; j < 9; j++) for (int i = 0; i < 14; i++) { POINT o{ m.left + (LONG)((i + .5f) * (m.right - m.left) / 14), m.top + (LONG)((j + .5f) * (m.bottom - m.top) / 9) }; all++; for (auto& t : q.v) if (PtInRect(&t.r, o)) { see += t.desk; break; } }
        if (see < all * .97f) return 0; if (q.bar || young) return -1; HDC s = GetDC(0); bool r = shrink(s, m.left, m.top, m); ReleaseDC(0, s); if (r) from = "tela"; return r ? 1 : 0;
    }
    // 2) programas de papel de parede animado desenham em uma janela atras dos icones
    static HWND behind() {
        struct Q { HWND h = 0; DWORD shell = 0; } q; GetWindowThreadProcessId(FindWindowW(L"Progman", 0), &q.shell);
        EnumWindows([](HWND t, LPARAM l) -> BOOL { wstring c = winClass(t); if (c != L"Progman" && c != L"WorkerW") return TRUE; auto& q = *(Q*)l; EnumChildWindows(t, [](HWND k, LPARAM l) -> BOOL { auto& q = *(Q*)l; DWORD p = 0; GetWindowThreadProcessId(k, &p); RECT r; if (p != q.shell && IsWindowVisible(k) && GetWindowRect(k, &r) && r.right - r.left > 600) { q.h = GetAncestor(k, GA_PARENT); return FALSE; } return TRUE; }, l); return !q.h; }, (LPARAM)&q); return q.h;
    }
    bool window(const RECT& m) {      // mais da metade preta: vieram so os icones, sem o papel animado
        HWND b = behind(); if (!b) return false; RECT r; for (HWND t : { b, GetAncestor(b, GA_ROOT) }) { if (!t || !GetWindowRect(t, &r) || r.right - r.left < 600) continue; HDC s = GetDC(0), d = CreateCompatibleDC(s); HBITMAP o = CreateCompatibleBitmap(s, r.right - r.left, r.bottom - r.top); HGDIOBJ k = SelectObject(d, o); BOOL ok = o && PrintWindow(t, d, 2 /*PW_RENDERFULLCONTENT*/); ok = ok && shrink(d, m.left - r.left, m.top - r.top, m); if (ok) { size_t z = std::count(px.begin(), px.end(), 0xFF000000u); if (z > px.size() / 2) { ok = FALSE; w = h = 0; px.clear(); } } SelectObject(d, k); DeleteObject(o); DeleteDC(d); ReleaseDC(0, s); if (ok) { from = "janela do papel de parede"; return true; } } return false;
    }
    bool image(const wstring& f, const RECT& m, int style = 10) {      // como o Windows encaixa a imagem: 10 preencher, 6 ajustar, 2 esticar, 0 centralizar, 22 em todas as telas
        using namespace Gdiplus; if (f.empty()) return false; Pix p; Com<IShellItem> it; Com<IShellItemImageFactory> fac; HBITMAP hb = 0;
        std::unique_ptr<Bitmap> b(new Bitmap(f.c_str())); if (b->GetLastStatus() != Ok) { b.reset(); if (SUCCEEDED(SHCreateItemFromParsingName(f.c_str(), 0, IID_PPV_ARGS(&it))) && SUCCEEDED(it->QueryInterface(IID_PPV_ARGS(&fac))) && SUCCEEDED(fac->GetImage(SIZE{ 1280, 1280 }, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &hb)) && hb) { b.reset(new Bitmap(hb, (HPALETTE)0)); } }      // videos: a miniatura do Explorador
        bool ok = b && b->GetLastStatus() == Ok && b->GetWidth() > 8; if (ok) {
            size(m); px.assign((size_t)w * h, 0xFF000000); { Bitmap d(w, h, w * 4, PixelFormat32bppRGB, (BYTE*)px.data()); Graphics g(&d); COLORREF bg = GetSysColor(COLOR_DESKTOP); g.Clear(Color(GetRValue(bg), GetGValue(bg), GetBValue(bg))); float z = (float)w / (m.right - m.left), X = 0, Y = 0, W = w, H = h; if (style == 22) { X = (GetSystemMetrics(SM_XVIRTUALSCREEN) - m.left) * z; Y = (GetSystemMetrics(SM_YVIRTUALSCREEN) - m.top) * z; W = GetSystemMetrics(SM_CXVIRTUALSCREEN) * z; H = GetSystemMetrics(SM_CYVIRTUALSCREEN) * z; }
            float iw = b->GetWidth(), ih = b->GetHeight(), k = std::max(W / iw, H / ih), kx = k, ky = k; if (style == 2) { kx = W / iw; ky = H / ih; } else if (style == 6) kx = ky = std::min(W / iw, H / ih); else if (style == 0) kx = ky = z; g.SetInterpolationMode(InterpolationModeHighQualityBilinear); g.SetPixelOffsetMode(PixelOffsetModeHalf); g.DrawImage(b.get(), RectF(X + (W - iw * kx) / 2, Y + (H - ih * ky) / 2, iw * kx, ih * ky), 0, 0, iw, ih, UnitPixel); g.Flush(FlushIntentionSync); }
            for (auto& c : px) c |= 0xFF000000; }
        b.reset(); if (hb) DeleteObject(hb); return ok;
    }
    // 3) Wallpaper Engine: config.json diz qual projeto esta em cada monitor; so leitura
    static wstring slurp(const wstring& f, size_t top) {
        HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return L""; DWORD n = GetFileSize(h, 0), r = 0; std::string b; if (n && n < top) { b.resize(n); if (!ReadFile(h, &b[0], n, &r, 0)) r = 0; b.resize(r); } CloseHandle(h);
        int k = MultiByteToWideChar(CP_UTF8, 0, b.data(), (int)b.size(), 0, 0); wstring w(k, 0); if (k) MultiByteToWideChar(CP_UTF8, 0, b.data(), (int)b.size(), &w[0], k); return w;
    }
    static size_t str(const wstring& j, size_t i, wstring& o) {      // le o texto que comeca nas aspas em i; devolve a posicao depois dele
        o.clear(); for (i++; i < j.size() && j[i] != L'"'; i++) { if (j[i] != L'\\') { o += j[i]; continue; } if (++i >= j.size()) break; wchar_t c = j[i]; if (c == L'u' && i + 4 < j.size()) { o += (wchar_t)wcstoul(j.substr(i + 1, 4).c_str(), 0, 16); i += 4; } else o += c == L'n' ? L'\n' : c == L't' ? L'\t' : c; } return i + 1;
    }
    // valor de texto de uma chave, a partir de a e antes de z
    static wstring value(const wstring& j, const wchar_t* key, size_t a, size_t z) { wstring k = wstring(L"\"") + key + L"\"", o; for (size_t i = j.find(k, a); i != wstring::npos && i < z; i = j.find(k, i + 1)) { size_t q = j.find_first_not_of(L" \t\r\n", i + k.size()); if (q == wstring::npos || j[q] != L':') continue; q = j.find_first_not_of(L" \t\r\n", q + 1); if (q != wstring::npos && j[q] == L'"') { str(j, q, o); return o; } } return L""; }
    static size_t close(const wstring& j, size_t a) { int n = 0; wstring t; for (size_t i = a; i < j.size();) { if (j[i] == L'"') { i = str(j, i, t); continue; } if (j[i] == L'{') n++; if (j[i] == L'}' && !--n) return i; i++; } return j.size(); }
    static wstring engineFile(const wstring& j, const wstring& user, const wstring& mon) {      // mon: caminho do monitor com barras normais
        size_t a = j.find(L"\"" + user + L"\""); if (a == wstring::npos) a = 0; size_t i = j.find(L"\"wallpaperconfig\"", a); if (i == wstring::npos) i = j.find(L"\"wallpaperconfig\""); if (i == wstring::npos) return L""; i = j.find(L"\"selectedwallpapers\"", i); if (i == wstring::npos) return L""; i = j.find(L'{', i); if (i == wstring::npos) return L""; size_t z = close(j, i); wstring first;
        for (size_t q = i + 1; q < z;) { if (j[q] != L'"') { q++; continue; } wstring k; q = str(j, q, k); size_t o = j.find_first_not_of(L" \t\r\n:", q); if (o == wstring::npos || o >= z) break; if (j[o] != L'{') { q = o; if (j[o] == L'"') q = str(j, o, k); continue; } size_t e = close(j, o); wstring f = value(j, L"file", o, e); if (!f.empty()) { if (first.empty()) first = f; wstring x = lower(k); for (auto& c : x) if (c == L'\\') c = L'/'; if (!mon.empty() && x == mon) return f; } q = e + 1; } return first;
    }
    static wstring engineDir() { vector<DWORD> v(4096); DWORD n = 0; if (EnumProcesses(v.data(), (DWORD)(v.size() * 4), &n)) for (DWORD i = 0; i < n / 4; i++) { wstring e = v[i] ? exeOf(v[i]) : L"", l = lower(e); if (ends(l, L"\\wallpaper32.exe") || ends(l, L"\\wallpaper64.exe")) return e.substr(0, e.find_last_of(L'\\')); } return L""; }
    bool engine(const RECT& m, HMONITOR hm) {
        wstring d = engineDir(); if (d.empty()) return false; wchar_t u[260] = L""; DWORD n = 260; GetUserNameW(u, &n); MONITORINFOEXW mi; mi.cbSize = sizeof mi; DISPLAY_DEVICEW dd{}; dd.cb = sizeof dd; wstring mon; if (GetMonitorInfoW(hm, &mi) && EnumDisplayDevicesW(mi.szDevice, 0, &dd, 1 /*nome da interface*/)) mon = lower(dd.DeviceID); for (auto& c : mon) if (c == L'\\') c = L'/';
        wstring f = engineFile(slurp(d + L"\\config.json", 60000000), u, mon); for (auto& c : f) if (c == L'/') c = L'\\'; if (f.empty()) return false; wstring dir = f.substr(0, f.find_last_of(L'\\')); from = "Wallpaper Engine";
        for (auto e : { L".mp4", L".webm", L".mkv", L".avi", L".mov", L".wmv", L".jpg", L".jpeg", L".png", L".gif", L".bmp" }) if (ends(f, e) && image(f, m)) return true; wstring p = value(slurp(dir + L"\\project.json", 4000000), L"preview", 0, wstring::npos); if (!p.empty() && p.find(L"..") == wstring::npos && image(dir + L"\\" + p, m)) return true;
        for (auto e : { L"\\preview.jpg", L"\\preview.png", L"\\preview.gif" }) if (image(dir + e, m)) return true; return false;
    }
    void find(const RECT& m, HMONITOR hm, const wstring& file, bool real) {      // na thread de apoio
        if (real && (window(m) || engine(m, hm))) return; wchar_t st[8] = L"10"; DWORD n = sizeof st; RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"WallpaperStyle", RRF_RT_REG_SZ, 0, st, &n); wchar_t t[MAX_PATH] = L""; ExpandEnvironmentStringsW(L"%APPDATA%\\Microsoft\\Windows\\Themes\\TranscodedWallpaper", t, MAX_PATH); from = "arquivo do Windows"; if (image(file, m, _wtoi(st)) || (real && image(t, m, _wtoi(st)))) return;
        size(m); COLORREF c = GetSysColor(COLOR_DESKTOP); px.assign((size_t)w * h, 0xFF000000 | GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c)); from = "cor da area de trabalho";
    }
    // pedaco (em px da tela) redimensionado para o destino
    void piece(uint32_t* out, int W, int H, float x, float y, float ww, float hh) const { using namespace Gdiplus; Bitmap s(w, h, w * 4, PixelFormat32bppRGB, (BYTE*)px.data()), d(W, H, W * 4, PixelFormat32bppRGB, (BYTE*)out); { Graphics g(&d); g.SetInterpolationMode(InterpolationModeHighQualityBilinear); g.SetPixelOffsetMode(PixelOffsetModeHalf); ImageAttributes a; a.SetWrapMode(WrapModeTileFlipXY); g.DrawImage(&s, RectF(0, 0, W, H), x * w, y * h, ww * w, hh * h, UnitPixel, &a); g.Flush(FlushIntentionSync); } for (size_t i = 0; i < (size_t)W * H; i++) out[i] |= 0xFF000000; }
};
