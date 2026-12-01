#include "PluginProcessor.h"
#include <memory>
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout LuisonicProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    for (int v = 0; v < 6; ++v)
    {
        const String vn = lf::VOICE_NAME[v];
        for (int k = 0; k < lf::NK; ++k)
        {
            const auto& d = lf::KEY_DEFS[k];
            const ParameterID pid{ keyId(v, k), 1 };
            const String nm = vn + " " + d.label;
            if (d.kind == 2) layout.add(std::make_unique<AudioParameterInt>(pid, nm, 0, d.mx, (int) std::lround(lf::DEFAULTS[v][k])));
            else             layout.add(std::make_unique<AudioParameterFloat>(pid, nm, NormalisableRange<float>(0.f, 1.f), lf::DEFAULTS[v][k]));
        }
        layout.add(std::make_unique<AudioParameterBool>(ParameterID{ muteId(v), 1 }, vn + " Mute", false));
        layout.add(std::make_unique<AudioParameterBool>(ParameterID{ soloId(v), 1 }, vn + " Solo", false));

        for (int k = 0; k < lf::VF_N; ++k)
        {
            const auto& d = lf::VF_DEFS[k];
            const ParameterID pid{ fxId(v, k), 1 };
            const String nm = vn + " FX " + d.label;
            if (d.kind == 1)      layout.add(std::make_unique<AudioParameterBool>(pid, nm, d.def > 0.5f));
            else if (d.kind == 2) layout.add(std::make_unique<AudioParameterInt>(pid, nm, 0, d.mx, (int) d.def));
            else                  layout.add(std::make_unique<AudioParameterFloat>(pid, nm, NormalisableRange<float>(0.f, 1.f), d.def));
        }
    }

    layout.add(std::make_unique<AudioParameterFloat>(ParameterID{ "mv", 1 }, "Master", NormalisableRange<float>(0.f, 1.f), 0.8f));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID{ "swing", 1 }, "Swing", NormalisableRange<float>(0.f, 1.f), 0.f));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID{ "tempo", 1 }, "Tempo (host parado)", NormalisableRange<float>(60.f, 200.f, 0.01f), 120.f));
    {
        StringArray pn;
        for (int i = 0; i < lf::SEQ_PATS; ++i) pn.add(String(lf::patName(i)));
        layout.add(std::make_unique<AudioParameterChoice>(ParameterID{ patternId(), 1 }, "Pattern", pn, 0));
    }
    return layout;
}

AudioProcessor::BusesProperties LuisonicProcessor::makeBuses()
{
    auto b = BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true);
#if LF_MULTI_OUT
    // salidas individuales: declaradas pero apagadas por defecto (el host las activa al usarlas)
    for (int v = 0; v < 6; ++v)
        b = b.withOutput("Out " + String(v + 1) + " - " + lf::VOICE_NAME[v], AudioChannelSet::stereo(), false);
#endif
    return b;
}

LuisonicProcessor::LuisonicProcessor()
    : AudioProcessor(makeBuses()),
      apvts(*this, nullptr, "LUISONICFM", createLayout())
{
    for (auto& g : gr) g.store(0.f);
    for (auto& t : uiTrig) t.store(0);
    for (auto& h : hitCnt) h.store(0);
    for (int v = 0; v < 6; ++v)
    {
        for (int k = 0; k < lf::NK; ++k)
            vp[v][k] = apvts.getRawParameterValue(keyId(v, k));
        mutep[v] = apvts.getRawParameterValue(muteId(v));
        solop[v] = apvts.getRawParameterValue(soloId(v));
        for (int k = 0; k < lf::VF_N; ++k)
            vfp[v][k] = apvts.getRawParameterValue(fxId(v, k));
    }
    masterp = apvts.getRawParameterValue("mv");
    swingp = apvts.getRawParameterValue("swing");
    tempop = apvts.getRawParameterValue("tempo");
    patp = apvts.getRawParameterValue(patternId());

    // biblioteca de memorias guardada en disco (compartida por todas las instancias y por Luisonic FM / Luisonic FM Multi)
    refreshLibraryFromDisk();
    // igual que el HTML al arrancar: se carga el patch 001 (si el proyecto trae estado guardado, ese estado lo reemplaza)
    if (patchUsed(0)) loadPatch(0);
}

