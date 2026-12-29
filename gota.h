#pragma once
// A gota. Quando uma musica comeca, um pedaco de vidro sai da ilha da direita e vira a ilha da musica; quando ela para, volta pelo mesmo caminho.
// Cada tipo e so uma funcao do tempo: diz onde esta cada pedaco de vidro, e o motor junta todos como liquido. Quem desenha e a propria ilha da direita,
// que cresce para os lados enquanto dura. Fora disso, nada aqui roda.
struct Gota {
    enum { ESTICA = 1, SALTA = 2 }; bool on = false, demo = false, ended = false; int kind = ESTICA, dir = 1; float t = 0, rest = 0;      // demo: mostra o movimento sem musica (nas configuracoes)
    Blob ex{}, bits[4]; int n = 0; float give = 0, squash = 0, glue = 1;      // ex: a gota que vira ilha; bits: fio e respingos; give e squash: quanto a ilha da direita cede. Tudo em px, contado da ponta esquerda e do meio dela
    float last() const { return kind == SALTA ? 1.6f : 1.45f; } float hand() const { return kind == SALTA ? 1.08f : .92f; }      // hand: a partir daqui a ilha ja tem janela propria
    void start(int k, bool show = false) { on = true; demo = show; ended = false; kind = k; dir = 1; t = rest = 0; }
    void back() { if (!on) { on = true; demo = ended = false; t = last() * .86f; } dir = -1; }
    void stop() { on = demo = false; }
    void step(float dt) {
        if (!on) return; if (rest > 0) { if ((rest -= dt) > 0) return; dir = -1; t = last() * .86f; } t += dt * dir * (dir < 0 ? 1.35f : 1) * cfg.speed;
        if (dir > 0 && t >= last()) { t = last(); if (demo) rest = .6f; else { on = false; ended = true; } } else if (dir < 0 && t <= 0) { t = 0; on = demo = false; ended = true; }
    }
    static float ss(float t, float a, float b) { float x = std::clamp((t - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); } static float mi(float a, float b, float x) { return a + (b - a) * x; }
    static float mo(float t, float a, float f, float z) { float q = t - a; if (q <= 0) return 0; float w = f * 6.2832f, d = w * std::sqrt(1 - z * z); return 1 - std::exp(-z * w * q) * (std::cos(d * q) + z * w / d * std::sin(d * q)); }      // mola de 0 a 1
    void bit(float x, float y, float w, float h) { if (n < 4 && w > 1.2f && h > 1.2f) bits[n++] = { x, y, w, h, std::min(w, h) / 2 }; }
    float up(float row) const { return kind == SALTA ? 120 * row / 48 - row / 2 : 0; }      // quanto passa por cima da ilha
    float left(float mw, float gap, float row) const { return gap + std::max(mw * 1.08f + 26 * row / 48, kind == SALTA ? mw * .68f + 82 * row / 48 : 0.f); }
    void pose(float mw, float row, float gap, float round) {      // mw e row: largura e altura da ilha da musica; gap: espaco entre as duas
        const float q = row / 48, X = -gap - mw / 2; n = 0; give = squash = 0; float w, h, cx, cy = 0;
        if (kind == SALTA) {
            const float A = .24f, B = .78f, x0 = std::min(40 * q, mw * .24f); struct P { float x, y, r; }; auto at = [&](float s) -> P { if (s < A) { float e = ss(s, .05f, A); return { x0, mi(-2, -25, e) * q, mi(6, 15, e) * q }; } float u = std::min((s - A) / (B - A), 1.f); return { mi(x0, X, u), (mi(-25, 8, u) - 316 * u * (1 - u)) * q, 15 * q }; };
            glue = 16 * q; P c = at(t); cx = c.x; cy = c.y; w = h = 2 * c.r;
            if (t < B) for (auto& z : { std::pair<float, float>{ .028f, .76f }, { .055f, .53f }, { .08f, .33f } }) { P b = at(std::max(0.f, t - z.first)); bit(b.x, b.y, 2 * b.r * z.second, 2 * b.r * z.second); }      // cauda
            else {
                float s = t - B; w = mi(32 * q, mw, mo(t, B, 1.7f, .7f)); h = row - q * (18 * std::exp(-6.5f * s) * std::cos(15 * s) + 13 * std::exp(-((s - .055f) / .045f) * ((s - .055f) / .045f))); cy = row / 2 - h / 2; glue = mi(9, 3, ss(t, B, B + .3f)) * q;      // cai, espalha e volta
                if (s < .42f) for (auto& v : { P{ -1, 150, 8 }, P{ 1, 185, 7 }, P{ -.45f, 215, 5 } }) { float e = 1 - s / .42f; bit(X + v.x * ((26 + 105 * s) * q + w * .18f), (12 - 1.35f * v.y * s + 620 * s * s) * q, v.r * e * q, v.r * e * q); }
            }
            float s = t - A; squash = q * (s < 0 ? -8 * ss(t, 0, .16f) * (1 - ss(t, .17f, A)) : 7 * std::exp(-7 * s) * std::sin(20 * s));
        } else {
            const float B = .6f, inc = ss(t, 0, .3f), go = ss(t, .2f, B), r = mi(8, 17, inc) * q;
            if (t < B) { cx = (mi(12, -7, inc) - go * 47) * q; w = 2 * r + go * 15 * q; h = 2 * r - go * 6 * q; float a = cx + w * .3f, b = 8 * q; if (b > a) bit((a + b) / 2, 0, b - a, mi(26, 2.2f, ss(t, .24f, B)) * q); glue = mi(20, 13, go) * ss(t, 0, .18f) * q; give = -(3 * inc + 6 * go) * q; }      // incha e estica
            else {      // o fio arrebenta: cada lado recolhe o seu pedaco
                float s = t - B, e = mo(t, B + .05f, 1.6f, .7f), v = ss(t, B, B + .24f); cx = mi(-54 * q, X, mo(t, B, 1.4f, .78f)); w = mi(49 * q, mw, e); h = mi(28 * q, row, mo(t, B, 2.2f, .42f)); glue = mi(9, 3, ss(t, B, B + .3f)) * q; give = -9 * q * std::exp(-9 * s) * std::cos(21 * s);
                if (v < 1) { bit(mi(-19 * q, 9 * q, v), 0, (7 - 2 * v) * q, (7 - 2 * v) * q); bit(mi(-27 * q, cx + w / 2 - 6 * q, v), 0, 5 * q, 5 * q); }
            }
        }
        float m = std::min(w, h) / 2; ex = { cx, cy, w, h, mi(m, std::min(m, row / 2 * round), ss(t, hand() - .2f, hand())) }; glue = std::max(glue, 1.f);
    }
};
static Gota gota;
