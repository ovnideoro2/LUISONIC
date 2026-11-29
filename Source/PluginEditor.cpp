#include "PluginEditor.h"
#include "Logo.h"

using namespace juce;

namespace
{
    const Colour kBg(0xff0a0b0d), kLine(0xff0b0c0e), kRed(0xffe8281e), kRedHi(0xffff4a3a), kAmb(0xffffb020), kDim(0xff9a9da5);

    // panel de rack: gradiente gris oscuro con filo superior claro y dos tornillos (como .panel del HTML)
    void drawPanel(Graphics& g, Rectangle<float> r, float corner = 10.f)
    {
        g.setGradientFill(ColourGradient(Colour(0xff2d2f35), 0.f, r.getY(), Colour(0xff1a1b1f), 0.f, r.getBottom(), false));
        g.fillRoundedRectangle(r, corner);
        g.setColour(kLine);
        g.drawRoundedRectangle(r.reduced(.5f), corner, 1.f);
        g.setColour(Colour(0xff5b5f68));
        g.drawLine(r.getX() + corner, r.getY() + 1.5f, r.getRight() - corner, r.getY() + 1.5f, 1.f);
        for (float sx : { r.getX() + 9.5f, r.getRight() - 9.5f })
        {
            g.setColour(Colour(0xff666666)); g.fillEllipse(sx - 3.5f, r.getY() + 5.f, 7.f, 7.f);
            g.setColour(Colour(0xffd0d0d0)); g.fillEllipse(sx - 2.5f, r.getY() + 5.5f, 3.f, 3.f);
        }
    }

    Font monoFont(float h) { return Font(Font::getDefaultMonospacedFontName(), h, Font::plain); }
    Font headFont(float h) { Font f(h, Font::bold); f.setExtraKerningFactor(.08f); return f; }

    String pct(double x) { return String(roundToInt(x * 100.0)); }
    String dBs(double x) { return String(roundToInt((x - .5) * 30.0)) + "dB"; }
    String xTimes(double v) { return String(CharPointer_UTF8("\xc3\x97")) + (std::abs(v - std::round(v)) < 1e-6 ? String((int) std::lround(v)) : String(v, v < 1 ? 1 : 2)); }
    std::function<String(double)> hz(double a, double b, double e)
    {
        return [=](double x) { const double f = a + std::pow(x, e) * b; return f >= 1000.0 ? String(f / 1000.0, 1) + "k" : String(roundToInt(f)); };
    }
    const char* const RL[8] = { "1:1", "2:1", "3:1", "4:1", "6:1", "10:1", "20:1", "NUKE" };
    const char* const DL[7] = { "1/32", "1/16", "1/16.", "1/8", "1/8.", "1/4", "1/4." };
    const char* const DT[4] = { "hard", "fold", "tube", "fuzz" };
    String pad3(int n) { return String(n).paddedLeft('0', 3); }
}

// ================================================================ LookAndFeel
LfLnF::LfLnF()
{
    setColour(PopupMenu::backgroundColourId, Colour(0xff16171b));
    setColour(PopupMenu::textColourId, Colour(0xfff6f6f8));
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xff7c2222));
    setColour(TextButton::buttonColourId, Colour(0xff34363d));
    setColour(TextButton::buttonOnColourId, Colour(0xffe8281e));
    setColour(TextButton::textColourOffId, Colour(0xfff6f6f8));
    setColour(TextButton::textColourOnId, Colours::white);
    setColour(ToggleButton::textColourId, Colour(0xff9a9da5));
    setColour(ToggleButton::tickColourId, Colour(0xffe8281e));
    setColour(ToggleButton::tickDisabledColourId, Colour(0xff555555));
    setColour(TextEditor::backgroundColourId, Colour(0xff16171b));
    setColour(TextEditor::textColourId, Colours::white);
    setColour(TextEditor::outlineColourId, Colour(0xff444444));
    setColour(TextEditor::focusedOutlineColourId, Colour(0xffff4a3a));
    setColour(ListBox::backgroundColourId, Colour(0xff121316));
}

void LfLnF::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle style, Slider& sl)
{
    if (style == Slider::LinearVertical)
    {
        const bool wh = (bool) sl.getProperties()["wh"];
        const auto b = Rectangle<float>((float) x, (float) y, (float) w, (float) h);
        // marcas laterales
        g.setColour(Colour(0x70ffffff));
        for (int i = 0; i <= 10; ++i)
        {
            const float yy = b.getY() + 8.f + (float) i * (b.getHeight() - 16.f) / 10.f;
            g.fillRect(b.getX(), yy, 5.f, 1.f);
            g.fillRect(b.getRight() - 5.f, yy, 5.f, 1.f);
        }
        const auto slot = Rectangle<float>(b.getCentreX() - 3.f, b.getY() + 8.f, 6.f, b.getHeight() - 16.f);
        g.setColour(Colour(0xff020203)); g.fillRoundedRectangle(slot, 3.f);
        g.setColour(Colour(0xff50535b)); g.drawRoundedRectangle(slot.expanded(.5f), 3.f, 1.f);
        const float py = jlimit(slot.getY(), slot.getBottom(), pos);
        const auto fill = Rectangle<float>(slot.getX() + 1.f, py, slot.getWidth() - 2.f, slot.getBottom() - py);
        if (wh) g.setGradientFill(ColourGradient(Colours::white, 0.f, fill.getY(), Colour(0xff8c8c92), 0.f, fill.getBottom(), false));
        else    g.setGradientFill(ColourGradient(Colour(0xffa63a3a), 0.f, fill.getY(), Colour(0xff4a1010), 0.f, fill.getBottom(), false));
        g.fillRoundedRectangle(fill, 2.f);
        // tapa
        const auto cap = Rectangle<float>(b.getX(), pos - 10.f, b.getWidth(), 20.f);
        if (wh) { ColourGradient cg(Colours::white, 0.f, cap.getY(), Colour(0xffa2a2a8), 0.f, cap.getBottom(), false); cg.addColour(.5, Colour(0xffd2d2d6)); g.setGradientFill(cg); }
        else    { ColourGradient cg(Colour(0xffa84242), 0.f, cap.getY(), Colour(0xff4a1010), 0.f, cap.getBottom(), false); cg.addColour(.45, Colour(0xff7c2222)); g.setGradientFill(cg); }
        g.fillRoundedRectangle(cap, 4.f);
        g.setColour(Colours::black); g.drawRoundedRectangle(cap, 4.f, 1.f);
        g.setColour(wh ? Colour(0xff222222) : Colours::white);
        g.fillRoundedRectangle(cap.getX() + 3.f, cap.getCentreY() - 1.f, cap.getWidth() - 6.f, 2.f, 1.f);
        return;
    }
    if (style == Slider::LinearHorizontal)
    {
        const float cy = (float) y + (float) h * .5f;
        const auto tr = Rectangle<float>((float) x, cy - 4.f, (float) w, 8.f);
        g.setColour(Colour(0xff0a0a0c)); g.fillRoundedRectangle(tr, 4.f);
        g.setColour(Colour(0xff8a2626)); g.fillRoundedRectangle(tr.withWidth(jmax(0.f, pos - tr.getX())), 4.f);
        g.setColour(Colours::black); g.drawRoundedRectangle(tr, 4.f, 1.f);
        const auto th = Rectangle<float>(pos - 6.5f, cy - 10.f, 13.f, 20.f);
        ColourGradient cg(Colour(0xff9a9a9e), th.getX(), 0.f, Colour(0xffb8b8bc), th.getRight(), 0.f, false);
        cg.addColour(.45, Colours::white);
        g.setGradientFill(cg); g.fillRoundedRectangle(th, 3.f);
        g.setColour(Colours::black); g.drawRoundedRectangle(th, 3.f, 1.f);
        return;
    }
    LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, pos, pos, style, sl);
}

// ================================================================ fader + lectura + rotulo
FaderCell::FaderCell(AudioProcessorValueTreeState& apvts, const String& id, const String& lbl, std::function<String(double)> f, bool white)
    : label(lbl), fmt(std::move(f))
{
    slider.setSliderStyle(Slider::LinearVertical);
    slider.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    if (white) slider.getProperties().set("wh", true);
    slider.onValueChange = [this]
    {
        refreshText();
        if (slider.isMouseButtonDown() && onLcd) onLcd(label, rd.getText());
    };
    addAndMakeVisible(slider);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(apvts, id, slider);
    if (auto* p = apvts.getParameter(id))
        slider.setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));

    rd.setJustificationType(Justification::centred);
    rd.setColour(Label::textColourId, Colours::white);
    rd.setFont(monoFont(11.f));
    rd.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(rd);
    nameL.setJustificationType(Justification::centred);
    nameL.setColour(Label::textColourId, Colours::white);
    nameL.setFont(Font(12.f, Font::bold));
    nameL.setText(lbl, dontSendNotification);
    nameL.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(nameL);
    refreshText();
}

void FaderCell::refreshText()
{
    const double v = slider.getValue();
    rd.setText(fmt ? fmt(v) : pct(v), dontSendNotification);
}

void FaderCell::resized()
{
    const int h = getHeight();
    slider.setBounds(5, 0, 32, h - 32);
    rd.setBounds(0, h - 31, W, 14);
    nameL.setBounds(-4, h - 16, W + 8, 14);
}