LuisonicProcessor::~LuisonicProcessor()
{
    cancelPendingUpdate();
    if (oneShotThread.joinable()) oneShotThread.join();
}

void LuisonicProcessor::prepareToPlay(double sampleRate, int)
{
    // El host llama a prepareToPlay cada vez que se activa/desactiva una salida del Multi. Si el sample rate no cambio, el motor
    // ya esta listo: volver a reservar los buffers de delay/reverb de las 6 voces mientras el audio corre es innecesario y riesgoso.
    if (sampleRate != enginePreparedSr)
    {
        engine.prepare((float) sampleRate);
        enginePreparedSr = sampleRate;
    }
    internalPos16 = 0.0; lastInternal = false; wasRunning = false;
}

bool LuisonicProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // salida principal estereo; las 6 salidas individuales: estereo o desactivadas
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::stereo())
        return false;
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& cs = layouts.outputBuses.getReference(i);
        if (! cs.isDisabled() && cs != AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void LuisonicProcessor::pullParameters()
{
    for (int v = 0; v < 6; ++v)
    {
        for (int k = 0; k < lf::NK; ++k)
            if (vp[v][k] != nullptr) engine.P[v][k] = vp[v][k]->load();
        for (int k = 0; k < lf::VF_N; ++k)
            engine.VF[v][k] = vfp[v][k]->load();
        engine.mute[v] = mutep[v]->load() > 0.5f;
        engine.solo[v] = solop[v]->load() > 0.5f;
    }
    engine.master = masterp->load();
}

namespace
{
    // notas MIDI de bateria GM -> instrumento (la misma tabla del HTML)
    int noteToVoice(int n)
    {
        switch (n)
        {
            case 36: case 35: return 0;                                   // BD
            case 38: case 40: case 37: return 1;                          // SD
            case 41: case 43: case 45: case 47: case 48: case 50: return 2;   // TOM
            case 42: case 44: return 3;                                   // CH
            case 46: return 4;                                            // OH
            case 49: case 51: case 57: case 55: return 5;                 // CYM
            default: return -1;
        }
    }
}

void LuisonicProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    buffer.clear();
    // si la interfaz esta cargando un patch o guardando el estado, este bloque no toca el secuenciador (nunca se espera)
    const SpinLock::ScopedTryLockType seqTry(seqLock);
    const bool seqOk = seqTry.isLocked();
    pullParameters();

    const int total = buffer.getNumSamples();
    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    // salida principal (bus 0)
    float* L = buffer.getWritePointer(0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : buffer.getWritePointer(0);

    // 6 salidas individuales (buses 1..6), solo las que el host tenga activas.
    float* voiceBase[12] = {};
    for (int v = 0; v < 6; ++v)
    {
        auto* bus = getBus(false, v + 1);
        if (bus == nullptr || ! bus->isEnabled() || bus->getNumberOfChannels() < 2)
            continue;
        const int c0 = getChannelIndexInProcessBlockBuffer(false, v + 1, 0);
        const int c1 = getChannelIndexInProcessBlockBuffer(false, v + 1, 1);
        if (c0 < 2 || c1 < 2 || c0 >= buffer.getNumChannels() || c1 >= buffer.getNumChannels())
            continue;
        voiceBase[v * 2]     = buffer.getWritePointer(c0);
        voiceBase[v * 2 + 1] = buffer.getWritePointer(c1);
    }

    // ---- transporte del host. Con el host sonando manda su tempo; con el host parado vale el parametro "Tempo".
    double bpm = (double) tempop->load(), ppq = 0.0;
    bool hostPlaying = false, havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();
            if (hostPlaying) if (auto b = pos->getBpm()) if (*b > 20.0) bpm = *b;
            if (auto q = pos->getPpqPosition()) { ppq = *q; havePpq = true; }
        }
    bpm = jlimit(20.0, 400.0, bpm);
    bpmShown.store((float) bpm);
    engine.bpm = (float) bpm;

    // ---- eventos: MIDI + golpes pedidos desde la interfaz + pasos del secuenciador
    int nev = 0, midiPat = -1;
    const bool rec = recArm.load() && wasRunning && seqOk;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (nev >= MAXEV) break;
        if (m.isNoteOn())
        {
            const int n = m.getNoteNumber(), v = noteToVoice(n);
            if (v >= 0)
            {
                evs[nev++] = { meta.samplePosition, v, (float) m.getVelocity() / 127.f, false };
                if (rec) seq.set(v, lastStep);      // REC: se graba en el paso actual
            }
            else if (n >= PATTERN_NOTE0 && n < PATTERN_NOTE0 + lf::SEQ_PATS) midiPat = n - PATTERN_NOTE0;   // elegir pattern por MIDI
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            evs[nev++] = { meta.samplePosition, 0, 0.f, true };
    }
    for (int v = 0; v < 6; ++v)
    {
        const int c = uiTrig[v].load();
        if (c != seenTrig[v]) { seenTrig[v] = c; if (nev < MAXEV) evs[nev++] = { 0, v, 1.f, false }; }
    }

    // ---- eleccion de pattern: parametro automatizable ("Pattern") y notas MIDI 60..75.
    // Con el transporte parado el cambio es inmediato; sonando, entra al terminar el compas (igual que los botones).
    if (seqOk)
    {
        const auto target = [this] { return seq.pending >= 0 ? seq.pending : seq.patIndex; };
        const int want = jlimit(0, lf::SEQ_PATS - 1, (int) std::lround(patp->load()));
        if (patResync.exchange(false))        lastSeenPat = want;                 // estado recien cargado: manda el secuenciador
        else if (want != lastSeenPat)
        {
            lastSeenPat = want;
            if (want != target()) seq.select(want, wasRunning);                   // lo movio el DAW (automatizacion / mouse en el host)
        }
        if (midiPat >= 0 && midiPat != target()) seq.select(midiPat, wasRunning);

        const int t = target();
        if (t == want) lastPushedPat = -1;
        else if (t != lastPushedPat) { lastPushedPat = t; patWant.store(t); triggerAsyncUpdate(); }   // el pattern cambio por otro lado: el parametro lo sigue
    }

    auto pushTrack = [&](int off, int tr)
    {
        if (nev < MAXEV) evs[nev++] = { off, tr, 1.f, false };
    };

    // pasos de 16avo que caen dentro de [s0, s1) (en unidades de 16avos). Los pasos impares se retrasan con el swing (como el HTML).
    const double swingDelay = (double) jlimit(0.f, 1.f, swingp->load()) * 0.66;
    auto runRange = [&](double s0, double s1, double sps)
    {
        long long s = (long long) std::floor(s0 - 1.0);
        if (s < 0) s = 0;
        for (; (double) s < s1 + 1.0; ++s)
        {
            const double e = (double) s + ((s & 1) ? swingDelay : 0.0);
            if (e < s0 || e >= s1) continue;
            const int o = jlimit(0, total - 1, (int) ((e - s0) * sps));
            if (seqOk) seq.stepTick(s, [&](int tr) { pushTrack(o, tr); });
            lastStep = (int) (s % lf::SEQ_STEPS);
            uiStep.store(lastStep);
        }
    };

    bool running = false;
    if (hostPlaying && havePpq)
    {
        running = true;
        lastInternal = false;
        const double sps = 60.0 / bpm / 4.0 * sr;
        const double s0 = ppq * 4.0;
        runRange(s0, s0 + (double) total / sps, sps);
    }
    else if (internalPlay.load())
    {
        running = true;
        if (! lastInternal) internalPos16 = 0.0;
        lastInternal = true;
        const double sps = 60.0 / bpm / 4.0 * sr;
        const double s0 = internalPos16, s1 = s0 + (double) total / sps;
        runRange(s0, s1, sps);
        internalPos16 = s1;
    }
    else
        lastInternal = false;

    if (seqOk && wasRunning && ! running && seq.pending >= 0)
        seq.apply(seq.pending);
    if (! running) uiStep.store(-1);
    wasRunning = running;
    seqRunning.store(running);

    // ordenar por posicion (insercion, n pequeno)
    for (int i = 1; i < nev; ++i)
    {
        const Ev e = evs[i];
        int j = i - 1;
        while (j >= 0 && evs[j].off > e.off) { evs[j + 1] = evs[j]; --j; }
        evs[j + 1] = e;
    }

    int pos = 0;
    auto renderTo = [&](int end)
    {
        end = jlimit(pos, total, end);
        if (end > pos)
        {
            float* vo[12];
            for (int k = 0; k < 12; ++k) vo[k] = voiceBase[k] != nullptr ? voiceBase[k] + pos : nullptr;
            engine.process(L + pos, R + pos, end - pos, vo);
            pos = end;
        }
    };
    for (int i = 0; i < nev; ++i)
    {
        renderTo(evs[i].off);
        if (evs[i].allOff) engine.allOff();
        else { engine.noteOn(evs[i].voice, evs[i].vel); hitCnt[evs[i].voice].fetch_add(1); }
    }
    renderTo(total);

    float pl = 0.f, pr = 0.f;
    for (int i = 0; i < total; ++i) { pl = jmax(pl, std::fabs(L[i])); pr = jmax(pr, std::fabs(R[i])); }
    meterL.store(jmax(pl, meterL.load())); meterR.store(jmax(pr, meterR.load()));
    for (int v = 0; v < 6; ++v) gr[v].store(engine.grDb(v));
}

