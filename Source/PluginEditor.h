#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include "PluginProcessor.h"

// ---------------------------------------------------------------- aspecto (colores del HTML)
class LfLnF : public juce::LookAndFeel_V4
{
public:
    LfLnF();
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius(juce::Slider& s) override { return s.isVertical() ? 10 : 7; }
};

// numero entero que se cambia arrastrando con el mouse o escribiendo con el teclado (zoom %, BPM)
class NumBox : public juce::Label
{
public:
    std::function<void(int)> onValue;
    int minV = 0, maxV = 100, stepV = 1, dragDiv = 6;
    juce::String suffix;

    void setValue(int v, bool notify)
    {
        value = juce::jlimit(minV, maxV, v);
        setText(juce::String(value) + suffix, juce::dontSendNotification);
        if (notify && onValue) onValue(value);
    }
    int getValue() const { return value; }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (isBeingEdited()) { juce::Label::mouseDown(e); return; }
        startValue = value; dragged = false;
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (isBeingEdited()) return;
        const int dy = e.getMouseDownScreenPosition().y - e.getScreenPosition().y;
        const int dx = e.getScreenPosition().x - e.getMouseDownScreenPosition().x;
        const int d = std::abs(dy) >= std::abs(dx) ? dy : dx;
        if (! dragged && std::abs(d) < 3) return;
        dragged = true;
        setValue(startValue + (d / dragDiv) * stepV, true);
    }
    void mouseUp(const juce::MouseEvent&) override { if (! dragged && ! isBeingEdited()) showEditor(); }
    void mouseDoubleClick(const juce::MouseEvent&) override {}
    void textWasEdited() override
    {
        const int v = getText().retainCharacters("0123456789").getIntValue();
        setValue(v > 0 ? v : value, true);
    }

protected:
    juce::TextEditor* createEditorComponent() override
    {
        auto* ed = juce::Label::createEditorComponent();
        ed->setInputRestrictions(4, "0123456789");
        return ed;
    }

private:
    int value = 0, startValue = 0;
    bool dragged = false;
};

// fader vertical + lectura + rotulo (como .f del HTML)
class FaderCell : public juce::Component
{
public:
    static constexpr int W = 43;
    FaderCell(juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label,
              std::function<juce::String(double)> fmt = {}, bool white = false);
    void resized() override;
    std::function<void(const juce::String&, const juce::String&)> onLcd;   // (rotulo, valor)
    juce::Slider slider;
private:
    void refreshText();
    juce::Label rd, nameL;
    juce::String label;
    std::function<juce::String(double)> fmt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// boton ligado a un parametro (ON/OFF de modulo, mute, solo, chips del compresor)
class ParamToggle : public juce::Button
{
public:
    enum Style { OnOff, Mini, Chip };
    ParamToggle(juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& text, Style st, int onValue = 1, int offValue = 0);
    void paintButton(juce::Graphics&, bool over, bool down) override;
    void clicked() override;
    void refresh();
    bool isOnNow() const;
private:
    juce::RangedAudioParameter* param;
    juce::String text;
    Style style;
    int onV, offV;
    bool lit = false;
};

class GrBar : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    float v = 0.f, db = 0.f;
};

// modulo: titulo vertical + (boton ON) + faders (+ extras debajo)
class ModPanel : public juce::Component
{
public:
    explicit ModPanel(const juce::String& title) : title(title) {}
    void addFader(std::unique_ptr<FaderCell> c) { addAndMakeVisible(*c); cells.push_back(std::move(c)); }
    void setOnButton(std::unique_ptr<ParamToggle> t) { onBtn = std::move(t); addAndMakeVisible(*onBtn); }
    void addExtra(juce::Component* c, int h) { addAndMakeVisible(c); extras.push_back(c); extraH = h; }
    int preferredWidth() const { return 40 + (int) cells.size() * FaderCell::W + 8; }
    void updateDim() { if (onBtn != nullptr) { const float a = onBtn->isOnNow() ? 1.f : .55f; for (auto& c : cells) c->setAlpha(a); } }
    void paint(juce::Graphics&) override;
    void resized() override;
    std::vector<std::unique_ptr<FaderCell>> cells;
    std::unique_ptr<ParamToggle> onBtn;
    std::vector<juce::Component*> extras;
    int extraH = 0;
private:
    juce::String title;
};

