#include "PluginEditor.h"

static const juce::Colour crownColours[] = {
    juce::Colour (0xffffc83d), juce::Colour (0xffe6b422), juce::Colour (0xfff7d774),
    juce::Colour (0xffd4af37), juce::Colour (0xffc9ced6), juce::Colour (0xffffb000)
};
static constexpr int numCrownColours = 6;
static const juce::Colour gold (0xffffc83d);

VipBassAudioProcessorEditor::VipBassAudioProcessorEditor (VipBassAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setSize (W, H);

    auto setup = [this] (juce::Slider& s, const juce::String& suffix)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                               juce::MathConstants<float>::pi * 2.8f, true);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
        s.setTextValueSuffix (suffix);
        s.setLookAndFeel (&lnf);
        s.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (s);
    };
    setup (vipSlider, " %");
    setup (bassSlider, " %");
    setup (outSlider, " dB");

    vipAtt  = std::make_unique<Attach> (proc.apvts, "vip",  vipSlider);
    bassAtt = std::make_unique<Attach> (proc.apvts, "bass", bassSlider);
    outAtt  = std::make_unique<Attach> (proc.apvts, "out",  outSlider);

    startTimerHz (30);
}

VipBassAudioProcessorEditor::~VipBassAudioProcessorEditor()
{
    stopTimer();
    vipSlider.setLookAndFeel (nullptr);
    bassSlider.setLookAndFeel (nullptr);
    outSlider.setLookAndFeel (nullptr);
}

void VipBassAudioProcessorEditor::resized()
{
    vipSlider.setBounds (205, 335, 150, 120);
    bassSlider.setBounds (50, 340, 110, 115);
    outSlider.setBounds (400, 340, 110, 115);
}

void VipBassAudioProcessorEditor::spawnCrown()
{
    FallingCrown c;
    c.x = (rng.nextFloat() < 0.5f) ? guyX + (rng.nextFloat() - 0.5f) * 100.0f
                                   : 20.0f + rng.nextFloat() * (W - 40.0f);
    c.y = -25.0f;
    c.vx = (rng.nextFloat() - 0.5f) * 20.0f;
    c.vy = 40.0f + rng.nextFloat() * 80.0f;
    c.rot = (rng.nextFloat() - 0.5f) * 1.2f;
    c.rotV = (rng.nextFloat() - 0.5f) * 4.0f;
    c.size = 12.0f + rng.nextFloat() * 6.0f;
    c.life = 1.0f;
    c.bounced = false;
    c.colour = crownColours[rng.nextInt (numCrownColours)];
    crowns.push_back (c);
}

void VipBassAudioProcessorEditor::timerCallback()
{
    const float dt = 1.0f / 30.0f;
    const float amount = getAmount();

    // the more VIP, the more crowns
    const float perSecond = 45.0f * std::pow (amount, 1.4f);
    spawnAccum += perSecond * dt;
    while (spawnAccum >= 1.0f)
    {
        if (crowns.size() < 160) spawnCrown();
        spawnAccum -= 1.0f;
    }

    const int stackCount = (int) (amount * 9.0f);
    const float stackTop = headTop + 6.0f - (float) stackCount * 6.0f;

    for (auto& c : crowns)
    {
        const bool onGround = c.y >= groundY - 4.0f;
        if (! onGround)
        {
            c.vy += 600.0f * dt;
            c.x += c.vx * dt;
            c.y += c.vy * dt;
            c.rot += c.rotV * dt;

            if (! c.bounced && std::abs (c.x - guyX) < 34.0f && c.y > stackTop)
            {
                c.bounced = true;
                c.vy = -c.vy * 0.25f;
                c.vx = (rng.nextBool() ? 1.0f : -1.0f) * (40.0f + rng.nextFloat() * 90.0f);
                c.rotV = (rng.nextFloat() - 0.5f) * 8.0f;
            }
            if (c.y >= groundY - 4.0f)
            {
                c.y = groundY - 4.0f;
                c.vy = 0.0f;
                c.vx *= 0.3f;
                c.rotV = 0.0f;
            }
        }
        else
        {
            c.life -= dt * 0.5f;
        }
    }

    crowns.erase (std::remove_if (crowns.begin(), crowns.end(),
                                  [] (const FallingCrown& c) { return c.life <= 0.0f; }),
                  crowns.end());

    repaint (0, 0, W, 320);
}