// ================================================================ boton ligado a parametro
ParamToggle::ParamToggle(AudioProcessorValueTreeState& apvts, const String& id, const String& t, Style st, int onValue, int offValue)
    : Button(t), param(apvts.getParameter(id)), text(t), style(st), onV(onValue), offV(offValue)
{
    lit = isOnNow();
}

bool ParamToggle::isOnNow() const
{
    if (param == nullptr) return false;
    const float v = param->convertFrom0to1(param->getValue());
    return std::abs(v - (float) onV) < .5f;
}

void ParamToggle::clicked()
{
    if (param == nullptr) return;
    const float nv = isOnNow() ? (float) offV : (float) onV;
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->convertTo0to1(nv));
    param->endChangeGesture();
    refresh();
}

void ParamToggle::refresh()
{
    const bool n = isOnNow();
    if (n != lit) { lit = n; repaint(); }
}

void ParamToggle::paintButton(Graphics& g, bool over, bool)
{
    auto b = getLocalBounds().toFloat().reduced(.5f);
    const bool on = isOnNow();
    if (style == Mini)
    {
        if (on) g.setGradientFill(ColourGradient(Colour(0xffff5a4a), 0.f, b.getY(), Colour(0xffc01a10), 0.f, b.getBottom(), false));
        else    g.setGradientFill(ColourGradient(Colour(0xff34363d), 0.f, b.getY(), Colour(0xff1b1c21), 0.f, b.getBottom(), false));
        g.fillRoundedRectangle(b, 3.f);
        g.setColour(Colours::black); g.drawRoundedRectangle(b, 3.f, 1.f);
        g.setColour(Colours::white);
        g.setFont(headFont(10.f));
        g.drawText(text, getLocalBounds(), Justification::centred, false);
        return;
    }
    if (on) g.setGradientFill(ColourGradient(Colour(0xffff5a4a), 0.f, b.getY(), Colour(0xffc01a10), 0.f, b.getBottom(), false));
    else    g.setGradientFill(ColourGradient(Colour(0xff26272c), 0.f, b.getY(), Colour(0xff141518), 0.f, b.getBottom(), false));
    g.fillRoundedRectangle(b, 4.f);
    if (on) { g.setColour(Colour(0x44ff3333)); g.drawRoundedRectangle(b.expanded(1.f), 5.f, 2.f); }
    g.setColour(Colours::black); g.drawRoundedRectangle(b, 4.f, 1.f);
    g.setColour(on ? Colours::white : (over ? Colour(0xffdddddd) : Colour(0xffaaaaaa)));
    g.setFont(headFont(style == OnOff ? 9.f : 10.f));
    g.drawText(style == OnOff ? (on ? "ON" : "OFF") : text, getLocalBounds(), Justification::centred, false);
}

void GrBar::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(Colour(0x88000000)); g.fillRoundedRectangle(b, 4.f);
    g.setGradientFill(ColourGradient(Colour(0x55e8281e), b.getX(), 0.f, Colour(0xcce8281e), b.getRight(), 0.f, false));
    g.fillRoundedRectangle(b.withWidth(b.getWidth() * jlimit(0.f, 1.f, v)), 4.f);
    g.setColour(Colour(0xff000000)); g.drawRoundedRectangle(b, 4.f, 1.f);
    g.setColour(Colours::white);
    g.setFont(monoFont(11.f));
    g.drawText("GR  " + String(db, 1) + " dB", getLocalBounds().reduced(8, 0), Justification::centredLeft, false);
}

// ================================================================ modulo
void ModPanel::paint(Graphics& g)
{
    g.setColour(Colours::white);
    g.fillRect(0, 0, getWidth(), 2);
    g.fillRect(0, 0, 2, getHeight());
    const float top = onBtn != nullptr ? 36.f : 8.f;
    const auto area = Rectangle<float>(4.f, top, 26.f, (float) getHeight() - top - (float) extraH - 6.f);
    g.saveState();
    g.addTransform(AffineTransform::rotation(-MathConstants<float>::halfPi, area.getCentreX(), area.getCentreY()));
    auto r = Rectangle<float>(0.f, 0.f, area.getHeight(), area.getWidth());
    r.setCentre(area.getCentre());
    g.setColour(Colours::white);
    g.setFont(headFont(14.f));
    g.drawText(title, r, Justification::centred, false);
    g.restoreState();
}

void ModPanel::resized()
{
    const int cellH = getHeight() - 14 - (extraH > 0 ? extraH + 4 : 0);
    if (onBtn != nullptr) onBtn->setBounds(3, 8, 28, 22);
    for (size_t i = 0; i < cells.size(); ++i)
        cells[i]->setBounds(38 + (int) i * FaderCell::W, 8, FaderCell::W, cellH);
    for (auto* e : extras)
        e->setBounds(38, 8 + cellH + 4, (int) cells.size() * FaderCell::W, extraH);
}

// ================================================================ pad / paso
void KeyButton::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(selected ? kRedHi : (bright ? Colours::white : Colour(0xaaffffff)));
    g.setFont(monoFont(11.f).boldened());
    g.drawText(text, Rectangle<float>(b.getX(), b.getY(), b.getWidth(), 14.f).toNearestInt(), Justification::centred, false);
    // LED
    const bool lit = ledFlash || on || playing;
    const auto led = Rectangle<float>(0.f, 0.f, 11.f, 11.f).withCentre(Point<float>(b.getCentreX(), b.getY() + 24.f));
    g.setColour(Colour(0xff0c0c0e)); g.fillEllipse(led.expanded(2.f));
    if (playing) { g.setColour(Colour(0x66ffffff)); g.fillEllipse(led.expanded(5.f)); g.setColour(Colours::white); }
    else if (lit) { g.setColour(Colour(0x55ff3a2a)); g.fillEllipse(led.expanded(5.f)); g.setColour(Colour(0xffff3b2e)); }
    else g.setColour(Colour(0xff3a0d0a));
    g.fillEllipse(led);
    // tecla
    auto cap = b.withTrimmedTop(36.f).withTrimmedBottom(7.f).reduced(1.f, 0.f);
    g.setColour(Colour(0xff08080a)); g.fillRoundedRectangle(cap.translated(0.f, 4.f), 6.f);
    if (on) g.setGradientFill(ColourGradient(Colour(0xff8c2a2a), 0.f, cap.getY(), Colour(0xff4a1010), 0.f, cap.getBottom(), false));
    else    g.setGradientFill(ColourGradient(Colour(0xff383a41), 0.f, cap.getY(), Colour(0xff1e1f24), 0.f, cap.getBottom(), false));
    g.fillRoundedRectangle(cap, 6.f);
    g.setColour(Colours::black); g.drawRoundedRectangle(cap, 6.f, 1.f);
    g.setColour(on ? Colour(0xffc46666) : Colour(0x25ffffff));
    g.drawLine(cap.getX() + 6.f, cap.getY() + 1.5f, cap.getRight() - 6.f, cap.getY() + 1.5f, 1.f);
    if (playing) { g.setColour(Colours::white); g.drawRoundedRectangle(cap.expanded(2.f), 7.f, 2.f); }
    else if (selected) { g.setColour(Colour(0xff7c2222)); g.drawRoundedRectangle(cap.expanded(2.f), 7.f, 2.f); }
}

// ================================================================ LCD, medidor, botones
void LcdBox::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill(ColourGradient(Colour(0xff3a0c0c), 0.f, b.getY(), Colour(0xff1e0505), 0.f, b.getBottom(), false));
    g.fillRoundedRectangle(b, 5.f);
    g.setColour(Colour(0x66000000)); g.drawRoundedRectangle(b.reduced(1.f), 5.f, 2.f);
    g.setColour(Colour(0xff000000)); g.drawRoundedRectangle(b, 5.f, 1.f);
    const auto area = Rectangle<int>(10, 0, textW > 0 ? textW : getWidth() - 20, getHeight());
    g.setFont(monoFont(single ? 14.f : jmin(15.f, b.getHeight() * .5f)).boldened());
    g.setColour(Colour(0x55ff3a2a));
    for (auto d : { Point<int>(-1, 0), Point<int>(1, 0), Point<int>(0, -1), Point<int>(0, 1) }) g.drawText(l1, area.translated(d.x, d.y), Justification::centredLeft, false);
    g.setColour(kRedHi);
    g.drawText(l1, area, Justification::centredLeft, false);
}

void MeterBox::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill(ColourGradient(Colour(0xff0c0505), 0.f, b.getY(), Colour(0xff150707), 0.f, b.getBottom(), false));
    g.fillRoundedRectangle(b, 3.f);
    const int N = 24;
    const float pad = 2.f, gap = 1.f, rh = (b.getHeight() - pad * 2.f - gap) / 2.f, sw = (b.getWidth() - pad * 2.f - gap * (float) (N - 1)) / (float) N;
    for (int c = 0; c < 2; ++c)
    {
        const float y = pad + (float) c * (rh + gap);
        for (int i = 0; i < N; ++i)
        {
            const float lo = i == N - 1 ? -.5f : -48.f + (float) i * 2.f, x = pad + (float) i * (sw + gap);
            if (! (lv[c] > lo)) { g.setColour(Colour(0x29781e1e)); g.fillRect(x, y, sw, rh); continue; }
            if (i == N - 1) g.setColour(Colour(0xffff2a1a));
            else            g.setColour(lo < -18.f ? Colour(0x8cc44646) : Colour(0xff5e1212));
            g.fillRect(x, y, sw, rh);
        }
        const float h = hold[c];
        if (h > -48.f && h < -.5f)
        {
            const int i = jlimit(0, N - 2, (int) std::floor((h + 48.f) / 2.f));
            g.setColour(Colour(0xd9ffaaa0));
            g.fillRect(pad + (float) i * (sw + gap), y, sw, rh);
        }
    }
}

