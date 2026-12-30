#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// KAIBEATS - hardware realista. Luz unica arriba-izquierda.
namespace kai
{
using namespace juce;

inline Rectangle<float> disc (Point<float> c, float r) { return { c.x - r, c.y - r, r * 2, r * 2 }; }

inline void metal (Graphics& g, Rectangle<float> a, uint32 hi, uint32 lo)
{
    g.setGradientFill (ColourGradient (Colour (hi), a.getTopLeft(), Colour (lo), a.getBottomRight(), false));
    g.fillEllipse (a);
}

inline void softShadow (Graphics& g, Point<float> c, float r)
{
    Point<float> s (c.x + r * .18f, c.y + r * .28f);
    ColourGradient sh (Colours::black.withAlpha (.75f), s, Colours::transparentBlack, s.translated (r * 1.45f, 0), true);
    sh.addColour (.6, Colours::black.withAlpha (.55f));
    g.setGradientFill (sh);
    g.fillEllipse (disc (s, r * 1.45f));
}

inline void drawScrew (Graphics& g, Point<float> c, float r, float angle)
{
    metal (g, disc (c, r * 1.35f), 0xff0b0b0b, 0xff6a6a68);        // avellanado
    softShadow (g, c, r * .75f);
    metal (g, disc (c, r), 0xfff4f2ea, 0xff45443f);                // cabeza
    metal (g, disc (c, r * .76f), 0xff77756f, 0xffd5d2c8);         // hueco concavo
    Path slot;
    slot.addRoundedRectangle (-r * .65f, -r * .13f, r * 1.3f, r * .26f, r * .06f);
    slot.addRoundedRectangle (-r * .13f, -r * .65f, r * .26f, r * 1.3f, r * .06f);
    auto t = AffineTransform::rotation (angle).translated (c.x, c.y);
    g.setColour (Colours::white.withAlpha (.5f));
    g.fillPath (slot, t.translated (.7f, .9f));
    g.setColour (Colour (0xff1b1a17));
    g.fillPath (slot, t);
}

// Panel cepillado con bisel y 4 tornillos. Crear en resized(), dibujar en paint().
inline Image makePanel (int w, int h, Colour base)
{
    Image img (Image::ARGB, w * 2, h * 2, true);
    Graphics g (img);
    g.addTransform (AffineTransform::scale (2));
    Rectangle<float> a (0, 0, (float) w, (float) h);
    g.setGradientFill (ColourGradient (base.brighter (.25f), 0, 0, base.darker (.45f), 0, (float) h, false));
    g.fillRoundedRectangle (a, 5);
    Random rnd (w * 31 + h);
    for (int i = 0; i < h * 3; ++i)
    {
        g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (rnd.nextFloat() * .07f));
        float x = rnd.nextFloat() * w;
        g.drawHorizontalLine (rnd.nextInt (h), x, jmin ((float) w, x + 20 + rnd.nextFloat() * w * .6f));
    }
    g.setColour (Colours::white.withAlpha (.28f)); g.drawRoundedRectangle (a.reduced (1.5f), 4, 1);
    g.setColour (Colours::black.withAlpha (.8f));  g.drawRoundedRectangle (a.reduced (.5f), 5, 1.2f);
    for (auto p : { Point<float> (13, 13), Point<float> (w - 13.f, 13), Point<float> (13, h - 13.f), Point<float> (w - 13.f, h - 13.f) })
        drawScrew (g, p, 6.5f, rnd.nextFloat() * MathConstants<float>::pi);
    return img;
}

