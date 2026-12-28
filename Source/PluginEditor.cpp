#include "PluginEditor.h"
using namespace orbitchop;
using ui::utf;

PadLook::PadLook()
{
    using namespace juce;
    setColour (TextButton::buttonColourId, ui::panel);        setColour (TextButton::textColourOffId, ui::text);
    setColour (TextButton::textColourOnId, Colours::white);   setColour (TextButton::buttonOnColourId, ui::red);
    setColour (ToggleButton::textColourId, ui::text);         setColour (Label::textColourId, ui::dim);
    setColour (Slider::trackColourId, ui::amber);             setColour (Slider::backgroundColourId, ui::line);
    setColour (Slider::thumbColourId, ui::text);              setColour (Slider::textBoxTextColourId, ui::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (ComboBox::backgroundColourId, ui::panel);      setColour (ComboBox::outlineColourId, ui::line);
    setColour (ComboBox::textColourId, ui::text);             setColour (ComboBox::arrowColourId, ui::dim);
    setColour (PopupMenu::backgroundColourId, ui::panel);     setColour (PopupMenu::textColourId, ui::text);
    setColour (PopupMenu::highlightedBackgroundColourId, ui::amber); setColour (PopupMenu::highlightedTextColourId, ui::back);
}
void PadLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto c = findColour (b.getToggleState() ? juce::TextButton::buttonOnColourId : juce::TextButton::buttonColourId);
    if (b.getToggleState() && b.isColourSpecified (juce::TextButton::buttonOnColourId)) c = b.findColour (juce::TextButton::buttonOnColourId);
    g.setColour (down ? c.brighter (0.25f) : over ? c.brighter (0.1f) : c);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (ui::line); g.drawRoundedRectangle (r, 5.0f, 1.0f);
}
void PadLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft (30).withSizeKeepingCentre (28, 16);
    g.setColour (b.getToggleState() ? ui::amber : ui::line); g.fillRoundedRectangle (box, 8);
    g.setColour (ui::back); g.fillEllipse (box.withWidth (16).reduced (2.5f).translated (b.getToggleState() ? 12.0f : 0.0f, 0));
    g.setColour (ui::text); g.setFont (ui::font (13)); g.drawText (b.getButtonText(), r.withTrimmedLeft (8), juce::Justification::centredLeft);
}

juce::Font PadLook::getTextButtonFont (juce::TextButton&, int) { return ui::font (13.0f, true); }

//==============================================================================
void WaveView::update()
{
    view = proc.engine.snapshot();
    if (view.audio.get() != last) { last = view.audio.get(); whole = true; dragging = held = -1; }
    if (whole)
    {
        from = 0;
        span = view.recording ? juce::jmax (view.length * 1.1, 8.0 * view.audio->rate) : juce::jmax (1, view.length);
    }
    else if ((view.playing || view.recording) && (view.position < from || view.position > from + span * 0.95))
        from = juce::jmax (0.0, view.position - span * 0.05);
    repaint();
}

void WaveView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (ui::panel); g.fillRoundedRectangle (b, 6);
    if (view.audio == nullptr || view.length == 0)
    {
        g.setColour (ui::dim); g.setFont (ui::font (15));
        g.drawFittedText (view.armed ? tr ("Play Logic to start recording.\nHit a pad wherever you want a cut.")
                                     : tr ("Drop an audio file here,\nor choose a track under Side Chain (top right) and press Record."), getLocalBounds().reduced (20), juce::Justification::centred, 3);
        return;
    }
    const float top = 20.0f, h = b.getHeight() - top - 6, mid = top + h / 2;

    for (int i = 0; i < view.count; ++i)
    {
        const float x0 = xOf (view.slices[(size_t) i].start), x1 = xOf (view.endOf (i));
        if (x1 < 0 || x0 > b.getWidth()) continue;
        const bool sel = i == view.selected, on = view.sounding[(size_t) i];
        g.setColour (on ? ui::red.withAlpha (0.45f) : sel ? ui::amber.withAlpha (0.22f) : juce::Colours::white.withAlpha (i % 2 ? 0.035f : 0.0f));
        g.fillRect (juce::Rectangle<float> (x0, top, x1 - x0, h + 4));
    }
    const bool warped = proc.isWarped();
    g.setColour (warped ? ui::wave : juce::Colour (0xffc9cacd));        // light blue means stretched, as on the MPC
    const auto& pk = view.audio->peaks;
    const double perPixel = span / juce::jmax (1, getWidth());
    for (int x = 0; x < getWidth(); ++x)
    {
        const int s0 = sampleAt ((float) x), s1 = juce::jmin (view.length, (int) (s0 + perPixel) + 1);
        if (s0 >= view.length) break;
        float p = 0;
        if (perPixel >= kPeakHop) for (int k = (s0 + kPeakHop - 1) / kPeakHop; k <= juce::jmin ((int) pk.size() - 1, (s1 - 1) / kPeakHop); ++k) p = juce::jmax (p, pk[(size_t) k]);
        else for (int k = s0; k < s1; ++k) p = juce::jmax (p, std::abs (view.audio->ch[0][(size_t) k]), std::abs (view.audio->ch[1][(size_t) k]));
        const float y = juce::jmax (0.5f, juce::jmin (1.0f, p) * h / 2);
        g.fillRect ((float) x, mid - y, 1.0f, y * 2);
    }
    g.setFont (ui::font (11, true));
    for (int i = 0; i < view.count; ++i)
    {
        const auto& s = view.slices[(size_t) i];
        const float x = xOf (s.start);
        if (x < -30 || x > b.getWidth()) continue;
        const auto c = i == view.selected ? ui::amber : ui::text;
        g.setColour (c); g.fillRect (x, 0.0f, 1.5f, b.getHeight());
        auto tag = juce::Rectangle<float> (x, 0, 24, 16); g.fillRect (tag);
        g.setColour (ui::back); g.drawText (juce::String (i + 1), tag, juce::Justification::centred);
        if (s.end > 0) { g.setColour (c.withAlpha (0.8f)); const float e = xOf (view.endOf (i)); g.fillRect (e - 1.0f, top, 1.5f, h); g.fillRect (e - 7, b.getHeight() - 8, 7.0f, 7.0f); }
    }
    if (warped)
    {
        const auto t = "WARP  " + juce::String (100.0 * proc.lengthRatio(), std::abs (proc.lengthRatio() - 1.0) < 0.0005 ? 0 : 1) + " %";
        auto tag = juce::Rectangle<float> (b.getRight() - 104, b.getBottom() - 24, 98, 18);
        g.setColour (ui::wave); g.fillRoundedRectangle (tag, 4); g.setColour (ui::back); g.setFont (ui::font (12, true)); g.drawText (t, tag, juce::Justification::centred);
    }
    if (view.playing || view.recording) { g.setColour (view.recording ? ui::red : juce::Colours::white); g.fillRect (xOf (view.position) - 1, 0.0f, 2.0f, b.getHeight()); }
}