void FlatButton::paintButton(Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat().reduced(.5f);
    if (flat)
    {
        g.setColour(Colours::white);
        g.setFont(Font(13.f, Font::bold));
        g.drawText(getButtonText(), getLocalBounds().withTrimmedLeft(4), Justification::centredLeft, false);
        return;
    }
    Colour top(0xff34363d), bot(0xff1b1c21), txt(Colours::white);
    if (useCol) { top = colTop; bot = colBot; }
    if (lit)
    {
        if (redStyle) { top = Colour(0xffff5a4a); bot = Colour(0xffc01a10); }
        else          { top = Colour(0xffe3e3e6); bot = Colour(0xffa0a0a4); txt = Colours::black; }
    }
    if (over) { top = top.brighter(.15f); bot = bot.brighter(.15f); }
    if (down) b = b.translated(0.f, 1.f);
    g.setGradientFill(ColourGradient(top, 0.f, b.getY(), bot, 0.f, b.getBottom(), false));
    g.fillRoundedRectangle(b, 5.f);
    if (lit && redStyle) { g.setColour(Colour(0x55ff3333)); g.drawRoundedRectangle(b.expanded(1.5f), 6.f, 2.f); }
    g.setColour(Colours::black); g.drawRoundedRectangle(b, 5.f, 1.f);
    if (outlineWhite) { g.setColour(Colours::white); g.drawRoundedRectangle(b.reduced(1.5f), 4.f, 1.8f); }
    g.setColour(txt);
    g.setFont(Font(tiny ? 11.f : 12.f, Font::bold));
    g.drawText(getButtonText(), getLocalBounds(), Justification::centred, false);
}

// ================================================================ pestana de instrumento
void TabBox::Disk::paintButton(Graphics& g, bool over, bool)
{
    auto b = getLocalBounds().toFloat().reduced(1.f);
    g.setColour(Colour(0xff1b1c21));
    g.fillRoundedRectangle(b, 3.f);
    g.setColour(Colours::black); g.drawRoundedRectangle(b, 3.f, 1.f);
    const auto ic = Rectangle<float>(0.f, 0.f, 12.f, 12.f).withCentre(b.getCentre());
    Path p;
    p.startNewSubPath(0.f, 0.f); p.lineTo(11.f, 0.f); p.lineTo(14.f, 3.f); p.lineTo(14.f, 14.f); p.lineTo(0.f, 14.f); p.closeSubPath();
    p.applyTransform(AffineTransform::scale(12.f / 14.f).translated(ic.getX(), ic.getY()));
    g.setColour(Colours::white.withAlpha(busy ? .35f : (over ? 1.f : .85f)));
    g.fillPath(p);
    g.setColour(Colour(0xff1b1c21));
    g.fillRect(ic.getX() + 3.f, ic.getY() + .5f, 5.f, 3.4f);
    g.fillRect(ic.getX() + 2.2f, ic.getY() + 7.4f, 8.6f, 4.6f);
}

TabBox::TabBox(AudioProcessorValueTreeState& apvts, int v)
{
    nameBtn.flat = true;
    nameBtn.setButtonText(String(v + 1) + " " + String(lf::VOICE_NAME[v]).toLowerCase());
    nameBtn.onClick = [this] { if (onSelect) onSelect(); };
    addAndMakeVisible(nameBtn);
    mBtn = std::make_unique<ParamToggle>(apvts, LuisonicProcessor::muteId(v), "M", ParamToggle::Mini);
    sBtn = std::make_unique<ParamToggle>(apvts, LuisonicProcessor::soloId(v), "S", ParamToggle::Mini);
    addAndMakeVisible(*mBtn); addAndMakeVisible(*sBtn);
    disk.setTooltip("Exportar WAV (one-shot con efectos)");
    disk.onClick = [this] { if (onDisk) onDisk(); };
    addAndMakeVisible(disk);
}

void TabBox::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    Path p;
    p.addRoundedRectangle(b.getX(), b.getY(), b.getWidth(), b.getHeight(), 9.f, 9.f, true, true, false, false);
    if (selected) g.setGradientFill(ColourGradient(Colour(0xff45474f), 0.f, b.getY(), Colour(0xff2b2d33), 0.f, b.getBottom(), false));
    else          g.setGradientFill(ColourGradient(Colour(0xff34363c), 0.f, b.getY(), Colour(0xff202126), 0.f, b.getBottom(), false));
    g.fillPath(p);
    g.setColour(Colour(0xff0b0c0e)); g.strokePath(p, PathStrokeType(1.f));
    g.setColour(Colour(0xff5b5f68)); g.drawLine(b.getX() + 9.f, b.getY() + 1.5f, b.getRight() - 9.f, b.getY() + 1.5f, 1.f);
    g.setColour(selected ? kRed : Colour(0xff0b0c0e));
    g.fillRect(b.getX() + 1.f, b.getBottom() - 3.f, b.getWidth() - 2.f, 3.f);
    const auto led = Rectangle<float>(0.f, 0.f, 9.f, 9.f).withCentre(Point<float>(14.f, b.getCentreY() - 1.f));
    g.setColour(Colour(0xff0c0c0e)); g.fillEllipse(led.expanded(2.f));
    if (ledLit) { g.setColour(Colour(0x66ff3a2a)); g.fillEllipse(led.expanded(5.f)); g.setColour(Colour(0xffff3b2e)); }
    else g.setColour(Colour(0xff3a0d0a));
    g.fillEllipse(led);
}

void TabBox::resized()
{
    const int w = getWidth(), h = getHeight();
    nameBtn.setBounds(26, 3, w - 26 - 90, h - 9);
    mBtn->setBounds(w - 86, (h - 3 - 18) / 2, 24, 18);
    sBtn->setBounds(w - 58, (h - 3 - 18) / 2, 24, 18);
    disk.setBounds(w - 30, (h - 3 - 18) / 2, 24, 18);
}

// ================================================================ lista de memorias (PRESET / PATCH)
MemoryPanel::MemoryPanel(LuisonicProcessor& p) : proc(p)
{
    list.setModel(this);
    list.setRowHeight(22);
    list.setColour(ListBox::backgroundColourId, Colour(0xff06080a));
    list.setColour(ListBox::outlineColourId, Colour(0xff444444));
    list.setOutlineThickness(1);
    addAndMakeVisible(list);

    nameEd.setMultiLine(false);
    nameEd.setInputRestrictions(24);
    nameEd.setTextToShowWhenEmpty("(vacio = conservar nombre)", Colour(0xff7a8792));
    nameEd.setColour(TextEditor::backgroundColourId, Colours::black);
    nameEd.setColour(TextEditor::textColourId, Colours::white);
    nameEd.setColour(TextEditor::outlineColourId, Colour(0xff444444));
    nameEd.setColour(TextEditor::focusedOutlineColourId, kRedHi);
    nameEd.onTextChange = [this] { resetConfirm(); };
    addAndMakeVisible(nameEd);

    saveBtn.onClick = [this] { doSave(); };
    loadBtn.onClick = [this] { doLoad(list.getSelectedRow()); };
    delBtn.onClick = [this] { doDelete(); };
    importBtn.onClick = [this] { doImport(); };
    exportBtn.onClick = [this] { doExport(); };
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    for (auto* b : { &saveBtn, &loadBtn, &delBtn, &importBtn, &exportBtn, &closeBtn }) addAndMakeVisible(*b);
}

bool MemoryPanel::slotUsed(int s) const { return mode == Preset ? proc.presetUsed(voice, s) : proc.patchUsed(s); }
String MemoryPanel::slotName(int s) const { return mode == Preset ? proc.presetName(voice, s) : proc.patchName(s); }

void MemoryPanel::openFor(Mode m, int v)
{
    mode = m; voice = jlimit(0, 5, v);
    proc.refreshLibraryFromDisk();       // trae memorias guardadas por otras instancias
    list.deselectAllRows();
    resetConfirm();
    list.updateContent();
    const int cur = mode == Preset ? proc.curPreset[voice] : proc.curPatch;
    list.selectRow(cur);
    list.scrollToEnsureRowIsOnscreen(cur);
    repaint();
}

void MemoryPanel::setVoice(int v) { if (mode == Preset) openFor(Preset, v); }

void MemoryPanel::resetConfirm()
{
    if (confirm) { confirm = false; saveBtn.setButtonText("SAVE"); }
    if (confirmDel) { confirmDel = false; delBtn.setButtonText("DELETE"); }
}

void MemoryPanel::selectedRowsChanged(int row)
{
    resetConfirm();
    if (row < 0) { nameEd.clear(); return; }
    nameEd.setText(slotName(row), false);
}

