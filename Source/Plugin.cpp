#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "KaiRealUI.h"
using namespace juce;
using APVTS = AudioProcessorValueTreeState;

static APVTS::ParameterLayout makeLayout()
{
    APVTS::ParameterLayout l;
    auto f = [&l] (const char* id, float lo, float hi, float def) {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, id, lo, hi, def)); };
    f ("input", -24, 24, 0); f ("output", -24, 24, 0);
    f ("gain", -20, 70, 0);  f ("trim", -18, 18, 0);  f ("mix", 0, 100, 100);
    f ("high", -12, 12, 0);  f ("mid", -12, 12, 0);   f ("low", -12, 12, 0);
    f ("peak", 0, 100, 30);  f ("makeup", 0, 30, 0);
    f ("wow", 0, 100, 15);   f ("sat", 0, 100, 30);
    for (auto id : { "preByp", "optoByp", "tapeByp" })
        l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, id, false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "speed", 1 }, "speed",
           StringArray { "7.5 ips", "15 ips", "30 ips" }, 1));
    return l;
}

class IronTape : public AudioProcessor
{
public:
    IronTape() : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::stereo())
                                                  .withOutput ("Out", AudioChannelSet::stereo())),
                 apvts (*this, nullptr, "state", makeLayout()) {}

    APVTS apvts;
    std::atomic<float> grDb { 0 }, vu { -40 }, inDb { -60 }, outDb { -60 };
    float val (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    void prepareToPlay (double rate, int block) override
    {
        sr = rate;
        base = (float) (sr * .005);                       // retardo fijo de la cinta
        delay.setMaximumDelayInSamples ((int) (sr * .02));
        delay.prepare ({ rate, (uint32) block, 2 });
        setLatencySamples (roundToInt (base));
        base = (float) roundToInt (base);
        for (auto& ch : filters) for (auto& x : ch) x.reset();
        env = slow = 0; wowPh = flutPh = 0;
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& b) const override
    {
        auto o = b.getMainOutputChannelSet();
        return o == b.getMainInputChannelSet() && (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo());
    }

    void processBlock (AudioBuffer<float>& buf, MidiBuffer&) override
    {
        ScopedNoDenormals noDenormals;
        const int nc = jmin (2, buf.getNumChannels()), n = buf.getNumSamples();
        if (n == 0 || nc == 0) return;
        auto g = [] (float db) { return Decibels::decibelsToGain (db); };
        const bool pre = val ("preByp") < .5f, opto = val ("optoByp") < .5f, tape = val ("tapeByp") < .5f;
        const int spd = roundToInt (val ("speed"));
        const auto v = kai::voicing (spd);
        for (int c = 0; c < nc; ++c)
        {
            auto* x = filters[c];
            x[0].setCoefficients (IIRCoefficients::makeHighShelf (sr, jmin (10000.0, sr * .4), .707, g (val ("high"))));
            x[1].setCoefficients (IIRCoefficients::makePeakFilter (sr, 1600.0, .8, g (val ("mid"))));
            x[2].setCoefficients (IIRCoefficients::makeLowShelf (sr, 110.0, .707, g (val ("low"))));
            x[3].setCoefficients (IIRCoefficients::makePeakFilter (sr, v.bumpHz, 1.0, g (v.bumpDb)));
            x[4].setCoefficients (IIRCoefficients::makeLowPass (sr, jmin ((double) v.lowPassHz, sr * .45)));
        }
        const float inG = g (val ("input")), outG = g (val ("output")), drive = g (val ("gain")),
                    trim = g (val ("trim")), mix = val ("mix") * .01f, thr = 6.f - val ("peak") * .48f,
                    makeup = g (val ("makeup")), sat = val ("sat") * .01f, wow = val ("wow") * .01f * v.wowScale;
        const float att = std::exp (-1.f / (float) (sr * .01)), fast = std::exp (-1.f / (float) (sr * .06)),
                    rel = std::exp (-1.f / (float) (sr * 1.0));
        float maxGr = 0, inPk = 0, outPk = 0, sum = 0;

        for (int i = 0; i < n; ++i)
        {
            float s[2] {};
            for (int c = 0; c < nc; ++c)
            {
                s[c] = buf.getSample (c, i) * inG;
                inPk = jmax (inPk, std::abs (s[c]));
                if (pre)
                {
                    float y = std::tanh (s[c] * drive) / std::sqrt (drive);
                    for (int k = 0; k < 3; ++k) y = filters[c][k].processSingleSampleRaw (y);
                    s[c] += (y * trim - s[c]) * mix;
                }
            }
            const float det = jmax (std::abs (s[0]), std::abs (s[1]));
            env = det + (env - det) * (det > env ? att : fast);
            slow = det > slow ? det + (slow - det) * att : det + (slow - det) * rel;
            float gr = 0;
            if (opto)
            {
                const float level = Decibels::gainToDecibels (.6f * env + .4f * slow);
                gr = jmax (0.f, level - thr) * .66f;
                const float a = g (-gr) * makeup;
                s[0] *= a; s[1] *= a;
            }
            maxGr = jmax (maxGr, gr);

            wowPh  = std::fmod (wowPh  + (float) (MathConstants<double>::twoPi * .8 / sr), MathConstants<float>::twoPi);
            flutPh = std::fmod (flutPh + (float) (MathConstants<double>::twoPi * 8.0 / sr), MathConstants<float>::twoPi);
            const float mod = tape ? wow * (float) sr * (.0015f * std::sin (wowPh) + .00005f * std::sin (flutPh)) : 0.f;

            for (int c = 0; c < nc; ++c)
            {
                float y = s[c];
                if (tape)
                {
                    y = std::tanh (y * (1.f + 3.f * sat)) / (1.f + 2.f * sat);
                    y = filters[c][4].processSingleSampleRaw (filters[c][3].processSingleSampleRaw (y));
                }
                delay.pushSample (c, y);
                y = delay.popSample (c, base + mod) * outG;
                buf.setSample (c, i, y);
                outPk = jmax (outPk, std::abs (y));
                sum += y * y;
            }
        }
        grDb = maxGr;
        vu = Decibels::gainToDecibels (std::sqrt (sum / (float) (n * nc))) + 18.f;   // 0 VU = -18 dBFS
        inDb = Decibels::gainToDecibels (inPk);
        outDb = Decibels::gainToDecibels (outPk);
    }
    using AudioProcessor::processBlock;

    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return "Iron Tape 2"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}
    void getStateInformation (MemoryBlock& d) override
    {
        if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, d);
    }
    void setStateInformation (const void* d, int size) override
    {
        if (auto xml = getXmlFromBinary (d, size)) apvts.replaceState (ValueTree::fromXml (*xml));
    }
