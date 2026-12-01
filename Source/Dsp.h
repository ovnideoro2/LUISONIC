// Luisonic FM - motor de audio (C++ puro, sin dependencias de JUCE)
// Portado de voice() / trigger() / mezcla / compresor master del HTML (Luisonic_FM-v7-7).
//
//  Cada instrumento (BD, SD, TOM, CH, OH, CYM) = 2 operadores FM estilo OPL3 (operador 0 = portadora con feedback,
//  operador 1 = modulador que modula la FRECUENCIA de la portadora) + ruido filtrado. Despues: fader de pista,
//  cadena de efectos propia (EQ > comp > dist > overdrive > delay > reverb), paneo, master y compresor master.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace lf {

constexpr float PI_F = 3.14159265358979323846f;
inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float dbToLin(float d) { return std::pow(10.f, d / 20.f); }
inline float linToDb(float x) { return 20.f * std::log10(std::max(x, 1e-9f)); }

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed = 0x9E3779B9u) : s(seed ? seed : 1u) {}
    inline float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) * (1.f / 8388608.f) - 1.f; }
};

// Biquad con la misma convencion que Web Audio (Q en dB para LP/HP).
struct Biquad {
    enum Type { LP, HP, BP, NOTCH, PEAK, LOWSHELF, HIGHSHELF };
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set(Type t, float fs, float f, float q, float gainDb = 0.f) {
        f = clampf(f, 10.f, fs * .45f);
        const float w = 2.f * PI_F * f / fs, c = std::cos(w), s = std::sin(w);
        float a0 = 1.f, al;
        switch (t) {
        case LP: al = s / (2.f * std::pow(10.f, q / 20.f)); a0 = 1 + al; b0 = (1 - c) * .5f; b1 = 1 - c; b2 = b0; a1 = -2 * c; a2 = 1 - al; break;
        case HP: al = s / (2.f * std::pow(10.f, q / 20.f)); a0 = 1 + al; b0 = (1 + c) * .5f; b1 = -(1 + c); b2 = b0; a1 = -2 * c; a2 = 1 - al; break;
        case BP: al = s / (2.f * std::max(q, 1e-3f)); a0 = 1 + al; b0 = al; b1 = 0; b2 = -al; a1 = -2 * c; a2 = 1 - al; break;
        case NOTCH: al = s / (2.f * std::max(q, 1e-3f)); a0 = 1 + al; b0 = 1; b1 = -2 * c; b2 = 1; a1 = -2 * c; a2 = 1 - al; break;
        case PEAK: {
            const float A = std::pow(10.f, gainDb / 40.f);
            al = s / (2.f * std::max(q, 1e-3f)); a0 = 1 + al / A; b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a1 = -2 * c; a2 = 1 - al / A; break; }
        case LOWSHELF: {
            const float A = std::pow(10.f, gainDb / 40.f), t2 = 2.f * std::sqrt(A) * (s * .5f * 1.41421356f);
            b0 = A * ((A + 1) - (A - 1) * c + t2); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - t2);
            a0 = (A + 1) + (A - 1) * c + t2; a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - t2; break; }
        case HIGHSHELF: {
            const float A = std::pow(10.f, gainDb / 40.f), t2 = 2.f * std::sqrt(A) * (s * .5f * 1.41421356f);
            b0 = A * ((A + 1) + (A - 1) * c + t2); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - t2);
            a0 = (A + 1) - (A - 1) * c + t2; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - t2; break; }
        }
        const float ia = 1.f / a0;
        b0 *= ia; b1 *= ia; b2 *= ia; a1 *= ia; a2 *= ia;
    }
    inline float process(float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void copyCoefs(const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }
};

} // namespace lf

#include "VoiceFx.h"