void MemoryPanel::doSave()
{
    const int row = list.getSelectedRow();
    const String who = mode == Preset ? String(lf::VOICE_NAME[voice]) : String("PATCH");
    if (row < 0) { say(who, "ELIGE MEMORIA"); return; }
    if (slotUsed(row) && ! confirm) { confirm = true; saveBtn.setButtonText("OVERWRITE?"); return; }   // 2do click confirma
    const bool ok = mode == Preset ? proc.savePreset(voice, row, nameEd.getText()) : proc.savePatch(row, nameEd.getText());
    resetConfirm();
    list.repaint();
    nameEd.setText(slotName(row), false);
    say(who, ok ? pad3(row + 1) + " GUARDADO" : String("ERROR"));
    if (onLoaded) onLoaded(row);
}

void MemoryPanel::doLoad(int row)
{
    const String who = mode == Preset ? String(lf::VOICE_NAME[voice]) : String("PATCH");
    if (row < 0) { say(who, "ELIGE MEMORIA"); return; }
    if (! slotUsed(row)) { say(who, pad3(row + 1) + " VACIA"); return; }
    const bool ok = mode == Preset ? proc.loadPreset(voice, row) : proc.loadPatch(row);
    if (ok && mode == Preset) proc.uiTrigger(voice);
    list.repaint();
    say(who, ok ? pad3(row + 1) + " CARGADO" : String("ERROR"));
    if (onLoaded) onLoaded(row);
}

void MemoryPanel::doDelete()
{
    const int row = list.getSelectedRow();
    const String who = mode == Preset ? String(lf::VOICE_NAME[voice]) : String("PATCH");
    if (row < 0 || ! slotUsed(row)) { say(who, "NADA QUE BORRAR"); return; }
    if (! confirmDel) { confirmDel = true; delBtn.setButtonText("SEGURO?"); return; }
    const bool ok = mode == Preset ? proc.deletePreset(voice, row) : proc.deletePatch(row);
    resetConfirm();
    list.repaint();
    nameEd.clear();
    say(who, ok ? pad3(row + 1) + " BORRADO" : String("ERROR"));
    if (onLoaded) onLoaded(row);
}

// EXPORT: guarda TODA la biblioteca de usuario (presets de los 6 instrumentos + patches) en un archivo .lfmlib
void MemoryPanel::doExport()
{
    bankChooser = std::make_unique<FileChooser>("Exportar banco Luisonic FM (.lfmlib)",
                      File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("LuisonicFM_banco.lfmlib"), "*.lfmlib", true);
    Component::SafePointer<MemoryPanel> sp(this);
    bankChooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [sp](const FileChooser& fc)
        {
            if (sp == nullptr) return;
            File f = fc.getResult();
            if (f == File()) return;                                // cancelado
            if (! f.hasFileExtension("lfmlib")) f = f.getSiblingFile(f.getFileName() + ".lfmlib");
            const bool ok = sp->proc.exportLibrary(f);
            sp->say("BANCO", ok ? String("EXPORTADO") : String("ERROR AL EXPORTAR"));
        });
}

// IMPORT: lee un .lfmlib y mezcla todas sus memorias (pisa las que coinciden; deja copia library_backup.lfmlib)
void MemoryPanel::doImport()
{
    bankChooser = std::make_unique<FileChooser>("Importar banco Luisonic FM (.lfmlib)",
                      File::getSpecialLocation(File::userDocumentsDirectory), "*.lfmlib", true);
    Component::SafePointer<MemoryPanel> sp(this);
    bankChooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
        [sp](const FileChooser& fc)
        {
            if (sp == nullptr) return;
            const File f = fc.getResult();
            if (f == File()) return;                                // cancelado
            const int n = sp->proc.importLibrary(f);
            sp->list.updateContent();
            sp->list.repaint();
            sp->say("BANCO", n < 0 ? String("ARCHIVO INVALIDO") : String(n) + " IMPORTADAS");
            if (sp->onLoaded) sp->onLoaded(-1);
        });
}

void MemoryPanel::paintListBoxItem(int row, Graphics& g, int w, int h, bool sel)
{
    const bool used = slotUsed(row);
    const bool isCur = row == (mode == Preset ? proc.curPreset[voice] : proc.curPatch);
    if (sel) g.fillAll(Colour(0xff7c2222));
    else if (row % 2) g.fillAll(Colour(0xff0b0f13));
    g.setFont(monoFont(13.f));
    g.setColour(sel ? Colours::white : (used ? Colour(0xfff2f5f8) : Colour(0xff5d6872)));
    g.drawText(pad3(row + 1) + "   " + (used ? slotName(row) : String("-- vacio --")), 10, 0, w - 90, h, Justification::centredLeft, true);
    if (isCur)
    {
        g.setColour(sel ? Colours::white : kRedHi);
        g.setFont(monoFont(10.f));
        g.drawText("ACTUAL", w - 80, 0, 72, h, Justification::centredRight, false);
    }
}

void MemoryPanel::resized()
{
    auto r = getLocalBounds().reduced(10);
    r.removeFromTop(28);
    auto right = r.removeFromRight(230);
    list.setBounds(r.withTrimmedRight(10));
    right.removeFromTop(22);
    nameEd.setBounds(right.removeFromTop(28));
    right.removeFromTop(10);
    saveBtn.setBounds(right.removeFromTop(30));
    right.removeFromTop(6);
    loadBtn.setBounds(right.removeFromTop(30));
    right.removeFromTop(6);
    delBtn.setBounds(right.removeFromTop(30));
    right.removeFromTop(6);
    {
        auto row = right.removeFromTop(30);                         // IMPORT | EXPORT lado a lado
        importBtn.setBounds(row.removeFromLeft(112));
        exportBtn.setBounds(row.removeFromRight(112));
    }
    right.removeFromTop(6);
    closeBtn.setBounds(right.removeFromTop(30));
}

void MemoryPanel::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    drawPanel(g, b);
    g.setColour(Colour(0xff0a0a0b));
    g.fillRoundedRectangle(8.f, 6.f, b.getWidth() - 16.f, 22.f, 3.f);
    g.setColour(Colours::white);
    g.setFont(headFont(11.f));
    g.drawText(mode == Preset ? "PRESETS  -  " + String(lf::VOICE_NAME[voice]) + "   (128 MEMORIAS)" : String("PATCHES   (128 MEMORIAS)"),
               getLocalBounds().removeFromTop(34).reduced(12, 0), Justification::centred, false);
    const int x = getWidth() - 10 - 230;
    g.setColour(Colour(0xffc7d0d8));
    g.setFont(Font(11.f));
    g.drawText("Nombre", x, 38, 230, 14, Justification::centredLeft, false);
    g.setColour(Colour(0xffa9b4bd));
    const String info = mode == Preset
        ? "Guarda este instrumento completo: portadora, modulador, ruido, volumen, paneo y toda su cadena de efectos con el ON/OFF de cada uno.\n\nClic en una memoria para elegirla; doble clic = cargar.\n\nEXPORT guarda tu biblioteca completa en un archivo .lfmlib; IMPORT carga un banco (pisa las memorias que coinciden y deja una copia de seguridad)."
        : "Guarda el kit completo: los 6 instrumentos (sintesis + efectos con su ON/OFF) y los PATTERNS propios de este patch.\n\nAl cargar un patch cambian tambien los patterns.\n\nEXPORT / IMPORT: igual que en los presets (una sola biblioteca).";
    g.drawFittedText(info, x, 270, 230, jmax(60, getHeight() - 270 - 10), Justification::topLeft, 14);
}

// ================================================================ editor
namespace
{
    // geometria (px a zoom 100 %)
    constexpr int PX = 8, PW = 1264;              // ancho de los paneles
    constexpr int MODS_X = 18, MODS_Y = 168, MODS_W = 1244, MODS_H = 528;
    constexpr int MOD_H = 150, COMP_EXTRA = 56;
    constexpr int ROW2_Y = 158, ROW3_Y = 370;
    constexpr int DECK_Y = 702;

    void styleNameEditor(TextEditor& ed)
    {
        ed.setMultiLine(false);
        ed.setReturnKeyStartsNewLine(false);
        ed.setInputRestrictions(24);
        ed.setFont(monoFont(14.f).boldened());
        ed.setColour(TextEditor::backgroundColourId, Colours::transparentBlack);
        ed.setColour(TextEditor::textColourId, kRedHi);
        ed.setColour(TextEditor::outlineColourId, Colours::transparentBlack);
        ed.setColour(TextEditor::focusedOutlineColourId, Colour(0x88ff4a3a));
        ed.setColour(CaretComponent::caretColourId, kRedHi);
        ed.setColour(TextEditor::highlightColourId, Colour(0x66ff4a3a));
        ed.setIndents(4, 5);
    }
    void styleCaption(Label& l, const String& t)
    {
        l.setText(t, dontSendNotification);
        l.setFont(Font(12.f));
        l.setColour(Label::textColourId, kDim);
        l.setJustificationType(Justification::centredRight);
        l.setInterceptsMouseClicks(false, false);
    }
}