int WaveView::markerAt (float x, bool& end) const
{
    int best = -1; float d = 6; end = false;
    for (int i = 0; i < view.count; ++i)
    {
        const float a = std::abs (xOf (view.slices[(size_t) i].start) - x);
        if (a < d) { d = a; best = i; end = false; }
        if (view.slices[(size_t) i].end > 0) { const float e = std::abs (xOf (view.endOf (i)) - 3 - x); if (e < d) { d = e; best = i; end = true; } }
    }
    return best;
}
int WaveView::sliceAt (int s) const { for (int i = view.count; --i >= 0;) if (s >= view.slices[(size_t) i].start) return s < view.endOf (i) ? i : -1; return -1; }

void WaveView::mouseDown (const juce::MouseEvent& e)
{
    if (view.length == 0 || view.recording) return;
    bool end; const int m = markerAt (e.position.x, end);
    if (e.mods.isPopupMenu())
    {
        const int i = m >= 0 ? m : sliceAt (sampleAt (e.position.x));
        if (i < 0) return;
        juce::PopupMenu menu; menu.addItem (1, tr ("Chop") + " " + juce::String (i + 1) + ": " + tr ("Delete"));
        menu.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<WaveView> (this), i] (int r) { if (r == 1 && safe != nullptr) safe->proc.engine.removeSlice (i); });
        return;
    }
    if (m >= 0) { dragging = m; dragEnd = end; proc.engine.select (m); return; }
    const int s = sampleAt (e.position.x);
    held = sliceAt (s);
    if (held >= 0 && ! view.playing) proc.engine.trigger (held, true, proc.settings());
    else proc.engine.seek (s);
}
void WaveView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    if (dragEnd) proc.engine.moveEnd (dragging, sampleAt (e.position.x)); else proc.engine.moveStart (dragging, sampleAt (e.position.x));
}
void WaveView::mouseUp (const juce::MouseEvent&) { if (held >= 0) proc.engine.trigger (held, false, proc.settings()); held = dragging = -1; }
void WaveView::mouseMove (const juce::MouseEvent& e) { bool end; setMouseCursor (markerAt (e.position.x, end) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
void WaveView::mouseDoubleClick (const juce::MouseEvent& e) { bool end; if (view.length > 0 && ! view.recording && markerAt (e.position.x, end) < 0) proc.engine.addSlice (sampleAt (e.position.x)); }
void WaveView::zoom (float x, double factor)
{
    if (view.length == 0) return;
    const double at = from + (double) x / getWidth() * span;
    span = juce::jlimit (juce::jmin (2000.0, (double) view.length), (double) view.length, span * factor);
    from = juce::jlimit (0.0, juce::jmax (0.0, view.length - span), at - (double) x / getWidth() * span);
    whole = span >= view.length;
}
void WaveView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (std::abs (w.deltaX) > std::abs (w.deltaY)) from = juce::jlimit (0.0, juce::jmax (0.0, view.length - span), from - w.deltaX * span);
    else zoom (e.position.x, std::exp (-w.deltaY * 2.0));
}
void WaveView::mouseMagnify (const juce::MouseEvent& e, float s) { zoom (e.position.x, 1.0 / juce::jmax (0.1f, s)); }

//==============================================================================
juce::Rectangle<int> PadGrid::cell (int pad) const
{
    const int w = getWidth() / 4, h = getHeight() / 4;
    return juce::Rectangle<int> (pad % 4 * w, (3 - pad / 4) * h, w, h).reduced (3);     // pad 1 is bottom left, like the hardware
}
void PadGrid::tick()
{
    if (view == nullptr) return;
    for (size_t i = 0; i < glow.size(); ++i) glow[i] = view->sounding[i] ? 1.0f : glow[i] * 0.72f;
    repaint();
}
void PadGrid::paint (juce::Graphics& g)
{
    if (view == nullptr) return;
    static const juce::Colour colours[] { juce::Colour (0xffe5383b), juce::Colour (0xffff9f2e), juce::Colour (0xff35c46a), juce::Colour (0xff3f8cff) };     // the same as on the MPC
    const auto colour = colours[bank];
    const bool keys = proc.get ("keys") > 0.5f;
    for (int p = 0; p < 16; ++p)
    {
        const int i = bank * 16 + p; const auto r = cell (p).toFloat();
        const bool has = keys ? view->selected >= 0 : i < view->count, chosen = has && ! keys && i == view->selected;
        const float lit = has && ! keys ? glow[(size_t) i] : 0.0f;
        const auto body = juce::Colour (0xff2b2d32).interpolatedWith (colour, has ? 0.20f + 0.80f * lit : 0.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 2), 7);
        g.setGradientFill (juce::ColourGradient (body.brighter (0.10f), r.getX(), r.getY(), body.darker (0.18f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 7);
        g.setColour (chosen ? ui::text : has ? colour.withAlpha (0.55f) : ui::line); g.drawRoundedRectangle (r.reduced (0.5f), 7, chosen ? 2.0f : 1.0f);

        juce::String name (i + 1);
        if (keys) { const int o = proc.settings().keyOffsets[(size_t) p]; name = o == 0 ? juce::String ("0") : (o > 0 ? "+" : "") + juce::String (o); }
        g.setColour (has ? juce::Colours::white : ui::dim.withAlpha (0.45f)); g.setFont (ui::font (juce::jlimit (14.0f, 24.0f, r.getHeight() * 0.28f), true));
        g.drawText (name, r, juce::Justification::centred);
        if (has && ! keys && std::abs (view->slices[(size_t) i].tune) > 0.004f)
        {
            const auto t = (float) proc.padPitch (view->slices[(size_t) i]);        // the pad's real pitch, not its offset
            g.setColour (juce::Colours::white.withAlpha (0.8f)); g.setFont (ui::font (11)); g.drawText ((t > 0 ? "+" : "") + juce::String (t, std::abs (t - std::round (t)) < 0.005f ? 0 : 2), r.reduced (6, 4), juce::Justification::bottomRight);
        }
    }
}
void PadGrid::mouseDown (const juce::MouseEvent& e)
{
    for (int p = 0; p < 16; ++p) if (cell (p).contains (e.getPosition())) { held = bank * 16 + p; proc.engine.trigger (held, true, proc.settings()); }
}
void PadGrid::mouseUp (const juce::MouseEvent&) { if (held >= 0) proc.engine.trigger (held, false, proc.settings()); held = -1; }

//==============================================================================
static void label (juce::Component& parent, juce::Label& l, float h = 13.0f) { l.setFont (ui::font (h)); l.setMinimumHorizontalScale (0.7f); parent.addAndMakeVisible (l); }
static void plain (juce::Component& parent, juce::Slider& s, int box = 64)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal); s.setTextBoxStyle (juce::Slider::TextBoxRight, false, box, 20);
    s.setWantsKeyboardFocus (false); parent.addAndMakeVisible (s);
}
static void showAs (juce::Slider& s, std::function<juce::String (double)> f, double reset)
{
    s.textFromValueFunction = std::move (f); s.setTextValueSuffix ({});
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setDoubleClickReturnValue (true, reset); s.updateText();
}
static juce::String signedText (double v, int places = 0) { const auto t = places == 0 ? juce::String (juce::roundToInt (v)) : juce::String (std::abs (v) < 0.005 ? 0.0 : v, places); return v > 0.004 ? "+" + t : t; }
static void rename (juce::ComboBox& c, int id, const juce::String& text)      // also refreshes the text shown when that item is chosen
{
    const bool chosen = c.getSelectedId() == id;        // must be asked first: it compares the shown text with the item
    c.changeItemText (id, text);
    if (chosen) { c.setSelectedId (0, juce::dontSendNotification); c.setSelectedId (id, juce::dontSendNotification); }
}
static juce::String percent (double v) { return juce::String (juce::roundToInt (v)) + " %"; }
static juce::String keyName (orbitchop::analysis::Key k)
{
    static const char* n[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return k.valid() ? juce::String (n[k.tonic]) + " " + tr (k.minor ? "minor" : "major") : tr ("not found");
}
static void fillKeys (juce::ComboBox& c, const juce::String& first)
{
    const int id = juce::jmax (1, c.getSelectedId());
    c.clear (juce::dontSendNotification); c.addItem (first, 1);
    for (int i = 0; i < 24; ++i) { orbitchop::analysis::Key k; k.tonic = i / 2; k.minor = i % 2 == 1; c.addItem (keyName (k), i + 2); }
    c.setSelectedId (id, juce::dontSendNotification);
}

PitchRow::PitchRow (OrbitChopProcessor& p) : proc (p)
{
    for (auto* b : { &down, &up, &all, &onePad }) { b->setWantsKeyboardFocus (false); addAndMakeVisible (b); }
    label (*this, name); label (*this, value, 20); value.setJustificationType (juce::Justification::centred); value.setColour (juce::Label::textColourId, ui::text);
    for (auto* b : { &all, &onePad }) b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff8a5a16));
    all.setConnectedEdges (juce::Button::ConnectedOnRight); onePad.setConnectedEdges (juce::Button::ConnectedOnLeft);
    all.onClick = [this] { proc.pitchPerPad = false; }; onePad.onClick = [this] { proc.pitchPerPad = true; };
    auto nudge = [this] (float d)
    {
        if (proc.pitchPerPad)
        {
            const auto v = proc.engine.snapshot();
            if (v.selected >= 0) proc.setPadPitch (v.selected, proc.padPitch (v.slices[(size_t) v.selected]) + d);
        }
        else proc.set ("pitch", juce::jlimit (-24.0f, 24.0f, proc.get ("pitch") + d));
    };
    down.onClick = [nudge] { nudge (-1); }; up.onClick = [nudge] { nudge (1); };
}
void PitchRow::retext()
{
    name.setText (tr ("Pitch"), juce::dontSendNotification);
    all.setButtonText (tr ("All")); onePad.setButtonText (tr ("This pad")); for (auto* b : { &all, &onePad }) b->setTooltip (tr ("All: every pad. This pad: only the pad played last"));
}
void PitchRow::update (const Engine::Snapshot& v)
{
    selected = v.selected;
    const bool one = proc.pitchPerPad, has = selected >= 0;
    all.setToggleState (! one, juce::dontSendNotification); onePad.setToggleState (one, juce::dontSendNotification);
    const double t = one ? (has ? proc.padPitch (v.slices[(size_t) selected]) : 0.0) : (double) proc.get ("pitch");
    value.setText (one && ! has ? "-" : (one ? juce::String (selected + 1) + ":  " : juce::String()) + signedText (std::round (t)) + " " + tr ("st"), juce::dontSendNotification);
    down.setEnabled (! one || has); up.setEnabled (! one || has);
}
void PitchRow::resized()
{
    auto a = getLocalBounds();
    name.setBounds (a.removeFromLeft (56)); onePad.setBounds (a.removeFromRight (84)); all.setBounds (a.removeFromRight (70)); a.removeFromRight (10);
    down.setBounds (a.removeFromLeft (44)); up.setBounds (a.removeFromRight (44)); value.setBounds (a);
}

