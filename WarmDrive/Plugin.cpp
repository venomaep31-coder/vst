#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;
using APVTS = AudioProcessorValueTreeState;

static const Colour navy (0xff0e2036), cyan (0xff27d8ee), blue (0xff1e7bf0), paper (0xffeef1f5);

class TubeProcessor : public AudioProcessor
{
public:
    TubeProcessor()
        : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::stereo(), true)
                                           .withOutput ("Out", AudioChannelSet::stereo(), true)),
          params (*this, nullptr, "PARAMS", layout()) {}

    static APVTS::ParameterLayout layout()
    {
        auto f = [] (const char* id, float lo, float hi, float def)
        { return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, id, lo, hi, def); };
        auto b = [] (const char* id, bool def)
        { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, id, def); };
        return { f ("beauty", 0, 10, 6), f ("beast", 0, 10, 2.5f), f ("post", 0, 9, 4.5f),
                 f ("mix", 0, 1, 0.9f), f ("pre", 0, 10, 3), f ("premix", 0, 1, 0.5f),
                 f ("sens", -12, 12, 0), f ("bass", 0, 100, 50), f ("output", -10, 10, 0),
                 b ("transformer", true), b ("typeb", false) };
    }

    float get (const char* id) const { return params.getRawParameterValue (id)->load(); }

    void prepareToPlay (double sr, int) override
    {
        rate = (float) sr;
        for (auto& s : st) s = {};
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        auto o = l.getMainOutputChannelSet();
        return o == l.getMainInputChannelSet()
            && (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo());
    }

    void processBlock (AudioBuffer<float>& buf, MidiBuffer&) override
    {
        ScopedNoDenormals nd;
        const float b = get ("beauty") / 10, k = get ("beast") / 10, mix = get ("mix");
        const float preGain = Decibels::decibelsToGain (get ("pre") * 1.8f), preMix = get ("premix");
        const float sens = Decibels::decibelsToGain (get ("sens"));
        const float out = Decibels::decibelsToGain (get ("output"));
        const float relief = get ("bass") / 100;
        const bool iron = get ("transformer") > 0.5f;
        const float bias = get ("typeb") > 0.5f ? 0.8f : 0.3f;
        auto coeff = [this] (float hz) { return 1.0f - std::exp (-MathConstants<float>::twoPi * hz / rate); };
        const float lowA = coeff (150), toneA = coeff (jmin (1500.0f * std::pow (1.32f, get ("post")), rate * 0.45f));
        const int chans = jmin (2, buf.getNumChannels());
        float sum = 0;

        for (int n = 0; n < buf.getNumSamples(); ++n)
        {
            for (int c = 0; c < chans; ++c)
            {
                auto& s = st[c];
                auto* d = buf.getWritePointer (c);
                const float dry = d[n];
                float x = dry * (1 + preMix * (preGain - 1)) * sens;
                s.low += lowA * (x - s.low);
                const float clean = s.low * relief;
                x -= clean;
                const float d1 = 1 + 3 * b;
                float y = (std::tanh (d1 * x + bias * b) - std::tanh (bias * b)) / d1 * (1 + b);
                y += k * (0.7f * std::tanh (y * (1 + 15 * k)) - y);
                y += clean;
                if (iron) y = std::tanh (1.2f * y) / 1.2f;
                s.dcOut = y - s.dcIn + 0.999f * s.dcOut;
                s.dcIn = y;
                s.tone += toneA * (s.dcOut - s.tone);
                d[n] = (dry + mix * (s.tone - dry)) * out;
                sum += d[n] * d[n];
            }
            if (chans > 0 && (n & 3) == 0)
            {
                const int w = writePos.load();
                scope[w].store (buf.getSample (0, n));
                writePos.store ((w + 1) % 256);
            }
        }
        const int count = jmax (1, chans * buf.getNumSamples());
        level.store (Decibels::gainToDecibels (std::sqrt (sum / (float) count), -60.0f));
    }

    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return "Warm Drive"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}
    void getStateInformation (MemoryBlock& m) override
    {
        if (auto x = params.copyState().createXml()) copyXmlToBinary (*x, m);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto x = getXmlFromBinary (data, size)) params.replaceState (ValueTree::fromXml (*x));
    }

    APVTS params;
    std::atomic<float> level { -60.0f }, scope[256] {};
    std::atomic<int> writePos { 0 };

private:
    struct State { float low = 0, tone = 0, dcIn = 0, dcOut = 0; } st[2];
    float rate = 44100;
};