namespace lf {

// ================================================================ parametros de cada instrumento
// Las claves (ids) son las mismas que usan los presets, el estado del proyecto y la automatizacion del DAW.
enum Key {
    C_vol, C_wav, C_fbk, C_mult, C_tune, C_fall, C_att, C_dec,      // portadora
    M_vol, M_wav, M_mult, M_tune, M_fall, M_att, M_dec,             // modulador
    N_vol, N_tone, N_dec,                                           // ruido
    T_lvl, T_pan,                                                   // pista (volumen / paneo)
    NK };

// kind: 0 = float 0..1, 2 = entero 0..mx (wav 0..7, mult 0..15)
struct KeyDef { int key; const char* id; const char* label; int kind; int mx; };
inline const KeyDef KEY_DEFS[NK] = {
    { C_vol, "c_vol", "Carrier Vol", 0, 0 }, { C_wav, "c_wav", "Carrier Wave", 2, 7 }, { C_fbk, "c_fbk", "Carrier Fbk", 0, 0 },
    { C_mult, "c_mult", "Carrier Mult", 2, 15 }, { C_tune, "c_tune", "Carrier Tune", 0, 0 }, { C_fall, "c_fall", "Carrier Fall", 0, 0 },
    { C_att, "c_att", "Carrier Att", 0, 0 }, { C_dec, "c_dec", "Carrier Dec", 0, 0 },
    { M_vol, "m_vol", "Mod Vol", 0, 0 }, { M_wav, "m_wav", "Mod Wave", 2, 7 }, { M_mult, "m_mult", "Mod Mult", 2, 15 },
    { M_tune, "m_tune", "Mod Tune", 0, 0 }, { M_fall, "m_fall", "Mod Fall", 0, 0 }, { M_att, "m_att", "Mod Att", 0, 0 },
    { M_dec, "m_dec", "Mod Dec", 0, 0 },
    { N_vol, "n_vol", "Noise Vol", 0, 0 }, { N_tone, "n_tone", "Noise Tone", 0, 0 }, { N_dec, "n_dec", "Noise Dec", 0, 0 },
    { T_lvl, "lvl", "Track Vol", 0, 0 }, { T_pan, "pan", "Track Pan", 0, 0 },
};

constexpr int NV = 6;
inline const char* const VOICE_NAME[NV] = { "BD", "SD", "TOM", "CH", "OH", "CYM" };
inline const int VOICE_BASE_HZ[NV] = { 50, 180, 110, 330, 330, 330 };   // frecuencia base de cada instrumento (D(base, ...) del HTML)

// valores iniciales por instrumento (los mismos del arreglo trk[] del HTML)
inline const float DEFAULTS[NV][NK] = {
    // c: vol wav fbk mult tune fall att dec | m: vol wav mult tune fall att dec | n: vol tone dec | lvl pan
    { .9f, 0, .1f, 1, .5f, .35f, 0, .35f,   .45f, 0, 1, .5f, .5f, 0, .2f,   0, .5f, .2f,   .8f, .5f },   // BD
    { .8f, 0, 0,   1, .5f, .25f, 0, .3f,    .5f,  1, 3, .5f, .2f, 0, .25f,  .6f, .4f, .3f,  .8f, .5f },   // SD
    { .9f, 0, 0,   1, .5f, .25f, 0, .45f,   .25f, 0, 2, .5f, .2f, 0, .2f,   0, .5f, .2f,   .8f, .5f },   // TOM
    { .6f, 6, 0,   5, .5f, 0,    0, .12f,   .7f,  6, 8, .5f, 0,   0, .1f,   .5f, .9f, .1f,  .8f, .5f },   // CH
    { .6f, 6, 0,   5, .5f, 0,    0, .35f,   .7f,  6, 8, .5f, 0,   0, .35f,  .5f, .9f, .35f, .8f, .5f },   // OH
    { .6f, 6, 0,   6, .5f, 0,    0, .6f,    .8f,  6, 9, .5f, 0,   0, .6f,   .5f, .8f, .6f,  .8f, .5f },   // CYM
};

inline const float MULTS[16] = { .5f, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 15, 16, 20, 24 };
inline float msA(float v) { return 2.f + v * v * 400.f; }     // ataque en ms
inline float msD(float v) { return 15.f + v * v * 2500.f; }   // decay en ms

// ================================================================ formas de onda estilo OPL3 (tablas con limite de armonicos, como PeriodicWave)
struct WaveBank {
    static constexpr int N = 4096, NB = 12, NHARM = 63;
    static constexpr int BANK_H[NB] = { 63, 48, 32, 24, 16, 12, 8, 6, 4, 3, 2, 1 };
    std::vector<float> tab[8][NB];