void LuisonicProcessor::handleAsyncUpdate()
{
    if (auto* prm = apvts.getParameter(patternId()))
    {
        const int t = jlimit(0, lf::SEQ_PATS - 1, patWant.load());
        if ((int) std::lround(prm->convertFrom0to1(prm->getValue())) != t)
            prm->setValueNotifyingHost(prm->convertTo0to1((float) t));
    }
}

AudioProcessorEditor* LuisonicProcessor::createEditor() { return new LuisonicEditor(*this); }

void LuisonicProcessor::getStateInformation(MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("zoom", zoom, nullptr);
    state.setProperty("trig", triggerOnTouch.load() ? 1 : 0, nullptr);
    {
        const SpinLock::ScopedLockType sl(seqLock);
        seq.commit();
        state.setProperty("seq", String(seq.serialize()), nullptr);
    }
    {
        const ScopedLock sl(libLock);
        state.setProperty("lib", String::fromUTF8(lib.serialize().c_str()), nullptr);
    }
    state.setProperty("curPatch", curPatch, nullptr);
    for (int v = 0; v < 6; ++v) state.setProperty("curPreset" + String(v), curPreset[v], nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void LuisonicProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto vt = ValueTree::fromXml(*xml);
            zoom = jlimit(0.5f, 2.0f, (float) vt.getProperty("zoom", 1.0));
            triggerOnTouch.store((int) vt.getProperty("trig", 1) != 0);
            const String sq = vt.getProperty("seq", String()).toString();
            if (sq.isNotEmpty()) { const SpinLock::ScopedLockType sl(seqLock); seq.deserialize(sq.toStdString()); }
            const String lb = vt.getProperty("lib", String()).toString();
            if (lb.isNotEmpty()) { const ScopedLock sl(libLock); lib.deserialize(lb.toStdString(), true); }   // lo del proyecto manda; el resto sale del disco
            curPatch = jlimit(0, lf::LIB_SLOTS - 1, (int) vt.getProperty("curPatch", 0));
            for (int v = 0; v < 6; ++v) curPreset[v] = jlimit(0, lf::LIB_SLOTS - 1, (int) vt.getProperty("curPreset" + String(v), 0));
            apvts.replaceState(vt);
            patResync.store(true);   // al cargar un proyecto manda el secuenciador guardado; el parametro se alinea solo
        }
}