static void arc (Graphics& g, Point<float> c, float r, float from, float to, Colour col, float w)
{
    Path p;
    p.addCentredArc (c.x, c.y, r, r, 0, from, to, true);
    g.setColour (col);
    g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
}

struct Look : LookAndFeel_V4
{
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, Slider&) override
    {
        auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre();
        const float r = jmin (w, h) * 0.5f - 4, a = a0 + pos * (a1 - a0);
        arc (g, c, r, a0, a1, Colour (0xff5d7590), 5);
        arc (g, c, r, a0, a, cyan, 5);
        auto knob = Rectangle<float> (r * 1.6f, r * 1.6f).withCentre (c);
        g.setColour (Colours::black.withAlpha (0.18f));
        g.fillEllipse (knob.translated (0, r * 0.1f));
        g.setGradientFill (ColourGradient (Colours::white, c.x, knob.getY(),
                                           Colour (0xffd3d9e1), c.x, knob.getBottom(), false));
        g.fillEllipse (knob);
        g.setColour (blue);
        g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.3f, a),
                                 c.getPointOnCircumference (r * 0.72f, a)), jmax (3.0f, r * 0.07f));
    }

    void drawToggleButton (Graphics& g, ToggleButton& t, bool, bool) override
    {
        auto r = t.getLocalBounds().toFloat().reduced (3);
        const bool on = t.getToggleState();
        if (t.getName() == "power")
        {
            g.setColour (navy);
            g.fillEllipse (r);
            g.setColour (on ? cyan : Colours::grey);
            g.drawEllipse (r.reduced (8), 5);
        }
        else
        {
            g.setColour (navy);
            g.fillRoundedRectangle (r, r.getWidth() / 2);
            g.setColour (cyan);
            g.fillEllipse (r.getX() + 2, on ? r.getBottom() - r.getWidth() + 2 : r.getY() + 2,
                           r.getWidth() - 4, r.getWidth() - 4);
        }
    }
};

class Canvas : public Component, private Timer
{
public:
    Canvas (TubeProcessor& proc) : p (proc)
    {
        setLookAndFeel (&look);
        const char* ids[] = { "beauty", "beast", "post", "mix", "pre", "premix", "sens", "bass", "output" };
        for (int i = 0; i < 9; ++i)
        {
            auto& s = knobs[i];
            s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
            s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
            s.setPopupDisplayEnabled (true, false, this);
            addAndMakeVisible (s);
            links[i] = std::make_unique<APVTS::SliderAttachment> (p.params, ids[i], s);
        }
        auto knob = [this] (int i, int cx, int cy, int d) { knobs[i].setBounds (cx - d / 2, cy - d / 2, d, d); };
        knob (0, 572, 290, 200); knob (1, 1148, 290, 200);
        knob (2, 798, 385, 80);  knob (3, 924, 385, 80);
        knob (4, 493, 527, 80);  knob (5, 493, 653, 80);
        knob (6, 125, 528, 92);  knob (7, 282, 528, 92);
        knob (8, 1221, 528, 92);

        power.setName ("power");
        power.setBounds (173, 628, 58, 58);
        tube.setBounds (1204, 630, 34, 54);
        addAndMakeVisible (power);
        addAndMakeVisible (tube);
        powerLink = std::make_unique<APVTS::ButtonAttachment> (p.params, "transformer", power);
        tubeLink = std::make_unique<APVTS::ButtonAttachment> (p.params, "typeb", tube);
        setSize (1344, 756);
        startTimerHz (30);
    }
    ~Canvas() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (paper);
        g.setColour (navy);
        g.fillRect (0, 0, 1344, 68);
        g.setColour (Colour (0xffc5ccd6));
        g.drawVerticalLine (396, 68, 756);
        g.drawHorizontalLine (444, 0, 396);

        auto text = [&g] (const String& s, int cx, int cy, float size, Colour col = navy)
        {
            g.setColour (col);
            g.setFont (Font (size, Font::bold));
            g.drawText (s, cx - 200, cy - 20, 400, 40, Justification::centred);
        };
        text ("TUBE METREAL", 140, 34, 26, Colours::white);
        text ("NEON SATURATION - INIT", 672, 34, 17, cyan);
        text ("TUBE", 862, 128, 40); text ("METREAL", 862, 162, 40);
        text ("HYBRID SATURATION PLUGIN", 862, 202, 14);
        text ("METREAL AUDIO", 862, 252, 18);
        text ("TONE", 861, 312, 18);