// x = centre, y = bottom edge of the crown
void VipBassAudioProcessorEditor::drawCrown (juce::Graphics& g, float x, float y, float rot,
                                             float size, juce::Colour c, float alpha) const
{
    g.saveState();
    g.addTransform (juce::AffineTransform::rotation (rot, x, y));

    juce::Path p;
    p.startNewSubPath (x - size, y);
    p.lineTo (x - size, y - size * 0.95f);
    p.lineTo (x - size * 0.5f, y - size * 0.45f);
    p.lineTo (x, y - size * 1.15f);
    p.lineTo (x + size * 0.5f, y - size * 0.45f);
    p.lineTo (x + size, y - size * 0.95f);
    p.lineTo (x + size, y);
    p.closeSubPath();

    g.setColour (c.withAlpha (alpha));
    g.fillPath (p);

    // band
    g.setColour (c.darker (0.35f).withAlpha (alpha));
    g.fillRect (x - size, y - size * 0.28f, size * 2.0f, size * 0.28f);

    // jewels on the tips
    g.setColour (juce::Colours::white.withAlpha (alpha));
    const float jr = juce::jmax (2.0f, size * 0.14f);
    g.fillEllipse (x - size - jr * 0.2f, y - size * 0.95f - jr, jr * 2.0f, jr * 2.0f);
    g.fillEllipse (x - jr, y - size * 1.15f - jr, jr * 2.0f, jr * 2.0f);
    g.fillEllipse (x + size - jr * 1.8f, y - size * 0.95f - jr, jr * 2.0f, jr * 2.0f);

    g.restoreState();
}