    static float wf(int i, double p) {
        const double s = std::sin(2.0 * 3.14159265358979323846 * p);
        switch (i) {
        case 0: return (float)s;
        case 1: return (float)(s > 0 ? s : 0);
        case 2: return (float)std::fabs(s);
        case 3: return (float)(std::fmod(p, .5) < .25 ? std::fabs(s) : 0.0);
        case 4: return (float)(p < .5 ? std::sin(4.0 * 3.14159265358979323846 * p) : 0.0);
        case 5: return (float)(p < .5 ? std::fabs(std::sin(4.0 * 3.14159265358979323846 * p)) : 0.0);
        case 6: return (float)(s >= 0 ? 1.0 : -1.0);
        default: { const double a = std::fabs(s); return (float)((s > 0 ? 1.0 : (s < 0 ? -1.0 : 0.0)) * (1.0 - std::pow(1.0 - a, 3.0))); }
        }
    }
    WaveBank() {
        std::vector<float> cs(N), sn(N);
        for (int i = 0; i < N; i++) { cs[(size_t)i] = (float)std::cos(2.0 * 3.14159265358979323846 * i / N); sn[(size_t)i] = (float)std::sin(2.0 * 3.14159265358979323846 * i / N); }
        for (int w = 0; w < 8; w++) {
            // coeficientes de Fourier como en el HTML (256 muestras, armonicos 1..63; sin continua)
            double re[NHARM + 1] = {}, im[NHARM + 1] = {};
            const int M = 256;
            for (int k = 1; k <= NHARM; k++) {
                double a = 0, b = 0;
                for (int n = 0; n < M; n++) { const double v = wf(w, (double)n / M); a += v * std::cos(2.0 * 3.14159265358979323846 * k * n / M); b += v * std::sin(2.0 * 3.14159265358979323846 * k * n / M); }
                re[k] = 2.0 * a / M; im[k] = 2.0 * b / M;
            }
            float norm = 1.f;
            for (int b = 0; b < NB; b++) {
                std::vector<float>& t = tab[w][b];
                t.assign((size_t)N + 1, 0.f);
                for (int i = 0; i < N; i++) {
                    double acc = 0;
                    for (int k = 1; k <= BANK_H[b]; k++) { const int idx = (int)(((long long)k * i) % N); acc += re[k] * cs[(size_t)idx] + im[k] * sn[(size_t)idx]; }
                    t[(size_t)i] = (float)acc;
                }
                if (b == 0) {   // normalizacion como PeriodicWave: pico = 1 (misma escala para todas las tablas de la onda)
                    float mx = 1e-9f;
                    for (int i = 0; i < N; i++) mx = std::max(mx, std::fabs(t[(size_t)i]));
                    norm = 1.f / mx;
                }
                for (int i = 0; i < N; i++) t[(size_t)i] *= norm;
                t[(size_t)N] = t[0];
            }
        }
    }
    static const WaveBank& get() { static const WaveBank wb; return wb; }
    // lectura con interpolacion lineal; la tabla se elige segun cuantos armonicos caben bajo Nyquist
    inline float read(int w, float ph, float absFreq, float fs) const {
        const int allowed = (int)(fs * .5f / std::max(absFreq, 1.f));
        int b = 0;
        while (b < NB - 1 && BANK_H[b] > allowed) b++;
        const std::vector<float>& t = tab[w][b];
        const float x = ph * (float)N;
        int i = (int)x; if (i >= N) i = N - 1;
        const float fr = x - (float)i;
        return t[(size_t)i] + (t[(size_t)i + 1] - t[(size_t)i]) * fr;
    }
};

// ================================================================ un golpe (un instrumento disparado)
struct FmHit {
    struct Op {
        int wav = 0;
        float f = 100, drop = 1, cur = 100, ratio = 1, fallN = 1;
        float attN = 1, decN = 1, peak = .0001f, dr = 1, env = .0001f, ph = 0;
        void setup(float wavP, float multP, float tuneP, float fallP, float attP, float decP, float vol, float base, bool isCar, float fs) {
            wav = (int)clampf(std::round(wavP), 0.f, 7.f);
            const int mi = (int)clampf(std::round(multP), 0.f, 15.f);
            f = base * MULTS[mi] * std::pow(2.f, (tuneP - .5f) * 2.f);
            const float decS = msD(decP) / 1000.f;
            drop = 1.f + fallP * 6.f;
            fallN = std::max(1.f, (.02f + decS * .15f) * fs);
            cur = f * drop;
            ratio = drop > 1.f ? std::exp(-std::log(drop) / fallN) : 1.f;
            attN = std::max(1.f, msA(attP) / 1000.f * fs);
            decN = std::max(1.f, decS * fs);
            peak = isCar ? std::max(.0001f, vol) : std::max(.0001f, vol * 6.f * f);
            dr = peak > .0001f ? std::exp(std::log(.0001f / peak) / decN) : 1.f;
            env = .0001f; ph = 0;
        }
        inline void stepEnv(long n) {
            if ((float)n < attN) env = .0001f + (peak - .0001f) * ((float)n / attN);
            else if ((float)n < attN + decN) { if ((float)(n - 1) < attN) env = peak; else env *= dr; }
            else env = 0.f;
        }
        inline void stepFreq(long n) { cur = (float)n < fallN ? cur * ratio : f; }
        inline float endN(float fs) const { return attN + decN + .05f * fs; }
    };

