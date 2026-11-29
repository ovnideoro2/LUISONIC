// Luisonic FM - efectos por voz (EQ 5 bandas, compresor tipo Distressor, distorsion, overdrive, delay, reverb)
// Portado del HTML. Se incluye desde Dsp.h (usa Biquad, clampf, PI_F definidos alli).
#pragma once

namespace lf {

enum VfKey {
    EQ_on, EQ_b0, EQ_b1, EQ_b2, EQ_b3, EQ_b4, EQ_q, EQ_fr,
    CP_on, CP_ratio, CP_opto, CP_hp, CP_dist, CP_brit, CP_inp, CP_att, CP_rel, CP_out, CP_mix,
    DS_on, DS_drive, DS_type, DS_bias, DS_tone, DS_lvl, DS_mix,
    OD_on, OD_drive, OD_tight, OD_mid, OD_tone, OD_lvl, OD_mix,
    DL_on, DL_div, DL_fb, DL_tone, DL_ping, DL_mod, DL_rate, DL_mix,
    RV_on, RV_size, RV_pre, RV_damp, RV_lo, RV_wid, RV_mix,
    VF_N };

// kind: 0 = float 0..1, 1 = bool, 2 = entero 0..mx
struct VfDef { int key; const char* id; const char* label; int kind; int mx; float def; };
inline const VfDef VF_DEFS[VF_N] = {
    { EQ_on, "eq_on", "EQ On", 1, 1, 0 },
    { EQ_b0, "eq_b0", "EQ 80", 0, 0, .5f }, { EQ_b1, "eq_b1", "EQ 300", 0, 0, .5f }, { EQ_b2, "eq_b2", "EQ 1k", 0, 0, .5f },
    { EQ_b3, "eq_b3", "EQ 3.5k", 0, 0, .5f }, { EQ_b4, "eq_b4", "EQ 9k", 0, 0, .5f },
    { EQ_q, "eq_q", "EQ Q", 0, 0, .4f }, { EQ_fr, "eq_fr", "EQ Shift", 0, 0, .5f },
    { CP_on, "cp_on", "Comp On", 1, 1, 0 }, { CP_ratio, "cp_ratio", "Comp Ratio", 2, 7, 3 },
    { CP_opto, "cp_opto", "Comp Opto", 1, 1, 0 }, { CP_hp, "cp_hp", "Comp Det HP", 1, 1, 0 },
    { CP_dist, "cp_dist", "Comp Dist", 2, 2, 0 }, { CP_brit, "cp_brit", "Comp Brit", 1, 1, 0 },
    { CP_inp, "cp_inp", "Comp Input", 0, 0, .5f }, { CP_att, "cp_att", "Comp Attack", 0, 0, .35f },
    { CP_rel, "cp_rel", "Comp Release", 0, 0, .5f }, { CP_out, "cp_out", "Comp Output", 0, 0, .62f },
    { CP_mix, "cp_mix", "Comp Mix", 0, 0, 1.f },
    { DS_on, "ds_on", "Dist On", 1, 1, 0 }, { DS_drive, "ds_drive", "Dist Drive", 0, 0, .5f },
    { DS_type, "ds_type", "Dist Tipo", 2, 3, 2 }, { DS_bias, "ds_bias", "Dist Bias", 0, 0, .2f },
    { DS_tone, "ds_tone", "Dist Tono", 0, 0, .6f }, { DS_lvl, "ds_lvl", "Dist Nivel", 0, 0, .5f },
    { DS_mix, "ds_mix", "Dist Mix", 0, 0, .6f },
    { OD_on, "od_on", "OD On", 1, 1, 0 }, { OD_drive, "od_drive", "OD Drive", 0, 0, .4f },
    { OD_tight, "od_tight", "OD Tight", 0, 0, .4f }, { OD_mid, "od_mid", "OD Mid", 0, 0, .5f },
    { OD_tone, "od_tone", "OD Tono", 0, 0, .5f }, { OD_lvl, "od_lvl", "OD Nivel", 0, 0, .5f },
    { OD_mix, "od_mix", "OD Mix", 0, 0, 1.f },
    { DL_on, "dl_on", "Delay On", 1, 1, 0 }, { DL_div, "dl_div", "Delay Tiempo", 2, 6, 3 },
    { DL_fb, "dl_fb", "Delay Fback", 0, 0, .4f }, { DL_tone, "dl_tone", "Delay Filtro", 0, 0, .6f },
    { DL_ping, "dl_ping", "Delay Ping", 0, 0, .7f }, { DL_mod, "dl_mod", "Delay Mod", 0, 0, .15f },
    { DL_rate, "dl_rate", "Delay M.Rate", 0, 0, .3f }, { DL_mix, "dl_mix", "Delay Mix", 0, 0, .3f },
    { RV_on, "rv_on", "Rev On", 1, 1, 0 }, { RV_size, "rv_size", "Rev Tamano", 0, 0, .5f },
    { RV_pre, "rv_pre", "Rev Pre", 0, 0, .1f }, { RV_damp, "rv_damp", "Rev Damp", 0, 0, .5f },
    { RV_lo, "rv_lo", "Rev Low Cut", 0, 0, .2f }, { RV_wid, "rv_wid", "Rev Ancho", 0, 0, 1.f },
    { RV_mix, "rv_mix", "Rev Mix", 0, 0, .3f },
};

// ---------------------------------------------------------------- EQ 5 bandas
struct VfEq {
    Biquad b[2][5];
    float last[7] = { -9, -9, -9, -9, -9, -9, -9 };
    void update(float fs, const float* p) {
        bool ch = false;
        for (int i = 0; i < 7; i++) if (p[EQ_b0 + i] != last[i]) { ch = true; last[i] = p[EQ_b0 + i]; }
        if (!ch) return;
        static const float f0[5] = { 80.f, 300.f, 1000.f, 3500.f, 9000.f };
        for (int k = 0; k < 5; k++) {
            const float gain = (p[EQ_b0 + k] - .5f) * 30.f;
            float f = f0[k], q = 1.f;
            if (k > 0 && k < 4) { q = .3f + p[EQ_q] * p[EQ_q] * 7.f; f = f0[k] * std::pow(2.f, (p[EQ_fr] - .5f) * 2.f); }
            const Biquad::Type t = k == 0 ? Biquad::LOWSHELF : (k == 4 ? Biquad::HIGHSHELF : Biquad::PEAK);
            b[0][k].set(t, fs, f, q, gain);
            b[1][k].copyCoefs(b[0][k]);
        }
    }
    inline void process(float& l, float& r) {
        for (int k = 0; k < 5; k++) { l = b[0][k].process(l); r = b[1][k].process(r); }
    }
};

// ---------------------------------------------------------------- compresor estilo Distressor
struct VfComp {
    float fs = 44100.f, gr = 0.f;
    float hs[2][2] = {}, dcs[2][2] = {};
    float K[5] = {};
    float iG = 1, oG = 1, mx = 1, sl = 0, aA = 0, aR = 0, th = -12, kn = 2;
    bool op = false, hp = false, br = false;
    int dm = 0;
    void prepare(float sr) {
        fs = sr; gr = 0;
        std::memset(hs, 0, sizeof(hs)); std::memset(dcs, 0, sizeof(dcs));
        const float w = 2.f * PI_F * 100.f / fs, cs = std::cos(w), al = std::sin(w) / 1.4142f, a0 = 1.f + al;
        K[0] = (1.f + cs) / 2.f / a0; K[1] = -(1.f + cs) / a0; K[2] = (1.f + cs) / 2.f / a0; K[3] = -2.f * cs / a0; K[4] = (1.f - al) / a0;
    }
    void update(const float* p) {
        static const float RT[8] = { 1, 2, 3, 4, 6, 10, 20, 100 };
        iG = dbToLin((p[CP_inp] - .5f) * 36.f); oG = dbToLin((p[CP_out] - .5f) * 36.f); mx = p[CP_mix];
        op = p[CP_opto] > .5f; hp = p[CP_hp] > .5f; br = p[CP_brit] > .5f; dm = (int)std::lround(p[CP_dist]);
        float R = RT[(int)clampf(std::round(p[CP_ratio]), 0.f, 7.f)];
        float at = .05f * std::pow(800.f, p[CP_att]), rl = 50.f * std::pow(70.f, p[CP_rel]);
        th = -12.f; kn = op ? 10.f : 2.f;
        if (br) { R = std::max(R, 10.f); th = -18.f; kn = 0.f; at *= .4f; rl *= .6f; }
        if (op) at = std::max(at, 6.f);
        sl = 1.f - 1.f / R;
        aA = std::exp(-1.f / (at * .001f * fs));
        const float dep = std::min(1.f, gr / 12.f);
        aR = std::exp(-1.f / (rl * (op ? .5f + 1.5f * dep : .4f + .6f * dep) * .001f * fs));
    }
    inline void process(float& l, float& r) {
        float x[2] = { l, r }, pk = 0.f;
        for (int c = 0; c < 2; c++) {
            float v = x[c] * iG;
            if (hp) { const float z = K[0] * v + hs[c][0]; hs[c][0] = K[1] * v - K[3] * z + hs[c][1]; hs[c][1] = K[2] * v - K[4] * z; v = z; }
            v = v < 0 ? -v : v; if (v > pk) pk = v;
        }
        const float o = 20.f * std::log10(pk + 1e-9f) - th;
        float rr = 0.f;
        if (2.f * o >= -kn) rr = (kn > 0.f && 2.f * o < kn) ? sl * (o + kn / 2.f) * (o + kn / 2.f) / (2.f * kn) : sl * o;
        gr = rr > gr ? aA * gr + (1.f - aA) * rr : aR * gr + (1.f - aR) * rr;
        const float gl = std::exp(-gr * .1151f);
        const float am = (dm || br) ? .15f + .85f * std::min(1.f, gr / 10.f) : 0.f;
        float* o2[2] = { &l, &r };
        for (int c = 0; c < 2; c++) {
            const float d = x[c];
            float v = d * iG * gl;
            if (am > 0.f) {
                const float e2 = (dm == 1 || br) ? .3f * am : 0.f, e3 = (dm == 2 || br) ? .33f * am : 0.f;
                v = v + e2 * v * v;
                const float t = v > 1.5f ? 1.5f : (v < -1.5f ? -1.5f : v);
                v = v - e3 * t * t * t;
                const float h = v - dcs[c][0] + .995f * dcs[c][1];
                dcs[c][0] = v; dcs[c][1] = h; v = h;
            }
            float w = v * oG * mx + d * (1.f - mx);
            if (!(w == w)) w = 0.f;
            *o2[c] = w > 4.f ? 4.f : (w < -4.f ? -4.f : w);
        }
    }
};

// ---------------------------------------------------------------- distorsion / overdrive
struct VfDrive {
    bool od = false;
    Biquad hp[2], pk[2], dc[2], lp[2];
    float curve[2048];
    int lt = -1; float lb = -1e9f;
    float pre = 1, lv = 1, dryG = 1, wetG = 0, prev[2] = {};
    float lastKey[8] = { -9, -9, -9, -9, -9, -9, -9, -9 };
    void prepare(float fs, bool isOd) {
        od = isOd;
        for (int c = 0; c < 2; c++) { hp[c].reset(); pk[c].reset(); dc[c].reset(); lp[c].reset(); prev[c] = 0; }
        dc[0].set(Biquad::HP, fs, 20.f, 1.f); dc[1].copyCoefs(dc[0]);
        pk[0].set(Biquad::PEAK, fs, 720.f, .9f, 0.f); pk[1].copyCoefs(pk[0]);
        for (int i = 0; i < 8; i++) lastKey[i] = -9;
        buildCurve(2, 0.f);
    }
    void buildCurve(int ty, float b) {
        for (int k = 0; k < 2048; k++) {
            const float x = (float)k / 2047.f * 2.f - 1.f + b;
            float a;
            switch (ty) {
            case 0: a = clampf(x * 1.5f, -1.f, 1.f); break;
            case 1: a = std::sin(x * 4.7f); break;
            case 2: a = x >= 0.f ? 1.f - std::exp(-3.f * x) : -.85f * (1.f - std::exp(2.f * x)); break;
            case 3: a = (x < 0.f ? -1.f : 1.f) * std::pow(std::fabs(x), .3f); break;
            default: a = std::tanh(2.5f * x); break;
            }
            curve[k] = a;
        }
    }
    // dist: drive,type(0..3),bias,tone,lvl,mix ; od: drive,tight,mid,tone,lvl,mix
    void update(float fs, float drive, float type, float bias, float tight, float mid, float tone, float lvl, float mix) {
        const float key[8] = { drive, type, bias, tight, mid, tone, lvl, mix };
        bool ch = false;
        for (int i = 0; i < 8; i++) if (key[i] != lastKey[i]) { ch = true; lastKey[i] = key[i]; }
        if (!ch) return;
        const int ty = od ? 4 : (int)std::lround(type);
        const float bs = od ? 0.f : bias;
        if (ty != lt || bs != lb) { buildCurve(ty, bs * .6f); lt = ty; lb = bs; }
        hp[0].set(Biquad::HP, fs, od ? 50.f + tight * tight * 700.f : 30.f, 1.f); hp[1].copyCoefs(hp[0]);
        pk[0].set(Biquad::PEAK, fs, 720.f, .9f, od ? (mid - .3f) * 20.f : 0.f); pk[1].copyCoefs(pk[0]);
        pre = 1.f + drive * drive * (od ? 25.f : 70.f);
        lp[0].set(Biquad::LP, fs, od ? 1500.f + tone * tone * 9000.f : 300.f + tone * tone * 13000.f, 1.f); lp[1].copyCoefs(lp[0]);
        lv = .1f + lvl * 1.2f;
        dryG = std::cos(mix * PI_F / 2.f); wetG = std::sin(mix * PI_F / 2.f);
    }
    inline float shape(float x) const {
        x = clampf(x, -1.f, 1.f);
        const float p = (x * .5f + .5f) * 2047.f;
        const int i = std::min(2046, (int)p);
        const float fr = p - (float)i;
        return curve[i] + (curve[i + 1] - curve[i]) * fr;
    }
    inline float chan(int c, float in) {
        float y = pk[c].process(hp[c].process(in)) * pre;
        const float s = .5f * (shape(.5f * (prev[c] + y)) + shape(y));
        prev[c] = y;
        return lp[c].process(dc[c].process(s)) * lv;
    }
    inline void process(float& l, float& r) {
        const float wl = chan(0, l), wr = chan(1, r);
        l = l * dryG + wl * wetG; r = r * dryG + wr * wetG;
    }
};

// ---------------------------------------------------------------- delay (estereo, sincronizado al tempo)
struct VfDelay {
    float fs = 44100.f;
    std::vector<float> bl, br;
    int wp = 0, size = 0;
    Biquad lp, hp;
    float ph = 0.f, tSec = .25f, fbG = 0.f, modAmp = 0.f, rate = 1.f, dryG = 1.f, wetG = 0.f, gLL = 1, gLR = 0, gRL = 1, gRR = 0;
    float lastLp = -1.f;
    void prepare(float sr) {
        fs = sr; size = (int)(sr * 3.6f) + 8;
        bl.assign((size_t)size, 0.f); br.assign((size_t)size, 0.f);
        wp = 0; ph = 0; lp.reset(); hp.reset(); lastLp = -1.f;
        hp.set(Biquad::HP, fs, 120.f, 1.f);
    }
    void update(const float* p, float bpm) {
        static const float DV[7] = { .125f, .25f, .375f, .5f, .75f, 1.f, 1.5f };
        tSec = clampf(DV[(int)clampf(std::round(p[DL_div]), 0.f, 6.f)] * 60.f / std::max(bpm, 20.f), .001f, 3.4f);
        fbG = p[DL_fb] * .92f;
        modAmp = p[DL_mod] * .004f;
        rate = .1f + p[DL_rate] * p[DL_rate] * 6.f;
        if (p[DL_tone] != lastLp) { lastLp = p[DL_tone]; lp.set(Biquad::LP, fs, 500.f + p[DL_tone] * p[DL_tone] * 14000.f, 1.f); }
        const float ping = p[DL_ping];
        const float aL = (1.f - ping) * PI_F / 4.f, aR = (1.f + ping) * PI_F / 4.f;
        gLL = std::cos(aL); gLR = std::sin(aL); gRL = std::cos(aR); gRR = std::sin(aR);
        dryG = std::cos(p[DL_mix] * PI_F / 2.f); wetG = std::sin(p[DL_mix] * PI_F / 2.f);
    }
    inline float rd(const std::vector<float>& b, float d) const {
        float pos = (float)wp - d;
        while (pos < 0.f) pos += (float)size;
        int i0 = (int)pos; const float fr = pos - (float)i0;
        if (i0 >= size) i0 -= size;
        int i1 = i0 + 1; if (i1 >= size) i1 = 0;
        return b[(size_t)i0] * (1.f - fr) + b[(size_t)i1] * fr;
    }
    inline void process(float& l, float& r) {
        ph += rate / fs; if (ph >= 1.f) ph -= 1.f;
        float d = (tSec + modAmp * std::sin(2.f * PI_F * ph)) * fs;
        d = clampf(d, 2.f, (float)size - 4.f);
        const float Ls = rd(bl, d), Rs = rd(br, d);
        const float in = (l + r) * .5f;
        bl[(size_t)wp] = in + Rs * fbG;
        br[(size_t)wp] = hp.process(lp.process(Ls));
        if (++wp >= size) wp = 0;
        const float wl = Ls * gLL + Rs * gRL, wr = Ls * gLR + Rs * gRR;
        l = l * dryG + wl * wetG; r = r * dryG + wr * wetG;
    }
};

// ---------------------------------------------------------------- reverb (FDN de 8 lineas, equivalente al IR de ruido del HTML)
struct VfReverb {
    static constexpr int N = 8;
    float fs = 44100.f;
    std::vector<float> line[N], pd;
    int len[N] = {}, wp[N] = {}, pdw = 0, pdLen = 1;
    float g[N] = {}, lpS[N] = {}, dampC = .3f, wid = 1.f, dryG = 1.f, wetG = 0.f;
    Biquad hp[2];
    float lastKey[3] = { -9, -9, -9 }, lastHp = -9.f;
    void prepare(float sr) {
        fs = sr;
        static const int base[N] = { 1031, 1327, 1523, 1801, 2053, 2311, 2579, 2837 };
        for (int i = 0; i < N; i++) {
            len[i] = std::max(16, (int)std::lround((float)base[i] * fs / 44100.f));
            line[i].assign((size_t)len[i] + 4, 0.f); wp[i] = 0; lpS[i] = 0.f;
        }
        pd.assign((size_t)(fs * .16f) + 8, 0.f); pdw = 0;
        hp[0].reset(); hp[1].reset();
        for (int i = 0; i < 3; i++) lastKey[i] = -9;
        lastHp = -9;
    }
    void update(const float* p) {
        if (p[RV_size] != lastKey[0] || p[RV_damp] != lastKey[1]) {
            lastKey[0] = p[RV_size]; lastKey[1] = p[RV_damp];
            const float rt = .4f + p[RV_size] * p[RV_size] * 4.6f;
            for (int i = 0; i < N; i++) g[i] = std::pow(10.f, -3.f * (float)len[i] / (fs * rt));
            dampC = p[RV_damp] * .7f;
        }
        if (p[RV_lo] != lastHp) { lastHp = p[RV_lo]; hp[0].set(Biquad::HP, fs, 20.f + p[RV_lo] * p[RV_lo] * 900.f, 1.f); hp[1].copyCoefs(hp[0]); }
        pdLen = std::max(1, std::min((int)pd.size() - 2, (int)(p[RV_pre] * .15f * fs)));
        wid = p[RV_wid];
        dryG = std::cos(p[RV_mix] * PI_F / 2.f); wetG = std::sin(p[RV_mix] * PI_F / 2.f);
    }
    inline void process(float& l, float& r) {
        const float in = (l + r) * .5f;
        pd[(size_t)pdw] = in;
        int rp = pdw - pdLen; if (rp < 0) rp += (int)pd.size();
        const float x = pd[(size_t)rp];
        if (++pdw >= (int)pd.size()) pdw = 0;
        float y[N], z[N];
        for (int i = 0; i < N; i++) {
            y[i] = line[i][(size_t)wp[i]];
            lpS[i] = lpS[i] * dampC + y[i] * (1.f - dampC);
            z[i] = lpS[i] * g[i];
        }
        // Hadamard 8x8
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h << 1)
                for (int j = i; j < i + h; j++) { const float a = z[j], b = z[j + h]; z[j] = a + b; z[j + h] = a - b; }
        for (int i = 0; i < N; i++) {
            line[i][(size_t)wp[i]] = x * .5f + z[i] * .35355339f;
            if (++wp[i] >= len[i]) wp[i] = 0;
        }
        float oL = (y[0] + y[2] + y[4] + y[6]) * .5f, oR = (y[1] + y[3] + y[5] + y[7]) * .5f;
        const float m = (oL + oR) * .5f, s = (oL - oR) * .5f;
        oL = m + s * wid; oR = m - s * wid;
        oL = hp[0].process(oL); oR = hp[1].process(oR);
        l = l * dryG + oL * wetG * OUTG; r = r * dryG + oR * wetG * OUTG;
    }
    static constexpr float OUTG = 1.2f;
};