LuisonicEditor::LuisonicEditor(LuisonicProcessor& p) : AudioProcessorEditor(&p), proc(p)
{
    setLookAndFeel(&lnf);
    if (auto xml = XmlDocument::parse(String::fromUTF8(lf::logoSvg())))
        logo = Drawable::createFromSVG(*xml);
    auto& apvts = proc.apvts;

    // ---- fila 1: patch (LCD + nombre + botones)
    patchLcd.single = true; patchLcd.textW = 96;
    addAndMakeVisible(patchLcd);
    styleNameEditor(patchName);
    patchName.setTextToShowWhenEmpty("main patch", Colour(0x66ff4a3a));
    addAndMakeVisible(patchName);
    pmPrev.onClick = [this]
    {
        proc.curPatch = (proc.curPatch + lf::LIB_SLOTS - 1) % lf::LIB_SLOTS;
        if (proc.loadPatch(proc.curPatch)) { lcd("PATCH", pad3(proc.curPatch + 1) + " CARGADO"); refreshPatterns(); }
    };
    pmNext.onClick = [this]
    {
        proc.curPatch = (proc.curPatch + 1) % lf::LIB_SLOTS;
        if (proc.loadPatch(proc.curPatch)) { lcd("PATCH", pad3(proc.curPatch + 1) + " CARGADO"); refreshPatterns(); }
    };
    pmList.onClick = [this] { toggleMemory(MemoryPanel::Patch); };
    pmSave.onClick = [this]
    {
        const bool ok = proc.savePatch(proc.curPatch, patchName.getText());
        lcd("PATCH", ok ? pad3(proc.curPatch + 1) + " GUARDADO (kit + patterns)" : String("ERROR AL GUARDAR"));
    };
    pmDel.onClick = [this]
    {
        const bool ok = proc.deletePatch(proc.curPatch);
        lcd("PATCH", ok ? pad3(proc.curPatch + 1) + " BORRADO" : String("VACIO"));
    };
    pmPrev.setTooltip("Patch anterior"); pmNext.setTooltip("Patch siguiente"); pmList.setTooltip("Lista de patches (128 memorias)");
    pmSave.setTooltip("Guarda el kit completo (6 instrumentos) y los patterns en este patch"); pmDel.setTooltip("Borrar patch");
    for (auto* b : { &pmPrev, &pmNext, &pmList, &pmSave, &pmDel }) addAndMakeVisible(*b);

    lcdBox.single = true;
    addAndMakeVisible(lcdBox);
    runBtn.redStyle = false;
    runBtn.onClick = [this]
    {
        if (proc.seqRunning.load() && ! proc.internalPlay.load()) { lcd("RUN", "SIGUE EL TRANSPORTE DEL DAW"); return; }
        proc.internalPlay.store(! proc.internalPlay.load());
    };
    runBtn.setTooltip("Con el DAW parado arranca el secuenciador propio; con el DAW sonando sigue su transporte");
    addAndMakeVisible(runBtn);
    recBtn.redStyle = true;
    recBtn.onClick = [this] { proc.recArm.store(! proc.recArm.load()); };
    recBtn.setTooltip("REC: con el secuenciador andando, las notas MIDI y los pads se graban en el paso actual");
    addAndMakeVisible(recBtn);
    styleCaption(bpmCap, "BPM");
    addAndMakeVisible(bpmCap);
    bpmBox.minV = 60; bpmBox.maxV = 200; bpmBox.dragDiv = 4;
    bpmBox.setJustificationType(Justification::centred);
    bpmBox.setColour(Label::textColourId, Colours::white);
    bpmBox.setColour(Label::outlineColourId, Colour(0xff444444));
    bpmBox.setFont(monoFont(13.f).boldened());
    bpmBox.setValue(120, false);
    bpmBox.setTooltip("Tempo con el DAW parado (con el DAW sonando manda su tempo). Arrastra, rueda o escribe");
    bpmBox.onValue = [this](int v)
    {
        if (auto* pp = proc.apvts.getParameter("tempo"))
        {
            pp->beginChangeGesture();
            pp->setValueNotifyingHost(pp->convertTo0to1((float) v));
            pp->endChangeGesture();
        }
    };
    addAndMakeVisible(bpmBox);
    trigToggle.setToggleState(proc.triggerOnTouch.load(), dontSendNotification);
    trigToggle.setTooltip("Si lo apagas, tocar un instrumento solo lo selecciona (sin sonido)");
    trigToggle.onClick = [this] { proc.triggerOnTouch.store(trigToggle.getToggleState()); };
    addAndMakeVisible(trigToggle);
    zoomBox.minV = 50; zoomBox.maxV = 200; zoomBox.stepV = 5; zoomBox.suffix = " %";
    zoomBox.setJustificationType(Justification::centred);
    zoomBox.setColour(Label::textColourId, Colours::white);
    zoomBox.setColour(Label::outlineColourId, Colour(0xff444444));
    zoomBox.setValue((int) std::lround(proc.getZoom() * 100.0), false);
    zoomBox.setTooltip("Zoom de la ventana (arrastra o escribe). Se guarda con el proyecto");
    zoomBox.onValue = [this](int pctv) { applyZoom((float) pctv / 100.0f); };
    addAndMakeVisible(zoomBox);

    // ---- fila 2: swing, master, medidor, estado
    styleCaption(swingCap, "Swing"); styleCaption(masterCap, "Master");
    addAndMakeVisible(swingCap); addAndMakeVisible(masterCap);
    for (auto* s : { &swingSl, &masterSl })
    {
        s->setSliderStyle(Slider::LinearHorizontal);
        s->setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible(*s);
    }
    swingAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(apvts, "swing", swingSl);
    masterAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(apvts, "mv", masterSl);
    swingSl.setDoubleClickReturnValue(true, 0.0); masterSl.setDoubleClickReturnValue(true, 0.8);
    addAndMakeVisible(meter);
    statusLbl.setFont(Font(12.f));
    statusLbl.setColour(Label::textColourId, kAmb);
    statusLbl.setJustificationType(Justification::centredLeft);
    statusLbl.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(statusLbl);

    // ---- patterns
    for (int i = 0; i < lf::SEQ_PATS; ++i)
    {
        patBtn[i].setButtonText(String(lf::patName(i)));
        patBtn[i].tiny = true;
        patBtn[i].onClick = [this, i] { pickPattern(i); };
        addAndMakeVisible(patBtn[i]);
    }
    copyBtn.onClick = [this] { proc.seq.copyCur(); lcd("PATTERN", String(lf::patName(proc.seq.patIndex)) + " COPIADO"); };
    pasteBtn.onClick = [this]
    {
        lcd("PATTERN", proc.seq.pasteCur() ? String(lf::patName(proc.seq.patIndex)) + " PEGADO" : String("NADA COPIADO"));
        refreshPatterns(); refreshSteps();
    };
    copyBtn.tiny = pasteBtn.tiny = true;
    addAndMakeVisible(copyBtn); addAndMakeVisible(pasteBtn);

    // ---- pestanas de instrumento
    for (int v = 0; v < 6; ++v)
    {
        tabs[v] = std::make_unique<TabBox>(apvts, v);
        tabs[v]->onSelect = [this, v] { padHit(v); };
        tabs[v]->onDisk = [this, v] { if (! shotBusy) startOneShot(v); };
        addAndMakeVisible(*tabs[v]);
    }

    // ---- modulos
    addAndMakeVisible(modsArea);
    compExtra.addAndMakeVisible(grBar);

    // ---- presets del instrumento
    presetLcd.single = true; presetLcd.textW = 74;
    addAndMakeVisible(presetLcd);
    styleNameEditor(presetName);
    presetName.setTextToShowWhenEmpty("preset", Colour(0x66ff4a3a));
    addAndMakeVisible(presetName);
    for (int i = 0; i < 10; ++i)
    {
        prQuick[i].setButtonText(String(i + 1));
        prQuick[i].onClick = [this, i] { loadPresetSlot(i); };
        addAndMakeVisible(prQuick[i]);
    }
    prPrev.onClick = [this] { loadPresetSlot((proc.curPreset[sel] + lf::LIB_SLOTS - 1) % lf::LIB_SLOTS); };
    prNext.onClick = [this] { loadPresetSlot((proc.curPreset[sel] + 1) % lf::LIB_SLOTS); };
    prList.onClick = [this] { toggleMemory(MemoryPanel::Preset); };
    prSave.onClick = [this]
    {
        const bool ok = proc.savePreset(sel, proc.curPreset[sel], presetName.getText());
        lcd(lf::VOICE_NAME[sel], ok ? pad3(proc.curPreset[sel] + 1) + " PRESET GUARDADO" : String("ERROR AL GUARDAR"));
    };
    prDel.onClick = [this]
    {
        const bool ok = proc.deletePreset(sel, proc.curPreset[sel]);
        lcd(lf::VOICE_NAME[sel], ok ? pad3(proc.curPreset[sel] + 1) + " PRESET BORRADO" : String("VACIO"));
    };
    prList.setTooltip("Lista de presets de este instrumento (128 memorias)");
    for (auto* b : { &prPrev, &prNext, &prList, &prSave, &prDel }) addAndMakeVisible(*b);

    // ---- pads, controles, pasos
    for (int i = 0; i < 6; ++i)
    {
        pads[i].text = String(i + 1) + " " + String(lf::VOICE_NAME[i]).toLowerCase();
        pads[i].onPress = [this, i](bool) { padHit(i); };
        addAndMakeVisible(pads[i]);
    }
    for (int s = 0; s < 16; ++s)
    {
        steps[s].text = String(s + 1);
        steps[s].bright = (s % 4) == 0;
        steps[s].onPress = [this, s](bool) { proc.seq.toggle(sel, s); refreshSteps(); };
        addAndMakeVisible(steps[s]);
    }
    clrPart.onClick = [this] { proc.seq.clearTrack(sel); refreshSteps(); };
    clrAll.onClick = [this] { proc.seq.clearAll(); refreshSteps(); };
    wigPart.onClick = [this] { proc.seq.wiggleTrack(sel); refreshSteps(); };
    wigAll.onClick = [this] { proc.seq.wiggleAll(); refreshSteps(); };
    for (auto* b : { &clrPart, &clrAll, &wigPart, &wigAll }) { b->tiny = true; addAndMakeVisible(*b); }

    memPanel.onMessage = [this](const String& a, const String& b) { lcd(a, b); };
    memPanel.onLoaded = [this](int) { refreshPatterns(); refreshSteps(); };
    memPanel.onClose = [this] { closeMemory(); };
    addChildComponent(memPanel);

    for (int v = 0; v < 6; ++v) lastHit[v] = proc.hitCnt[v].load();
    setSize(BASE_W, BASE_H);
    applyZoom(proc.getZoom());
    selectVoice(0);
    startTimerHz(30);
}