    bool active = false;
    float fs = 44100.f, vel = 1.f, fbAmp = 0.f;
    long n = 0;
    Op c, m;
    float fbBuf[128];
    int fbPos = 0;
    bool noiseOn = false;
    float nEnv = 0, nDr = 1, nEndN = 1, nDecN = 1;
    Biquad nHp;
    Rng rng;
    float endN = 1;
    const WaveBank* wb = nullptr;

    void init(const float* p, float base, float sr, float v, uint32_t seed) {
        fs = sr; vel = v; n = 0; active = true; fbPos = 0; wb = &WaveBank::get();
        std::memset(fbBuf, 0, sizeof(fbBuf));
        rng = Rng(seed);
        c.setup(p[C_wav], p[C_mult], p[C_tune], p[C_fall], p[C_att], p[C_dec], p[C_vol], base, true, fs);
        m.setup(p[M_wav], p[M_mult], p[M_tune], p[M_fall], p[M_att], p[M_dec], p[M_vol], base, false, fs);
        fbAmp = p[C_fbk] > 0.f ? p[C_fbk] * c.f * 1.5f : 0.f;
        noiseOn = p[N_vol] > 0.f;
        if (noiseOn) {
            nEnv = p[N_vol] * .8f;
            nDecN = std::max(1.f, msD(p[N_dec]) / 1000.f * fs);
            nDr = nEnv > .0001f ? std::exp(std::log(.0001f / nEnv) / nDecN) : 1.f;
            nEndN = nDecN + .05f * fs;
            nHp.reset(); nHp.set(Biquad::HP, fs, 300.f + p[N_tone] * 9000.f, 1.f);
            for (int i = (int)((rng.next() * .5f + .5f) * 5000.f); i > 0; i--) rng.next();   // arranque aleatorio en el ruido
        }
        endN = std::max(c.endN(fs), noiseOn ? nEndN : 0.f);
    }
    inline float tick() {
        c.stepEnv(n); m.stepEnv(n);
        const float nyq = fs * .5f;
        // modulador (su salida, en Hz, suma a la frecuencia de la portadora)
        float mo = 0.f;
        if ((float)n < m.endN(fs)) {
            const float fm = clampf(m.cur, -nyq, nyq);
            mo = wb->read(m.wav, m.ph, std::fabs(fm), fs) * m.env;
            m.ph += fm / fs; m.ph -= std::floor(m.ph);
        }
        // portadora con feedback (senal cruda de hace 128 muestras)
        const float fb = fbBuf[fbPos];
        const float fc = clampf(c.cur + mo + fbAmp * fb, -nyq, nyq);
        const float raw = wb->read(c.wav, c.ph, std::fabs(fc), fs);
        c.ph += fc / fs; c.ph -= std::floor(c.ph);
        fbBuf[fbPos] = raw; fbPos = (fbPos + 1) & 127;
        float y = raw * c.env;
        if (noiseOn && (float)n < nEndN) {
            y += nHp.process(rng.next()) * nEnv;
            if ((float)n < nDecN) nEnv *= nDr; else nEnv = 0.f;
        }
        c.stepFreq(n); m.stepFreq(n);
        ++n;
        if ((float)n >= endN) active = false;
        return y * vel;
    }
};

// ================================================================ compresor master (equivalente al DynamicsCompressor por defecto de Web Audio)
//  threshold -24 dB, rodilla 30 dB, ratio 12, ataque 3 ms, release 250 ms, con la ganancia de compensacion automatica de Chrome.
struct MasterComp {
    float fs = 44100.f, thrDb = -24.f, kneeDb = 30.f, ratio = 12.f;
    float lt = 0, kneeT = 0, kneeTDb = 0, yKneeTDb = 0, k = 5.f, slope = 0, makeup = 1.f;
    float envDb = 0.f, ca = 0.f, cr = 0.f;
    float kneeCurve(float x, float kk) const { return x < lt ? x : lt + (1.f - std::exp(-kk * (x - lt))) / kk; }
    float slopeAt(float x, float kk) const {
        if (x < lt) return 1.f;
        const float x2 = x * 1.001f;
        const float xDb = linToDb(x), x2Db = linToDb(x2), yDb = linToDb(kneeCurve(x, kk)), y2Db = linToDb(kneeCurve(x2, kk));
        return (y2Db - yDb) / (x2Db - xDb);
    }
    float kAtSlope(float desired) const {
        const float x = dbToLin(thrDb + kneeDb);
        float minK = .1f, maxK = 10000.f, kk = 5.f;
        for (int i = 0; i < 15; i++) {
            if (slopeAt(x, kk) < desired) maxK = kk; else minK = kk;
            kk = std::sqrt(minK * maxK);
        }
        return kk;
    }
    float saturate(float x) const {
        if (x < kneeT) return kneeCurve(x, k);
        return dbToLin(yKneeTDb + slope * (linToDb(x) - kneeTDb));
    }
    void prepare(float sr) {
        fs = sr; envDb = 0.f;
        lt = dbToLin(thrDb); slope = 1.f / ratio;
        kneeTDb = thrDb + kneeDb; kneeT = dbToLin(kneeTDb);
        k = kAtSlope(slope);
        yKneeTDb = linToDb(kneeCurve(kneeT, k));
        makeup = std::pow(1.f / saturate(1.f), .6f);
        ca = std::exp(-1.f / (.003f * fs)); cr = std::exp(-1.f / (.25f * fs));
    }
    inline void process(float& l, float& r) {
        const float in = std::max(std::fabs(l), std::fabs(r));
        float tgt = 0.f;
        if (in > 1e-4f) { const float att = saturate(in) / in; tgt = std::max(0.f, -linToDb(att)); }
        envDb = tgt > envDb ? ca * envDb + (1.f - ca) * tgt : cr * envDb + (1.f - cr) * tgt;
        const float g = dbToLin(-envDb) * makeup;
        l *= g; r *= g;
    }
};

// ================================================================ motor
class Engine {
public:
    static constexpr int NH = 8;          // golpes simultaneos por instrumento
    float P[NV][NK];
    float VF[NV][VF_N];
    float master = .8f;
    bool mute[NV] = {}, solo[NV] = {};
    float bpm = 120.f;
    bool masterOn = true;                 // false = sin master ni compresor master (lo usa el render One-Shot, igual que el HTML)