// ================================================================ memorias (PRESET / PATCH)
namespace
{
    String fmtVal(float v)
    {
        return std::abs(v - std::round(v)) < 1e-6f ? String((int) std::lround(v)) : String(v, 5);
    }
}

String LuisonicProcessor::capturePairs(const std::vector<std::pair<String, String>>& ids) const
{
    String o;
    for (const auto& p : ids)
        if (auto* prm = apvts.getParameter(p.second))
            o << p.first << "=" << fmtVal(prm->convertFrom0to1(prm->getValue())) << ";";
    return o;
}

void LuisonicProcessor::applyPairs(const String& data, const String& prefix)
{
    StringArray toks;
    toks.addTokens(data, ";", "");
    for (const auto& t : toks)
    {
        const int eq = t.indexOfChar('=');
        if (eq <= 0) continue;
        if (auto* prm = apvts.getParameter(prefix + t.substring(0, eq)))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost(prm->convertTo0to1(t.substring(eq + 1).getFloatValue()));
            prm->endChangeGesture();
        }
    }
}

String LuisonicProcessor::captureVoice(int v) const
{
    std::vector<std::pair<String, String>> ids;
    const String pre = "v" + String(v) + "_";
    for (int k = 0; k < lf::NK; ++k)
        ids.push_back({ String(lf::KEY_DEFS[k].id), pre + lf::KEY_DEFS[k].id });         // portadora, modulador, ruido, volumen y paneo
    for (int k = 0; k < lf::VF_N; ++k)
        ids.push_back({ String("fx_") + lf::VF_DEFS[k].id, fxId(v, k) });                 // cadena de FX propia: valores + ON/OFF
    return capturePairs(ids);
}