private:
    IIRFilter filters[2][5];
    dsp::DelayLine<float, dsp::DelayLineInterpolationTypes::Linear> delay;
    double sr = 44100;
    float base = 220, env = 0, slow = 0, wowPh = 0, flutPh = 0;
};

class Editor : public AudioProcessorEditor, private Timer
{
public:
    explicit Editor (IronTape& proc) : AudioProcessorEditor (proc), p (proc)
    {
        setLookAndFeel (&lnf);
        header = kai::makePanel (976, 66, Colour (0xff34312e));
        prePanel = kai::makePanel (302, 362, Colour (0xff2d496b));
        optoPanel = kai::makePanel (322, 362, Colour (0xffc4c2ba));
        tapePanel = kai::makePanel (301, 362, Colour (0xff34363a));
        bottom = kai::makePanel (976, 182, Colour (0xff302a26));

        const Colour red (0xffa3201c), blue (0xff24599a), grey (0xff8b8d8e), black (0xff202020);
        knob ("gain", "GAIN", 114, 208, 130, red);
        knob ("trim", "TRIM", 225, 213, 74, grey);
        knob ("mix", "MIX", 297, 213, 74, grey);
        knob ("high", "HIGH", 97, 345, 76, red);
        knob ("mid", "MID", 194, 345, 76, blue);
        knob ("low", "LOW", 290, 345, 76, grey);
        knob ("peak", "PEAK REDUCTION", 422, 345, 96, black, true);
        knob ("makeup", "GAIN", 576, 345, 96, black, true);
        kai::setupSpeedKnob (knob ("speed", "TAPE SPEED", 726, 345, 96, grey));
        knob ("wow", "WOW & FLUTTER", 828, 345, 76, grey);
        knob ("sat", "TAPE SAT", 920, 345, 76, grey);
        knob ("input", "INPUT", 97, 520, 100, grey);
        knob ("output", "OUTPUT", 745, 520, 100, grey);

        bypass ("preByp", 214, Colours::white);
        bypass ("optoByp", 537, Colour (0xff151515));
        bypass ("tapeByp", 861, Colours::white);

        addAndMakeVisible (gr); gr.setBounds (382, 160, 236, 118);
        addAndMakeVisible (vu); vu.setBounds (385, 450, 258, 128);
        addAndMakeVisible (reels); reels.setBounds (683, 150, 267, 140);

        addAndMakeVisible (presets);
        presets.addItemList ({ "Init", "Voz calida", "Bus de bateria", "808 gordo", "Master suave" }, 1);
        presets.setTextWhenNothingSelected ("Elegir");
        presets.setBounds (460, 22, 175, 30);
        presets.onChange = [this] { load (presets.getSelectedItemIndex()); };
        int bx = 642;
        for (auto* b : { &prev, &next })
        {
            addAndMakeVisible (b); b->setBounds (bx, 22, 28, 30); bx += 32;
        }
        prev.onClick = [this] { presets.setSelectedItemIndex (jmax (0, presets.getSelectedItemIndex() - 1)); };
        next.onClick = [this] { presets.setSelectedItemIndex (jmin (4, presets.getSelectedItemIndex() + 1)); };
        setSize (1000, 632);
        startTimerHz (30);
    }
    ~Editor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (Colour (0xff121110));
        g.drawImage (header, { 12, 4, 976, 66 });
        g.drawImage (prePanel, { 35, 73, 302, 362 });
        g.drawImage (optoPanel, { 340, 73, 322, 362 });
        g.drawImage (tapePanel, { 666, 73, 301, 362 });
        g.drawImage (bottom, { 12, 440, 976, 182 });
        auto text = [&g] (String t, int x, int y, int w, float size, Colour c)
        {
            g.setColour (c); g.setFont (Font (size, Font::bold));
            g.drawText (t, x, y, w, (int) size + 6, Justification::centred);
        };
        text ("KAIBEATS", 35, 24, 170, 24, Colours::white);
        text ("IRON TAPE", 200, 12, 210, 28, Colours::white);
        text ("PREAMP - COMPRESSOR - TAPE", 200, 44, 210, 11, Colours::lightgrey);
        text ("73 PREAMP", 48, 94, 150, 20, Colours::white);
        text ("OPTO 2A", 355, 94, 140, 20, Colour (0xffa3120c));
        text ("TAPE 800", 680, 94, 140, 20, Colours::white);
        text ("IRON TAPE", 179, 515, 200, 28, Colour (0xffd9a860));
        text ("KAIBEATS - ANALOG CHANNEL", 180, 600, 640, 12, Colours::grey);
        for (int i = 0; i < labels.size(); ++i)
        {
            auto b = sliders[i]->getBounds();
            text (labels[i], b.getCentreX() - 60, b.getBottom(), 120, 12,
                  dark[i] ? Colour (0xff151515) : Colours::white);
        }
        leds (g, 169, p.inDb.load());
        leds (g, 813, p.outDb.load());
    }