class RealLookAndFeel : public LookAndFeel_V4
{
public:
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) override
    {
        const bool ips = s.getProperties().contains ("ips");
        auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre();
        const float r = jmin (w, h) * (ips ? .30f : .37f);
        const int ticks = ips ? 2 : 10;
        for (int i = 0; i <= ticks; ++i)
        {
            const float a = a0 + (a1 - a0) * i / ticks;
            g.setColour (Colours::white.withAlpha (.75f));
            g.drawLine ({ c.getPointOnCircumference (r * 1.14f, a), c.getPointOnCircumference (r * 1.28f, a) }, 1.2f);
            if (ips)
            {
                const String labels[] { String::fromUTF8 ("7\xc2\xbd"), "15", "30" };
                g.setFont (Font (jmax (10.f, r * .46f), Font::bold));
                g.drawText (labels[i], Rectangle<float> (26, 13).withCentre (c.getPointOnCircumference (r * 1.56f, a)),
                            Justification::centred, false);
            }
        }
        softShadow (g, c, r);
        metal (g, disc (c, r), 0xffe9e9e6, 0xff2c2c2c);
        for (int i = 0; i < 56; ++i)                                  // moleteado
        {
            const float a = MathConstants<float>::twoPi * i / 56 + pos * (a1 - a0);
            g.setColour (Colours::black.withAlpha (.45f));
            g.drawLine ({ c.getPointOnCircumference (r * .83f, a), c.getPointOnCircumference (r * .98f, a) }, 1.1f);
        }
        auto col = s.findColour (Slider::rotarySliderFillColourId);
        softShadow (g, c, r * .62f);
        metal (g, disc (c, r * .75f), col.brighter (.7f).getARGB(), col.darker (1.3f).getARGB());
        metal (g, disc (c, r * .60f), col.darker (.1f).getARGB(), col.brighter (.15f).getARGB());
        const float a = a0 + pos * (a1 - a0);
        g.setColour (Colours::white);
        g.drawLine ({ c.getPointOnCircumference (r * .22f, a), c.getPointOnCircumference (r * .72f, a) }, jmax (2.f, r * .1f));
        g.setColour (Colours::white.withAlpha (.35f));
        g.fillEllipse (disc (c.translated (-r * .28f, -r * .32f), r * .11f));
    }

    // toggleState = true significa BYPASS activo (palanca abajo, LED apagado)
    void drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool) override
    {
        auto area = b.getLocalBounds().toFloat();
        const bool on = ! b.getToggleState();
        const float h = area.getHeight(), r = h * .27f;
        Point<float> c (h * .5f, h * .5f);
        softShadow (g, c, r * 1.15f);
        Path hex;
        hex.addPolygon (c, 6, r * 1.2f, .2f);
        g.setGradientFill (ColourGradient (Colour (0xffeeeeea), c.translated (-r, -r), Colour (0xff4b4b49), c.translated (r, r), false));
        g.fillPath (hex);
        metal (g, disc (c, r * .78f), 0xff333333, 0xffbdbdb8);
        metal (g, disc (c, r * .52f), 0xff050505, 0xff3a3a3a);

        Point<float> tip (c.x, c.y + (on ? -h * .34f : h * .34f));
        g.setColour (Colours::black.withAlpha (.45f));
        g.drawLine ({ c.translated (3, 4), tip.translated (5, 7) }, r * .6f);
        Path lever;
        lever.startNewSubPath (c.x - r * .22f, c.y);
        lever.lineTo (tip.x - r * .38f, tip.y);
        lever.lineTo (tip.x + r * .38f, tip.y);
        lever.lineTo (c.x + r * .22f, c.y);
        lever.closeSubPath();
        ColourGradient chrome (Colour (0xff6f6f6c), c.x - r * .4f, 0, Colour (0xff3b3b39), c.x + r * .4f, 0, false);
        chrome.addColour (.35, Colour (0xffffffff));
        g.setGradientFill (chrome);
        g.fillPath (lever);
        metal (g, disc (tip, r * .42f), 0xffffffff, 0xff55554f);

        Point<float> led (area.getRight() - h * .28f, c.y);
        const float lr = h * .14f;
        if (on)
        {
            g.setGradientFill (ColourGradient (Colour (0xaaff2a14), led, Colours::transparentBlack, led.translated (lr * 2, 0), true));
            g.fillEllipse (disc (led, lr * 2));
        }
        metal (g, disc (led, lr * 1.35f), 0xff222222, 0xffd8d8d2);
        metal (g, disc (led, lr), on ? 0xffff9a80 : 0xff6a2a24, on ? 0xffc30d00 : 0xff1d0605);
        g.setColour (Colours::white.withAlpha (on ? .9f : .3f));
        g.fillEllipse (disc (led.translated (-lr * .35f, -lr * .35f), lr * .22f));

        g.setColour (b.findColour (ToggleButton::textColourId).withMultipliedAlpha (over ? 1.f : .9f));
        g.setFont (Font (h * .3f, Font::bold));
        g.drawText (b.getButtonText(), area.withTrimmedLeft (h).withTrimmedRight (h * .55f), Justification::centred);
    }
};