LuisonicEditor::~LuisonicEditor()
{
    stopTimer();
    chooser.reset();
    allToggles.clear();
    panels.clear(); cxBtns.clear();
    swingAtt.reset(); masterAtt.reset();
    setLookAndFeel(nullptr);
}

void LuisonicEditor::lcd(const String& a, const String& b)
{
    statusLbl.setText((a + "  " + b).trim(), dontSendNotification);
    msgTicks = 90;     // ~3 s
}

void LuisonicEditor::applyZoom(float z)
{
    z = jlimit(0.5f, 2.0f, z);
    proc.setZoom(z);
    setScaleFactor(z);
}

void LuisonicEditor::toggleMemory(MemoryPanel::Mode m)
{
    if (memPanel.isVisible() && memPanel.getMode() == m) { closeMemory(); return; }
    memPanel.openFor(m, sel);
    memPanel.setVisible(true);
    memPanel.toFront(false);
}

void LuisonicEditor::closeMemory() { memPanel.setVisible(false); }

void LuisonicEditor::padHit(int v)
{
    selectVoice(v);
    if (proc.triggerOnTouch.load()) proc.uiTrigger(v);
    if (proc.recArm.load() && proc.seqRunning.load())
    {
        const int st = proc.uiStep.load();
        if (st >= 0) { proc.seq.set(v, st); refreshSteps(); }
    }
}

void LuisonicEditor::pickPattern(int i)
{
    proc.seq.select(i, proc.seqRunning.load());
    if (auto* pp = proc.apvts.getParameter(proc.patternId()))      // que el DAW vea (y pueda grabar) el cambio
    {
        pp->beginChangeGesture();
        pp->setValueNotifyingHost(pp->convertTo0to1((float) i));
        pp->endChangeGesture();
    }
    lcd("PATTERN", String(lf::patName(i)) + (proc.seq.pending >= 0 ? " NEXT BAR" : ""));
    refreshPatterns(); refreshSteps();
}

void LuisonicEditor::loadPresetSlot(int slot)
{
    proc.curPreset[sel] = slot;
    if (proc.loadPreset(sel, slot)) { proc.uiTrigger(sel); lcd(lf::VOICE_NAME[sel], pad3(slot + 1) + " " + proc.presetName(sel, slot)); }
    else lcd(lf::VOICE_NAME[sel], pad3(slot + 1) + " VACIO");
    if (memPanel.isVisible() && memPanel.getMode() == MemoryPanel::Preset) memPanel.openFor(MemoryPanel::Preset, sel);
}

void LuisonicEditor::startOneShot(int v)
{
    if (shotBusy) return;
    shotBusy = true;
    for (int i = 0; i < 6; ++i) tabs[i]->disk.busy = true;
    const String nm = String(lf::VOICE_NAME[v]);
    chooser = std::make_unique<FileChooser>("One Shot WAV (16 bit / 44100 Hz) - " + nm,
                                            File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("LuisonicFM_" + nm + ".wav"), "*.wav", true);
    Component::SafePointer<LuisonicEditor> safe(this);
    chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [safe, v, nm](const FileChooser& fc)
        {
            if (safe == nullptr) return;
            File f = fc.getResult();
            if (f == File())                                   // cancelado
            {
                safe->shotBusy = false;
                for (int i = 0; i < 6; ++i) { safe->tabs[i]->disk.busy = false; safe->tabs[i]->disk.repaint(); }
                return;
            }
            if (! f.hasFileExtension("wav")) f = f.getSiblingFile(f.getFileName() + ".wav");
            safe->lcd(nm, "RENDERIZANDO...");
            safe->proc.startOneShot(v, f, [safe](bool ok, String msg)
            {
                if (safe != nullptr) safe->oneShotFinished(ok, msg);
            });
        });
}

void LuisonicEditor::oneShotFinished(bool ok, const String& msg)
{
    shotBusy = false;
    for (int i = 0; i < 6; ++i) { tabs[i]->disk.busy = false; tabs[i]->disk.repaint(); }
    lcd("ONE SHOT", ok ? String("WAV GUARDADO") : msg);
}

// ---- instrumento elegido: pestana, pads, pasos y modulos
void LuisonicEditor::selectVoice(int v)
{
    sel = jlimit(0, 5, v);
    for (int i = 0; i < 6; ++i) { tabs[i]->selected = (i == sel); tabs[i]->repaint(); }
    buildModules();
    if (memPanel.isVisible() && memPanel.getMode() == MemoryPanel::Preset) memPanel.openFor(MemoryPanel::Preset, sel);
    shownVoice = -1;
    refreshSteps();
    refreshMemory();
}

