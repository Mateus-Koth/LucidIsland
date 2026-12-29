// Motor de vidro: refracao, desfoque, brilho de borda. Tudo em CPU, sem dependencias.
#pragma once
#include <cstdint>
#include <vector>
#include <cmath>
#include <algorithm>

struct Spring {
    float x = 0, v = 0, t = 0, k = 300, c = 28;
    void set(float a) { x = t = a; v = 0; }
    bool step(float dt) {
        if (std::fabs(t - x) < 0.0015f * (1 + std::fabs(t)) && std::fabs(v) < 0.02f * (1 + std::fabs(t))) { bool m = x != t; x = t; v = 0; return m; }
        while (dt > 0) { float h = dt < 0.004f ? dt : 0.004f; v += (k * (t - x) - c * v) * h; x += v * h; dt -= h; }
        return true;
    }
    bool busy() const { return x != t || v != 0; }
};

struct Style {
    float blur = 3;        // desfoque em dip
    float refr = 1;        // 0..2
    float opac = 0.16f;    // tinta 0..1
    bool  neutral = true;  // sem cor: clareia ou escurece conforme o fundo
    float r = 1, g = 1, b = 1;
    float rim = 1, shadow = 1;   // brilho da borda e sombra
};

struct Sprite {
    int w = 0, h = 0;
    std::vector<uint32_t> px;   // BGRA pre-multiplicado
    bool mask = false;          // true: so o alfa importa, a cor vem do conteudo
    bool lcd = false;           // texto: cobertura separada por canal (ClearType)
    bool ok() const { return w > 0; }
};

struct Pill { float x, y, w, h, a, r; };   // lente do hover (px, centro, raio)
struct Light { float x, y, a; };        // luz que segue o mouse

struct Blob { float x, y, w, h, r; };   // pedaco de vidro solto: centro, tamanho e canto (px)

struct Area {        // pedaco da janela, em px
    int l = 0, t = 0, r = 0, b = 0; bool none() const { return r <= l || b <= t; }
    void add(int x0, int y0, int x1, int y1) { if (x1 <= x0 || y1 <= y0) return; if (none()) { l = x0; t = y0; r = x1; b = y1; } else { l = std::min(l, x0); t = std::min(t, y0); r = std::max(r, x1); b = std::max(b, y1); } }
    void add(const Area& o) { add(o.l, o.t, o.r, o.b); }
};

struct Glass {
    int W = 0, H = 0;               // janela em px
    float sx = 0, sy = 0, sw = 0, sh = 0, sr = 0, sc = 1;  // forma
    std::vector<uint32_t> raw, blr, base, out;
    // mapas da lente em formato compacto: 9 bytes por pixel em vez de 24
    std::vector<int16_t> dx, dy; std::vector<uint16_t> rim; std::vector<uint8_t> edge, cov, shd;
    float lum = 0.5f; int y0 = 0;   // linhas acima de y0 ficam vazias (espaco para o icone crescer)

    void shape(int w, int h, float x, float y, float ww, float hh, float r, float scale);
    std::vector<std::pair<int, int>> reshape(float x, float ww);   // so muda a largura: devolve as colunas alteradas
    void cols(int x0, int x1);
    std::vector<Blob> blob; float glue = 1;      // quase sempre vazio. Com pedacos (o primeiro e a propria ilha), a forma e a soma deles, juntos como liquido quando ficam a menos de "glue" px
    std::vector<float> deep, veil; float kSc = 0, kBand = 0; void curves(float band);      // lente, brilho e sombra por profundidade, calculados uma vez por tamanho
    int bx0 = 0, bx1 = 0;             // colunas ja desfocadas
    bool blurred(float radiusPx) const { float m = 3.f * std::lround(radiusPx * .6f); return bx0 <= std::max(0.f, sx - m) && bx1 >= std::min((float)W, sx + sw + m); }
    void blurRaw(float radiusPx, bool wide = true);
    void release();
    void build(const Style& s, float dark, float extraRefr, int x0 = 0, int x1 = 1 << 30, bool rimOnly = false);  // dark: 0 = conteudo claro, 1 = conteudo escuro
    int c0 = 0, c1 = 1 << 30, soft = 0;      // recorte lateral das figuras em tamanho natural, com a borda suave
    Area now, was; bool fresh = true;        // now: onde "out" tem alguma coisa; was: o que mudou desde o ultimo envio para o Windows
    void begin();                            // recomeca o quadro a partir do vidro pronto, copiando so o pedaco usado
    void touch(int x0, int y0, int x1, int y1) { now.add(std::max(x0, 0), std::max(y0, 0), std::min(x1, W), std::min(y1, H)); }
    Area sent() { Area a = was; a.add(now); was = Area(); return a; }      // pedaco que precisa ir para a tela
    void light(const Light& l, float dark);
    void pill(const Pill& p, float dark);
    void sprite(const Sprite& s, float cx, float cy, float scale, float a, float dark);
    void dot(float cx, float cy, float w, float h, float a, float dark, uint32_t rgb = 0, bool colored = false);
};