void LuisonicProcessor::applyVoice(int v, const String& data) { applyPairs(data, "v" + String(v) + "_"); }

bool LuisonicProcessor::presetUsed(int v, int s) const
{
    if (v < 0 || v > 5 || s < 0 || s >= lf::LIB_SLOTS) return false;
    const ScopedLock sl(libLock); return lib.preset[v][s].used;
}
String LuisonicProcessor::presetName(int v, int s) const
{
    if (! presetUsed(v, s)) return {};
    const ScopedLock sl(libLock); return String::fromUTF8(lib.preset[v][s].name.c_str());
}
bool LuisonicProcessor::patchUsed(int s) const
{
    if (s < 0 || s >= lf::LIB_SLOTS) return false;
    const ScopedLock sl(libLock); return lib.patch[s].used;
}
String LuisonicProcessor::patchName(int s) const
{
    if (! patchUsed(s)) return {};
    const ScopedLock sl(libLock); return String::fromUTF8(lib.patch[s].name.c_str());
}

bool LuisonicProcessor::savePreset(int v, int s, const String& name)
{
    if (v < 0 || v > 5 || s < 0 || s >= lf::LIB_SLOTS) return false;
    const String data = captureVoice(v);
    {
        const ScopedLock sl(libLock);
        auto& p = lib.preset[v][s];
        std::string nm = lf::Library::cleanName(name.toStdString());
        if (nm.empty()) nm = p.used ? p.name : "preset " + std::string(String(s + 1).toRawUTF8());
        p.used = true; p.name = nm; p.data = data.toStdString();
    }
    curPreset[v] = s;
    flushSlotToDisk(0, v, s);
    return true;
}