// VU / GR con bombilla interior que enciende y apaga gradualmente
class VUMeter : public Component, private Timer
{
public:
    explicit VUMeter (String n = "VU") : name (n) { startTimerHz (60); }
    void setLevel (float db)   { target = jlimit (-40.f, 3.f, db); }
    void setPowered (bool on)  { powered = on; }

    void paint (Graphics& g) override
    {
        auto outer = getLocalBounds().toFloat();
        auto f = outer.reduced (10);
        g.setGradientFill (ColourGradient (Colour (0xff3a3a3a), outer.getTopLeft(), Colour (0xff050505), outer.getBottomLeft(), false));
        g.fillRoundedRectangle (outer, 6);
        g.setColour (Colour (0xffffa63a).withAlpha (.22f * lamp));    // luz que escapa
        for (float e = 1; e <= 5; ++e) g.drawRoundedRectangle (f.expanded (e), 4, 1.5f);

        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (f.toNearestInt());
        g.setColour (Colour (0xff4a3b26)); g.fillRect (f);
        Point<float> bulb (f.getCentreX(), f.getBottom());
        ColourGradient light (Colour (0xfffff6cf).withAlpha (lamp), bulb, Colour (0xffb9651c).withAlpha (lamp),
                              bulb.translated (f.getWidth() * .62f, 0), true);
        light.addColour (.55, Colour (0xffffc461).withAlpha (lamp));
        g.setGradientFill (light); g.fillRect (f);

        const float R = jmin (f.getHeight() * 1.2f, f.getWidth() * .62f);
        Point<float> p (f.getCentreX(), f.getY() + f.getHeight() * .3f + R);
        auto angle = [] (float db) { return -.75f + 1.5f * jlimit (0.f, 1.f, std::pow (10.f, (db - 3.f) / 20.f)); };
        Path arc, red;
        arc.addCentredArc (p.x, p.y, R, R, 0, angle (-20), angle (0), true);
        red.addCentredArc (p.x, p.y, R - 2, R - 2, 0, angle (0), angle (3), true);
        g.setColour (Colour (0xff1c140a)); g.strokePath (arc, PathStrokeType (1.4f));
        g.setColour (Colour (0xffb3160c)); g.strokePath (red, PathStrokeType (5));
        g.setFont (Font (jmax (9.f, f.getHeight() * .12f), Font::bold));
        for (int db : { -20, -10, -7, -5, -3, 0, 1, 3 })
        {
            const float a = angle ((float) db);
            g.setColour (Colour (db > 0 ? 0xffb3160c : 0xff1c140a));
            g.drawLine ({ p.getPointOnCircumference (R, a), p.getPointOnCircumference (R + 5, a) }, 1.3f);
            g.drawText (String (db), Rectangle<float> (24, 12).withCentre (p.getPointOnCircumference (R + 12, a)), Justification::centred, false);
        }
        g.setColour (Colour (0xff1c140a));
        g.drawText (name, f.withTrimmedTop (f.getHeight() * .55f), Justification::centredTop);
        const auto tip = p.getPointOnCircumference (R + 3, angle (shown));
        g.setColour (Colours::black.withAlpha (.25f)); g.drawLine ({ p.translated (4, 3), tip.translated (4, 3) }, 2);
        g.setColour (Colour (0xff120d08));             g.drawLine ({ p, tip }, 1.6f);
        g.fillEllipse (disc ({ p.x, f.getBottom() + 6 }, 20));

        g.setGradientFill (ColourGradient (Colours::white.withAlpha (.22f), f.getTopLeft(),
                                           Colours::transparentWhite, f.getCentre(), false));
        g.fillRect (f);                                                // reflejo del cristal
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (.55f), 0, f.getY(),
                                           Colours::transparentBlack, 0, f.getY() + 12, false));
        g.fillRect (f);
    }