void LuisonicEditor::buildModules()
{
    allToggles.clear();
    panels.clear();
    cxBtns.clear();
    auto& ap = proc.apvts;
    const int v = sel;
    const String vn = String(lf::VOICE_NAME[v]).toLowerCase();
    auto lcdCb = [this](const String& a, const String& b) { lcd(String(lf::VOICE_NAME[sel]) + " " + a, b); };

    auto fcell = [&](const String& pid, const String& lbl, std::function<String(double)> fm, bool wh = false)
    {
        auto c = std::make_unique<FaderCell>(ap, pid, lbl, fm, wh);
        c->onLcd = lcdCb;
        return c;
    };
    auto key = [&](int k) { return LuisonicProcessor::keyId(v, k); };
    auto fx = [&](int k) { return LuisonicProcessor::fxId(v, k); };

    const auto fWav  = [](double x) { return "W" + String((int) std::lround(x) + 1); };
    const auto fMult = [](double x) { return xTimes(lf::MULTS[jlimit(0, 15, (int) std::lround(x))]); };
    const auto fTune = [](double x) { return String(roundToInt((x - .5) * 24.0)) + "st"; };
    const auto fAtt  = [](double x) { return String(roundToInt(lf::msA((float) x))) + "ms"; };
    const auto fDec  = [](double x) { return String(roundToInt(lf::msD((float) x))) + "ms"; };
    const auto fPan  = [](double x) { return String(x < .45 ? "L" : (x > .55 ? "R" : "C")); };
    const auto cdb   = [](double x) { return String(roundToInt((x - .5) * 36.0)) + "dB"; };

    // -- sintesis
    {
        auto m = std::make_unique<ModPanel>(vn + " carrier");
        m->addFader(fcell(key(lf::C_vol), "vol", pct));
        m->addFader(fcell(key(lf::C_wav), "wav", fWav));
        m->addFader(fcell(key(lf::C_fbk), "fbk", pct));
        m->addFader(fcell(key(lf::C_mult), "mult", fMult));
        m->addFader(fcell(key(lf::C_tune), "tune", fTune));
        m->addFader(fcell(key(lf::C_fall), "fall", pct));
        m->addFader(fcell(key(lf::C_att), "att", fAtt));
        m->addFader(fcell(key(lf::C_dec), "dec", fDec));
        panels.push_back(std::move(m));
    }
    {
        auto m = std::make_unique<ModPanel>(vn + " modulator");
        m->addFader(fcell(key(lf::M_vol), "vol", pct));
        m->addFader(fcell(key(lf::M_wav), "wav", fWav));
        m->addFader(fcell(key(lf::M_mult), "mult", fMult));
        m->addFader(fcell(key(lf::M_tune), "tune", fTune));
        m->addFader(fcell(key(lf::M_fall), "fall", pct));
        m->addFader(fcell(key(lf::M_att), "att", fAtt));
        m->addFader(fcell(key(lf::M_dec), "dec", fDec));
        panels.push_back(std::move(m));
    }
    {
        auto m = std::make_unique<ModPanel>(vn + " noise");
        m->addFader(fcell(key(lf::N_vol), "vol", pct));
        m->addFader(fcell(key(lf::N_tone), "tone", pct));
        m->addFader(fcell(key(lf::N_dec), "dec", fDec));
        panels.push_back(std::move(m));
    }
    {
        auto m = std::make_unique<ModPanel>("track");
        m->addFader(fcell(key(lf::T_lvl), "vol", pct, true));
        m->addFader(fcell(key(lf::T_pan), "pan", fPan));
        panels.push_back(std::move(m));
    }

    // -- efectos por instrumento (cada modulo con su ON/OFF)
    auto fxPanel = [&](const String& title, int onKey)
    {
        auto m = std::make_unique<ModPanel>(title);
        m->setOnButton(std::make_unique<ParamToggle>(ap, fx(onKey), "ON", ParamToggle::OnOff));
        return m;
    };
    {
        auto m = fxPanel("eq 5 bandas", lf::EQ_on);
        const char* L[5] = { "80", "300", "1k", "3.5k", "9k" };
        for (int k = 0; k < 5; ++k) m->addFader(fcell(fx(lf::EQ_b0 + k), L[k], dBs));
        m->addFader(fcell(fx(lf::EQ_q), "Q", [](double x) { return String(.3 + x * x * 7.0, 1); }));
        m->addFader(fcell(fx(lf::EQ_fr), "shift", [](double x) { return xTimes(std::pow(2.0, (x - .5) * 2.0)); }));
        panels.push_back(std::move(m));
    }
    {
        auto m = fxPanel("compresor", lf::CP_on);
        m->addFader(fcell(fx(lf::CP_ratio), "ratio", [](double x) { return String(RL[jlimit(0, 7, (int) std::lround(x))]); }));
        m->addFader(fcell(fx(lf::CP_inp), "input", cdb));
        m->addFader(fcell(fx(lf::CP_att), "attack", [](double x) { const double t = .05 * std::pow(800.0, x); return t < 1 ? String(t, 2) + "ms" : String(t, 1) + "ms"; }));
        m->addFader(fcell(fx(lf::CP_rel), "release", [](double x) { const double t = 50.0 * std::pow(70.0, x); return t < 1000 ? String(roundToInt(t)) + "ms" : String(t / 1000.0, 1) + "s"; }));
        m->addFader(fcell(fx(lf::CP_out), "output", cdb));
        m->addFader(fcell(fx(lf::CP_mix), "mix", pct));
        // OPTO / DET HP / DIST 2 / DIST 3 / BRIT + medidor de reduccion de ganancia
        struct Cx { const char* t; int key; int on; };
        const Cx cx[5] = { { "OPTO", lf::CP_opto, 1 }, { "DET HP", lf::CP_hp, 1 }, { "DIST 2", lf::CP_dist, 1 }, { "DIST 3", lf::CP_dist, 2 }, { "BRIT", lf::CP_brit, 1 } };
        for (int i = 0; i < 5; ++i)
        {
            auto b = std::make_unique<ParamToggle>(ap, fx(cx[i].key), cx[i].t, ParamToggle::Chip, cx[i].on, 0);
            compExtra.addAndMakeVisible(*b);
            cxBtns.push_back(std::move(b));
        }
        m->addExtra(&compExtra, COMP_EXTRA);
        panels.push_back(std::move(m));
    }
    {
        auto m = fxPanel("distorsion", lf::DS_on);
        m->addFader(fcell(fx(lf::DS_drive), "drive", pct));
        m->addFader(fcell(fx(lf::DS_type), "tipo", [](double x) { return String(DT[jlimit(0, 3, (int) std::lround(x))]); }));
        m->addFader(fcell(fx(lf::DS_bias), "bias", pct));
        m->addFader(fcell(fx(lf::DS_tone), "tono", hz(300, 13000, 2)));
        m->addFader(fcell(fx(lf::DS_lvl), "nivel", pct));
        m->addFader(fcell(fx(lf::DS_mix), "mix", pct));
        panels.push_back(std::move(m));
    }
    {
        auto m = fxPanel("overdrive", lf::OD_on);
        m->addFader(fcell(fx(lf::OD_drive), "drive", pct));
        m->addFader(fcell(fx(lf::OD_tight), "tight", hz(50, 700, 2)));
        m->addFader(fcell(fx(lf::OD_mid), "mid", [](double x) { return String(roundToInt((x - .3) * 20.0)) + "dB"; }));
        m->addFader(fcell(fx(lf::OD_tone), "tono", hz(1500, 9000, 2)));
        m->addFader(fcell(fx(lf::OD_lvl), "nivel", pct));
        m->addFader(fcell(fx(lf::OD_mix), "mix", pct));
        panels.push_back(std::move(m));
    }
    {
        auto m = fxPanel("delay", lf::DL_on);
        m->addFader(fcell(fx(lf::DL_div), "tiempo", [](double x) { return String(DL[jlimit(0, 6, (int) std::lround(x))]); }));
        m->addFader(fcell(fx(lf::DL_fb), "fback", pct));
        m->addFader(fcell(fx(lf::DL_tone), "filtro", hz(500, 14000, 2)));
        m->addFader(fcell(fx(lf::DL_ping), "ping", pct));
        m->addFader(fcell(fx(lf::DL_mod), "mod", pct));
        m->addFader(fcell(fx(lf::DL_rate), "m.rate", pct));
        m->addFader(fcell(fx(lf::DL_mix), "mix", pct));
        panels.push_back(std::move(m));
    }
    {
        auto m = fxPanel("reverb", lf::RV_on);
        m->addFader(fcell(fx(lf::RV_size), "tamano", [](double x) { return String(.4 + x * x * 4.6, 1) + "s"; }));
        m->addFader(fcell(fx(lf::RV_pre), "pre", [](double x) { return String(roundToInt(x * 150.0)) + "ms"; }));
        m->addFader(fcell(fx(lf::RV_damp), "damp", pct));
        m->addFader(fcell(fx(lf::RV_lo), "low cut", hz(20, 900, 2)));
        m->addFader(fcell(fx(lf::RV_wid), "ancho", pct));
        m->addFader(fcell(fx(lf::RV_mix), "mix", pct));
        panels.push_back(std::move(m));
    }

    for (auto& pn : panels) { modsArea.addAndMakeVisible(*pn); if (pn->onBtn != nullptr) allToggles.push_back(pn->onBtn.get()); }
    for (auto& b : cxBtns) allToggles.push_back(b.get());
    for (int i = 0; i < 6; ++i) { allToggles.push_back(tabs[i]->mBtn.get()); allToggles.push_back(tabs[i]->sBtn.get()); }
    layoutModules();
}

void LuisonicEditor::layoutModules()
{
    // fila 1: carrier, modulator, noise, track | fila 2: eq, comp, dist, od | fila 3: delay, reverb
    const int rows[3][4] = { { 0, 1, 2, 3 }, { 4, 5, 6, 7 }, { 8, 9, -1, -1 } };
    const int ys[3] = { 0, ROW2_Y, ROW3_Y };
    for (int r = 0; r < 3; ++r)
    {
        int x = 0;
        for (int c = 0; c < 4; ++c)
        {
            const int idx = rows[r][c];
            if (idx < 0 || idx >= (int) panels.size()) continue;
            auto& pn = *panels[(size_t) idx];
            const int h = pn.extraH > 0 ? MOD_H + COMP_EXTRA + 4 : MOD_H;
            pn.setBounds(x, ys[r], pn.preferredWidth(), h);
            x += pn.preferredWidth() + 6;
        }
    }
    // extras del compresor: 5 chips + barra GR
    const int cw = 49;
    for (size_t i = 0; i < cxBtns.size(); ++i) cxBtns[i]->setBounds((int) i * (cw + 3), 0, cw, 20);
    grBar.setBounds(0, 26, cxBtns.empty() ? 200 : 6 * FaderCell::W - 4, 20);
}

void LuisonicEditor::refreshSteps()
{
    const int cs = proc.uiStep.load();
    const bool run = proc.seqRunning.load();
    for (int s = 0; s < 16; ++s)
    {
        const bool on = proc.seq.cur.s[sel][s] != 0, pl = run && cs == s;
        auto& k = steps[s];
        if (k.on != on || k.playing != pl) { k.on = on; k.playing = pl; k.repaint(); }
    }
    for (int i = 0; i < 6; ++i)
        if (pads[i].selected != (i == sel)) { pads[i].selected = (i == sel); pads[i].repaint(); }
}

void LuisonicEditor::refreshPatterns()
{
    for (int i = 0; i < lf::SEQ_PATS; ++i)
    {
        auto& b = patBtn[i];
        const bool cur = i == proc.seq.patIndex, pend = i == proc.seq.pending, fl = proc.seq.has(i);
        const bool uc = fl || pend;
        const Colour top = pend ? Colour(0xffc7646b) : Colour(0xff7c2222), bot = pend ? Colour(0xff8a3a40) : Colour(0xff4a1010);
        if (b.useCol != uc || b.outlineWhite != cur || b.colTop != top)
        {
            b.useCol = uc; b.outlineWhite = cur; b.colTop = top; b.colBot = bot;
            b.repaint();
        }
    }
}

