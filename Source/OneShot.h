// Luisonic FM - render One-Shot de un instrumento a WAV PCM 16 bits / 44100 Hz estereo (el icono de diskette de cada pestana).
// C++ puro (sin JUCE). Usa una copia propia del motor: no toca el sonido en vivo ni depende del sample rate del host.
// Igual que exportWav() del HTML: sintesis + fader de pista + efectos propios + paneo (sin master ni compresor master),
// recorta el silencio del principio y del final y, si pasa de 0 dBFS, baja todo el archivo (jamas lo sube).
#pragma once
#include "Dsp.h"
#include <vector>
#include <cstdint>
#include <memory>
#include <cmath>

namespace lf {

struct OneShotSetup {
    float P[NK];
    float VF[VF_N];
    float bpm = 120.f;
};

constexpr int ONESHOT_SR = 44100;

inline void renderOneShot(int voice, const OneShotSetup& s, std::vector<float>& outL, std::vector<float>& outR)
{
    outL.clear(); outR.clear();
    if (voice < 0 || voice >= NV) return;
    const int sr = ONESHOT_SR;

    // duracion estimada (igual que el HTML): sintesis + .15 s + cola de delay / reverb, tope 12 s
    float dur = 0.f;
    dur = std::max(dur, (msA(s.P[C_att]) + msD(s.P[C_dec])) / 1000.f);
    dur = std::max(dur, (msA(s.P[M_att]) + msD(s.P[M_dec])) / 1000.f);
    if (s.P[N_vol] > 0.f) dur = std::max(dur, msD(s.P[N_dec]) / 1000.f);
    float tail = 0.f;
    if (s.VF[RV_on] > .5f) tail = .4f + s.VF[RV_size] * s.VF[RV_size] * 4.6f + s.VF[RV_pre] * .15f;
    if (s.VF[DL_on] > .5f) {
        static const float DV[7] = { .125f, .25f, .375f, .5f, .75f, 1.f, 1.5f };
        const float t = DV[(int)clampf(std::round(s.VF[DL_div]), 0.f, 6.f)] * 60.f / std::max(s.bpm, 20.f), fb = s.VF[DL_fb] * .92f;
        tail = std::max(tail, t * (1.f + (fb > .02f ? std::min(40.f, std::log(.001f) / std::log(fb)) : 0.f)));
    }
    const float lenS = std::min(12.f, dur + .15f + tail);
    const int total = (int)std::ceil((float)sr * lenS);

    auto eng = std::make_unique<Engine>();            // en el heap: el motor es grande y esto corre en un hilo aparte
    Engine& e = *eng;
    e.masterOn = false;
    e.bpm = s.bpm;
    for (int k = 0; k < NK; k++) e.P[voice][k] = s.P[k];
    for (int k = 0; k < VF_N; k++) e.VF[voice][k] = s.VF[k];
    e.prepare((float)sr);
    for (int v = 0; v < NV; v++) { e.mute[v] = false; e.solo[v] = false; }
    e.noteOn(voice, 1.f);

    std::vector<float> L((size_t)total), R((size_t)total);
    const int B = 2048;
    for (int pos = 0; pos < total; pos += B) {
        const int n = std::min(B, total - pos);
        e.process(L.data() + pos, R.data() + pos, n);
    }
    for (int i = 0; i < total; i++) { if (!std::isfinite(L[(size_t)i])) L[(size_t)i] = 0.f; if (!std::isfinite(R[(size_t)i])) R[(size_t)i] = 0.f; }

    int n = total;
    while (n > 1 && std::fabs(L[(size_t)n - 1]) < .0005f && std::fabs(R[(size_t)n - 1]) < .0005f) n--;
    n = std::min(total, n + (int)std::lround(sr * .03));
    int s0 = 0;
    while (s0 < n - 1 && std::fabs(L[(size_t)s0]) < .0003f && std::fabs(R[(size_t)s0]) < .0003f) s0++;
    s0 = std::max(0, s0 - (int)std::lround(sr * .002));
    float pk = 0.f;
    for (int i = s0; i < n; i++) pk = std::max(pk, std::max(std::fabs(L[(size_t)i]), std::fabs(R[(size_t)i])));
    const float g = pk > .98f ? .98f / pk : 1.f;
    outL.assign(L.begin() + s0, L.begin() + n);
    outR.assign(R.begin() + s0, R.begin() + n);
    if (g != 1.f) for (size_t i = 0; i < outL.size(); i++) { outL[i] *= g; outR[i] *= g; }
}

// WAV PCM 16 bits, estereo, 44100 Hz (cabecera de 44 bytes). Redondeo a entero con saturacion.
inline std::vector<uint8_t> encodeWav16(const std::vector<float>& L, const std::vector<float>& R, int sr = ONESHOT_SR)
{
    const uint32_t n = (uint32_t)L.size(), dataBytes = n * 4u;
    std::vector<uint8_t> o; o.reserve(44 + dataBytes);
    auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) o.push_back((uint8_t)((v >> (8 * i)) & 255u)); };
    auto p16 = [&](uint16_t v) { o.push_back((uint8_t)(v & 255u)); o.push_back((uint8_t)(v >> 8)); };
    auto tag = [&](const char* t) { for (int i = 0; i < 4; i++) o.push_back((uint8_t)t[i]); };
    tag("RIFF"); p32(36u + dataBytes); tag("WAVE"); tag("fmt "); p32(16); p16(1); p16(2); p32((uint32_t)sr); p32((uint32_t)sr * 4u); p16(4); p16(16);
    tag("data"); p32(dataBytes);
    auto q = [](float x) { x = x > 1.f ? 1.f : (x < -1.f ? -1.f : x); return (int16_t)std::lround(x * 32767.f); };
    for (uint32_t i = 0; i < n; i++) { p16((uint16_t)q(L[i])); p16((uint16_t)q(R[i])); }
    return o;
}

} // namespace lf