        const char* names[] = { "BEAUTY", "BEAST", "POST", "MIX", "PRE", "SENSITIVITY",
                                "BASS RELIEF", "OUTPUT", "TRANSFORMER", "TUBE TYPE", "TUBE HARMONICS" };
        const int pos[][2] = { {572,418}, {1148,418}, {798,447}, {924,451}, {494,580}, {125,595},
                               {282,595}, {1221,595}, {202,707}, {1221,707}, {855,707} };
        for (int i = 0; i < 11; ++i)
            text (names[i], pos[i][0], pos[i][1], i < 2 ? 22.0f : 16.0f);

        text ("Dry", 453, 698, 13); text ("Wet", 535, 698, 13);
        text ("Off", 153, 658, 14); text ("On", 250, 658, 14);
        text ("Type A", 1268, 643, 14); text ("Type B", 1268, 672, 14);

        for (int cx : { 572, 1148 })
            for (int i = 0; i <= 10; ++i)
            {
                auto t = Point<float> ((float) cx, 290).getPointOnCircumference (
                    128, MathConstants<float>::pi * (1.25f + 0.15f * (float) i));
                text (String (i), roundToInt (t.x), roundToInt (t.y), 17);
            }

        // gösterge
        g.setColour (navy);
        g.fillRoundedRectangle (46, 113, 313, 298, 18);
        const Point<float> hub (202, 330);
        for (int i = 1; i <= 10; ++i)
        {
            const float a = -0.9f + 0.2f * (float) (i - 1);
            auto t = hub.getPointOnCircumference (152, a);
            text (String (i * 10), roundToInt (t.x), roundToInt (t.y), 15, i >= 7 ? Colours::hotpink : cyan);
        }
        arc (g, hub, 130, -0.9f, 0.3f, cyan, 3);
        arc (g, hub, 130, 0.3f, 0.9f, Colours::hotpink, 3);
        text ("SATURATION", 202, 253, 16, Colours::lightgrey);
        g.setColour (cyan);
        g.drawLine (Line<float> (hub, hub.getPointOnCircumference (148, -0.9f + 1.8f * needle)), 3);
        g.setColour (Colour (0xff1b2f48));
        g.fillEllipse (162, 300, 80, 80);
        text (String (p.level.load(), 1) + " dB", 298, 297, 16, cyan);

        // dalga ekranı
        Rectangle<float> screen (586, 491, 537, 195);
        g.setColour (navy);
        g.fillRoundedRectangle (screen, 14);
        g.setColour (Colours::white.withAlpha (0.08f));
        for (int x = 620; x < 1110; x += 40) g.drawVerticalLine (x, 500, 678);
        const int w = p.writePos.load();
        auto wave = [&] (int shift, float gain, Colour col)
        {
            Path path;
            for (int i = 0; i < 192; ++i)
            {
                const float v = jlimit (-1.0f, 1.0f, p.scope[(w + i + shift) % 256].load() * gain);
                const float x = screen.getX() + 10 + (float) i * (screen.getWidth() - 20) / 191;
                const float y = screen.getCentreY() - v * 85;
                if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
            }
            g.setColour (col);
            g.strokePath (path, PathStrokeType (2.5f));
        };
        wave (40, 0.6f, blue.withAlpha (0.4f));
        wave (20, 0.8f, blue);
        wave (0, 1.0f, cyan);
    }

private:
    void timerCallback() override
    {
        const float target = jlimit (0.0f, 1.0f, (p.level.load() + 40) / 40);
        needle += 0.3f * (target - needle);
        repaint (46, 113, 313, 298);
        repaint (586, 491, 537, 195);
    }

    TubeProcessor& p;
    Look look;
    Slider knobs[9];
    ToggleButton power, tube;
    std::unique_ptr<APVTS::SliderAttachment> links[9];
    std::unique_ptr<APVTS::ButtonAttachment> powerLink, tubeLink;
    float needle = 0;
};

struct Editor : AudioProcessorEditor
{
    Editor (TubeProcessor& p) : AudioProcessorEditor (p), canvas (p)
    {
        addAndMakeVisible (canvas);
        canvas.setTransform (AffineTransform::scale (0.75f));
        setSize (1008, 567);
    }
    Canvas canvas;
};

AudioProcessorEditor* TubeProcessor::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TubeProcessor(); }
