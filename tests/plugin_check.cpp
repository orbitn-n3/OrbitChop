#include <CoreFoundation/CoreFoundation.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>
#include <limits>
#include <unistd.h>
using namespace juce;
static int checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); std::exit (1); } } while (0)

struct Host : AudioPlayHead { bool playing = false; Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying (playing); p.setBpm (120.0); p.setPpqPosition (0.0); return p; } };
static void pump (int ms) { const auto end = Time::getMillisecondCounter() + (uint32) ms; while (Time::getMillisecondCounter() < end) CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.01, false); }
static void shot (AudioProcessorEditor& e, const File& f)
{ pump (120); auto img = e.createComponentSnapshot (e.getLocalBounds(), true, 2.0f); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (img, o); }

// Damaged or made-up projects and audio files must neither hang nor crash the host. which: 0 all, 1 tempo, 2 tempo source, 3 parameters, 4 audio files
static void hostile (const File& out, int which)
{
    alarm (60);      // a hang ends the check instead of waiting forever
    const File f (out.getChildFile ("tmp-hostile.wav")); f.deleteFile();
    { AudioBuffer<float> b (2, 48000); for (int i = 0; i < 48000; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, 0.3f * std::sin (0.05f * (float) i));
      std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (new FileOutputStream (f), 48000, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
    Host host; OrbitChopProcessor q; q.setPlayHead (&host); q.setRateAndBufferSizeDetails (48000, 512); q.prepareToPlay (48000, 512); std::unique_ptr<AudioProcessorEditor> e (q.createEditor());
    q.load (f); pump (500); MemoryBlock good; q.getStateInformation (good);
    auto process = [&] { AudioBuffer<float> b (2, 512); b.clear(); MidiBuffer m; m.addEvent (MidiMessage::noteOn (1, 36, (uint8) 100), 0); q.processBlock (b, m); for (int i = 0; i < 512; ++i) CHECK (std::isfinite (b.getSample (0, i))); };
    auto open = [&] (const std::function<void (XmlElement&, XmlElement&)>& change) { auto x = AudioProcessor::getXmlFromBinary (good.getData(), (int) good.getSize()); change (*x, *x->getChildByName ("Chops")); MemoryBlock m; AudioProcessor::copyXmlToBinary (*x, m); q.setStateInformation (m.getData(), (int) m.getSize()); process(); pump (400); process(); };
    auto value = [] (XmlElement& x, const char* id, const char* v) { for (auto* c : x.getChildIterator()) if (c->getStringAttribute ("id") == id) c->setAttribute ("value", v); };
    if (which == 0 || which == 1) for (auto* bpm : { "inf", "-inf", "nan", "1e308", "1e-320", "5e-324", "0.001", "-40" })
    {
        open ([&] (XmlElement& x, XmlElement& c) { value (x, "tempo", "1"); c.setAttribute ("bpm", bpm); });
        CHECK (std::isfinite (q.sampleBpm()) && q.sampleBpm() >= 0 && q.sampleBpm() <= 400); CHECK (q.lengthRatio() >= 0.125 && q.lengthRatio() <= 8);
    }
    if (which == 0 || which == 1) for (double h : { std::numeric_limits<double>::infinity(), 1e-320, 1e308, std::numeric_limits<double>::quiet_NaN(), -3.0 }) { q.setSampleBpm (100); q.set ("tempo", 1); q.hostBpm = h; CHECK (q.lengthRatio() >= 0.125 && q.lengthRatio() <= 8); }
    if (which == 0 || which == 2) for (int from : { -1, 4, 99, 1 << 30, std::numeric_limits<int>::min() })
    {
        open ([&] (XmlElement&, XmlElement& c) { c.setAttribute ("bpm", 90); c.setAttribute ("bpmFrom", from); });
        CHECK (q.bpmFrom() >= OrbitChopProcessor::unknown && q.bpmFrom() <= OrbitChopProcessor::typed);
    }
    if (which == 0 || which == 3) for (auto* v : { "nan", "inf", "-inf", "1e300", "text" })
    {
        open ([&] (XmlElement& x, XmlElement& c) { for (auto* p : x.getChildIterator()) if (p->hasAttribute ("value")) p->setAttribute ("value", v); c.setAttribute ("slices", String ("-9:2000000000:") + v + ":" + v + ":" + v + ":" + v + ":" + v + ":" + v + ":" + v + ":1 99999999999:x"); });
        for (auto* id : { "pitch", "fine", "flex", "tempo", "velocity", "gain", "swing", "tapMs" }) CHECK (std::isfinite (q.get (id)));
        CHECK (std::isfinite (q.lengthRatio()) && std::isfinite (q.totalPitch()));
    }
    if (which == 0 || which == 4)
    {
        q.setStateInformation (good.getData(), (int) good.getSize()); pump (300); CHECK (q.engine.snapshot().length == 48000);
        MemoryBlock wav; f.loadFileAsData (wav); auto at = [&] (const char* id) { for (size_t i = 0; i + 8 < wav.getSize(); ++i) if (std::memcmp ((char*) wav.getData() + i, id, 4) == 0) return i; return (size_t) 0; };
        const auto fmt = at ("fmt "), data = at ("data"); CHECK (fmt > 0 && data > 0);
        auto file = [&] (const char* name, uint32 rate, uint32 bytes) { MemoryBlock m (wav); auto* d = (char*) m.getData(); const uint32 r = ByteOrder::swapIfBigEndian (rate), n = ByteOrder::swapIfBigEndian (bytes); std::memcpy (d + fmt + 12, &r, 4); if (bytes) std::memcpy (d + data + 4, &n, 4); const auto g = out.getChildFile (name); g.replaceWithData (d, m.getSize()); q.load (g); pump (600); g.deleteFile(); return q.engine.snapshot(); };
        CHECK (file ("tmp-h1.wav", 48000, 0x7ffffff0).length <= 48000 + 64);          // claims two gigabytes, holds one second
        q.load (f); pump (400); for (uint32 rate : { 0u, 1u, 100u, 0x7fffffffu, 0xffffffffu }) { q.message = {}; const auto v = file ("tmp-h2.wav", rate, 0); CHECK (v.audio == nullptr || (v.audio->rate >= 8000 && v.audio->rate <= 384000)); CHECK (q.message.isNotEmpty() || (v.audio != nullptr && v.length <= 48000 + 64)); process(); }      // refused, or read with sane values
    }
    e = nullptr; f.deleteFile(); alarm (0);
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[1]))); out.createDirectory();
    if (argc > 3 && String (argv[2]) == "hostile") { hostile (out, String (argv[3]).getIntValue()); std::printf ("OK %d checks\n", checks); return 0; }
    hostile (out, 0);
    constexpr double sr = 48000; constexpr int block = 512;
    OrbitChopProcessor p; Host host; p.setPlayHead (&host);
    AudioProcessor::BusesLayout l; l.inputBuses.add (AudioChannelSet::stereo()); l.outputBuses.add (AudioChannelSet::stereo());
    CHECK (p.checkBusesLayoutSupported (l)); CHECK (p.setBusesLayout (l));
    p.setRateAndBufferSizeDetails (sr, block); p.prepareToPlay (sr, block);
    CHECK (lang::store().getFile().loadFileAsString().contains ("name=\"system\" val=\"" + String (lang::system())));      // the line the MPC script looks for

    // four bars of synthetic drums
    std::vector<float> song ((size_t) (sr * 8)); Random rnd (1); std::vector<int> hits;
    for (int h = 0; h < 16; ++h) { const int at = 12000 + h * 24000; if (at + 20000 > (int) song.size()) break; hits.push_back (at);
        for (int i = 0; i < 20000; ++i) { const double t = i / sr; song[(size_t) (at + i)] += (float) (h % 2 ? 0.5 * std::exp (-t * 18) * (rnd.nextDouble() * 2 - 1) : 0.8 * std::exp (-t * 9) * std::sin (2 * MathConstants<double>::pi * (50 + 90 * std::exp (-t * 40)) * t)); } }

    auto run = [&] (int from, int to, bool feed, const std::vector<std::pair<int, MidiMessage>>& ev = {})
    {
        std::vector<float> res;
        for (int s = from; s < to; s += block)
        {
            AudioBuffer<float> b (2, block); b.clear();
            if (feed) for (int c = 0; c < 2; ++c) for (int i = 0; i < block && s + i < (int) song.size(); ++i) b.setSample (c, i, song[(size_t) (s + i)]);
            MidiBuffer m; for (auto& e : ev) if (e.first >= s && e.first < s + block) m.addEvent (e.second, e.first - s);
            p.processBlock (b, m); for (int i = 0; i < block; ++i) res.push_back (b.getSample (0, i));
        }
        return res;
    };
    lang::choose (lang::korean);
    std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); shot (*ed, out.getChildFile ("1-empty.png"));

    // record the side-chain while tapping 20 ms late
    p.toggleRecord(); host.playing = true; std::vector<std::pair<int, MidiMessage>> taps;
    for (size_t i = 0; i < hits.size(); ++i) { taps.push_back ({ hits[i] + 960, MidiMessage::noteOn (10, 36 + (int) i % 16, (uint8) 100) }); taps.push_back ({ hits[i] + 4000, MidiMessage::noteOff (10, 36 + (int) i % 16) }); }
    auto silent = run (0, 200000, true, taps); for (float x : silent) CHECK (x == 0.0f);
    { FileOutputStream o (out.getChildFile ("lcd-1-record.syx")); o.setPosition (0); o.truncate(); for (auto& t : MpcScreen::encode (MpcScreen::render (p.engine.snapshot(), false))) { o.writeByte ((char) 0xF0); o.write (t.data(), t.size()); o.writeByte ((char) 0xF7); } }
    shot (*ed, out.getChildFile ("2-recording.png")); run (200000 / block * block + block, (int) song.size(), true, [&] { auto t = taps; return t; }());
    host.playing = false; run (0, block, false); pump (600);
    auto v = p.engine.snapshot(); CHECK (! v.recording); CHECK (v.count == (int) hits.size()); CHECK (p.sourceFile.existsAsFile());
    for (int i = 0; i < v.count; ++i) CHECK (std::abs (v.slices[(size_t) i].start - hits[(size_t) i]) < 100);

    // pads play right away, on the MPC's drum channel
    auto heard = run (0, 9600, false, { { 0, MidiMessage::noteOn (10, 38, (uint8) 127) } });
    float peak = 0; for (float x : heard) peak = jmax (peak, std::abs (x)); CHECK (peak > 0.2f);
    run (0, 512 * 60, false); run (0, 2048, false, { { 0, MidiMessage::noteOn (10, 40, (uint8) 127) } }); shot (*ed, out.getChildFile ("3-play.png"));

    // MPC display pictures, as the bytes that are sent
    { auto save = [&] (const char* name, bool chop) { FileOutputStream o (out.getChildFile (name)); o.setPosition (0); o.truncate();
          for (auto& t : MpcScreen::encode (MpcScreen::render (p.engine.snapshot(), chop))) { CHECK (t.size() < 2400); for (auto b : t) CHECK (b < 128); o.writeByte ((char) 0xF0); o.write (t.data(), t.size()); o.writeByte ((char) 0xF7); } };
      save ("lcd-3-pad.syx", false); p.engine.setPlaying (true); run (0, 48000, false); save ("lcd-2-chop.syx", true); p.engine.setPlaying (false); run (0, 4096, false); }

    // MPC script commands
    run (0, block, false, { { 0, MidiMessage::controllerEvent (10, orbitchop::cmdChop, 127) } }); pump (100); CHECK (p.settings().chop);
    run (0, block, false, { { 0, MidiMessage::noteOn (10, 0, (uint8) 127) }, { 9, MidiMessage::noteOff (10, 0) } }); pump (100); CHECK (! p.settings().chop);
    p.engine.select (3); { const int was = p.engine.snapshot().slices[3].start; run (0, block, false, { { 0, MidiMessage::noteOn (10, 3, (uint8) 69) }, { 0, MidiMessage::noteOff (10, 3) } }); CHECK (p.engine.snapshot().slices[3].start == was + 5 * 96); }

    // project save and restore
    p.engine.moveEnd (1, p.engine.snapshot().slices[1].start + 5000); v = p.engine.snapshot();
    p.engine.editSlice (2, [] (orbitchop::Slice& x) { x.tune = -2.5f; x.levelDb = 3; x.pan = -0.25f; x.cutoff = 0.7f; x.attackMs = 12; x.releaseMs = 34; x.reverse = true; });
    p.setSampleBpm (93.5); v = p.engine.snapshot();
    p.params.getParameter ("pitch")->setValueNotifyingHost (p.params.getParameter ("pitch")->convertTo0to1 (-3.0f));
    MemoryBlock mb; p.getStateInformation (mb); { auto xml = AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); CHECK (xml != nullptr && xml->hasTagName ("PadChop")); }      // renaming this would orphan every saved project
    OrbitChopProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); pump (800);
    auto w = q.engine.snapshot(); CHECK (w.count == v.count); CHECK (w.length == v.length); CHECK (std::abs (q.settings().pitch + 3.0f) < 0.02f); CHECK (std::abs (q.sampleBpm() - 93.5) < 0.01);
    { const auto& x = w.slices[2]; CHECK (x.tune == -2.5f && x.levelDb == 3 && x.pan == -0.25f && std::abs (x.cutoff - 0.7f) < 1e-3f && x.attackMs == 12 && x.releaseMs == 34 && x.reverse); }
    for (int i = 0; i < v.count; ++i) { CHECK (w.slices[(size_t) i].start == v.slices[(size_t) i].start); CHECK (w.slices[(size_t) i].end == v.slices[(size_t) i].end); }
    {   // projects saved by earlier builds come back with the MPC sound
        auto xml = AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); xml->getChildByName ("Chops")->removeAttribute ("version");
        MemoryBlock old; AudioProcessor::copyXmlToBinary (*xml, old); q.set ("keepLength", 1); q.set ("velocity", 0.8f); q.setStateInformation (old.getData(), (int) old.getSize()); pump (300);
        CHECK (q.get ("keepLength") < 0.5f); CHECK (std::abs (q.settings().velocity - 0.5f) < 0.01f);
        q.set ("keepLength", 1); MemoryBlock now; q.getStateInformation (now); q.set ("keepLength", 0); q.setStateInformation (now.getData(), (int) now.getSize()); CHECK (q.get ("keepLength") > 0.5f);   // a choice made now is kept
        auto with = [&] (double follow, double flex) { auto x = AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); x->getChildByName ("Chops")->setAttribute ("version", 2);
            for (auto* e : x->getChildIterator()) { if (e->getStringAttribute ("id") == "tempo") e->setAttribute ("id", "follow"), e->setAttribute ("value", follow); else if (e->getStringAttribute ("id") == "flex") e->setAttribute ("value", flex); }
            MemoryBlock m; AudioProcessor::copyXmlToBinary (*x, m); q.setStateInformation (m.getData(), (int) m.getSize()); return q.tempoMode(); };
        CHECK (with (1, 100) == OrbitChopProcessor::followLogic); CHECK (with (0, 80) == OrbitChopProcessor::byHand); CHECK (with (0, 100) == OrbitChopProcessor::original);
    }
    q.setStateInformation ("junk", 4); q.load (File ("/nope/missing.wav")); pump (300); CHECK (q.message.isNotEmpty());

    // export
    p.set ("pitch", 0); pump (900);
    auto files = p.exportSlices(); CHECK (files.size() == v.count); WavAudioFormat wav;
    std::unique_ptr<AudioFormatReader> r (wav.createReaderFor (new FileInputStream (File (files[1])), true)); CHECK (r != nullptr); CHECK (std::abs ((int) r->lengthInSamples - 5000) < 10); CHECK (r->bitsPerSample == 24); r = nullptr;
    CHECK (p.settings().velocity > 0); p.set ("velocityOn", 0); CHECK (p.settings().velocity == 0.0f); p.set ("velocityOn", 1);

    // key, tuning, tempo and length, the whole way through: A minor, 20 cents flat, 100 BPM -> C minor at 120 BPM
    if (argc > 2)
    {
        auto chords = [] (int tonic, double cents, double bpm, double secs)
        {
            std::vector<float> x ((size_t) (secs * 48000)); const int c[4][3] { { 0, 3, 7 }, { 5, 8, 12 }, { 7, 10, 14 }, { 0, 3, 7 } }; const double beat = 60 / bpm;
            for (size_t i = 0; i < x.size(); ++i)
            {
                const double t = (double) i / 48000, b = std::fmod (t, beat); double y = 0;
                for (int k = 0; k < 4; ++k) { const double m = (k == 3 ? 36 + c[(int) (t / beat / 4) % 4][0] : 60 + c[(int) (t / beat / 4) % 4][k]) + tonic + cents / 100; for (int h = 1; h < 5; ++h) y += 0.07 / h * std::sin (2 * MathConstants<double>::pi * 440 * std::exp2 ((m - 69) / 12) * h * t); }
                y += 0.5 * std::exp (-b * 30) * std::sin (2 * MathConstants<double>::pi * 60 * b); x[i] = (float) (y * 0.7);
            }
            return x;
        };
        const auto x = chords (9, -20, 100, 16); const File f (out.getChildFile ("tmp-am.wav")); f.deleteFile();
        { AudioBuffer<float> b (2, (int) x.size()); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, x.data(), (int) x.size()); std::unique_ptr<AudioFormatWriter> wr (wav.createWriterFor (new FileOutputStream (f), 48000, 2, 24, {}, 0)); wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        OrbitChopProcessor k; k.setPlayHead (&host); CHECK (k.setBusesLayout (l)); k.setRateAndBufferSizeDetails (sr, block); k.prepareToPlay (sr, block);
        k.load (f); pump (1500); f.deleteFile();
        CHECK (k.detectedKey.tonic == 9 && k.detectedKey.minor); CHECK (std::abs (k.detectedKey.cents + 20) < 4); CHECK (std::abs (k.sampleBpm() - 100) < 0.3);
        { AudioBuffer<float> b (2, block); b.clear(); MidiBuffer m; k.processBlock (b, m); }                 // Logic reports 120 BPM
        k.set ("songKey", 2); k.set ("keyMatch", 1); pump (900);
        CHECK (k.engine.currentWarp().audio == nullptr && ! k.isRendering());             // matching the key alone leaves the sound untouched
        CHECK (k.tempoMode() == OrbitChopProcessor::original && k.lengthRatio() == 1.0 && ! k.isWarped()); CHECK (k.bpmFrom() == OrbitChopProcessor::detected);
        k.set ("tempo", 1); pump (2500); CHECK (k.isWarped());
        CHECK (std::abs (k.totalPitch() - 3.2) < 0.05); CHECK (std::abs (k.lengthRatio() - 100.0 / 120) < 0.003); CHECK (! k.isRendering());
        auto wp = k.engine.currentWarp(); CHECK (wp.audio != nullptr);
        auto got = orbitchop::analysis::findKey (*wp.audio); CHECK (got.tonic == 0 && got.minor); CHECK (std::abs (got.cents) < 4); CHECK (std::abs (orbitchop::analysis::findTempo (*wp.audio) - 120) < 0.4);
        CHECK (k.settings().keyOffsets[7] == 0 && k.settings().keyOffsets[9] == 3 && k.settings().keyOffsets[14] == 12 && k.settings().keyOffsets[0] == -12);   // C minor steps
        k.set ("flex", 50); pump (300); CHECK (std::abs (k.lengthRatio() - 100.0 / 120) < 0.003);      // the hand setting does not add to following Logic
        k.set ("tempo", 2); pump (1500); CHECK (std::abs (k.engine.currentWarp().audio->length / (double) k.engine.snapshot().length - 0.5) < 0.003);
        CHECK (std::abs (k.engine.currentWarp().semis) < 1e-6); k.set ("keepLength", 1); pump (1500); CHECK (std::abs (k.engine.currentWarp().semis - 3.2) < 0.05); k.set ("keepLength", 0);
        k.set ("tempo", 0); pump (900); CHECK (k.engine.currentWarp().audio == nullptr);
        // the song's key by ear
        k.set ("songKey", 0); k.set ("keyMatch", 0); const auto song2 = chords (4, 0, 120, 13); k.listenForKey(); CHECK (k.isListening());
        for (size_t at = 0; at + block <= song2.size(); at += block) { AudioBuffer<float> b (2, block); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, song2.data() + at, block); MidiBuffer m; k.processBlock (b, m); }
        pump (1500); CHECK (! k.isListening()); CHECK (k.songKey().tonic == 4 && k.songKey().minor); CHECK (k.settings().pitch > -5.5f && std::abs (k.settings().pitch - (-4.8f)) < 0.06f);
        k.set ("tempo", 1); k.autoChop (0.3f); k.engine.editSlice (2, [] (orbitchop::Slice& z) { z.tune = 3; }); k.engine.select (2); pump (1200);
        for (int i = lang::korean; i <= lang::japanese; ++i)
        {
            lang::choose (i); std::unique_ptr<AudioProcessorEditor> e (k.createEditor()); const String n (i == 1 ? "ko" : i == 2 ? "en" : "ja");
            if (i == 1) { k.set ("tempo", 0); pump (600); shot (*e, out.getChildFile ("tempo-original.png")); k.set ("tempo", 2); k.set ("flex", 140); pump (900); shot (*e, out.getChildFile ("tempo-hand.png")); k.set ("tempo", 1); pump (900); }
            shot (*e, out.getChildFile ("main-" + n + ".png")); dynamic_cast<OrbitChopEditor&> (*e).showPage (1);
            shot (*e, out.getChildFile ("pitch-" + n + ".png"));
            {   // the detected key is shown, and no menu went blank when the language changed
                StringArray shown; std::function<void (Component&)> walk = [&] (Component& c) { if (auto* b = dynamic_cast<ComboBox*> (&c)) shown.add (b->getText()); for (auto* x : c.getChildren()) walk (*x); };
                walk (*e); CHECK (shown.contains (tr ("Auto") + ": A " + tr ("minor"))); CHECK (shown.contains (tr ("Clean"))); CHECK (! shown.contains (String())); CHECK (! shown.contains ("-"));
            } dynamic_cast<OrbitChopEditor&> (*e).showPage (2); shot (*e, out.getChildFile ("pads-" + n + ".png"));
            if (i == 2) { e->setSize (840, 570); shot (*e, out.getChildFile ("small-pads.png")); dynamic_cast<OrbitChopEditor&> (*e).showPage (0); shot (*e, out.getChildFile ("small-main.png")); }
        }
        lang::choose (lang::korean);

        // all pads down 4, then one pad up 1: that pad is at -3, the others stay at -4
        k.set ("keyMatch", 0); k.set ("tempo", 0); k.set ("pitch", 0); k.equalChop (4); pump (300);
        std::unique_ptr<AudioProcessorEditor> e (k.createEditor());
        auto seen = [&] (Component* c) { for (; c != e.get(); c = c->getParentComponent()) if (! c->isVisible()) return false; return true; };
        StringArray shown; std::function<void (Component&)> labels = [&] (Component& c) { if (auto* x = dynamic_cast<Label*> (&c)) if (seen (x)) shown.add (x->getText()); for (auto* x : c.getChildren()) labels (*x); };
        auto shows = [&] (const char* t) { pump (80); shown.clear(); labels (*e); return shown.contains (String::fromUTF8 (t)); };
        auto press = [&] (const String& t) { std::function<bool (Component&)> go = [&] (Component& c) { if (auto* b = dynamic_cast<TextButton*> (&c)) if (seen (b) && b->getButtonText() == t) { b->onClick(); return true; } for (auto* x : c.getChildren()) if (go (*x)) return true; return false; }; CHECK (go (*e)); };
        {   // the thank-you link: only behind "More", and nowhere while there is no address
            auto link = [&] (int page) { dynamic_cast<OrbitChopEditor&> (*e).showPage (page); std::function<bool (Component&)> go = [&] (Component& c) { if (auto* b = dynamic_cast<TextButton*> (&c)) if (seen (b) && b->getButtonText().endsWith (tr ("Buy me a coffee"))) return true; for (auto* x : c.getChildren()) if (go (*x)) return true; return false; }; return go (*e); };
            const auto* real = links::coffee; links::coffee = ""; for (int i = 0; i < 3; ++i) CHECK (! link (i));
            links::coffee = "https://example.com"; CHECK (! link (0)); CHECK (link (1)); shot (*e, out.getChildFile ("coffee.png")); CHECK (link (2)); links::coffee = real; dynamic_cast<OrbitChopEditor&> (*e).showPage (0);
        }
        k.engine.select (0);
        for (int i = 0; i < 4; ++i) press ("-");
        CHECK (shows ("-4 반음")); press (tr ("This pad")); CHECK (shows ("1:  -4 반음")); press ("+"); CHECK (shows ("1:  -3 반음"));
        press (tr ("All")); CHECK (shows ("-4 반음")); press ("-"); CHECK (shows ("-5 반음")); press (tr ("This pad")); CHECK (shows ("1:  -4 반음"));      // moving all pads takes the single one along
        k.engine.select (1); CHECK (shows ("2:  -5 반음")); press (tr ("All")); press ("+"); pump (60);
        const auto v4 = k.engine.snapshot(); const double full = v4.slices[1].start;      // and it sounds like that: lower means longer
        CHECK (std::abs (orbitchop::Engine::bounce (v4, {}, 0, k.settings())[0].size() / (full * std::exp2 (3 / 12.0)) - 1) < 0.01);
        CHECK (std::abs (orbitchop::Engine::bounce (v4, {}, 1, k.settings())[0].size() / (full * std::exp2 (4 / 12.0)) - 1) < 0.01);
        k.set ("fine", 20); k.setPadPitch (0, -3.0); CHECK (std::abs (k.padPitch (k.engine.snapshot().slices[0]) + 3.0) < 1e-4); k.set ("fine", 0);
    }
    p.autoChop (0.5f); CHECK (p.engine.snapshot().count >= (int) hits.size()); p.equalChop (16); CHECK (p.engine.snapshot().count == 16);

    // leave nothing behind: only files made above
    File (files[0]).getParentDirectory().deleteRecursively(); p.sourceFile.deleteFile();
    ed = nullptr; std::printf ("OK %d checks\n", checks);
}