void LuisonicEditor::refreshMemory()
{
    // patch
    {
        const int c = proc.curPatch;
        const bool used = proc.patchUsed(c);
        patchLcd.setText("PATCH " + pad3(c + 1) + (used ? "" : " *"), "");
        if (! patchName.hasKeyboardFocus(true))
        {
            const String nm = used ? proc.patchName(c) : String();
            if (patchName.getText() != nm) patchName.setText(nm, false);
        }
        shownPatch = c;
    }
    // preset del instrumento elegido
    {
        const int c = proc.curPreset[sel];
        const bool used = proc.presetUsed(sel, c);
        presetLcd.setText(String(lf::VOICE_NAME[sel]) + " " + pad3(c + 1) + (used ? "" : " *"), "");
        if (! presetName.hasKeyboardFocus(true))
        {
            const String nm = used ? proc.presetName(sel, c) : String();
            if (presetName.getText() != nm) presetName.setText(nm, false);
        }
        for (int i = 0; i < 10; ++i)
        {
            auto& b = prQuick[i];
            const bool u = proc.presetUsed(sel, i);
            if (b.useCol != u || b.outlineWhite != (c == i)) { b.useCol = u; b.outlineWhite = (c == i); b.repaint(); }
        }
        shownPreset = c;
    }
}

void LuisonicEditor::timerCallback()
{
    const float dt = 1.f / 30.f, pk[2] = { proc.meterL.exchange(0.f), proc.meterR.exchange(0.f) };
    for (int c = 0; c < 2; ++c)
    {
        const float db = pk[c] > 1e-5f ? 20.f * std::log10(pk[c]) : -90.f;
        meter.lv[c] = db > meter.lv[c] ? db : jmax(-90.f, meter.lv[c] - dt * 36.f);
        meter.hold[c] = db > meter.hold[c] ? db : jmax(-90.f, meter.hold[c] - dt * 8.f);
    }
    meter.repaint();
    for (auto* t : allToggles) t->refresh();
    for (auto& pn : panels) pn->updateDim();

    // LED de pads y pestanas: parpadean con cada golpe
    for (int v = 0; v < 6; ++v)
    {
        const int h = proc.hitCnt[v].load();
        if (h != lastHit[v]) { lastHit[v] = h; flashLeft[v] = 4; }
        const bool on = flashLeft[v] > 0;
        if (flashLeft[v] > 0) --flashLeft[v];
        if (pads[v].ledFlash != on) { pads[v].ledFlash = on; pads[v].repaint(); }
        if (tabs[v]->ledLit != on) { tabs[v]->ledLit = on; tabs[v]->repaint(); }
    }

    const bool running = proc.seqRunning.load();
    if (runBtn.lit != running)
    {
        runBtn.lit = running;
        runBtn.setButtonText(String(CharPointer_UTF8(running ? "\xe2\x96\xa0 Stop" : "\xe2\x96\xb6 Run")));
        runBtn.repaint();
    }
    if (recBtn.lit != proc.recArm.load()) { recBtn.lit = proc.recArm.load(); recBtn.repaint(); }
    if (! bpmBox.isBeingEdited()) bpmBox.setValue((int) std::lround(proc.bpmShown.load()), false);
    refreshSteps();
    refreshPatterns();
    refreshMemory();

    // LCD de pattern / tempo (como lcd() del HTML)
    {
        const String nm = String(lf::patName(proc.seq.patIndex)) + (proc.seq.pending >= 0 ? String(CharPointer_UTF8("\xe2\x86\x92")) + String(lf::patName(proc.seq.pending)) : String());
        lcdBox.setText("PTN " + nm + " " + String(CharPointer_UTF8("\xc2\xb7")) + " BPM " + String(roundToInt(proc.bpmShown.load())), "");
    }
    if (msgTicks > 0 && --msgTicks == 0) statusLbl.setText({}, dontSendNotification);

    const float g = proc.gr[sel].load();
    grShown = jmax(g, grShown * .92f);
    grBar.v = jmin(1.f, grShown / 20.f); grBar.db = grShown; grBar.repaint();
}

void LuisonicEditor::paint(Graphics& g)
{
    g.setGradientFill(ColourGradient(Colour(0xff2c3038), (float) getWidth() * .5f, -60.f, kBg, (float) getWidth() * .5f, 560.f, true));
    g.fillAll();
    const float W = (float) PW;
    drawPanel(g, Rectangle<float>((float) PX, 6.f, W, 76.f));            // barra superior
    drawPanel(g, Rectangle<float>((float) PX, 88.f, W, 36.f));           // patterns
    drawPanel(g, Rectangle<float>((float) PX, (float) MODS_Y - 6.f, W, (float) MODS_H + 14.f));   // modulos
    drawPanel(g, Rectangle<float>((float) PX, (float) DECK_Y + 6.f, W, 168.f));                   // pads + pasos

    g.setColour(kDim);
    g.setFont(Font(11.f));
    g.drawText("PATTERNS", 20, 94, 90, 24, Justification::centredLeft, false);
    g.drawText("OPL3-style " + String(CharPointer_UTF8("\xc2\xb7")) + " 6 drums", getWidth() - 220, 94, 200, 24, Justification::centredRight, false);

    // bloque de presets del instrumento (junto a delay / reverb)
    const int px = MODS_X + 692, py = MODS_Y + ROW3_Y, pw = MODS_X + MODS_W - px;
    g.setColour(Colours::white);
    g.fillRect(px, py, pw, 2); g.fillRect(px, py, 2, MOD_H);
    g.setColour(kDim);
    g.setFont(headFont(11.f));
    g.drawText("PRESETS " + String(CharPointer_UTF8("\xc2\xb7")) + " " + String(lf::VOICE_NAME[sel]), px + 14, py + 8, 200, 16, Justification::centredLeft, false);

    if (logo != nullptr)
        logo->drawWithin(g, Rectangle<float>((float) getWidth() - 300.f, (float) DECK_Y + 16.f, 270.f, 60.f), RectanglePlacement::xRight | RectanglePlacement::yMid | RectanglePlacement::onlyReduceInSize, 1.0f);
}

void LuisonicEditor::resized()
{
    const int W = getWidth();
    // ---- barra superior, fila 1
    patchLcd.setBounds(16, 12, 300, 30);
    patchName.setBounds(16 + 100, 14, 194, 26);
    pmPrev.setBounds(322, 12, 28, 30); pmNext.setBounds(352, 12, 28, 30); pmList.setBounds(382, 12, 28, 30);
    pmSave.setBounds(414, 12, 52, 30); pmDel.setBounds(470, 12, 42, 30);
    lcdBox.setBounds(526, 12, 220, 30);
    runBtn.setBounds(756, 12, 74, 30); recBtn.setBounds(834, 12, 66, 30);
    bpmCap.setBounds(910, 14, 38, 26); bpmBox.setBounds(952, 15, 50, 24);
    trigToggle.setBounds(1020, 12, 150, 30);
    zoomBox.setBounds(W - PX - 12 - 54, 15, 54, 24);
    // fila 2
    swingCap.setBounds(10, 48, 56, 24); swingSl.setBounds(70, 48, 130, 24);
    masterCap.setBounds(212, 48, 58, 24); masterSl.setBounds(274, 48, 130, 24);
    meter.setBounds(424, 49, 230, 22);
    statusLbl.setBounds(672, 48, 580, 24);

    // ---- patterns
    for (int i = 0; i < lf::SEQ_PATS; ++i)
        patBtn[i].setBounds(112 + (i / 4) * 170 + (i % 4) * 38, 94, 34, 24);
    copyBtn.setBounds(800, 94, 60, 24); pasteBtn.setBounds(864, 94, 64, 24);

    // ---- pestanas
    for (int v = 0; v < 6; ++v) tabs[v]->setBounds(MODS_X + v * 208, 128, 200, 36);

    // ---- modulos y presets
    modsArea.setBounds(MODS_X, MODS_Y, MODS_W, MODS_H);
    memPanel.setBounds(14, MODS_Y - 2, PW - 12, MODS_H + 8);
    {
        const int px = MODS_X + 692, py = MODS_Y + ROW3_Y;
        presetLcd.setBounds(px + 14, py + 30, 250, 30);
        presetName.setBounds(px + 14 + 84, py + 32, 160, 26);
        prPrev.setBounds(px + 274, py + 30, 28, 30); prNext.setBounds(px + 304, py + 30, 28, 30); prList.setBounds(px + 334, py + 30, 28, 30);
        prSave.setBounds(px + 366, py + 30, 52, 30); prDel.setBounds(px + 422, py + 30, 42, 30);
        for (int i = 0; i < 10; ++i)
            prQuick[i].setBounds(px + 14 + (i % 5) * 58, py + 72 + (i / 5) * 36, 52, 30);
    }

    // ---- pads, controles, pasos
    for (int i = 0; i < 6; ++i) pads[i].setBounds(18 + i * 80, DECK_Y + 12, 74, 76);
    clrPart.setBounds(510, DECK_Y + 22, 108, 26); clrAll.setBounds(624, DECK_Y + 22, 108, 26);
    wigPart.setBounds(510, DECK_Y + 54, 108, 26); wigAll.setBounds(624, DECK_Y + 54, 108, 26);
    const float pitch = (float) (PW - 20) / 16.f;
    for (int s = 0; s < 16; ++s)
        steps[s].setBounds(PX + 10 + (int) (pitch * (float) s), DECK_Y + 96, (int) pitch - 6, 74);
}