void VipBassAudioProcessorEditor::drawGuy (juce::Graphics& g, float amount) const
{
    const float tms = (float) juce::Time::getMillisecondCounterHiRes();
    const float wob = amount > 0.6f ? std::sin (tms * 0.03f) * (amount - 0.6f) * 6.0f : 0.0f;

    g.saveState();
    g.addTransform (juce::AffineTransform::translation (wob, 0.0f));

    // legs + shoes
    g.setColour (juce::Colour (0xff2b3a67));
    g.fillRoundedRectangle (262.0f, 262.0f, 14.0f, 38.0f, 4.0f);
    g.fillRoundedRectangle (284.0f, 262.0f, 14.0f, 38.0f, 4.0f);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (257.0f, 292.0f, 22.0f, 9.0f, 4.0f);
    g.fillRoundedRectangle (281.0f, 292.0f, 22.0f, 9.0f, 4.0f);

    // hoodie + arms
    g.setColour (juce::Colour (0xff111118));
    g.fillRoundedRectangle (250.0f, 205.0f, 60.0f, 62.0f, 14.0f);
    g.fillRoundedRectangle (238.0f, 212.0f, 13.0f, 46.0f, 6.0f);
    g.fillRoundedRectangle (309.0f, 212.0f, 13.0f, 46.0f, 6.0f);

    // gold chain + pendant
    juce::Path chain;
    chain.addCentredArc (guyX, 208.0f, 15.0f, 18.0f, 0.0f,
                         juce::MathConstants<float>::pi * 0.62f,
                         juce::MathConstants<float>::pi * 1.38f, true);
    g.setColour (gold);
    g.strokePath (chain, juce::PathStrokeType (2.0f));
    g.fillEllipse (guyX - 5.0f, 222.0f, 10.0f, 10.0f);

    // head
    g.setColour (juce::Colour (0xffc68642));
    g.fillEllipse (guyX - 24.0f, headTop, 48.0f, 48.0f);

    // eyes
    const float eyeR = 3.0f + amount * 2.5f;
    g.setColour (juce::Colours::white);
    g.fillEllipse (guyX - 11.0f - eyeR, 176.0f - eyeR, eyeR * 2.0f, eyeR * 2.0f);
    g.fillEllipse (guyX + 11.0f - eyeR, 176.0f - eyeR, eyeR * 2.0f, eyeR * 2.0f);
    g.setColour (juce::Colours::black);
    g.fillEllipse (guyX - 11.0f - 1.8f, 174.5f, 3.6f, 3.6f);
    g.fillEllipse (guyX + 11.0f - 1.8f, 174.5f, 3.6f, 3.6f);

    // mouth with GRILLZ (opens wider the more crowns fall)
    const float mouthH = 8.0f + amount * 8.0f;
    const float mouthY = 188.0f;
    g.setColour (juce::Colour (0xff2a0a0a));
    g.fillRoundedRectangle (guyX - 12.0f, mouthY, 24.0f, mouthH, 4.0f);

    // upper gold teeth
    g.setColour (gold);
    g.fillRect (guyX - 11.0f, mouthY, 22.0f, 5.0f);
    // lower gold teeth
    g.fillRect (guyX - 9.0f, mouthY + mouthH - 4.0f, 18.0f, 4.0f);
    // tooth gaps
    g.setColour (juce::Colour (0xffb8860b));
    for (int i = 1; i < 5; ++i)
        g.drawLine (guyX - 11.0f + (float) i * 4.4f, mouthY, guyX - 11.0f + (float) i * 4.4f, mouthY + 5.0f, 1.0f);
    for (int i = 1; i < 4; ++i)
        g.drawLine (guyX - 9.0f + (float) i * 4.5f, mouthY + mouthH - 4.0f,
                    guyX - 9.0f + (float) i * 4.5f, mouthY + mouthH, 1.0f);

    // twinkle on the grillz
    const float tw = 0.5f + 0.5f * std::sin (tms * 0.008f);
    const float sx = guyX + 9.0f, sy = mouthY - 1.0f, sl = 2.0f + tw * 4.0f;
    g.setColour (juce::Colours::white.withAlpha (0.4f + 0.6f * tw));
    g.drawLine (sx - sl, sy, sx + sl, sy, 1.5f);
    g.drawLine (sx, sy - sl, sx, sy + sl, 1.5f);

    // crowns stacked on his head
    const int stackCount = (int) (amount * 9.0f);
    for (int i = 0; i < stackCount; ++i)
        drawCrown (g, guyX + ((i % 2) ? 3.0f : -3.0f), headTop + 8.0f - (float) i * 6.0f,
                   ((i % 3) - 1) * 0.08f, 17.0f, crownColours[i % numCrownColours], 1.0f);

    g.restoreState();
}

void VipBassAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff14141f));

    // sky
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff07070f), 0.0f, 0.0f,
                                             juce::Colour (0xff3a1c5e), 0.0f, groundY, false));
    g.fillRect (0.0f, 0.0f, (float) W, groundY);

    // ground
    g.setColour (juce::Colour (0xff1b1b26));
    g.fillRect (0.0f, groundY, (float) W, 20.0f);

    const float amount = getAmount();
    drawGuy (g, amount);

    for (const auto& c : crowns)
        drawCrown (g, c.x, c.y, c.rot, c.size, c.colour, juce::jlimit (0.0f, 1.0f, c.life));

    // title
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("VIP BASS", 16, 10, 300, 32, juce::Justification::centredLeft);
    g.setColour (gold);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("turn it up. it's raining crowns.", 16, 38, 300, 18, juce::Justification::centredLeft);

    // knob labels
    g.setColour (juce::Colours::lightgrey);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText ("BASS", 50, 322, 110, 18, juce::Justification::centred);
    g.drawText ("OUT",  400, 322, 110, 18, juce::Justification::centred);
    g.setColour (gold);
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    g.drawText ("VIP", 205, 318, 150, 20, juce::Justification::centred);
}
