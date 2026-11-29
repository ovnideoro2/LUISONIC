// Prueba offline del motor: renderiza cada instrumento y comprueba que no haya NaN, picos absurdos o silencio.
#include "../Source/Dsp.h"
#include "../Source/OneShot.h"
#include "../Source/Library.h"
#include "../Source/Sequencer.h"
#include "../Source/Factory.h"
#include <map>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cstring>
using namespace lf;
static void wav(const char* fn, const std::vector<float>& L, const std::vector<float>& R, int sr) {
    FILE* f = fopen(fn, "wb"); int n = (int)L.size(); int ds = n * 4;
    auto w32 = [&](int v) { fwrite(&v, 4, 1, f); }; auto w16 = [&](short v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); w32(36 + ds); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(2); w32(sr); w32(sr * 4); w16(4); w16(16); fwrite("data", 1, 4, f); w32(ds);
    for (int i = 0; i < n; i++) { short a = (short)(clampf(L[i], -1, 1) * 32767), b = (short)(clampf(R[i], -1, 1) * 32767); w16(a); w16(b); }
    fclose(f);
}

// aplica "clave=valor;..." a un instrumento del motor (lo mismo que hace applyPairs() en el plugin, pero sin DAW)
static int applyData(Engine& e, int v, const std::string& data) {
    std::map<std::string, float> m; std::stringstream ss(data); std::string tok; int n = 0;
    while (std::getline(ss, tok, ';')) { const size_t q = tok.find('='); if (q == std::string::npos) continue; m[tok.substr(0, q)] = (float)std::atof(tok.substr(q + 1).c_str()); }
    for (int k = 0; k < NK; k++) { auto it = m.find(KEY_DEFS[k].id); if (it != m.end()) { e.P[v][k] = it->second; n++; } }
    for (int k = 0; k < VF_N; k++) { auto it = m.find(std::string("fx_") + VF_DEFS[k].id); if (it != m.end()) { e.VF[v][k] = it->second; n++; } }
    return n;
}
static int extraTests(const char* outDir) {
    int bad = 0; const int sr = 44100;
    // presets de fabrica: 60 presets, todos con TODOS los parametros (NK + VF_N) y sonido sano
    { int worstKeys = 1 << 30, nan = 0; float maxPk = 0, minPk = 9;
      for (int v = 0; v < NV; v++) for (int i = 0; i < FACTORY_PRESETS_PER_VOICE; i++) {
          Engine e; e.prepare((float)sr); const int n = applyData(e, v, FACTORY_PRESETS[v][i].data); worstKeys = std::min(worstKeys, n);
          e.noteOn(v, 1.f); std::vector<float> L(sr * 2), R(sr * 2); e.process(L.data(), R.data(), sr * 2);
          float pk = 0; for (size_t k = 0; k < L.size(); k++) { if (!std::isfinite(L[k])) nan++; pk = std::max(pk, std::fabs(L[k])); }
          maxPk = std::max(maxPk, pk); minPk = std::min(minPk, pk);
          if (pk < .005f) { printf("  preset mudo: %s %d %s\n", VOICE_NAME[v], i + 1, FACTORY_PRESETS[v][i].name); bad++; } }
      printf("presets de fabrica: claves minimas aplicadas=%d (esperado %d) nan=%d pico min=%.3f max=%.3f\n", worstKeys, NK + VF_N, nan, minPk, maxPk);
      if (worstKeys != NK + VF_N || nan || maxPk > 6.f) bad++; }
    // patches de fabrica + patterns
    { Library lib; seedFactory(lib); int ok = 1; for (int i = 0; i < FACTORY_PATCH_COUNT; i++) ok = ok && lib.patch[i].used && !lib.patch[i].voice[5].empty();
      Sequencer q; q.deserialize(lib.patch[0].seq); int steps = 0; for (int t = 0; t < 6; t++) for (int k = 0; k < 16; k++) steps += q.cur.s[t][k];
      int filled = 0; for (int i = 0; i < SEQ_PATS; i++) filled += q.filled[i];
      printf("patches=%d nombre0=%s pasos del pattern A1=%d patterns de fabrica=%d idx=%d\n", FACTORY_PATCH_COUNT, lib.patch[0].name.c_str(), steps, filled, q.patIndex);
      if (!ok || steps != 25 || filled != 10 || q.patIndex != 0 || lib.preset[3][9].name != "close") bad++; }
    // secuenciador: cambio de pattern al final del compas, copy/paste, serializacion
    { Sequencer q; int hits = 0; q.toggle(2, 3); q.select(5, true); if (q.pending != 5 || q.patIndex != 0) bad++;
      for (int st = 0; st < 33; st++) q.stepTick(st, [&](int) { hits++; });
      if (q.patIndex != 5 || q.pending != -1) { printf("fallo cambio de pattern\n"); bad++; }
      q.toggle(1, 1); q.copyCur(); q.select(7, false); q.pasteCur(); const std::string t = q.serialize(); Sequencer r; r.deserialize(t);
      int ok = r.patIndex == 7 && r.cur.s[1][1] && r.filled[0] && r.filled[7] && !r.filled[9] && patName(15) == "D4" && patName(5) == "B2";
      printf("secuenciador %s\n", ok ? "ok" : "FALLO"); if (!ok) bad++; }
    // biblioteca: ida y vuelta + fusion
    { Library a; a.preset[2][5] = { true, "Tom 909", "c_vol=1;fx_rv_on=1;" }; a.preset[0][127] = { true, "Kick", "c_dec=0.5;" };
      Sequencer q1, q2; q1.toggle(1, 3); q1.commit(); q2.toggle(2, 9); q2.commit();
      a.patch[0] = { true, "Kit A", { "v0", "v1", "v2", "v3", "v4", "v5" }, q1.serialize() }; a.patch[127] = { true, "Kit B", { "a", "b", "c", "d", "e", "f" }, q2.serialize() };
      Library b; b.deserialize(a.serialize(), true);
      int ok = b.preset[2][5].used && b.preset[2][5].name == "Tom 909" && b.preset[2][5].data == "c_vol=1;fx_rv_on=1;" && b.preset[0][127].data == "c_dec=0.5;" && !b.preset[1][0].used
            && b.patch[127].voice[5] == "f" && b.patch[0].seq == q1.serialize() && b.patch[0].seq != b.patch[127].seq;
      Library c; c.patch[0] = { true, "Mio", { "", "", "", "", "", "" }, "s" }; c.deserialize(a.serialize(), false); ok = ok && c.patch[0].name == "Mio" && c.patch[127].used;
      c.deserialize(a.serialize(), true); ok = ok && c.patch[0].name == "Kit A";
      Library d; d.deserialize("basura\nP\t0\t0\tx\ty\n", true); ok = ok && !d.preset[0][0].used;
      ok = ok && Library::cleanName("  hola\tmundo  ") == "hola mundo" && Library::cleanName("") == "";
      printf("biblioteca ida y vuelta %s\n", ok ? "ok" : "FALLO"); if (!ok) bad++; }
    // one-shot: los 6 instrumentos con y sin FX
    for (int v = 0; v < NV; v++) for (int fx = 0; fx < 2; fx++) {
        OneShotSetup s; std::memcpy(s.P, DEFAULTS[v], sizeof(s.P)); for (int k = 0; k < VF_N; k++) s.VF[k] = VF_DEFS[k].def;
        if (fx) { s.VF[RV_on] = 1; s.VF[DL_on] = 1; s.VF[EQ_on] = 1; s.VF[CP_on] = 1; }
        std::vector<float> L, R; renderOneShot(v, s, L, R); auto w = encodeWav16(L, R);
        float pk = 0; int nan = 0; for (size_t i = 0; i < L.size(); i++) { if (!std::isfinite(L[i])) nan++; pk = std::max(pk, std::fabs(L[i])); }
        const bool okHdr = w.size() == 44 + L.size() * 4 && w[0] == 'R' && w[8] == 'W' && w[34] == 16 && w[22] == 2 && (w[24] | (w[25] << 8)) == 44100;
        printf("oneshot %-3s fx=%d len=%.2fs peak=%.3f hdr=%d\n", VOICE_NAME[v], fx, L.size() / 44100.0, pk, okHdr);
        if (nan || pk < .01f || pk > .99f || !okHdr || L.size() < 2000) bad++;
        if (outDir) { char fn[96]; snprintf(fn, 96, "%s/OneShot_%s_%d.wav", outDir, VOICE_NAME[v], fx); FILE* f = fopen(fn, "wb"); fwrite(w.data(), 1, w.size(), f); fclose(f); } }
    return bad;
}
int main(int argc, char** argv) {
    const int sr = 44100, N = sr * 3; int bad = 0;
    { MasterComp mc; mc.prepare((float)sr); printf("master comp: k=%.2f makeup=%.3f (%.1f dB) sat(1)=%.3f sat(.5)=%.3f sat(.1)=%.3f\n", mc.k, mc.makeup, linToDb(mc.makeup), mc.saturate(1.f), mc.saturate(.5f), mc.saturate(.1f)); }
    for (int v = 0; v < NV; v++) {
        Engine e; e.prepare((float)sr);
        e.noteOn(v, 1.f);
        std::vector<float> L(N), R(N); e.process(L.data(), R.data(), N);
        float pk = 0, rms = 0; int nan = 0; int last = 0;
        for (int i = 0; i < N; i++) { if (!std::isfinite(L[i])) nan++; pk = std::max(pk, std::fabs(L[i])); rms += L[i] * L[i]; if (std::fabs(L[i]) > .001f) last = i; }
        rms = std::sqrt(rms / N);
        printf("%-4s peak=%.3f rms=%.4f audible_until=%.2fs nan=%d\n", VOICE_NAME[v], pk, rms, last / (float)sr, nan);
        if (nan || pk < .01f || pk > 4.f) bad++;
        if (argc > 1) { char fn[96]; snprintf(fn, 96, "%s/%s.wav", argv[1], VOICE_NAME[v]); wav(fn, L, R, sr); }
    }
    // todas las ondas y rangos de multiplicador / feedback extremos: sin NaN
    { Engine e; e.prepare((float)sr); int nan = 0; float pk = 0;
      for (int w = 0; w < 8; w++) for (int mi = 0; mi < 16; mi += 3) {
          for (int v = 0; v < NV; v++) { e.P[v][C_wav] = (float)w; e.P[v][M_wav] = (float)((w + 3) % 8); e.P[v][C_mult] = (float)mi; e.P[v][M_mult] = (float)(15 - mi); e.P[v][C_fbk] = 1.f; e.P[v][M_vol] = 1.f; e.P[v][C_fall] = 1.f; e.noteOn(v, 1.f); }
          std::vector<float> L(2048), R(2048); e.process(L.data(), R.data(), 2048);
          for (int i = 0; i < 2048; i++) { if (!std::isfinite(L[i]) || !std::isfinite(R[i])) nan++; pk = std::max(pk, std::fabs(L[i])); } }
      printf("estres ondas/mult: nan=%d pico=%.2f\n", nan, pk); if (nan || pk > 20.f) bad++; }
    // todos los efectos activos en todos los instrumentos
    { Engine e; e.prepare((float)sr); int nan = 0; float pk = 0;
      for (int v = 0; v < NV; v++) for (int k = 0; k < VF_N; k++) if (VF_DEFS[k].kind == 1 && std::strstr(VF_DEFS[k].id, "_on")) e.VF[v][k] = 1.f;
      for (int b = 0; b < 400; b++) { if (b % 3 == 0) for (int v = 0; v < NV; v++) e.noteOn(v, .6f + .4f * (b % 5) / 4.f);
          std::vector<float> L(512), R(512); e.process(L.data(), R.data(), 512);
          for (int i = 0; i < 512; i++) { if (!std::isfinite(L[i]) || !std::isfinite(R[i])) nan++; pk = std::max(pk, std::fabs(L[i])); } }
      printf("estres FX: nan=%d pico=%.2f\n", nan, pk); if (nan || pk > 8.f) bad++; }
    bad += extraTests(argc > 1 ? argv[1] : nullptr);
    printf(bad ? "FALLO\n" : "OK\n"); return bad ? 1 : 0;
}
