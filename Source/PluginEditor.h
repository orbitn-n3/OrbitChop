#pragma once
#include "PluginProcessor.h"
#include "Links.h"

namespace ui
{
    const juce::Colour back { 0xff17181b }, panel { 0xff212328 }, line { 0xff3a3d45 }, text { 0xffe9e9ea }, dim { 0xff9a9da6 },
                       red { 0xffe5383b }, amber { 0xffffa62b }, wave { 0xff8fb8de };
    inline juce::String utf (const char* s) { return juce::String::fromUTF8 (s); }
    inline juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
}

struct PadLook : juce::LookAndFeel_V4
{
    PadLook();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

// Waveform: click a chop to hear it, drag its marker to move it, double-click to cut, right-click to delete, wheel to zoom
class WaveView : public juce::Component
{
public:
    explicit WaveView (OrbitChopProcessor& p) : proc (p) {}
    void update();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float) override;
    orbitchop::Engine::Snapshot view;
private:
    float  xOf (double sample) const { return (float) ((sample - from) / juce::jmax (1.0, span) * getWidth()); }
    int    sampleAt (float x) const  { return (int) (from + (double) x / juce::jmax (1, getWidth()) * span); }
    int    markerAt (float x, bool& end) const;
    int    sliceAt (int sample) const;
    void   zoom (float x, double factor);
    OrbitChopProcessor& proc;
    orbitchop::Audio* last = nullptr;
    double from = 0, span = 1;
    bool   whole = true, dragEnd = false;
    int    dragging = -1, held = -1;
};

class PadGrid : public juce::Component
{
public:
    explicit PadGrid (OrbitChopProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    const orbitchop::Engine::Snapshot* view = nullptr;
    int bank = 0;
    void tick();
private:
    std::array<float, orbitchop::kMaxSlices> glow {};
    juce::Rectangle<int> cell (int pad) const;
    OrbitChopProcessor& proc;
    int held = -1;
};

struct DragOut : juce::TextButton
{
    std::function<void()> onDragOut;
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() > 6 && ! dragged) { dragged = true; if (onDragOut) onDragOut(); }
    }
    void mouseUp (const juce::MouseEvent& e) override { if (! dragged) TextButton::mouseUp (e); else setState (buttonNormal); dragged = false; }
    bool dragged = false;
};

// Pitch  [-]  +3 semitones  [+]  [All | This pad]
class PitchRow : public juce::Component
{
public:
    explicit PitchRow (OrbitChopProcessor&);
    void retext();
    void update (const orbitchop::Engine::Snapshot&);
    void resized() override;
private:
    OrbitChopProcessor& proc;
    int selected = -1;
    juce::Label name, value;
    juce::TextButton down { "-" }, up { "+" }, all, onePad;
};

// Under the waveform, always visible:  sample tempo -> what is done with it -> result
class TempoBar : public juce::Component
{
public:
    explicit TempoBar (OrbitChopProcessor&);
    void retext();
    void update (const orbitchop::Engine::Snapshot&);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    OrbitChopProcessor& proc;
    juce::Label name, bpm, source, result;
    juce::TextButton half { "/2" }, twice { "x2" }, modes[3];
    juce::Slider flex;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> aFlex;
};

// The first screen: only what is used all the time
class SimplePage : public juce::Component
{
public:
    explicit SimplePage (OrbitChopProcessor&);
    void retext();
    void update (const orbitchop::Engine::Snapshot&);
    void resized() override;
private:
    using S = juce::AudioProcessorValueTreeState;
    OrbitChopProcessor& proc;
    PitchRow pitch;
    juce::ToggleButton match, repeat, oneShot, velocity;
    juce::ComboBox songKey, division, tone;
    juce::Slider gain;
    juce::Label lTone, lGain;
    juce::OwnedArray<S::ButtonAttachment> buttons;
    juce::OwnedArray<S::ComboBoxAttachment> combos;
    std::unique_ptr<S::SliderAttachment> aGain;
};

// Everything about pitch, key, tempo and length
class PitchPage : public juce::Component
{
public:
    explicit PitchPage (OrbitChopProcessor&);
    void retext();
    void update (const orbitchop::Engine::Snapshot&);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    using S = juce::AudioProcessorValueTreeState;
    OrbitChopProcessor& proc;
    orbitchop::Engine::Snapshot view;
    PitchRow pitch;
    juce::TextButton listen;
    juce::Slider fine;
    juce::ToggleButton match, keep;
    juce::ComboBox sampleKey, songKey;
    juce::Label lFine, lSample, lSong, now;
    std::unique_ptr<S::ButtonAttachment> aMatch, aKeep;
    std::unique_ptr<S::ComboBoxAttachment> aSample, aSong;
};

// Settings of the pad played last, and how the pads play
class PadPage : public juce::Component
{
public:
    explicit PadPage (OrbitChopProcessor&);
    void retext();
    void update (const orbitchop::Engine::Snapshot&);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    using S = juce::AudioProcessorValueTreeState;
    OrbitChopProcessor& proc;
    int selected = -1;
    juce::Slider level, pan, filter, in, out, swing, tap, gain;
    juce::Label title, lLevel, lPan, lFilter, lIn, lOut, lSwing, lTap, lGain, lTone;
    juce::ToggleButton reverse, oneShot, mono, velocity, snap, repeat, keys;
    juce::ComboBox division, tone;
    juce::OwnedArray<S::ButtonAttachment> buttons;
    juce::OwnedArray<S::SliderAttachment> sliders;
    juce::OwnedArray<S::ComboBoxAttachment> combos;
    int divider = 0;
};

class OrbitChopEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit OrbitChopEditor (OrbitChopProcessor&);
    ~OrbitChopEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    bool keyPressed (const juce::KeyPress&) override;
    void showPage (int);        // 0 simple, 1 pitch and tempo, 2 pads and playing
private:
    void timerCallback() override;
    void retext();
    OrbitChopProcessor& proc;
    PadLook look;
    WaveView wave;
    PadGrid  pads;
    TempoBar tempoBar;
    SimplePage simplePage;
    PitchPage pitchPage;
    PadPage   padPage;
    juce::TextButton record, play, chop, open, undo, clear, autoCut, equal, banks[4], tabs[2], more, coffee;
    DragOut  drag;
    juce::ToggleButton padStarts;
    juce::ComboBox language;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aChop, aStarts;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tips { this, 600 };
    juce::Rectangle<int> status;
    juce::String statusText;
    int shownLanguage = -1, page = 0;
};