static void fillTones (juce::ComboBox& c)
{
    if (c.getNumItems() == 0) for (int i = 1; i <= 3; ++i) c.addItem ("-", i);
    rename (c, 1, tr ("Clean")); rename (c, 2, tr ("Old sampler (warm)")); rename (c, 3, tr ("Old sampler (gritty)"));
}
static void fillDivisions (juce::ComboBox& c) { int id = 1; for (const char* d : { "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T" }) c.addItem (d, id++); }

//==============================================================================
TempoBar::TempoBar (OrbitChopProcessor& p) : proc (p)
{
    label (*this, name); label (*this, source, 12); label (*this, result, 14); label (*this, bpm, 16);
    bpm.setJustificationType (juce::Justification::centred); bpm.setColour (juce::Label::textColourId, ui::text); bpm.setColour (juce::Label::outlineColourId, ui::line);
    bpm.setEditable (true); bpm.onTextChange = [this] { proc.setSampleBpm (bpm.getText().getDoubleValue()); };
    for (auto* b : { &half, &twice, &modes[0], &modes[1], &modes[2] }) { b->setWantsKeyboardFocus (false); addAndMakeVisible (b); }
    half.onClick = [this] { proc.setSampleBpm (proc.sampleBpm() / 2); }; twice.onClick = [this] { proc.setSampleBpm (proc.sampleBpm() * 2); };
    for (int i = 0; i < 3; ++i)
    {
        modes[i].setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 2 ? juce::Button::ConnectedOnRight : 0));
        modes[i].setColour (juce::TextButton::buttonOnColourId, i == 0 ? juce::Colour (0xff6a6d75) : juce::Colour (0xff3f78a8));
        modes[i].onClick = [this, i] { proc.set ("tempo", (float) i); };
    }
    plain (*this, flex, 58);
    aFlex = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.params, "flex", flex);
    flex.setColour (juce::Slider::trackColourId, ui::wave);
}
void TempoBar::retext()
{
    name.setText (tr ("Sample tempo"), juce::dontSendNotification);
    bpm.setTooltip (tr ("The sample's own tempo. Click to type it; /2 and x2 if it was counted wrong"));
    modes[0].setButtonText (tr ("Original")); modes[2].setButtonText (tr ("By hand"));
    for (auto& m : modes) m.setTooltip (tr ("Original: the sample is not changed. Logic: fitted to the project tempo. By hand: any length"));
    showAs (flex, percent, 100);
}
void TempoBar::update (const Engine::Snapshot& v)
{
    const bool has = v.length > 0 && ! v.recording && ! v.armed;
    const double own = proc.sampleBpm(), logic = proc.hostBpm, ratio = proc.lengthRatio();
    const auto mode = proc.tempoMode();
    if (! bpm.isBeingEdited()) bpm.setText (has && own > 0 ? juce::String (own, 1) : "-", juce::dontSendNotification);
    static const char* from[] { "unknown", "detected", "from Logic", "typed in" };
    source.setText (has ? "BPM  " + tr (from[proc.bpmFrom()]) : "BPM", juce::dontSendNotification);
    for (auto* x : { static_cast<juce::Component*> (&bpm), static_cast<juce::Component*> (&half), static_cast<juce::Component*> (&twice) }) x->setEnabled (has);
    half.setEnabled (has && own > 0); twice.setEnabled (has && own > 0);

    modes[1].setButtonText (logic > 0 ? "Logic " + juce::String (logic, std::abs (logic - std::round (logic)) < 0.05 ? 0 : 1) : juce::String ("Logic"));
    for (int i = 0; i < 3; ++i) modes[i].setToggleState (i == mode, juce::dontSendNotification);
    const bool hand = mode == OrbitChopProcessor::byHand;
    if (flex.isVisible() != hand) { flex.setVisible (hand); resized(); }

    juce::String s; auto colour = ui::wave;
    const auto change = juce::String (juce::roundToInt (std::abs (100.0 * ratio - 100.0))) + "% " + tr (ratio < 1 ? "shorter" : "longer");
    if (! has) {}
    else if (mode == OrbitChopProcessor::original) { s = tr ("untouched"); colour = ui::dim; }
    else if (hand) { if (own > 0) s = utf ("→ ") + juce::String (own / ratio, 1) + " BPM"; }
    else if (own <= 0) { s = tr ("Type the sample's BPM first"); colour = ui::red.brighter (0.4f); }
    else if (std::abs (ratio - 1.0) < 0.0005) s = tr ("same tempo");
    else s = juce::String (own, 1) + utf (" → ") + juce::String (own / ratio, 1) + " BPM  (" + change + ")";
    if (proc.isRendering()) s << "  ...";
    result.setText (s, juce::dontSendNotification); result.setColour (juce::Label::textColourId, colour);
}
void TempoBar::paint (juce::Graphics& g) { g.setColour (ui::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6); }
void TempoBar::resized()
{
    auto r = getLocalBounds().reduced (8, 4);
    name.setBounds (r.removeFromLeft (lang::current() == lang::japanese ? 108 : lang::current() == lang::english ? 92 : 70));
    bpm.setBounds (r.removeFromLeft (62)); r.removeFromLeft (4);
    half.setBounds (r.removeFromLeft (32)); r.removeFromLeft (3); twice.setBounds (r.removeFromLeft (32));
    source.setBounds (r.removeFromLeft (124)); r.removeFromLeft (6);
    modes[0].setBounds (r.removeFromLeft (70)); modes[1].setBounds (r.removeFromLeft (90)); modes[2].setBounds (r.removeFromLeft (68)); r.removeFromLeft (8);
    if (flex.isVisible()) { result.setBounds (r.removeFromRight (104)); flex.setBounds (r); } else result.setBounds (r);
}