bool LuisonicProcessor::loadPreset(int v, int s)
{
    if (! presetUsed(v, s)) return false;
    String data;
    { const ScopedLock sl(libLock); data = String::fromUTF8(lib.preset[v][s].data.c_str()); }
    applyVoice(v, data);
    curPreset[v] = s;
    return true;
}

bool LuisonicProcessor::deletePreset(int v, int s)
{
    if (v < 0 || v > 5 || s < 0 || s >= lf::LIB_SLOTS || ! presetUsed(v, s)) return false;
    { const ScopedLock sl(libLock); lib.preset[v][s] = lf::PresetSlot(); }
    flushSlotToDisk(0, v, s);
    return true;
}

bool LuisonicProcessor::savePatch(int s, const String& name)
{
    if (s < 0 || s >= lf::LIB_SLOTS) return false;
    lf::PatchSlot ps;
    for (int v = 0; v < 6; ++v) ps.voice[v] = captureVoice(v).toStdString();       // los 6 instrumentos completos
    {
        const SpinLock::ScopedLockType sl(seqLock);
        seq.commit();
        ps.seq = seq.serialize();                                                    // patterns propios de este patch
    }
    {
        const ScopedLock sl(libLock);
        auto& d = lib.patch[s];
        std::string nm = lf::Library::cleanName(name.toStdString());
        if (nm.empty()) nm = d.used ? d.name : "main patch " + std::string(String(s + 1).toRawUTF8());
        ps.used = true; ps.name = nm;
        d = ps;
    }
    curPatch = s;
    flushSlotToDisk(1, 0, s);
    return true;
}

bool LuisonicProcessor::loadPatch(int s)
{
    if (! patchUsed(s)) return false;
    lf::PatchSlot ps;
    { const ScopedLock sl(libLock); ps = lib.patch[s]; }
    for (int v = 0; v < 6; ++v) applyVoice(v, String::fromUTF8(ps.voice[v].c_str()));
    {
        const SpinLock::ScopedLockType sl(seqLock);
        seq.deserialize(ps.seq);                      // cambia el set completo de patterns (pattern actual + banco A1..D4)
    }
    curPatch = s;
    return true;
}

bool LuisonicProcessor::deletePatch(int s)
{
    if (s < 0 || s >= lf::LIB_SLOTS || ! patchUsed(s)) return false;
    { const ScopedLock sl(libLock); lib.patch[s] = lf::PatchSlot(); }
    flushSlotToDisk(1, 0, s);
    return true;
}

File LuisonicProcessor::libraryFile()
{
    return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("LuisonicFM").getChildFile("library.lfmlib");
}

void LuisonicProcessor::refreshLibraryFromDisk()
{
    const auto f = libraryFile();
    if (! f.existsAsFile())
    {
        // primera vez en esta PC: se siembran los presets y patches de fabrica (solo en memorias vacias) y se crea el archivo
        auto fresh = std::make_unique<lf::Library>();
        lf::seedFactory(*fresh);
        std::string txt;
        {
            const ScopedLock sl(libLock);
            lib.deserialize(fresh->serialize(), false);
            txt = lib.serialize();
        }
        f.getParentDirectory().createDirectory();
        f.replaceWithText(String::fromUTF8(txt.c_str()));
        return;
    }
    const String txt = f.loadFileAsString();
    if (txt.isEmpty()) return;
    const ScopedLock sl(libLock);
    lib.deserialize(txt.toStdString(), false);        // solo rellena memorias vacias
}

void LuisonicProcessor::flushSlotToDisk(int kind, int v, int slot)
{
    // lee el archivo, cambia solo esta memoria y lo vuelve a escribir (varias instancias pueden compartirlo)
    const auto f = libraryFile();
    auto d = std::make_unique<lf::Library>();
    const String old = f.existsAsFile() ? f.loadFileAsString() : String();
    if (old.isNotEmpty()) d->deserialize(old.toStdString(), true);
    {
        const ScopedLock sl(libLock);
        if (kind == 0) d->preset[v][slot] = lib.preset[v][slot];
        else           d->patch[slot] = lib.patch[slot];
    }
    f.getParentDirectory().createDirectory();
    f.replaceWithText(String::fromUTF8(d->serialize().c_str()));
}