private:
    void timerCallback() override
    {
        shown += (target - shown) * .18f;
        lamp  += ((powered ? 1.f : 0.f) - lamp) * .1f;
        repaint();
    }
    String name;
    float target = -40, shown = -40, lamp = 0;
    bool powered = true;
};

// Carretes: velocidad real proporcional a ips, con inercia de motor
class TapeReels : public Component, private Timer
{
public:
    TapeReels() { startTimerHz (60); }
    void setSpeed (float newIps)  { ips = newIps; }
    void setRunning (bool r)      { running = r; }

    void paint (Graphics& g) override
    {
        auto a = getLocalBounds().toFloat();
        const float r = jmin (a.getWidth() * .235f, a.getHeight() * .44f);
        const Point<float> l (a.getWidth() * .26f, a.getCentreY()), rr (a.getWidth() * .74f, a.getCentreY());
        g.setColour (Colour (0xff2a160c));
        g.drawLine ({ l.translated (0, r * .97f), rr.translated (0, r * .97f) }, 3);
        for (auto c : { l, rr })
        {
            softShadow (g, c, r);
            metal (g, disc (c, r), 0xfff0f0ec, 0xff5a5a58);
            metal (g, disc (c, r * .93f), 0xff9c9c98, 0xffd0d0ca);
            for (int i = 0; i < 3; ++i)
            {
                const float s = phase + i * MathConstants<float>::twoPi / 3;
                Path win;
                win.addPieSegment (disc (c, r * .82f), s, s + 1.45f, .4f);
                g.setGradientFill (ColourGradient (Colour (0xff6a3d24), c.translated (-r, -r), Colour (0xff24120a), c.translated (r, r), false));
                g.fillPath (win);
                g.setColour (Colours::black.withAlpha (.6f)); g.strokePath (win, PathStrokeType (1.5f));
            }
            metal (g, disc (c, r * .29f), 0xffffffff, 0xff5c5c58);
            for (int i = 0; i < 3; ++i)
                metal (g, disc (c.getPointOnCircumference (r * .17f, phase + .7f + i * 2.094f), r * .045f), 0xff111111, 0xff555555);
            metal (g, disc (c, r * .07f), 0xff777777, 0xff111111);
            Path sheen;                                               // reflejo fijo
            sheen.addPieSegment (disc (c, r * .97f), -1.15f, -.45f, .35f);
            g.setColour (Colours::white.withAlpha (.14f)); g.fillPath (sheen);
        }
    }
private:
    void timerCallback() override
    {
        const double now = Time::getMillisecondCounterHiRes() * .001;
        const float dt = (float) jlimit (0.0, .05, now - last);
        last = now;
        const float goal = running ? MathConstants<float>::twoPi * ips / 22.f : 0.f;
        speed += (goal - speed) * jmin (1.f, dt * 2.5f);
        phase = std::fmod (phase + speed * dt, MathConstants<float>::twoPi);
        if (std::abs (speed) > .001f) repaint();
    }
    float ips = 15, speed = 0, phase = 0;
    double last = 0;
    bool running = true;
};

// Selector 7.5 / 15 / 30
inline void setupSpeedKnob (Slider& s)
{
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    s.setRange (0, 2, 1);
    s.setRotaryParameters (MathConstants<float>::pi * 1.7f, MathConstants<float>::pi * 2.3f, true);
    s.getProperties().set ("ips", true);
}
inline float ipsFor (int index) { return index == 0 ? 7.5f : index == 1 ? 15.f : 30.f; }

// Punto de partida para el DSP (ajustar de oido)
struct Voicing { float bumpHz, bumpDb, lowPassHz, wowScale; };
inline Voicing voicing (int index)
{
    if (index == 0) return { 35.f, 3.0f, 12000.f, 1.6f };
    if (index == 1) return { 55.f, 2.0f, 18000.f, 1.0f };
    return { 90.f, 1.2f, 22000.f, .6f };
}
}