SimplePage::SimplePage (OrbitChopProcessor& p) : proc (p), pitch (p)
{
    addAndMakeVisible (pitch);
    for (auto* t : { &match, &repeat, &oneShot, &velocity }) { t->setWantsKeyboardFocus (false); addAndMakeVisible (t); }
    fillKeys (songKey, "-"); fillDivisions (division); fillTones (tone);
    for (auto* c : { &songKey, &division, &tone }) addAndMakeVisible (c);
    label (*this, lTone); label (*this, lGain); plain (*this, gain, 62);
    buttons.add (new S::ButtonAttachment (p.params, "keyMatch", match));   buttons.add (new S::ButtonAttachment (p.params, "repeat", repeat));
    buttons.add (new S::ButtonAttachment (p.params, "oneShot", oneShot));  buttons.add (new S::ButtonAttachment (p.params, "velocityOn", velocity));
    combos.add (new S::ComboBoxAttachment (p.params, "songKey", songKey)); combos.add (new S::ComboBoxAttachment (p.params, "division", division)); combos.add (new S::ComboBoxAttachment (p.params, "vintage", tone));
    aGain = std::make_unique<S::SliderAttachment> (p.params, "gain", gain);
}
void SimplePage::retext()
{
    pitch.retext();
    match.setButtonText (tr ("Match key")); match.setTooltip (tr ("Moves the sample to the song's key the short way and corrects its tuning"));
    repeat.setButtonText (tr ("Note repeat")); repeat.setTooltip (tr ("Hold a pad to repeat it in time"));
    oneShot.setButtonText (tr ("One shot")); oneShot.setTooltip (tr ("On: plays to the end. Off: plays while held"));
    velocity.setButtonText (tr ("Velocity")); velocity.setTooltip (tr ("On: the harder you hit, the louder. Off: always the same"));
    lTone.setText (tr ("Tone"), juce::dontSendNotification); lGain.setText (tr ("Volume"), juce::dontSendNotification);
    fillKeys (songKey, tr ("Choose")); fillTones (tone);
    showAs (gain, [] (double v) { return signedText (v, 1) + " dB"; }, 0);
}
void SimplePage::update (const Engine::Snapshot& v) { pitch.update (v); }
void SimplePage::resized()
{
    auto r = getLocalBounds();
    const int h = juce::jlimit (28, 40, (r.getHeight() - 40) / 5), gap = juce::jmax (8, (r.getHeight() - h * 5) / 5), half = r.getWidth() / 2;
    auto row = [&] { auto x = r.removeFromTop (h); r.removeFromTop (gap); return x; };
    pitch.setBounds (row());
    auto a = row(); match.setBounds (a.removeFromLeft (half - 20)); songKey.setBounds (a.reduced (0, 2));
    a = row(); repeat.setBounds (a.removeFromLeft (half - 20)); division.setBounds (a.removeFromLeft (90).reduced (0, 2));
    a = row(); oneShot.setBounds (a.removeFromLeft (half - 20)); velocity.setBounds (a);
    a = row(); lTone.setBounds (a.removeFromLeft (46)); tone.setBounds (a.removeFromLeft (half - 76).reduced (0, 2)); a.removeFromLeft (10); lGain.setBounds (a.removeFromLeft (76)); gain.setBounds (a);
}