    Engine() {
        for (int v = 0; v < NV; v++) std::memcpy(P[v], DEFAULTS[v], sizeof(P[v]));
        for (int v = 0; v < NV; v++) for (int k = 0; k < VF_N; k++) VF[v][k] = VF_DEFS[k].def;
    }
    float grDb(int v) const { return vfx[v].grDb(); }

    void prepare(float sampleRate) {
        fs = sampleRate;
        WaveBank::get();                  // arma las tablas una sola vez
        for (int v = 0; v < NV; v++) { for (int i = 0; i < NH; i++) hits[v][i].active = false; vfx[v].prepare(fs); lvlS[v] = P[v][T_lvl]; }
        mcomp.prepare(fs);
        smoothA = 1.f - std::exp(-1.f / (.005f * fs));
    }
    bool audible(int v) const {
        bool anySolo = false;
        for (int i = 0; i < NV; i++) anySolo |= solo[i];
        return !mute[v] && (!anySolo || solo[v]);
    }
    void noteOn(int v, float vel) {
        if (v < 0 || v >= NV || !audible(v)) return;
        int slot = -1;
        for (int i = 0; i < NH; i++) if (!hits[v][i].active) { slot = i; break; }
        if (slot < 0) { long best = -1; for (int i = 0; i < NH; i++) if (hits[v][i].n > best) { best = hits[v][i].n; slot = i; } }
        hits[v][slot].init(P[v], (float)VOICE_BASE_HZ[v], fs, clampf(vel, 0.f, 1.f), seedCounter += 0x9E3779B1u);
    }
    void allOff() { for (int v = 0; v < NV; v++) for (int i = 0; i < NH; i++) hits[v][i].active = false; }