// ---------------------------------------------------------------- cadena por voz
struct VoiceFx {
    float fs = 44100.f, bpm = 120.f;
    VfEq eq; VfComp cp; VfDrive ds, od; VfDelay dl; VfReverb rv;
    const float* p = nullptr;
    bool on[6] = {}, stereo = false;
    unsigned cnt = 0;
    void prepare(float sr) {
        fs = sr; eq = VfEq(); cp.prepare(sr); ds.prepare(sr, false); od.prepare(sr, true); dl.prepare(sr); rv.prepare(sr);
    }
    void setParams(const float* params, float tempo) {
        p = params; bpm = tempo;
        on[0] = p[EQ_on] > .5f; on[1] = p[CP_on] > .5f; on[2] = p[DS_on] > .5f; on[3] = p[OD_on] > .5f; on[4] = p[DL_on] > .5f; on[5] = p[RV_on] > .5f;
        stereo = on[4] || on[5];
    }
    bool active() const { return on[0] || on[1] || on[2] || on[3] || on[4] || on[5]; }
    float grDb() const { return cp.gr; }
    void refresh() {
        if (on[0]) eq.update(fs, p);
        if (on[1]) cp.update(p);
        if (on[2]) ds.update(fs, p[DS_drive], p[DS_type], p[DS_bias], 0, 0, p[DS_tone], p[DS_lvl], p[DS_mix]);
        if (on[3]) od.update(fs, p[OD_drive], 0, 0, p[OD_tight], p[OD_mid], p[OD_tone], p[OD_lvl], p[OD_mix]);
        if (on[4]) dl.update(p, bpm);
        if (on[5]) rv.update(p);
    }
    inline void process(float& l, float& r) {
        if ((cnt++ & 31u) == 0) refresh();
        if (on[0]) eq.process(l, r);
        if (on[1]) cp.process(l, r);
        if (on[2]) ds.process(l, r);
        if (on[3]) od.process(l, r);
        if (on[4]) dl.process(l, r);
        if (on[5]) rv.process(l, r);
    }
};

} // namespace lf