PitchPage::PitchPage (OrbitChopProcessor& p) : proc (p), pitch (p)
{
    addAndMakeVisible (pitch);
    listen.setWantsKeyboardFocus (false); addAndMakeVisible (listen);
    for (auto* l : { &lFine, &lSample, &lSong, &now }) label (*this, *l);
    for (auto* t : { &match, &keep }) { t->setWantsKeyboardFocus (false); addAndMakeVisible (t); }
    addAndMakeVisible (sampleKey); addAndMakeVisible (songKey);
    now.setColour (juce::Label::textColourId, ui::amber);
    plain (*this, fine, 72); fine.setRange (-50, 50, 1);

    fine.onValueChange = [this]
    {
        const float c = (float) fine.getValue();
        if (proc.pitchPerPad) { if (view.selected >= 0) proc.setPadPitch (view.selected, std::round (proc.padPitch (view.slices[(size_t) view.selected])) + c * 0.01); }
        else proc.set ("fine", c);
    };
    listen.onClick = [this] { proc.listenForKey(); };
    fillKeys (sampleKey, "-"); fillKeys (songKey, "-");
    aMatch  = std::make_unique<S::ButtonAttachment> (p.params, "keyMatch", match);
    aKeep   = std::make_unique<S::ButtonAttachment> (p.params, "keepLength", keep);
    aSample = std::make_unique<S::ComboBoxAttachment> (p.params, "sampleKey", sampleKey);
    aSong   = std::make_unique<S::ComboBoxAttachment> (p.params, "songKey", songKey);
    songKey.onChange = [this] { if (songKey.getSelectedId() > 1 && songKey.isMouseOver (true)) proc.set ("keyMatch", 1); };
}
void PitchPage::retext()
{
    pitch.retext();
    lFine.setText (tr ("Fine"), juce::dontSendNotification);
    match.setButtonText (tr ("Match key")); match.setTooltip (tr ("Moves the sample to the song's key the short way and corrects its tuning"));
    lSample.setText (tr ("Sample"), juce::dontSendNotification); lSong.setText (tr ("Song"), juce::dontSendNotification);
    listen.setTooltip (tr ("Finds the song's key from the Side Chain track"));
    keep.setButtonText (tr ("Keep length"));
    fillKeys (sampleKey, tr ("Auto")); fillKeys (songKey, tr ("Choose"));
    showAs (fine, [] (double v) { return signedText (v) + " " + tr ("cents"); }, 0);
}
void PitchPage::update (const orbitchop::Engine::Snapshot& v)
{
    view = v;
    pitch.update (v);
    const bool one = proc.pitchPerPad, any = v.selected >= 0;
    const double tune = one && any ? proc.padPitch (v.slices[(size_t) v.selected]) : 0.0;
    if (! fine.isMouseButtonDown (true)) fine.setValue (one ? std::round ((tune - std::round (tune)) * 100.0) : (double) proc.get ("fine"), juce::dontSendNotification);
    fine.setEnabled (! one || any);
    const bool has = v.length > 0;
    const auto automatic = tr ("Auto") + (has ? ": " + keyName (proc.detectedKey) : juce::String());
    if (sampleKey.getItemText (0) != automatic) rename (sampleKey, 1, automatic);
    listen.setButtonText (tr (proc.isListening() ? "Listening..." : "Listen")); listen.setToggleState (proc.isListening(), juce::dontSendNotification);
    const double st = proc.totalPitch() + (one && any ? v.slices[(size_t) v.selected].tune : 0.0f), length = 100.0 * proc.lengthRatio() / (proc.keepsLength() ? 1.0 : std::exp2 (st / 12.0));
    auto s = tr ("Now") + ":  " + signedText (st, 2) + " " + tr ("semitones") + "   " + tr ("length") + " " + juce::String (length, 1) + " %";
    if (proc.isRendering()) s << "   " << tr ("processing...");
    now.setText (s, juce::dontSendNotification);
}
void PitchPage::paint (juce::Graphics& g)
{
    g.setColour (ui::line);
    for (auto* c : { static_cast<juce::Component*> (&match), static_cast<juce::Component*> (&keep) }) g.fillRect (0, c->getY() - 8, getWidth(), 1);
}
void PitchPage::resized()
{
    auto r = getLocalBounds();
    const int h = juce::jlimit (26, 38, (r.getHeight() - 60) / 5), gap = 8;
    auto row = [&] { auto x = r.removeFromTop (h); r.removeFromTop (gap); return x; };
    auto a = row();
    pitch.setBounds (a);
    a = row(); lFine.setBounds (a.removeFromLeft (76)); fine.setBounds (a);
    r.removeFromTop (12);
    a = row(); match.setBounds (a.removeFromLeft (juce::jmin (180, a.getWidth() / 2))); listen.setBounds (a.removeFromRight (110));
    a = row(); auto left = a.removeFromLeft (a.getWidth() / 2); lSample.setBounds (left.removeFromLeft (58)); left.removeFromRight (8); sampleKey.setBounds (left); lSong.setBounds (a.removeFromLeft (44)); songKey.setBounds (a);
    r.removeFromTop (12);
    a = row(); keep.setBounds (a.removeFromLeft (juce::jmin (190, a.getWidth() * 2 / 5))); now.setBounds (a);
}