    // vOut (opcional): 12 punteros (L,R de cada instrumento) con la senal individual (despues de fader, FX propios y paneo; antes de master).
    void process(float* L, float* R, int num, float* const* vOut = nullptr) {
        const float mg = masterOn ? master : 1.f;
        for (int v = 0; v < NV; v++) vfx[v].setParams(VF[v], bpm);
        for (int s = 0; s < num; s++) {
            float oL = 0, oR = 0;
            for (int v = 0; v < NV; v++) {
                float x = 0.f;
                bool any = false;
                for (int i = 0; i < NH; i++) if (hits[v][i].active) { x += hits[v][i].tick(); any = true; }
                lvlS[v] += (P[v][T_lvl] - lvlS[v]) * smoothA;
                if (!any && !vfx[v].active()) continue;
                x *= lvlS[v];
                const float pan = clampf(P[v][T_pan] * 2.f - 1.f, -1.f, 1.f);
                float l, r;
                if (vfx[v].active()) {
                    float fl = x, fr = x;
                    vfx[v].process(fl, fr);
                    if (vfx[v].stereo) {      // panner estereo (igual que StereoPannerNode)
                        const float xx = pan <= 0.f ? pan + 1.f : pan, gL = std::cos(xx * PI_F / 2.f), gR = std::sin(xx * PI_F / 2.f);
                        if (pan <= 0.f) { l = fl + fr * gL; r = fr * gR; } else { l = fl * gL; r = fr + fl * gR; }
                    } else { const float a = (pan + 1.f) * .5f * (PI_F * .5f); l = fl * std::cos(a); r = fl * std::sin(a); }
                } else { const float a = (pan + 1.f) * .5f * (PI_F * .5f); l = x * std::cos(a); r = x * std::sin(a); }
                if (!std::isfinite(l)) l = 0.f;
                if (!std::isfinite(r)) r = 0.f;
                if (vOut != nullptr && vOut[v * 2] != nullptr && vOut[v * 2 + 1] != nullptr) {
                    vOut[v * 2][s] = clampf(l, -4.f, 4.f); vOut[v * 2 + 1][s] = clampf(r, -4.f, 4.f);   // salida propia: no suena en el Main (como Titanwerk Multi). Tope de seguridad +12 dBFS (no toca el sonido normal)
                    continue;
                }
                oL += l; oR += r;
            }
            oL *= mg; oR *= mg;
            if (masterOn) mcomp.process(oL, oR);
            if (!std::isfinite(oL)) oL = 0;
            if (!std::isfinite(oR)) oR = 0;
            L[s] = oL; R[s] = oR;
        }
    }

private:
    float fs = 44100.f, smoothA = .01f;
    FmHit hits[NV][NH];
    VoiceFx vfx[NV];
    MasterComp mcomp;
    float lvlS[NV] = {};
    uint32_t seedCounter = 12345u;
};

} // namespace lf
