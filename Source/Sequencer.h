// Luisonic FM - secuenciador: 6 pistas x 16 pasos, banco de 16 patterns (A1..D4). Portado del HTML.
// C++ puro. El cambio de pattern durante la reproduccion se aplica al terminar el compas (16 pasos).
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace lf {

constexpr int SEQ_TRACKS = 6, SEQ_STEPS = 16, SEQ_PATS = 16;

struct Pattern {
    uint8_t s[SEQ_TRACKS][SEQ_STEPS];
    Pattern() { clear(); }
    void clear() { std::memset(s, 0, sizeof(s)); }
    bool any() const { for (int t = 0; t < SEQ_TRACKS; t++) for (int i = 0; i < SEQ_STEPS; i++) if (s[t][i]) return true; return false; }
};

inline std::string patName(int i) {
    if (i < 0) i = 0;
    if (i >= SEQ_PATS) i = SEQ_PATS - 1;
    std::string o; o += "ABCD"[i >> 2]; o += (char)('1' + (i & 3));
    return o;
}

class Sequencer {
public:
    Pattern cur, bank[SEQ_PATS], clip;
    bool filled[SEQ_PATS] = {};
    bool hasClip = false;
    int patIndex = 0, pending = -1;

    Sequencer() { initDefault(); }
    // el mismo ritmo inicial del HTML: bombo a negras, caja en 2 y 4, hi-hat a corcheas, open hat en el paso 15
    void initDefault() {
        cur.clear();
        for (int i : { 0, 4, 8, 12 }) cur.s[0][i] = 1;
        for (int i : { 4, 12 }) cur.s[1][i] = 1;
        for (int i = 0; i < 16; i += 2) cur.s[3][i] = 1;
        cur.s[4][14] = 1;
    }

    // Llamar una vez por paso (semicorchea). trig(pista 0..5) se invoca por cada golpe.
    template <class F> void stepTick(int64_t step, F trig) {
        if (step > 0 && step % 16 == 0 && pending >= 0) apply(pending);
        for (int tr = 0; tr < SEQ_TRACKS; tr++)
            if (cur.s[tr][step % SEQ_STEPS]) trig(tr);
    }
    void commit() { if (filled[patIndex] || cur.any()) { bank[patIndex] = cur; filled[patIndex] = true; } }
    void apply(int i) {
        if (i < 0 || i >= SEQ_PATS) return;
        if (i == patIndex) { pending = -1; return; }
        commit(); patIndex = i;
        if (filled[i]) cur = bank[i]; else cur.clear();
        pending = -1;
    }
    void select(int i, bool playing) {
        if (i == patIndex && pending < 0) return;
        if (playing) { pending = i; return; }
        apply(i);
    }
    void toggle(int tr, int step) { if (tr >= 0 && tr < SEQ_TRACKS && step >= 0 && step < SEQ_STEPS) cur.s[tr][step] ^= 1; }
    void set(int tr, int step) { if (tr >= 0 && tr < SEQ_TRACKS && step >= 0 && step < SEQ_STEPS) cur.s[tr][step] = 1; }
    void clearTrack(int tr) { if (tr >= 0 && tr < SEQ_TRACKS) std::memset(cur.s[tr], 0, SEQ_STEPS); }
    void clearAll() { cur.clear(); }
    // "Wiggle": pasos al azar (30 %), como en el HTML
    void wiggleTrack(int tr) { if (tr >= 0 && tr < SEQ_TRACKS) for (int i = 0; i < SEQ_STEPS; i++) cur.s[tr][i] = (std::rand() % 100) < 30 ? 1 : 0; }
    void wiggleAll() { for (int t = 0; t < SEQ_TRACKS; t++) wiggleTrack(t); }
    void copyCur() { clip = cur; hasClip = true; }
    bool pasteCur() { if (!hasClip) return false; cur = clip; bank[patIndex] = cur; filled[patIndex] = true; return true; }
    bool has(int i) const { return i == patIndex ? cur.any() : (filled[i] && bank[i].any()); }

    // ---- guardado en el proyecto / en los patches (texto de 0/1)
    std::string serialize() const {
        std::string o; o += std::to_string(patIndex); o += '|';
        auto put = [&](const Pattern& p) { for (int t = 0; t < SEQ_TRACKS; t++) for (int i = 0; i < SEQ_STEPS; i++) o += p.s[t][i] ? '1' : '0'; o += '|'; };
        put(cur);
        for (int i = 0; i < SEQ_PATS; i++) { o += filled[i] ? 'F' : 'E'; put(bank[i]); }
        return o;
    }
    void deserialize(const std::string& in) {
        size_t pos = 0;
        auto nextTok = [&]() { size_t e = in.find('|', pos); std::string t = in.substr(pos, e == std::string::npos ? std::string::npos : e - pos); pos = e == std::string::npos ? in.size() : e + 1; return t; };
        auto get = [&](Pattern& p, const std::string& t, size_t off) {
            for (int tr = 0; tr < SEQ_TRACKS; tr++) for (int i = 0; i < SEQ_STEPS; i++) { const size_t k = off + (size_t)(tr * SEQ_STEPS + i); p.s[tr][i] = (k < t.size() && t[k] == '1') ? 1 : 0; }
        };
        const std::string idx = nextTok(); if (idx.empty()) return;
        const int pi = std::atoi(idx.c_str()); if (pi < 0 || pi >= SEQ_PATS) return;
        const std::string c = nextTok(); if ((int)c.size() < SEQ_TRACKS * SEQ_STEPS) return;
        get(cur, c, 0); patIndex = pi; pending = -1;
        for (int i = 0; i < SEQ_PATS; i++) { const std::string t = nextTok(); filled[i] = !t.empty() && t[0] == 'F'; get(bank[i], t, 1); }
    }
};

} // namespace lf