//==============================================================================
PadPage::PadPage (OrbitChopProcessor& p) : proc (p)
{
    label (*this, title, 14); title.setColour (juce::Label::textColourId, ui::amber);
    for (auto* l : { &lLevel, &lPan, &lFilter, &lIn, &lOut, &lSwing, &lTap, &lGain, &lTone }) label (*this, *l);
    for (auto* s : { &level, &pan, &filter, &in, &out, &swing, &tap, &gain }) plain (*this, *s, 58);
    for (auto* t : { &reverse, &oneShot, &mono, &velocity, &snap, &repeat, &keys }) { t->setWantsKeyboardFocus (false); addAndMakeVisible (t); }
    level.setRange (-24, 12, 0.5); pan.setRange (-1, 1, 0.01); filter.setRange (0, 1, 0.005);
    in.setRange (0, 1000, 1); in.setSkewFactorFromMidPoint (120); out.setRange (0, 2000, 1); out.setSkewFactorFromMidPoint (250);
    auto edit = [this] (juce::Slider& s, float Slice::* field) { s.onValueChange = [this, &s, field] { const float v = (float) s.getValue(); proc.engine.editSlice (selected, [field, v] (Slice& x) { x.*field = v; }); }; };
    edit (level, &Slice::levelDb); edit (pan, &Slice::pan); edit (filter, &Slice::cutoff); edit (in, &Slice::attackMs); edit (out, &Slice::releaseMs);
    reverse.onClick = [this] { const bool on = reverse.getToggleState(); proc.engine.editSlice (selected, [on] (Slice& x) { x.reverse = on; }); };

    fillDivisions (division); fillTones (tone);
    addAndMakeVisible (division); addAndMakeVisible (tone);
    buttons.add (new S::ButtonAttachment (p.params, "oneShot", oneShot));   buttons.add (new S::ButtonAttachment (p.params, "mono", mono));
    buttons.add (new S::ButtonAttachment (p.params, "velocityOn", velocity)); buttons.add (new S::ButtonAttachment (p.params, "snap", snap));
    buttons.add (new S::ButtonAttachment (p.params, "repeat", repeat));     buttons.add (new S::ButtonAttachment (p.params, "keys", keys));
    sliders.add (new S::SliderAttachment (p.params, "swing", swing)); sliders.add (new S::SliderAttachment (p.params, "tapMs", tap)); sliders.add (new S::SliderAttachment (p.params, "gain", gain));
    combos.add (new S::ComboBoxAttachment (p.params, "division", division)); combos.add (new S::ComboBoxAttachment (p.params, "vintage", tone));
}
void PadPage::retext()
{
    auto text = [] (juce::Label& l, const char* s) { l.setText (tr (s), juce::dontSendNotification); };
    text (lLevel, "Level"); text (lPan, "Pan"); text (lFilter, "Filter"); text (lIn, "Fade in"); text (lOut, "Fade out"); text (lSwing, "Swing"); text (lTap, "Tap offset"); text (lGain, "Volume"); text (lTone, "Tone");
    auto button = [] (juce::ToggleButton& b, const char* s, const char* tip) { b.setButtonText (tr (s)); b.setTooltip (tip != nullptr ? tr (tip) : juce::String()); };
    button (reverse, "Reverse", nullptr); button (oneShot, "One shot", "On: plays to the end. Off: plays while held"); button (mono, "Cut each other", nullptr);
    button (velocity, "Velocity", "On: the harder you hit, the louder. Off: always the same"); button (snap, "Snap to hits", nullptr);
    button (repeat, "Note repeat", "Hold a pad to repeat it in time"); button (keys, "16 level tune", "The 16 pads play the last chop at 16 pitches; pad 8 is the original");
    tap.setTooltip (tr ("Raise this if your cuts keep landing late"));
    fillTones (tone);
    auto db = [] (double v) { return signedText (v, 1) + " dB"; }; auto ms = [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; };
    showAs (level, db, 0); showAs (gain, db, 0); showAs (in, ms, 0); showAs (out, ms, 0); showAs (tap, ms, 10); showAs (swing, percent, 50);
    showAs (pan, [] (double v) { const int p = juce::roundToInt (v * 100); return p == 0 ? juce::String ("C") : (p < 0 ? "L " : "R ") + juce::String (std::abs (p)); }, 0);
    showAs (filter, [] (double v) { const double hz = 60 * std::exp2 (8.4 * v); return v >= 0.995 ? tr ("off") : hz < 1000 ? juce::String (juce::roundToInt (hz)) + " Hz" : juce::String (hz / 1000, 1) + " kHz"; }, 1);
}
void PadPage::update (const orbitchop::Engine::Snapshot& v)
{
    selected = v.selected;
    const bool has = selected >= 0;
    title.setText (has ? tr ("Pad") + " " + juce::String (selected + 1) : tr ("Pad") + " -", juce::dontSendNotification);
    const Slice s = has ? v.slices[(size_t) selected] : Slice();
    auto put = [has] (juce::Slider& x, float y) { x.setEnabled (has); if (! x.isMouseButtonDown (true)) x.setValue (y, juce::dontSendNotification); };
    put (level, s.levelDb); put (pan, s.pan); put (filter, s.cutoff); put (in, s.attackMs); put (out, s.releaseMs);
    reverse.setEnabled (has); reverse.setToggleState (s.reverse, juce::dontSendNotification);
}
void PadPage::paint (juce::Graphics& g) { g.setColour (ui::line); g.fillRect (0, divider, getWidth(), 1); }
void PadPage::resized()
{
    auto r = getLocalBounds();
    const int h = juce::jlimit (24, 32, (r.getHeight() - 52) / 8), gap = 4, half = (r.getWidth() - 16) / 2;
    auto row = [&] { auto x = r.removeFromTop (h); r.removeFromTop (gap); return x; };
    auto pair = [&] (juce::Label& l1, juce::Slider& s1, juce::Label& l2, juce::Slider& s2)
    { auto a = row(), b = a.removeFromRight (half); a.setWidth (half); l1.setBounds (a.removeFromLeft (74)); s1.setBounds (a); l2.setBounds (b.removeFromLeft (74)); s2.setBounds (b); };
    auto a = row(); title.setBounds (a.removeFromLeft (half + 16)); reverse.setBounds (a);
    pair (lLevel, level, lPan, pan);
    pair (lIn, in, lOut, out);
    a = row(); lFilter.setBounds (a.removeFromLeft (74)); filter.setBounds (a);
    r.removeFromTop (6); divider = r.getY(); r.removeFromTop (8);
    a = row(); const int q = a.getWidth() / 4; oneShot.setBounds (a.removeFromLeft (q)); mono.setBounds (a.removeFromLeft (q)); velocity.setBounds (a.removeFromLeft (q)); snap.setBounds (a);
    a = row(); repeat.setBounds (a.removeFromLeft (juce::jmin (128, half - 80))); division.setBounds (a.removeFromLeft (76).reduced (0, 2)); a.removeFromLeft (16); lSwing.setBounds (a.removeFromLeft (52)); swing.setBounds (a);
    a = row(); keys.setBounds (a.removeFromLeft (half)); a.removeFromLeft (16); lTone.setBounds (a.removeFromLeft (52)); tone.setBounds (a.reduced (0, 2));
    pair (lTap, tap, lGain, gain);
}

