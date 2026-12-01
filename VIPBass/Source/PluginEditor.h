#pragma once
#include "PluginProcessor.h"

// Simple round knob
class CapLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                           float pos, float startA, float endA, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float ang = startA + pos * (endA - startA);

        g.setColour (juce::Colour (0xff23232f));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

        juce::Path track;
        track.addCentredArc (c.x, c.y, r - 4.0f, r - 4.0f, 0.0f, startA, endA, true);
        g.setColour (juce::Colour (0xff3b3b4d));
        g.strokePath (track, juce::PathStrokeType (4.0f));

        juce::Path val;
        val.addCentredArc (c.x, c.y, r - 4.0f, r - 4.0f, 0.0f, startA, ang, true);
        g.setColour (juce::Colour (0xffff3d6e));
        g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

        juce::Path p;
        p.addRoundedRectangle (-1.5f, -r + 9.0f, 3.0f, r * 0.38f, 1.5f);
        g.setColour (juce::Colours::white);
        g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }
};

class VipBassAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit VipBassAudioProcessorEditor (VipBassAudioProcessor&);
    ~VipBassAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct FallingCrown
    {
        float x, y, vx, vy, rot, rotV, size, life;
        bool bounced;
        juce::Colour colour;
    };

    void timerCallback() override;
    void spawnCrown();
    void drawCrown (juce::Graphics&, float x, float y, float rot, float size,
                  juce::Colour c, float alpha) const;
    void drawGuy (juce::Graphics&, float amount) const;
    float getAmount() const { return (float) (vipSlider.getValue() / 100.0); }

    VipBassAudioProcessor& proc;
    CapLookAndFeel lnf;
    juce::Slider vipSlider, bassSlider, outSlider;

    using Attach = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Attach> vipAtt, bassAtt, outAtt;

    std::vector<FallingCrown> crowns;
    juce::Random rng;
    float spawnAccum = 0.0f;

    static constexpr int W = 560;
    static constexpr int H = 460;
    static constexpr float groundY = 300.0f;
    static constexpr float guyX = 280.0f;
    static constexpr float headTop = 158.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VipBassAudioProcessorEditor)
};
