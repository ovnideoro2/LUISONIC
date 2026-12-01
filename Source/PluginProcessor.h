#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "Dsp.h"
#include "Sequencer.h"
#include "Library.h"
#include "Factory.h"
#include "OneShot.h"
#include <functional>
#include <thread>

// 0 = Luisonic FM (solo salida estereo), 1 = Luisonic FM Multi (estereo + 6 salidas individuales)
#ifndef LF_MULTI_OUT
 #define LF_MULTI_OUT 0
#endif

class LuisonicProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    LuisonicProcessor();
    ~LuisonicProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

#if LF_MULTI_OUT
    const juce::String getName() const override { return "Luisonic FM Multi"; }
#else
    const juce::String getName() const override { return "Luisonic FM"; }
#endif
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // zoom de la interfaz (0.5 .. 2.0), se guarda con el proyecto
    float getZoom() const { return zoom; }
    void setZoom(float z) { zoom = juce::jlimit(0.5f, 2.0f, z); }

    static juce::String keyId(int v, int key) { return "v" + juce::String(v) + "_" + lf::KEY_DEFS[key].id; }
    static juce::String fxId(int v, int key) { return "v" + juce::String(v) + "_fx_" + lf::VF_DEFS[key].id; }
    static juce::String muteId(int v) { return "v" + juce::String(v) + "_mute"; }
    static juce::String soloId(int v) { return "v" + juce::String(v) + "_solo"; }
    static juce::String patternId() { return "pattern"; }   // parametro automatizable: A1..D4

    // notas MIDI: las de la bateria GM (ver processBlock) y 60 (C3 en Ableton) .. 75 eligen pattern A1..D4
    static constexpr int PATTERN_NOTE0 = 60;

    juce::AudioProcessorValueTreeState apvts;

    // ---- memorias: 128 PRESETS por instrumento + 128 PATCHES (kit + patterns propios). Se usan desde el hilo de la interfaz.
    juce::String captureVoice(int v) const;                 // todos los parametros del instrumento (sintesis + pista + FX propios)
    void applyVoice(int v, const juce::String& data);
    bool presetUsed(int v, int slot) const;
    juce::String presetName(int v, int slot) const;
    bool savePreset(int v, int slot, const juce::String& name);   // name vacio = conservar el nombre actual
    bool loadPreset(int v, int slot);
    bool deletePreset(int v, int slot);
    bool patchUsed(int slot) const;
    juce::String patchName(int slot) const;
    bool savePatch(int slot, const juce::String& name);
    bool loadPatch(int slot);
    bool deletePatch(int slot);
    void refreshLibraryFromDisk();                           // rellena huecos con lo guardado por otras instancias
    int curPatch = 0;                                        // patch elegido en pantalla (se guarda con el proyecto)
    int curPreset[6] = { 0, 0, 0, 0, 0, 0 };                 // preset elegido por instrumento

    // bancos: exporta/importa toda la biblioteca de usuario (presets + patches) a un archivo .lfmlib
    bool exportLibrary(const juce::File& dest);
    int importLibrary(const juce::File& src);                // -1 = archivo invalido; si no, cantidad de memorias importadas

    // ---- render One-Shot (WAV 16 bits / 44100 Hz). done() se llama en el hilo de la interfaz.
    void startOneShot(int voice, const juce::File& dest, std::function<void(bool, juce::String)> done);
    std::atomic<bool> oneShotBusy { false };
    juce::SpinLock seqLock;   // protege el secuenciador al cargar un patch / guardar el estado

    // ---- secuenciador y control desde la interfaz
    lf::Sequencer seq;
    std::atomic<bool> internalPlay { false };   // boton RUN (si el host esta parado)
    std::atomic<bool> seqRunning { false };     // reproduciendo (host o interno)
    std::atomic<bool> recArm { false };         // REC: las notas MIDI se graban en el paso actual
    std::atomic<bool> triggerOnTouch { true };  // "Trigger al tocar" (pads y pestanas suenan al tocarlos)
    std::atomic<int> uiStep { -1 };
    std::atomic<float> meterL { 0.f }, meterR { 0.f }, bpmShown { 120.f };
    std::atomic<float> gr[6];
    std::atomic<int> hitCnt[6];                 // cuenta de golpes por instrumento (para que parpadeen los LED)
    void uiTrigger(int voice) { if (voice >= 0 && voice < 6) uiTrig[voice].fetch_add(1); }   // suena un golpe (vista previa)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static BusesProperties makeBuses();
    void pullParameters();
    void handleAsyncUpdate() override;   // pone el parametro "pattern" al dia cuando el pattern cambia por MIDI / patch / interfaz

    static juce::File libraryFile();
    void flushSlotToDisk(int kind, int v, int slot);   // kind 0 = preset, 1 = patch (lee-modifica-escribe)
    juce::String capturePairs(const std::vector<std::pair<juce::String, juce::String>>& ids) const;
    void applyPairs(const juce::String& data, const juce::String& prefix);
    lf::Library lib;
    mutable juce::CriticalSection libLock;
    std::thread oneShotThread;

    lf::Engine engine;
    double enginePreparedSr = 0.0;   // sample rate con el que se preparo el motor (0 = todavia no)
    std::atomic<float>* vp[6][lf::NK] = {};
    std::atomic<float>* vfp[6][lf::VF_N] = {};
    std::atomic<float>* mutep[6] = {};
    std::atomic<float>* solop[6] = {};
    std::atomic<float>* masterp = nullptr;
    std::atomic<float>* swingp = nullptr;
    std::atomic<float>* tempop = nullptr;
    std::atomic<float>* patp = nullptr;
    std::atomic<bool> patResync { true };     // recien cargado: el parametro sigue al secuenciador (no al reves)
    std::atomic<int> patWant { 0 };
    int lastSeenPat = -1, lastPushedPat = -1;
    float zoom = 1.0f;

    std::atomic<int> uiTrig[6];
    int seenTrig[6] = {};

    // reloj interno / estado del transporte
    double internalPos16 = 0.0, lastBpm = 120.0;
    bool lastInternal = false, wasRunning = false;
    int lastStep = 0;

    struct Ev { int off; int voice; float vel; bool allOff; };
    static constexpr int MAXEV = 1024;
    Ev evs[MAXEV];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LuisonicProcessor)
};