//==============================================================================
OrbitChopEditor::OrbitChopEditor (OrbitChopProcessor& p) : AudioProcessorEditor (p), proc (p), wave (p), pads (p), tempoBar (p), simplePage (p), pitchPage (p), padPage (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (wave); addAndMakeVisible (pads); pads.view = &wave.view;
    addAndMakeVisible (tempoBar); addAndMakeVisible (simplePage); addChildComponent (pitchPage); addChildComponent (padPage);

    auto button = [this] (juce::TextButton& b, std::function<void()> f) { b.onClick = std::move (f); b.setWantsKeyboardFocus (false); addAndMakeVisible (b); };
    button (record, [this] { proc.toggleRecord(); });
    button (play,   [this] { proc.engine.setPlaying (! wave.view.playing); });
    button (chop, {}); chop.setClickingTogglesState (true);
    button (open, [this]
    {
        chooser = std::make_unique<juce::FileChooser> (tr ("Open..."), juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.mp3;*.m4a;*.flac;*.caf");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& c) { if (c.getResult().existsAsFile()) proc.load (c.getResult()); });
    });
    button (undo,  [this] { proc.engine.removeNewest(); });
    button (clear, [this] { proc.engine.clearSlices(); });
    button (autoCut, [this]
    {
        juce::PopupMenu m; m.addItem (1, tr ("Few")); m.addItem (2, tr ("Normal")); m.addItem (3, tr ("Many"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (autoCut), [safe = SafePointer<OrbitChopEditor> (this)] (int r) { if (r > 0 && safe != nullptr) safe->proc.autoChop (r == 1 ? 0.1f : r == 2 ? 0.5f : 0.9f); });
    });
    button (equal, [this]
    {
        juce::PopupMenu m; for (int n : { 4, 8, 16, 32, 64 }) m.addItem (n, juce::String (n) + " " + tr ("parts"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (equal), [safe = SafePointer<OrbitChopEditor> (this)] (int r) { if (r > 0 && safe != nullptr) safe->proc.equalChop (r); });
    });
    button (drag, [this] { const auto f = proc.exportSlices(); if (! f.isEmpty()) juce::File (f[0]).revealToUser(); });
    drag.onDragOut = [this] { const auto f = proc.exportSlices(); if (! f.isEmpty()) juce::DragAndDropContainer::performExternalDragDropOfFiles (f, false, &drag); };
    drag.setColour (juce::TextButton::buttonColourId, ui::panel.brighter (0.15f));
    for (int i = 0; i < 4; ++i) { button (banks[i], [this, i] { pads.bank = i; }); banks[i].setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i))); }
    for (int i = 0; i < 2; ++i) { button (tabs[i], [this, i] { showPage (i + 1); }); tabs[i].setColour (juce::TextButton::buttonOnColourId, ui::line.brighter (0.15f)); }
    button (more, [this] { showPage (page == 0 ? 1 : 0); });
    button (coffee, [] { juce::URL (links::coffee).launchInDefaultBrowser(); });
    coffee.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    play.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff2e9e5b));
    aChop = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.params, "chop", chop);
    padStarts.setWantsKeyboardFocus (false); addAndMakeVisible (padStarts);
    aStarts = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.params, "padStarts", padStarts);

    language.addItem ("Auto", 1); language.addItem (utf ("한국어"), 2); language.addItem ("English", 3); language.addItem (utf ("日本語"), 4);
    language.setSelectedId (lang::chosen() + 1, juce::dontSendNotification);
    language.onChange = [this] { lang::choose (language.getSelectedId() - 1); };
    addAndMakeVisible (language);

    retext(); showPage (0);
    setWantsKeyboardFocus (true);
    setResizable (true, true); setResizeLimits (840, 570, 1800, 1200); setSize (940, 640);
    startTimerHz (30);
}
OrbitChopEditor::~OrbitChopEditor() { setLookAndFeel (nullptr); }

void OrbitChopEditor::showPage (int i)
{
    page = i;
    simplePage.setVisible (i == 0); pitchPage.setVisible (i == 1); padPage.setVisible (i == 2);
    for (int k = 0; k < 2; ++k) { tabs[k].setVisible (i > 0); tabs[k].setToggleState (k + 1 == i, juce::dontSendNotification); }
    more.setButtonText (i == 0 ? tr ("More") + utf (" ▸") : utf ("◂ ") + tr ("Back"));
    for (auto* b : { &undo, &clear, &autoCut, &equal }) b->setVisible (i == 0);
    coffee.setVisible (i > 0 && *links::coffee != 0);
    resized();
}
void OrbitChopEditor::retext()
{
    shownLanguage = lang::current();
    auto text = [] (juce::Button& b, const char* s, const char* tip = nullptr) { b.setButtonText (tr (s)); if (tip != nullptr) b.setTooltip (tr (tip)); };
    record.setTooltip (tr ("Records the side-chain track; starts when Logic plays"));
    text (chop, "Chop mode", "While the sample plays, every pad hit makes a cut"); text (open, "Open...");
    text (padStarts, "First pad starts", "In chop mode the first pad hit starts the music and becomes chop 1");
    text (undo, "Undo cut"); text (clear, "Clear all"); text (autoCut, "Auto chop"); text (equal, "Equal parts");
    text (drag, "Drag chops out", "Drag onto a Logic track or sampler; click to save to a folder");
    text (tabs[0], "Pitch and tempo"); text (tabs[1], "Pads and playing");
    coffee.setButtonText (utf ("☕ ") + tr ("Buy me a coffee"));
    rename (language, 1, tr ("Auto"));
    language.setTooltip (tr ("Language"));
    tempoBar.retext(); tempoBar.resized(); simplePage.retext(); pitchPage.retext(); padPage.retext(); showPage (page);
}

