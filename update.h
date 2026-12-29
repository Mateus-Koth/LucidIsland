#pragma once
// Versao nova: pergunta ao GitHub uma vez por dia qual e a ultima e, quando a pessoa clica no aviso, troca o proprio arquivo e reabre.
// A internet so e usada por um processo separado que dura segundos (look e apply). O app principal nunca abre uma conexao nem carrega as partes de rede do Windows.
#include <winhttp.h>
#include <wincrypt.h>
namespace upd {
#ifdef UPD_TEST
static const wchar_t* REPO = UPD_TEST;      // so nos testes: servidor local
#else
static const wchar_t* REPO = L"https://github.com/Mateus-Koth/LucidIsland/releases/";
#endif
enum { MSG = WM_APP + 13 };
static const wchar_t *NEU = L".lucid-new", *OLD_ = L".lucid-old";      // nomes so nossos, ao lado do .exe, e so durante a troca
enum Told { NOANSWER, LATEST, PERCENT, READY, FAIL };

// ---- versoes: 2.3.0 vira 20300 ----
static int verIn(const void* p, size_t n) { for (size_t i = 0; i + sizeof(VS_FIXEDFILEINFO) <= n; i += 4) { VS_FIXEDFILEINFO f; memcpy(&f, (const BYTE*)p + i, sizeof f); if (f.dwSignature == 0xFEEF04BD) return HIWORD(f.dwFileVersionMS) * 10000 + LOWORD(f.dwFileVersionMS) * 100 + HIWORD(f.dwFileVersionLS); } return 0; }
static int mine() { static const int v = [] { HRSRC r = FindResourceW(0, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(16)); HGLOBAL g = r ? LoadResource(0, r) : 0; const void* p = g ? LockResource(g) : 0; return p ? verIn(p, SizeofResource(0, r)) : 0; }(); return v; }
static wstring text(int v) { return std::to_wstring(v / 10000) + L"." + std::to_wstring(v / 100 % 100) + L"." + std::to_wstring(v % 100); }
static int parse(const wstring& s) {
    int v = 0; size_t i = 0; for (int part = 0; part < 3; part++) { int x = 0, d = 0; for (; i < s.size() && s[i] >= L'0' && s[i] <= L'9' && d < 3; d++) x = x * 10 + s[i++] - L'0'; if (!d || x > 99) return 0; v = v * 100 + x; if (part < 2 && (i >= s.size() || s[i++] != L'.')) return 0; } return i == s.size() ? v : 0;
}

// ---- internet: so le, so do GitHub, sempre com https e certificado conferido pelo Windows ----
struct Web {
    HMODULE dll = LoadLibraryExW(L"winhttp.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); HINTERNET ses = 0;      // so a dll do Windows, nunca uma da pasta do app
#define FN(n) decltype(&WinHttp##n) n = dll ? (decltype(&WinHttp##n))(void*)GetProcAddress(dll, "WinHttp" #n) : nullptr;
    FN(Open) FN(Connect) FN(OpenRequest) FN(SendRequest) FN(ReceiveResponse) FN(QueryHeaders) FN(ReadData) FN(SetTimeouts) FN(SetOption) FN(CloseHandle)
#undef FN
    struct Own { Web& w; HINTERNET h; ~Own() { if (h) w.CloseHandle(h); } };
    Web() { if (Open && Connect && OpenRequest && SendRequest && ReceiveResponse && QueryHeaders && ReadData && SetTimeouts && SetOption && CloseHandle) ses = Open(L"LucidIsland", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, 0, 0, 0); if (ses) SetTimeouts(ses, 10000, 10000, 15000, 20000); }
    ~Web() { if (ses) CloseHandle(ses); if (dll) FreeLibrary(dll); }
    static bool allowed(const wstring& h) { return h == L"github.com" || ends(h, L".githubusercontent.com"); }
    // tag: para assim que um endereco disser qual e a versao (…/download/v2.3.0/…), sem baixar nada
    bool get(wstring url, size_t cap, std::string* out, int* tag, const std::function<void(int)>& step = {}) {
        if (!ses) return false;
        for (int hop = 0; hop < 6; hop++) {
            INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT; DWORD sec = WINHTTP_FLAG_SECURE; size_t a = 8; bool fine = !url.compare(0, 8, L"https://");
#ifdef UPD_TEST
            if (!url.compare(0, 17, L"http://127.0.0.1:")) { fine = true; a = 7; sec = 0; port = (INTERNET_PORT)_wtoi(url.c_str() + 17); }
#endif
            if (!fine) return false; size_t e = url.find(L'/', a); if (e == wstring::npos) return false; wstring host = lower(url.substr(a, e - a)), path = url.substr(e); size_t base = e;
            if (sec) { if (!allowed(host)) return false; } else host = L"127.0.0.1";
            Own c{ *this, Connect(ses, host.c_str(), port, 0) }; if (!c.h) return false; Own r{ *this, OpenRequest(c.h, L"GET", path.c_str(), 0, 0, 0, sec) }; if (!r.h) return false;
            DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION; SetOption(r.h, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
            if (!SendRequest(r.h, 0, 0, 0, 0, 0, 0) || !ReceiveResponse(r.h, 0)) return false; DWORD code = 0, n = sizeof code; if (!QueryHeaders(r.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &n, 0)) return false;
            if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
                wchar_t to[4096]; n = sizeof to; if (!QueryHeaders(r.h, WINHTTP_QUERY_LOCATION, 0, to, &n, 0)) return false; wstring next = to; if (!next.empty() && next[0] == L'/') next = url.substr(0, base) + next; url = next;
                if (tag) { size_t q = url.find(L"/releases/download/"); if (q != wstring::npos) { wstring t = url.substr(q + 19); t = t.substr(0, t.find(L'/')); if (!t.empty() && t[0] == L'v') t.erase(0, 1); *tag = parse(t); return *tag > 0; } }
                continue;
            }
            if (code != 200 || !out) return false; DWORD len = 0; n = sizeof len; if (!QueryHeaders(r.h, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, 0, &len, &n, 0)) len = 0; if (len > cap) return false;
            out->clear(); vector<char> b(32768); for (;;) { DWORD got = 0; if (!ReadData(r.h, b.data(), (DWORD)b.size(), &got)) return false; if (!got) break; if (out->size() + got > cap) return false; out->append(b.data(), got); if (step && len) step((int)(out->size() * 100ull / len)); }
            return !len || out->size() == len;
        }
        return false;
    }
};
static std::string sha256(const std::string& d) {
    HCRYPTPROV p = 0; HCRYPTHASH h = 0; BYTE b[32]; DWORD n = sizeof b; std::string s; if (!CryptAcquireContextW(&p, 0, 0, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return s;
    if (CryptCreateHash(p, CALG_SHA_256, 0, 0, &h)) { if (CryptHashData(h, (const BYTE*)d.data(), (DWORD)d.size(), 0) && CryptGetHashParam(h, HP_HASHVAL, b, &n, 0) && n == 32) for (BYTE q : b) { s += "0123456789abcdef"[q >> 4]; s += "0123456789abcdef"[q & 15]; } CryptDestroyHash(h); } CryptReleaseContext(p, 0); return s;
}
static std::string sumOf(const std::string& list, const char* name) {      // linhas "codigo  arquivo" do SHA256SUMS.txt
    for (size_t a = 0; a < list.size();) {
        size_t b = list.find('\n', a); if (b == std::string::npos) b = list.size(); std::string l = list.substr(a, b - a); a = b + 1; while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); if (l.size() < 67 || l.compare(66, std::string::npos, name)) continue;
        std::string h = l.substr(0, 64); for (auto& c : h) if (c >= 'A' && c <= 'F') c += 32; if (h.find_first_not_of("0123456789abcdef") == std::string::npos) return h;
    }
    return "";
}

// ---- a troca ----
// Tres processos participam: o app, o ajudante (apply) e o vigia. O app avisa por um evento com nome que esta saindo para dar lugar a versao nova;
// o codigo de saida nao serve para isso, porque o Windows pode muda-lo no ultimo instante. Se o ajudante for interrompido, o vigia reabre o app.
static wstring goName(DWORD app) { return L"Local\\LucidIslandTroca" + std::to_wstring(app); }
static void note(const char* what, DWORD v = 0, bool first = false) {      // anota cada passo da ultima atualizacao; nada sobre a pessoa
#ifdef UPD_LOG_HERE
    wchar_t b[1100]; GetModuleFileNameW(0, b, 1024); if (wchar_t* s = wcsrchr(b, L'\\')) wcscpy(s + 1, L"atualizacao.log");
#else
    wchar_t b[1100]; ExpandEnvironmentStringsW(L"%APPDATA%\\LucidIsland\\update.log", b, 1100);
#endif
    HANDLE f = CreateFileW(b, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, first ? CREATE_ALWAYS : OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0); if (f == INVALID_HANDLE_VALUE) return; SYSTEMTIME t; GetLocalTime(&t);
    char l[300]; int n = wsprintfA(l, "%02d:%02d:%02d.%03d [%lu] %s %lu\r\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, GetCurrentProcessId(), what, v); DWORD w; if (n > 0) WriteFile(f, l, (DWORD)n, &w, 0); CloseHandle(f);
}
static int look(HWND to) { int v = 0; Web w; bool ok = w.get(wstring(REPO) + L"latest/download/SHA256SUMS.txt", 4096, 0, &v); PostMessageW(to, MSG, ok ? LATEST : NOANSWER, v); return 0; }
static bool move(const wstring& a, const wstring& b) { for (int i = 0; i < 24; i++) { if (MoveFileExW(a.c_str(), b.c_str(), 0)) return true; if (GetLastError() == ERROR_FILE_NOT_FOUND) return false; Sleep(250); } return false; }      // o antivirus pode segurar o arquivo por um instante
static void drop(const wstring& f) { for (int i = 0; i < 20 && !DeleteFileW(f.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND; i++) Sleep(250); }
static HANDLE start(const wstring& exe, const wchar_t* arg, DWORD* pid = 0) { wstring c = L"\"" + exe + L"\" " + arg; STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{}; if (!CreateProcessW(exe.c_str(), &c[0], 0, 0, FALSE, NORMAL_PRIORITY_CLASS, 0, 0, &si, &pi)) { note("abrir falhou, erro", GetLastError()); return 0; } CloseHandle(pi.hThread); note("abriu o processo", pi.dwProcessId); if (pid) *pid = pi.dwProcessId; return pi.hProcess; }
static bool opened(DWORD not_ = 0) { HWND h = FindWindowW(L"IlhasControle", 0); DWORD q = 0; if (h) GetWindowThreadProcessId(h, &q); return q && q != not_; }
static bool alive(HANDLE p, DWORD pid) {      // a versao nova abriu e continua de pe?
    ULONGLONG t0 = GetTickCount64(), up = 0; for (;;) {
        if (WaitForSingleObject(p, 200) == WAIT_OBJECT_0) { DWORD c = 1; GetExitCodeProcess(p, &c); note("a versao nova fechou, codigo", c); return !c; } ULONGLONG t = GetTickCount64(); DWORD q = 0; HWND h = FindWindowW(L"IlhasControle", 0); if (h) GetWindowThreadProcessId(h, &q);
        if (q != pid) up = 0; else if (!up) up = t; if (up && t - up > 4000) return true; if (!up && t - t0 > 25000) { TerminateProcess(p, 1); WaitForSingleObject(p, 5000); return false; }
    }
}
static int apply(HWND to, DWORD pid, int ver) {
    wchar_t b[1024]; GetModuleFileNameW(0, b, 1024); const wstring me = b, neu = me + NEU, old = me + OLD_; auto tell = [&](Told c, int v = 0) { PostMessageW(to, MSG, c, v); };
    note("ajudante aberto, versao", ver, true); HANDLE app = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE, FALSE, pid), go = OpenEventW(SYNCHRONIZE, FALSE, goName(pid).c_str()); CreateMutexW(0, TRUE, (goName(pid) + L"ajudante").c_str()); bool ok = false;      // o mutex solta sozinho quando este processo acaba: e como o vigia sabe
    if (!app || !go) { note("sem acesso ao app, erro", GetLastError()); tell(FAIL); return 1; }
    HANDLE f = CreateFileW(neu.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);      // pasta sem permissao: descobre antes de baixar
    if (f != INVALID_HANDLE_VALUE) {
        std::string sums, exe; { Web w; const wstring base = wstring(REPO) + L"download/v" + text(ver) + L"/"; int last = -9; ok = ver > mine() && w.get(base + L"SHA256SUMS.txt", 4096, &sums, 0) && w.get(base + L"LucidIsland.exe", 64 << 20, &exe, 0, [&](int p) { if (p - last >= 3 || p == 100) tell(PERCENT, last = p); }); }
        const std::string want = sumOf(sums, "LucidIsland.exe"); ok = ok && want.size() == 64 && sha256(exe) == want; DWORD n = 0; ok = ok && WriteFile(f, exe.data(), (DWORD)exe.size(), &n, 0) && n == exe.size() && FlushFileBuffers(f); CloseHandle(f);
        if (ok) { DWORD z = 0, s = GetFileVersionInfoSizeW(neu.c_str(), &z); vector<BYTE> v(s); ok = s && GetFileVersionInfoW(neu.c_str(), 0, s, v.data()) && verIn(v.data(), s) == ver; }      // e mesmo a versao prometida?
    }
    if (!ok) { note("download recusado, erro", GetLastError()); tell(FAIL); drop(neu); return 1; }
    note("download conferido"); tell(READY); HANDLE w[] = { go, app }; WaitForMultipleObjects(2, w, FALSE, INFINITE);
    if (WaitForSingleObject(go, 0) != WAIT_OBJECT_0) { note("o app foi fechado pela pessoa"); drop(neu); return 0; }      // nao reabre sozinho
    if (WaitForSingleObject(app, 8000) != WAIT_OBJECT_0) { note("o app demorou para fechar"); TerminateProcess(app, 1); WaitForSingleObject(app, 5000); } DWORD code = 0; GetExitCodeProcess(app, &code); note("app fechou, codigo", code);
    drop(old); bool a = move(me, old); if (!a) note("guardar a versao antiga falhou, erro", GetLastError()); bool c = a && move(neu, me); if (a && !c) { note("colocar a versao nova falhou, erro", GetLastError()); move(old, me); }
    if (c) { note("arquivo trocado"); DWORD np = 0; HANDLE p = start(me, L"--atualizado", &np); if (p && alive(p, np)) { note("pronto"); return 0; } note("a versao nova nao abriu, voltando"); if (move(me, neu)) move(old, me); }
    drop(neu); start(me, L"--falhou"); return 1;
}
static void rescue(DWORD pid) {      // no vigia: o app saiu para atualizar; garante que alguma versao reabra
    if (HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, (goName(pid) + L"ajudante").c_str())) { WaitForSingleObject(m, 90000); CloseHandle(m); } for (int i = 0; i < 16; i++) { if (opened(pid)) return; Sleep(250); }
    wchar_t b[1024]; GetModuleFileNameW(0, b, 1024); const wstring me = b, old = me + OLD_; if (GetFileAttributesW(me.c_str()) == INVALID_FILE_ATTRIBUTES) move(old, me); note("ajudante interrompido; o vigia reabre"); start(me, L"--falhou");
}

// ---- no app ----
struct State {
    enum Act { IDLE, LOOK, LOAD, SWAP } act = IDLE; int ver = 0, pct = 0, day = 0; bool failed = false, asked = false, fresh = false; int said = 0; double next = 0; HANDLE proc = 0; int gone = 0; HANDLE go = 0;      // ver: versao mais nova que esta, ou 0; said: resposta da ultima procura (1 em dia, 2 sem resposta)
    static int today() { FILETIME f; GetSystemTimeAsFileTime(&f); return (int)(((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) / 864000000000ull); }
    void load(const wchar_t* ini) { ver = GetPrivateProfileIntW(L"versao", L"nova", 0, ini); day = GetPrivateProfileIntW(L"versao", L"dia", 0, ini); if (ver <= mine()) ver = 0; }      // o aviso continua depois de reiniciar, sem perguntar de novo
    void save(const wchar_t* ini) { WritePrivateProfileStringW(L"versao", L"nova", std::to_wstring(ver).c_str(), ini); WritePrivateProfileStringW(L"versao", L"dia", std::to_wstring(day).c_str(), ini); }
    bool show(bool on) const { return ver && (on || asked || act >= LOAD || failed); }
    bool spawn(const wstring& arg) {
        wchar_t b[1024]; GetModuleFileNameW(0, b, 1024); wstring c = L"\"" + wstring(b) + L"\" " + arg; STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{}; if (proc) { CloseHandle(proc); proc = 0; }
        if (!CreateProcessW(b, &c[0], 0, 0, FALSE, BELOW_NORMAL_PRIORITY_CLASS, 0, 0, &si, &pi)) return false; CloseHandle(pi.hThread); proc = pi.hProcess; return true;
    }
    int sweep = 12; double sweepAt = 0; void clean(double t) {      // apaga a versao antiga assim que o Windows soltar o arquivo
        if (!sweep || t < sweepAt || act >= LOAD) return; wchar_t b[1024]; GetModuleFileNameW(0, b, 1024); bool left = false; for (auto x : { NEU, OLD_ }) if (!DeleteFileW((wstring(b) + x).c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) left = true; sweep = left ? sweep - 1 : 0; sweepAt = t + 5;
    }
    bool lost() { gone = act != IDLE && proc && WaitForSingleObject(proc, 0) == WAIT_OBJECT_0 ? gone + 1 : 0; return gone > 1; }      // o processo acabou sem responder
};
}