// pad / paso del secuenciador (como .key del HTML): numero arriba, LED y tecla
class KeyButton : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { if (onPress) onPress(e.mods.isShiftDown()); }
    bool on = false, playing = false, selected = false, bright = false, ledFlash = false;
    juce::String text;
    std::function<void(bool)> onPress;
};

class LcdBox : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void setText(const juce::String& a, const juce::String& b) { if (a != l1 || b != l2) { l1 = a.substring(0, 28); l2 = b.substring(0, 28); repaint(); } }
    bool single = false;      // una sola linea grande (LCD de PATCH / PRESET, deja sitio para el nombre a la derecha)
    int textW = 0;            // ancho reservado para el texto cuando hay un editor de nombre encima
private:
    juce::String l1, l2;
};

class MeterBox : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    float lv[2] = { -90.f, -90.f }, hold[2] = { -90.f, -90.f };
};

class FlatButton : public juce::Button
{
public:
    explicit FlatButton(const juce::String& t = juce::String()) : juce::Button(t) {}
    void paintButton(juce::Graphics&, bool, bool) override;
    bool lit = false, redStyle = false, tiny = false, flat = false, useCol = false, outlineWhite = false;
    juce::Colour colTop { 0xff7c2222 }, colBot { 0xff4a1010 };
};

// pestana de instrumento: LED + nombre + M + S + diskette (One-Shot WAV)
class TabBox : public juce::Component
{
public:
    TabBox(juce::AudioProcessorValueTreeState&, int voice);
    void paint(juce::Graphics&) override;
    void resized() override;
    bool selected = false, ledLit = false, busy = false;
    std::function<void()> onSelect, onDisk;
    std::unique_ptr<ParamToggle> mBtn, sBtn;
    struct Disk : juce::Button { Disk() : juce::Button(juce::String()) {} void paintButton(juce::Graphics&, bool, bool) override; bool busy = false; } disk;
    FlatButton nameBtn;
};

// lista de memorias con SAVE / LOAD / DEL / IMPORT / EXPORT / CLOSE: sirve para PRESET (del instrumento elegido) y para PATCH
class MemoryPanel : public juce::Component, private juce::ListBoxModel
{
public:
    enum Mode { Preset, Patch };
    explicit MemoryPanel(LuisonicProcessor&);
    void openFor(Mode m, int voice);
    void setVoice(int v);
    Mode getMode() const { return mode; }
    std::function<void(const juce::String&, const juce::String&)> onMessage;   // (linea 1, linea 2) para el LCD
    std::function<void(int)> onLoaded;                                           // se cargo una memoria (para refrescar la pantalla)
    std::function<void()> onClose;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    int getNumRows() override { return lf::LIB_SLOTS; }
    void paintListBoxItem(int row, juce::Graphics&, int w, int h, bool selected) override;
    void selectedRowsChanged(int lastRow) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override { doLoad(row); }
    void doSave();
    void doLoad(int row);
    void doDelete();
    void doExport();
    void doImport();
    void resetConfirm();
    void say(const juce::String& a, const juce::String& b) { if (onMessage) onMessage(a, b); }
    bool slotUsed(int slot) const;
    juce::String slotName(int slot) const;

    LuisonicProcessor& proc;
    Mode mode = Preset;
    int voice = 0;
    bool confirm = false, confirmDel = false;
    juce::ListBox list { "memorias", nullptr };
    juce::TextEditor nameEd;
    juce::TextButton saveBtn { "SAVE" }, loadBtn { "LOAD" }, delBtn { "DELETE" }, importBtn { "IMPORT" }, exportBtn { "EXPORT" }, closeBtn { "CLOSE" };
    std::unique_ptr<juce::FileChooser> bankChooser;
};

class LuisonicEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LuisonicEditor(LuisonicProcessor&);
    ~LuisonicEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int BASE_W = 1280, BASE_H = 880;

private:
    void timerCallback() override;
    void selectVoice(int v);
    void buildModules();
    void layoutModules();
    void applyZoom(float z);
    void lcd(const juce::String& a, const juce::String& b);   // mensaje corto en la barra de estado
    void refreshSteps();
    void refreshPatterns();
    void refreshMemory();
    void toggleMemory(MemoryPanel::Mode m);
    void closeMemory();
    void loadPresetSlot(int slot);
    void startOneShot(int voice);
    void oneShotFinished(bool ok, const juce::String& msg);
    void padHit(int voice);
    void pickPattern(int i);

    LuisonicProcessor& proc;
    LfLnF lnf;
    juce::TooltipWindow tooltipWindow { this, 700 };
    std::unique_ptr<juce::Drawable> logo;

    // barra superior, fila 1: patch + pattern + transporte
    LcdBox patchLcd, lcdBox;
    juce::TextEditor patchName;
    FlatButton pmPrev { juce::String(juce::CharPointer_UTF8("\xe2\x97\x80")) }, pmNext { juce::String(juce::CharPointer_UTF8("\xe2\x96\xb6")) },
               pmList { juce::String(juce::CharPointer_UTF8("\xe2\x96\xbc")) }, pmSave { "SAVE" }, pmDel { "DEL" };
    FlatButton runBtn { juce::String(juce::CharPointer_UTF8("\xe2\x96\xb6 Run")) }, recBtn { juce::String(juce::CharPointer_UTF8("\xe2\x97\x8f Rec")) };
    juce::Label bpmCap, bpmUnit;
    NumBox bpmBox, zoomBox;
    juce::ToggleButton trigToggle { "Trigger al tocar" };
    // fila 2: swing, master, medidor
    juce::Label swingCap, masterCap;
    juce::Slider swingSl, masterSl;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> swingAtt, masterAtt;
    MeterBox meter;
    juce::Label statusLbl;
    // patterns
    FlatButton patBtn[lf::SEQ_PATS];
    FlatButton copyBtn { "COPY" }, pasteBtn { "PASTE" };
    // pestanas de instrumento
    std::unique_ptr<TabBox> tabs[6];
    // modulos del instrumento elegido
    juce::Component modsArea;
    std::vector<std::unique_ptr<ModPanel>> panels;
    std::vector<std::unique_ptr<ParamToggle>> cxBtns;
    GrBar grBar;
    juce::Component compExtra;
    MemoryPanel memPanel { proc };
    std::unique_ptr<juce::FileChooser> chooser;
    bool shotBusy = false;
    // presets del instrumento
    LcdBox presetLcd;
    juce::TextEditor presetName;
    FlatButton prQuick[10];
    FlatButton prPrev { juce::String(juce::CharPointer_UTF8("\xe2\x97\x80")) }, prNext { juce::String(juce::CharPointer_UTF8("\xe2\x96\xb6")) },
               prList { juce::String(juce::CharPointer_UTF8("\xe2\x96\xbc")) }, prSave { "SAVE" }, prDel { "DEL" };
    // pads, controles y pasos
    KeyButton pads[6];
    KeyButton steps[16];
    FlatButton clrPart { "Clear Part" }, clrAll { "Clear All" }, wigPart { "Wiggle Part" }, wigAll { "Wiggle All" };

    int sel = 0;
    int blinkTick = 0, msgTicks = 0;
    int lastHit[6] = {}, flashLeft[6] = {};
    int shownPatch = -2, shownPreset = -2, shownVoice = -1;
    float grShown = 0.f;
    std::vector<ParamToggle*> allToggles;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LuisonicEditor)
};
