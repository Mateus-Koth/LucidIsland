#pragma once
// Tempo real: a placa de video avisa quando a tela muda e entrega so o pedaco atras da barra (Desktop Duplication).
// So existe com a opcao ligada e algo passando por tras; se falhar por qualquer motivo, o app volta para a captura comum.
#include <d3d11.h>
#include <dxgi1_2.h>
struct Dup {
    ID3D11Device* dev = 0; ID3D11DeviceContext* ctx = 0; IDXGIOutput1* out = 0; IDXGIOutputDuplication* d = 0; ID3D11Texture2D *stg = 0, *tex = 0; int sw = 0, sh = 0, fails = 0, trial = 0; bool bad = false, held = false, first = false, all = false; double retry = 0; RECT mon{}; vector<RECT> hit; vector<BYTE> meta;
    template <class T> static void rel(T*& p) { if (p) { p->Release(); p = 0; } }
    void done() { rel(tex); if (held && d) d->ReleaseFrame(); held = false; }
    void drop() { done(); rel(d); }                                    // para de observar a tela
    void close() { drop(); rel(stg); rel(out); rel(ctx); rel(dev); sw = sh = 0; }        // devolve tudo
    bool device(HMONITOR m) {
        static auto mk = (HRESULT(WINAPI*)(REFIID, void**))(void*)GetProcAddress(LoadLibraryExW(L"dxgi.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), "CreateDXGIFactory1"); static auto dv = (PFN_D3D11_CREATE_DEVICE)(void*)GetProcAddress(LoadLibraryExW(L"d3d11.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), "D3D11CreateDevice"); if (!mk || !dv) return false;
        IDXGIFactory1* f = 0; if (FAILED(mk(__uuidof(IDXGIFactory1), (void**)&f)) || !f) return false; bool ok = false; IDXGIAdapter1* a = 0;
        for (UINT i = 0; !ok && f->EnumAdapters1(i, &a) == S_OK; i++) {      // a placa que esta ligada nesta tela (em notebook a principal costuma ser a integrada)
            IDXGIOutput* o = 0; for (UINT j = 0; !ok && a->EnumOutputs(j, &o) == S_OK; j++) { DXGI_OUTPUT_DESC q{}; if (SUCCEEDED(o->GetDesc(&q)) && q.Monitor == m && q.Rotation <= DXGI_MODE_ROTATION_IDENTITY && SUCCEEDED(o->QueryInterface(__uuidof(IDXGIOutput1), (void**)&out)) && SUCCEEDED(dv(a, D3D_DRIVER_TYPE_UNKNOWN, 0, D3D11_CREATE_DEVICE_SINGLETHREADED, 0, 0, D3D11_SDK_VERSION, &dev, 0, &ctx))) { mon = q.DesktopCoordinates; ok = true; } else { rel(out); rel(dev); rel(ctx); } o->Release(); }
            a->Release();
        }
        f->Release(); return ok;
    }
    bool open(HMONITOR m, double t) {
        if (d) return true; if (bad || t < retry) return false; if (!dev && !device(m)) { bad = true; return false; }
        HRESULT h = out->DuplicateOutput(dev, &d); if (FAILED(h) || !d) { d = 0; retry = t + 1; if (h != DXGI_ERROR_ACCESS_LOST && h != E_ACCESSDENIED && ++fails >= 3) { bad = true; } close(); return false; }      // tela de senha ou troca de modo: tenta de novo daqui a pouco
        DXGI_OUTDUPL_DESC q{}; d->GetDesc(&q); if (q.ModeDesc.Format != DXGI_FORMAT_B8G8R8A8_UNORM) { bad = true; close(); return false; } first = true; return true;
    }
    int next(DWORD ms) {      // 1: quadro novo; 0: nada mudou; -1: perdeu o acesso
        done(); DXGI_OUTDUPL_FRAME_INFO fi{}; IDXGIResource* r = 0; HRESULT h = d->AcquireNextFrame(ms, &fi, &r); if (h == DXGI_ERROR_WAIT_TIMEOUT) return 0; if (FAILED(h)) { rel(r); drop(); return -1; }
        held = true; if (!r || FAILED(r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&tex))) { rel(r); drop(); return -1; } r->Release(); if (!first && !fi.LastPresentTime.QuadPart) { done(); return 0; }      // so o mouse se mexeu
        hit.clear(); all = first; first = false; UINT n = fi.TotalMetadataBufferSize, u = 0; if (!n) all = true;
        if (!all) {
            if (meta.size() < n) meta.resize(n); if (SUCCEEDED(d->GetFrameMoveRects(n, (DXGI_OUTDUPL_MOVE_RECT*)meta.data(), &u))) { auto* q = (DXGI_OUTDUPL_MOVE_RECT*)meta.data(); for (UINT i = 0; i < u / sizeof *q; i++) hit.push_back(q[i].DestinationRect); } else all = true;
            if (!all && SUCCEEDED(d->GetFrameDirtyRects(n, (RECT*)meta.data(), &u))) { auto* q = (RECT*)meta.data(); for (UINT i = 0; i < u / sizeof *q; i++) hit.push_back(q[i]); } else all = true;
        }
        return 1;
    }
    bool touches(RECT r) const { OffsetRect(&r, -mon.left, -mon.top); RECT x; if (all) return true; for (auto& q : hit) if (IntersectRect(&x, &q, &r)) return true; return false; }
    template <class F> bool read(const RECT& r, F f) {      // copia so o retangulo pedido para a memoria
        int w = r.right - r.left, h = r.bottom - r.top; if (!tex || w <= 0 || h <= 0 || r.left < mon.left || r.top < mon.top || r.right > mon.right || r.bottom > mon.bottom) return false;
        if (w > sw || h > sh || !stg) { rel(stg); sw = std::max(w, sw); sh = std::max(h, sh); D3D11_TEXTURE2D_DESC q{}; q.Width = sw; q.Height = sh; q.MipLevels = q.ArraySize = 1; q.Format = DXGI_FORMAT_B8G8R8A8_UNORM; q.SampleDesc.Count = 1; q.Usage = D3D11_USAGE_STAGING; q.CPUAccessFlags = D3D11_CPU_ACCESS_READ; if (FAILED(dev->CreateTexture2D(&q, 0, &stg))) { stg = 0; sw = sh = 0; return false; } }
        D3D11_BOX b{ (UINT)(r.left - mon.left), (UINT)(r.top - mon.top), 0, (UINT)(r.right - mon.left), (UINT)(r.bottom - mon.top), 1 }; ctx->CopySubresourceRegion(stg, 0, 0, 0, 0, tex, 0, &b); D3D11_MAPPED_SUBRESOURCE p{}; if (FAILED(ctx->Map(stg, 0, D3D11_MAP_READ, 0, &p))) return false; f((const uint32_t*)p.pData, (int)(p.RowPitch / 4)); ctx->Unmap(stg, 0); return true;
    }
};