// ---- bancos (.lfmlib): exportar / importar toda la biblioteca de usuario
bool LuisonicProcessor::exportLibrary(const File& dest)
{
    refreshLibraryFromDisk();                                  // incluye lo guardado por otras instancias
    std::string s;
    { const ScopedLock sl(libLock); s = lib.serialize(); }
    return dest.replaceWithText(String::fromUTF8(s.c_str()));
}

int LuisonicProcessor::importLibrary(const File& src)
{
    if (! src.existsAsFile()) return -1;
    const String txt = src.loadFileAsString();
    if (! txt.trimStart().startsWith("LFLIB")) return -1;

    auto in = std::make_unique<lf::Library>();                 // (se arma en el heap: la biblioteca es grande)
    in->deserialize(txt.toStdString(), true);

    int n = 0;
    {
        const ScopedLock sl(libLock);                          // lo importado pisa las memorias que coinciden
        for (int v = 0; v < 6; ++v)
            for (int s = 0; s < lf::LIB_SLOTS; ++s)
                if (in->preset[v][s].used) { lib.preset[v][s] = in->preset[v][s]; ++n; }
        for (int s = 0; s < lf::LIB_SLOTS; ++s)
            if (in->patch[s].used) { lib.patch[s] = in->patch[s]; ++n; }
    }

    // al disco: copia de seguridad del archivo anterior + mezcla (lo importado manda)
    const auto f = libraryFile();
    auto d = std::make_unique<lf::Library>();
    if (f.existsAsFile())
    {
        f.copyFileTo(f.getSiblingFile("library_backup.lfmlib"));
        const String old = f.loadFileAsString();
        if (old.isNotEmpty()) d->deserialize(old.toStdString(), true);
    }
    for (int v = 0; v < 6; ++v)
        for (int s = 0; s < lf::LIB_SLOTS; ++s)
            if (in->preset[v][s].used) d->preset[v][s] = in->preset[v][s];
    for (int s = 0; s < lf::LIB_SLOTS; ++s)
        if (in->patch[s].used) d->patch[s] = in->patch[s];
    f.getParentDirectory().createDirectory();
    f.replaceWithText(String::fromUTF8(d->serialize().c_str()));
    return n;
}

// ================================================================ One-Shot
void LuisonicProcessor::startOneShot(int voice, const File& dest, std::function<void(bool, String)> done)
{
    if (voice < 0 || voice > 5) { if (done) done(false, "ERROR"); return; }
    if (oneShotBusy.exchange(true)) { if (done) done(false, "OCUPADO"); return; }
    if (oneShotThread.joinable()) oneShotThread.join();

    // foto de los parametros actuales (el render usa su propio motor, no toca el sonido en vivo)
    auto setup = std::make_shared<lf::OneShotSetup>();
    for (int k = 0; k < lf::NK; k++) setup->P[k] = vp[voice][k]->load();
    for (int k = 0; k < lf::VF_N; k++) setup->VF[k] = vfp[voice][k]->load();
    setup->bpm = bpmShown.load();

    oneShotThread = std::thread([this, voice, dest, setup, done]
    {
        std::vector<float> L, R;
        lf::renderOneShot(voice, *setup, L, R);
        const auto wav = lf::encodeWav16(L, R);
        bool ok = false;
        if (dest.getParentDirectory().exists())
            ok = dest.replaceWithData(wav.data(), wav.size());
        const String msg = ok ? String("GUARDADO") : String("ERROR AL GUARDAR");
        oneShotBusy.store(false);
        MessageManager::callAsync([done, ok, msg] { if (done) done(ok, msg); });
    });
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LuisonicProcessor(); }