bool OrbitChopEditor::keyPressed (const juce::KeyPress& k)
{
    if (k != juce::KeyPress::spaceKey || wave.view.length == 0 || proc.wrapperType != juce::AudioProcessor::wrapperType_Standalone) return false;   // Logic keeps its space bar
    proc.engine.setPlaying (! wave.view.playing); return true;
}
bool OrbitChopEditor::isInterestedInFileDrag (const juce::StringArray& f)
{
    return f.size() == 1 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;mp3;m4a;flac;caf");
}
void OrbitChopEditor::filesDropped (const juce::StringArray& f, int, int) { proc.load (juce::File (f[0])); }

void OrbitChopEditor::timerCallback()
{
    if (shownLanguage != lang::current()) { language.setSelectedId (lang::chosen() + 1, juce::dontSendNotification); retext(); }
    wave.update(); pads.tick(); tempoBar.update (wave.view);
    const auto& v = wave.view;
    const bool has = v.length > 0, busy = v.recording || v.armed;
    if (page == 0) simplePage.update (v); else if (page == 1) pitchPage.update (v); else padPage.update (v);
    record.setToggleState (busy, juce::dontSendNotification);
    record.setButtonText (v.recording ? utf ("■ ") + tr ("Recording") : utf ("● ") + tr (v.armed ? "Waiting" : "Record"));
    play.setToggleState (v.playing, juce::dontSendNotification); play.setButtonText (v.playing ? utf ("■ ") + tr ("Stop") : utf ("▶ ") + tr ("Play"));
    play.setEnabled (has && ! busy);
    for (auto* b : { &undo, &clear }) b->setEnabled (v.count > 0);
    for (auto* b : { &autoCut, &equal }) b->setEnabled (has && ! busy);
    drag.setEnabled (v.count > 0 && ! busy);
    for (int i = 0; i < 4; ++i) banks[i].setToggleState (pads.bank == i, juce::dontSendNotification);

    juce::String s = proc.message;
    if ((busy || proc.isListening()) && ! proc.sidechainConnected) s = tr ("No sound is coming in. Choose a track under Side Chain (top right).");
    else if (proc.isListening()) s = tr ("Play a part with chords or bass in Logic; 12 seconds are enough");
    else if (has && ! busy && ! v.playing && v.count == 0 && proc.settings().chop) s = tr (proc.settings().padStarts ? "Hit any pad to start, then hit a pad wherever you want a cut" : "Press Play, then hit a pad wherever you want a cut");
    else if (s.isEmpty() && has) s = (proc.sourceFile == juce::File() ? juce::String() : proc.sourceFile.getFileName() + "   ") + juce::String (v.length / v.audio->rate, 1) + " " + tr ("sec") + "   " + tr ("chops") + ": " + juce::String (v.count);
    statusText = s;
    repaint (status);
}

void OrbitChopEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::back);
    auto r = status; auto meter = r.removeFromRight (120).withSizeKeepingCentre (110, 6).toFloat();
    g.setColour (ui::dim); g.setFont (ui::font (13)); g.drawText (statusText, r, juce::Justification::centredLeft);
    g.setColour (ui::line); g.fillRoundedRectangle (meter, 3);
    const float db = juce::Decibels::gainToDecibels (proc.sidechainLevel.load(), -60.0f);
    g.setColour (ui::amber); g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 60) / 60)), 3);
}

void OrbitChopEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto put = [] (juce::Rectangle<int>& row, juce::Component& c, int w) { c.setBounds (row.removeFromLeft (w)); row.removeFromLeft (6); };
    auto top = r.removeFromTop (32);
    put (top, record, 108); put (top, play, 88); put (top, chop, 100); put (top, open, 74);
    const auto starts = top.withTrimmedLeft (4);
    drag.setBounds (top.removeFromRight (160)); top.removeFromRight (6); language.setBounds (top.removeFromRight (96).reduced (0, 3));
    padStarts.setBounds (starts.withRight (juce::jmin (top.getRight() - 4, starts.getX() + 190)));
    r.removeFromTop (6); status = r.removeFromTop (22); r.removeFromTop (4);
    coffee.setBounds (status.withTrimmedRight (126).removeFromRight (190));
    auto bottom = r.removeFromBottom (juce::jmax (292, r.getHeight() * 11 / 20)); r.removeFromBottom (10);
    tempoBar.setBounds (r.removeFromBottom (36)); r.removeFromBottom (6);
    wave.setBounds (r);

    auto left = bottom.removeFromLeft (juce::jmin (bottom.getHeight() * 14 / 10, bottom.getWidth() / 2));
    auto bank = left.removeFromLeft (34); const int bh = left.getHeight() / 4;
    for (int i = 3; i >= 0; --i) banks[i].setBounds (bank.removeFromTop (bh).reduced (0, 3));
    left.removeFromLeft (4); pads.setBounds (left);

    bottom.removeFromLeft (20);
    auto head = bottom.removeFromTop (30);
    more.setBounds (head.removeFromRight (84)); head.removeFromRight (8);
    auto tab = head; tabs[0].setBounds (tab.removeFromLeft (tab.getWidth() / 2).withTrimmedRight (3)); tabs[1].setBounds (tab.withTrimmedLeft (3));
    const int w = (head.getWidth() - 18) / 4; put (head, undo, w); put (head, clear, w); put (head, autoCut, w); equal.setBounds (head);
    bottom.removeFromTop (14); simplePage.setBounds (bottom); pitchPage.setBounds (bottom); padPage.setBounds (bottom);
}