private:
    Slider& knob (const char* id, const char* label, int cx, int cy, int size, Colour col, bool darkText = false)
    {
        auto* s = sliders.add (new Slider (Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox));
        s->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        s->setColour (Slider::rotarySliderFillColourId, col);
        s->setPopupDisplayEnabled (true, false, this);
        s->setBounds (cx - size / 2, cy - size / 2, size, size);
        addAndMakeVisible (s);
        atts.add (new APVTS::SliderAttachment (p.apvts, id, *s));
        labels.add (label); dark.add (darkText);
        return *s;
    }
    void bypass (const char* id, int x, Colour text)
    {
        auto* b = toggles.add (new ToggleButton ("BYPASS"));
        b->setColour (ToggleButton::textColourId, text);
        b->setBounds (x, 88, 112, 44);
        addAndMakeVisible (b);
        toggleAtts.add (new APVTS::ButtonAttachment (p.apvts, id, *b));
    }
    void load (int i)
    {
        if (i < 0) return;
        const char* ids[] { "gain", "low", "high", "peak", "makeup", "sat", "speed" };
        const float t[5][7] { { 0, 0, 0, 30, 0, 30, 1 }, { 8, -1, 3, 45, 4, 25, 1 }, { 6, 2, 2, 50, 4, 45, 2 },
                              { 14, 4, -1, 35, 3, 65, 0 }, { 0, 1, 1, 25, 1, 20, 2 } };
        for (int k = 0; k < 7; ++k)
            if (auto* q = p.apvts.getParameter (ids[k]))
                q->setValueNotifyingHost (q->convertTo0to1 (t[i][k]));
    }
    void leds (Graphics& g, int x, float db)
    {
        for (int i = 0; i < 16; ++i)
        {
            const bool on = db > -48.f + i * 3.f;
            const Colour c = i > 13 ? Colours::red : i > 11 ? Colours::yellow : Colours::limegreen;
            g.setColour (on ? c : c.darker (3.f));
            for (int side : { 0, 11 })
                g.fillRoundedRectangle ((float) (x + side), 562.f - i * 6.f, 8.f, 4.f, 1.f);
        }
    }
    void timerCallback() override
    {
        const bool optoOn = p.val ("optoByp") < .5f;
        reels.setSpeed (kai::ipsFor (roundToInt (p.val ("speed"))));
        reels.setRunning (p.val ("tapeByp") < .5f);
        gr.setLevel (-p.grDb.load()); gr.setPowered (optoOn);
        vu.setLevel (p.vu.load());
        repaint (165, 465, 30, 105); repaint (810, 465, 30, 105);
    }

    IronTape& p;
    kai::RealLookAndFeel lnf;
    Image header, prePanel, optoPanel, tapePanel, bottom;
    OwnedArray<Slider> sliders;
    OwnedArray<ToggleButton> toggles;
    OwnedArray<APVTS::SliderAttachment> atts;
    OwnedArray<APVTS::ButtonAttachment> toggleAtts;
    StringArray labels;
    Array<bool> dark;
    kai::VUMeter gr { "GR" }, vu { "VU" };
    kai::TapeReels reels;
    ComboBox presets;
    TextButton prev { "<" }, next { ">" };
};

AudioProcessorEditor* IronTape::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new IronTape(); }
