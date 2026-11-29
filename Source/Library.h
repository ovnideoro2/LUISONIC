// Luisonic FM - biblioteca de memorias: 128 PRESETS por instrumento + 128 PATCHES.
// C++ puro (sin JUCE) para poder probarla offline con tools/test_dsp.cpp.
//
//  PRESET (por instrumento): estado completo de UN instrumento = portadora, modulador, ruido, volumen y paneo de pista
//          y TODA su cadena de efectos propia (EQ, compresor, distorsion, overdrive, delay, reverb: valores + ON/OFF).
//  PATCH:  kit completo = los 6 instrumentos (cada uno igual que un preset) + SU PROPIO set de patterns
//          (pattern actual + banco A1..D4). Cada patch tiene los suyos: no se pisan entre patches.
//
// Los datos de cada instrumento se guardan como texto "clave=valor;clave=valor" (las claves son los ids de los
// parametros sin el prefijo de instrumento), asi el formato sigue siendo valido aunque se agreguen parametros nuevos.
#pragma once
#include <string>
#include <vector>
#include <cstddef>
#include <cstdlib>

namespace lf {

constexpr int LIB_SLOTS = 128;

struct PresetSlot { bool used = false; std::string name; std::string data; };
struct PatchSlot  { bool used = false; std::string name; std::string voice[6]; std::string seq; };

class Library {
public:
    PresetSlot preset[6][LIB_SLOTS];
    PatchSlot  patch[LIB_SLOTS];

    // nombres sin tabuladores / saltos de linea, recortados
    static std::string cleanName(const std::string& in, size_t maxLen = 24) {
        std::string o;
        for (char c : in) { if (c == '\t' || c == '\n' || c == '\r') c = ' '; o += c; }
        size_t a = o.find_first_not_of(' ');
        if (a == std::string::npos) return std::string();
        size_t b = o.find_last_not_of(' ');
        o = o.substr(a, b - a + 1);
        if (o.size() > maxLen) o.resize(maxLen);
        return o;
    }

    std::string serialize() const {
        std::string o = "LFLIB1\n";
        for (int v = 0; v < 6; v++)
            for (int s = 0; s < LIB_SLOTS; s++) {
                const PresetSlot& p = preset[v][s];
                if (!p.used) continue;
                o += "P\t" + std::to_string(v) + "\t" + std::to_string(s) + "\t" + p.name + "\t" + p.data + "\n";
            }
        for (int s = 0; s < LIB_SLOTS; s++) {
            const PatchSlot& p = patch[s];
            if (!p.used) continue;
            o += "T\t" + std::to_string(s) + "\t" + p.name;
            for (int v = 0; v < 6; v++) o += "\t" + p.voice[v];
            o += "\t" + p.seq + "\n";
        }
        return o;
    }

    // Mezcla el texto en esta biblioteca. incomingWins=true: lo que viene pisa lo existente; false: solo rellena huecos.
    void deserialize(const std::string& in, bool incomingWins) {
        size_t pos = 0;
        bool first = true;
        while (pos < in.size()) {
            size_t e = in.find('\n', pos);
            std::string line = in.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
            pos = e == std::string::npos ? in.size() : e + 1;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (first) { first = false; if (line.rfind("LFLIB", 0) != 0) return; continue; }
            std::vector<std::string> f = split(line);
            if (f.empty()) continue;
            if (f[0] == "P" && f.size() >= 5) {
                const int v = toInt(f[1]), s = toInt(f[2]);
                if (v < 0 || v > 5 || s < 0 || s >= LIB_SLOTS) continue;
                PresetSlot& d = preset[v][s];
                if (d.used && !incomingWins) continue;
                d.used = true; d.name = f[3]; d.data = f[4];
            } else if (f[0] == "T" && f.size() >= 10) {
                const int s = toInt(f[1]);
                if (s < 0 || s >= LIB_SLOTS) continue;
                PatchSlot& d = patch[s];
                if (d.used && !incomingWins) continue;
                d.used = true; d.name = f[2];
                for (int v = 0; v < 6; v++) d.voice[v] = f[3 + (size_t)v];
                d.seq = f[9];
            }
        }
    }

private:
    static int toInt(const std::string& s) { return s.empty() ? -1 : std::atoi(s.c_str()); }
    static std::vector<std::string> split(const std::string& l) {
        std::vector<std::string> r; size_t p = 0;
        for (;;) { size_t t = l.find('\t', p); if (t == std::string::npos) { r.push_back(l.substr(p)); break; } r.push_back(l.substr(p, t - p)); p = t + 1; }
        return r;
    }
};

} // namespace lf
