#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Stretch.h"
using namespace orbitchop;

constexpr double kMaxSeconds = 360.0;

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    using B = juce::AudioParameterBool; using F = juce::AudioParameterFloat; using ID = juce::ParameterID;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<B> (ID { "chop", 1 },     "Chop Mode", false));
    l.add (std::make_unique<B> (ID { "padStarts", 1 }, "First Pad Starts", true));
    l.add (std::make_unique<B> (ID { "oneShot", 1 },  "One Shot", true));
    l.add (std::make_unique<B> (ID { "mono", 1 },     "Mono", true));
    l.add (std::make_unique<B> (ID { "snap", 1 },     "Snap to Hits", true));
    using C = juce::AudioParameterChoice;
    juce::StringArray keys { "-" };
    for (int t = 0; t < 12; ++t) for (const char* m : { " major", " minor" }) keys.add (juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }[t] + m);
    l.add (std::make_unique<F> (ID { "pitch", 1 },      "Pitch", juce::NormalisableRange<float> (-24, 24, 1), 0.0f));
    l.add (std::make_unique<F> (ID { "fine", 1 },       "Fine Tune", juce::NormalisableRange<float> (-50, 50, 1), 0.0f));
    l.add (std::make_unique<B> (ID { "keepLength", 1 }, "Keep Length", false));
    l.add (std::make_unique<B> (ID { "keyMatch", 1 },   "Match Key", false));
    l.add (std::make_unique<C> (ID { "sampleKey", 1 },  "Sample Key", keys, 0));
    l.add (std::make_unique<C> (ID { "songKey", 1 },    "Song Key", keys, 0));
    l.add (std::make_unique<C> (ID { "tempo", 1 },      "Tempo", juce::StringArray { "Original", "Follow Logic", "By Hand" }, 0));
    l.add (std::make_unique<F> (ID { "flex", 1 },       "Time Flex", [] { juce::NormalisableRange<float> x (25, 400, 0.1f); x.setSkewForCentre (100); return x; }(), 100.0f));
    l.add (std::make_unique<B> (ID { "velocityOn", 1 }, "Velocity", true));
    l.add (std::make_unique<F> (ID { "velocity", 1 },   "Velocity Amount", juce::NormalisableRange<float> (0, 1), 0.5f));
    l.add (std::make_unique<B> (ID { "keys", 1 },       "16 Level Tune", false));
    l.add (std::make_unique<B> (ID { "repeat", 1 },     "Note Repeat", false));
    l.add (std::make_unique<C> (ID { "division", 1 },   "Repeat Rate", juce::StringArray { "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T" }, 4));
    l.add (std::make_unique<F> (ID { "swing", 1 },      "Swing", juce::NormalisableRange<float> (50, 75, 1), 50.0f));
    l.add (std::make_unique<C> (ID { "vintage", 1 },    "Vintage", juce::StringArray { "Off", "12 bit 40 kHz", "12 bit 26 kHz" }, 0));
    l.add (std::make_unique<F> (ID { "tapMs", 1 },      "Tap Offset", juce::NormalisableRange<float> (0, 80, 1), 10.0f));
    l.add (std::make_unique<F> (ID { "gain", 1 },       "Volume", juce::NormalisableRange<float> (-24, 12, 0.1f), 0.0f));
    return l;
}

OrbitChopProcessor::OrbitChopProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)
          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "PadChop", layout())      // the plug-in's first name; projects are saved under it
{
    lang::system();      // leaves the Mac's language where the MPC script finds it
    for (int i = 0; i < 16; ++i) keyOffsets[(size_t) i] = i - 7;
    formats.registerBasicFormats();
    startTimerHz (30);
}
std::atomic<OrbitChopProcessor*> OrbitChopProcessor::screenOwner { nullptr };
OrbitChopProcessor::~OrbitChopProcessor()
{
    auto* me = this;
    screenOwner.compare_exchange_strong (me, nullptr);
    stopTimer();
    if (cancelWarp != nullptr) *cancelWarp = true;
    warpPool.removeAllJobs (true, 10000);
    pool.removeAllJobs (true, 10000);
}

Settings OrbitChopProcessor::settings() const
{
    Settings s;
    s.chop = get ("chop") > 0.5f; s.padStarts = get ("padStarts") > 0.5f; s.oneShot = get ("oneShot") > 0.5f; s.mono = get ("mono") > 0.5f; s.snap = get ("snap") > 0.5f;
    s.pitch = (float) totalPitch();
    s.velocity = get ("velocityOn") > 0.5f ? get ("velocity") : 0.0f;
    s.tapMs = get ("tapMs"); s.gain = juce::Decibels::decibelsToGain (get ("gain"));
    s.keys = get ("keys") > 0.5f; s.repeat = get ("repeat") > 0.5f; s.division = (int) get ("division"); s.swing = get ("swing") * 0.01f; s.vintage = (int) get ("vintage");
    for (size_t i = 0; i < 16; ++i) s.keyOffsets[i] = keyOffsets[i];
    return s;
}

double OrbitChopProcessor::totalPitch() const { return get ("pitch") + get ("fine") * 0.01f + (get ("keyMatch") > 0.5f ? keyShift.load() : 0.0f); }

void OrbitChopProcessor::set (const char* id, float value)
{
    auto* p = params.getParameter (id);
    p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture();
}

void OrbitChopProcessor::prepareToPlay (double sampleRate, int) { engine.prepare (sampleRate); }

bool OrbitChopProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet(), in = l.getMainInputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (out == mono || out == stereo) && (in.isDisabled() || in == mono || in == stereo);
}

void OrbitChopProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    // The side-chain shares memory with the output, so it is copied before the output is written
    auto side = getBusBuffer (buffer, true, 0);
    auto out  = getBusBuffer (buffer, false, 0);
    const int inChannels = std::min (2, side.getNumChannels());
    float peak = 0;
    for (int c = 0; c < inChannels; ++c) peak = std::max (peak, side.getMagnitude (c, 0, n));
    sidechainConnected = inChannels > 0;
    sidechainLevel = std::max (peak, sidechainLevel.load() * 0.9f);
    listen (side, inChannels, n);

    int count = 0;
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        Event e; e.offset = juce::jlimit (0, n, m.samplePosition);
        if (msg.isNoteOn())          { e.type = Event::noteOn;  e.number = msg.getNoteNumber(); e.value = msg.getVelocity(); }
        else if (msg.isNoteOff())    { e.type = Event::noteOff; e.number = msg.getNoteNumber(); }
        else if (msg.isController()) { e.type = Event::control; e.number = msg.getControllerNumber(); e.value = msg.getControllerValue(); }
        else continue;
        if (e.type != Event::control && e.number <= cmdLast - cmdChop)     // notes 0-9 are commands, not pads
        {
            if (e.type == Event::noteOff) { if (e.number != cmdRepeat - cmdChop) continue; e.value = 0; }    // repeat lasts while held
            e.type = Event::control; e.number += cmdChop;
        }
        if (count < (int) events.size()) events[(size_t) count++] = e;
    }

    if (count > 0) { lastPlayed = juce::Time::getMillisecondCounter(); screenOwner = this; }

    bool playing = false, hasTransport = false;
    double ppq = 0;
    if (wrapperType != wrapperType_Standalone)
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
            {
                hasTransport = true; playing = pos->getIsPlaying();
                if (auto b = pos->getBpm()) if (*b > 0) hostBpm = *b;
                if (auto q = pos->getPpqPosition()) ppq = *q;
            }

    // Work in small pieces so the copy can live on the stack
    constexpr int kPiece = 256;
    float copy[2][kPiece];
    int next = 0;
    auto s = settings();
    s.bpm = hostBpm > 0 ? hostBpm.load() : 120.0; s.hostPlaying = playing;
    for (int start = 0; start < n; start += kPiece)
    {
        const int len = std::min (kPiece, n - start);
        s.ppq = ppq + start * s.bpm / 60.0 / getSampleRate();
        const float* in[2] { copy[0], copy[1] };
        for (int c = 0; c < inChannels; ++c) juce::FloatVectorOperations::copy (copy[c], side.getReadPointer (c, start), len);
        const int first = next;
        while (next < count && (events[(size_t) next].offset < start + len || start + len == n)) { events[(size_t) next].offset -= start; ++next; }
        float* dst[2] {};
        const int outChannels = std::min (2, out.getNumChannels());
        for (int c = 0; c < outChannels; ++c) dst[c] = out.getWritePointer (c, start);
        engine.process (in, inChannels, dst, outChannels, len, events.data() + first, next - first, s, playing, hasTransport);
    }
    midi.clear();
}

//==============================================================================
void OrbitChopProcessor::timerCallback()
{
    const int r = engine.requests.exchange (0);
    if (r & Engine::requestChop)   toggleChop();
    if (r & Engine::requestRecord) toggleRecord();
    if (r & Engine::requestKeys)   set ("keys", get ("keys") > 0.5f ? 0.0f : 1.0f);
    if (const int d = engine.divisionRequest.exchange (-1); d >= 0 && d != (int) get ("division")) set ("division", (float) d);
    engine.snapTappedSlices (settings().snap);
    if (engine.takeRecordingFinished()) saveRecording();
    updateKeys();
    updateWarp();
    engine.collectGarbage();
    if (++ticks % 4 == 0) updateMpcScreen();
}

//============================================================================== key
static analysis::Key keyFromChoice (int c) { analysis::Key k; if (c > 0) { k.tonic = (c - 1) / 2; k.minor = (c - 1) % 2 == 1; k.confidence = 1; } return k; }
analysis::Key OrbitChopProcessor::sampleKey() const
{
    auto k = keyFromChoice ((int) get ("sampleKey"));
    if (! k.valid()) return detectedKey;
    k.cents = detectedKey.cents;                // the tuning is measured even when the key is set by hand
    return k;
}
analysis::Key OrbitChopProcessor::songKey() const { return keyFromChoice ((int) get ("songKey")); }

void OrbitChopProcessor::updateKeys()
{
    const auto from = sampleKey(), to = songKey();
    keyShift = from.valid() && to.valid() ? (float) (analysis::shiftBetween (from, to) - from.cents * 0.01) : 0.0f;

    // 16 level tune: seven notes per octave when a key is known, otherwise semitones. Pad 8 is the original.
    const auto k = get ("keyMatch") > 0.5f && to.valid() ? to : from;
    static constexpr int scales[2][7] { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 } };
    for (int i = 0; i < 16; ++i)
    {
        const int d = i - 7, oct = (int) std::floor (d / 7.0);
        keyOffsets[(size_t) i] = k.valid() ? oct * 12 + scales[k.minor ? 1 : 0][d - oct * 7] : d;
    }

    if (listening)
    {
        AudioPtr done;
        { const juce::SpinLock::ScopedLockType l (listenLock); if (listenBuffer != nullptr && listenBuffer->length >= listenBuffer->capacity()) std::swap (done, listenBuffer); }
        if (done == nullptr) return;
        juce::WeakReference<OrbitChopProcessor> self (this);
        pool.addJob ([self, done]
        {
            const auto found = analysis::findKey (*done);
            juce::MessageManager::callAsync ([self, found]
            {
                if (self == nullptr) return;
                self->listening = false;
                if (! found.valid()) { self->message = tr ("No key found. Try a part with chords or bass."); return; }
                self->set ("songKey", (float) (found.tonic * 2 + (found.minor ? 1 : 0) + 1));
                self->set ("keyMatch", 1);
                self->message = {};
            });
        });
    }
}

void OrbitChopProcessor::listenForKey()
{
    AudioPtr a;
    if (! listening) { a = std::make_shared<Audio>(); a->allocate ((int) (getSampleRate() * 12), getSampleRate()); }
    listening = a != nullptr;
    const juce::SpinLock::ScopedLockType l (listenLock);
    std::swap (a, listenBuffer);
}

void OrbitChopProcessor::listen (const juce::AudioBuffer<float>& side, int channels, int n)
{
    const juce::SpinLock::ScopedTryLockType l (listenLock);
    if (! l.isLocked() || listenBuffer == nullptr || channels == 0) return;
    auto& a = *listenBuffer; int w = a.length;
    if (w == 0 && side.getMagnitude (0, 0, n) < 0.003f) return;         // starts with the music
    for (int i = 0; i < n && w < a.capacity(); ++i, ++w) for (int c = 0; c < 2; ++c) a.ch[c][(size_t) w] = side.getSample (std::min (c, channels - 1), i);
    a.length = w;
}

void OrbitChopProcessor::analyse (AudioPtr a, double knownBpm, BpmFrom source)
{
    knownBpm = usableBpm (knownBpm); detectedKey = {}; bpm = knownBpm; from = source;
    juce::WeakReference<OrbitChopProcessor> self (this);
    pool.addJob ([self, a, knownBpm]
    {
        const auto key = analysis::findKey (*a);
        const double tempo = knownBpm > 0 ? knownBpm : analysis::findTempo (*a);
        juce::MessageManager::callAsync ([self, a, key, tempo] { if (self != nullptr && self->engine.snapshot().audio == a) { self->detectedKey = key; self->bpm = tempo; } });
    });
}

//============================================================================== length
double OrbitChopProcessor::lengthRatio() const
{
    double r = tempoMode() == byHand ? get ("flex") * 0.01 : 1.0;
    const double host = hostBpm;
    if (tempoMode() == followLogic && bpm >= 1 && host >= 1 && host <= 1000)      // also false for NaN
    {
        double t = bpm / host;
        while (t > 1.42) t *= 0.5;              // 70 and 140 count as the same tempo
        while (t < 0.71) t *= 2.0;
        r *= t;
    }
    return std::isfinite (r) ? juce::jlimit (0.125, 8.0, r) : 1.0;
}

void OrbitChopProcessor::updateWarp()
{
    const auto v = engine.snapshot();
    if (v.audio == nullptr || v.length == 0 || v.recording || v.armed) { warpSource = nullptr; return; }
    const double semis = keepsLength() ? totalPitch() : 0.0, ratio = lengthRatio();
    if (v.audio != warpSource) { warpSource = v.audio; warpSemis = 0; warpRatio = 1; settled = 0; if (cancelWarp != nullptr) *cancelWarp = true; rendering = false; }
    auto same = [] (double a, double b) { return std::abs (a - b) < 0.0005; };
    if (! same (semis, wantSemis) || ! same (ratio, wantRatio)) { wantSemis = semis; wantRatio = ratio; settled = 0; return; }
    if (same (semis, warpSemis) && same (ratio, warpRatio)) return;
    if (++settled < 4) return;                  // wait until the knob stops moving

    if (cancelWarp != nullptr) *cancelWarp = true;
    warpSemis = semis; warpRatio = ratio;
    if (same (semis, 0) && same (ratio, 1)) { engine.setWarp ({}); rendering = false; return; }
    auto stop = cancelWarp = std::make_shared<std::atomic<bool>> (false);
    rendering = true;
    juce::WeakReference<OrbitChopProcessor> self (this);
    warpPool.addJob ([self, stop, a = v.audio, semis, ratio]
    {
        Warp w; w.source = a.get(); w.semis = semis; w.ratio = ratio;
        try { w.audio = stretch (*a, semis, ratio, *stop); } catch (const std::bad_alloc&) {}      // reported below
        juce::MessageManager::callAsync ([self, stop, w, a]
        {
            if (self == nullptr || *stop) return;
            self->rendering = false;
            if (w.audio != nullptr) self->engine.setWarp (w); else self->message = tr ("The pitch could not be processed");
        });
    });
}

void OrbitChopProcessor::updateMpcScreen()
{
    const auto v = engine.snapshot();
    if (v.armed || v.recording) screenOwner = this;
    if (screenOwner.load() != this) return;
    if (v.armed || v.recording || v.playing || juce::Time::getMillisecondCounter() - lastPlayed.load() < 3000)
        mpc.show (MpcScreen::render (v, settings().chop, get ("keys") > 0.5f, totalPitch(), get ("padStarts") > 0.5f, isWarped()));
}

void OrbitChopProcessor::toggleChop()
{
    set ("chop", get ("chop") > 0.5f ? 0.0f : 1.0f);
}

void OrbitChopProcessor::toggleRecord()
{
    const auto v = engine.snapshot();
    if (v.armed || v.recording) { engine.stopRecording(); return; }
    engine.arm (kMaxSeconds);
    sourceFile = juce::File();
    message = {};
}

juce::File OrbitChopProcessor::folder (const juce::String& name)
{
    auto f = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("OrbitChop").getChildFile (name);
    f.createDirectory();
    return f;
}

bool OrbitChopProcessor::writeWav (const juce::File& file, const float* const* ch, int n, double rate)
{
    if (n <= 0) return false;
    juce::AudioBuffer<float> b (const_cast<float* const*> (ch), 2, n);
    file.deleteFile();
    auto stream = file.createOutputStream();
    if (stream == nullptr) return false;
    std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (stream.get(), rate, 2, 24, {}, 0));
    if (w == nullptr) return false;
    stream.release();
    return w->writeFromAudioSampleBuffer (b, 0, n);
}

void OrbitChopProcessor::saveRecording()
{
    const auto v = engine.snapshot();
    if (v.audio == nullptr || v.length < (int) (v.audio->rate * 0.05)) { message = tr ("Nothing was recorded"); return; }
    const auto file = folder ("Recordings").getNonexistentChildFile ("Chop " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S"), ".wav", false);
    sourceFile = file;
    analyse (v.audio, hostBpm, hostBpm > 0 ? project : detected);                 // it came out of this project, so the tempo is known
    juce::WeakReference<OrbitChopProcessor> self (this);
    pool.addJob ([self, a = v.audio, file, n = v.length]
    {
        const float* ch[2] { a->ch[0].data(), a->ch[1].data() };
        const bool ok = writeWav (file, ch, n, a->rate);
        juce::MessageManager::callAsync ([self, ok, file] { if (self != nullptr) self->message = ok ? tr ("Saved") + ": " + file.getFileName() : tr ("The recording could not be saved"); });
    });
}

void OrbitChopProcessor::load (const juce::File& file, std::vector<Slice> slices, double knownBpm, BpmFrom source)
{
    sourceFile = file;
    message = tr ("Loading...");
    juce::WeakReference<OrbitChopProcessor> self (this);
    pool.addJob ([this, self, file, slices, knownBpm, source]
    {
        AudioPtr a; bool cut = false;
        try
        {
        std::unique_ptr<juce::AudioFormatReader> r { formats.createReaderFor (file) };
        if (r != nullptr && r->sampleRate >= 8000 && r->sampleRate <= 384000)       // the header may say anything
        {
            auto length = r->lengthInSamples;
            const auto type = r->getFormatName();
            if (type.startsWith ("WAV") || type.startsWith ("AIFF"))                // uncompressed: no longer than the file itself
                length = std::min (length, file.getSize() * 8 / std::max (1, (int) (r->bitsPerSample * r->numChannels)));
            const auto limit = (juce::int64) (std::min (r->sampleRate, 192000.0) * kMaxSeconds);
            const int n = (int) juce::jlimit ((juce::int64) 0, limit, length);
            cut = length > limit;
            juce::AudioBuffer<float> b (2, std::max (1, n));
            b.clear();
            if (n > 0 && r->read (&b, 0, n, 0, true, true))
            {
                a = std::make_shared<Audio>();
                a->allocate (n, r->sampleRate);
                for (int c = 0; c < 2; ++c) std::copy_n (b.getReadPointer (c), n, a->ch[c].begin());
                for (int i = 0; i < n; ++i) a->addPeak (i);
                a->length = n;
            }
        }
        }
        catch (const std::bad_alloc&) { a = nullptr; }                              // shown as "Cannot read this file"
        juce::MessageManager::callAsync ([self, a, file, slices, cut, knownBpm, source]
        {
            if (self == nullptr || self->sourceFile != file) return;
            if (a == nullptr) { self->message = (file.existsAsFile() ? tr ("Cannot read this file") : tr ("File not found")) + ": " + file.getFullPathName(); return; }
            self->engine.setAudio (a, slices);
            self->analyse (a, knownBpm, source);
            self->message = cut ? tr ("Only the first 6 minutes were loaded") : juce::String();
        });
    });
}

void OrbitChopProcessor::autoChop (float sensitivity)
{
    const auto v = engine.snapshot();
    if (v.audio != nullptr && v.length > 0 && ! v.recording) engine.setSlices (onset::find (*v.audio, sensitivity));
}
void OrbitChopProcessor::equalChop (int parts)
{
    const auto v = engine.snapshot();
    std::vector<int> p;
    for (int i = 0; i < parts; ++i) p.push_back ((int) ((juce::int64) v.length * i / parts));
    if (v.length > 0 && ! v.recording) engine.setSlices (p);
}

juce::StringArray OrbitChopProcessor::exportSlices()
{
    juce::StringArray files;
    const auto v = engine.snapshot();
    if (v.audio == nullptr || v.count == 0 || v.recording) return files;
    const auto base = sourceFile == juce::File() ? juce::String ("Chop") : sourceFile.getFileNameWithoutExtension();
    const auto dir = folder ("Slices").getNonexistentChildFile (juce::File::createLegalFileName (base), "", true);
    dir.createDirectory();
    for (int i = 0; i < v.count; ++i)
    {
        const auto f = dir.getChildFile (juce::File::createLegalFileName (base) + " " + juce::String (i + 1).paddedLeft ('0', 2) + ".wav");
        const auto sound = Engine::bounce (v, engine.currentWarp(), i, settings());      // with pitch, length and pad settings
        const float* ch[2] { sound[0].data(), sound[1].data() };
        if (writeWav (f, ch, (int) sound[0].size(), v.audio->rate)) files.add (f.getFullPathName());
    }
    message = files.size() == v.count ? juce::String (files.size()) + " " + tr ("chops saved") + ": " + dir.getFileName() : tr ("The chops could not be saved");
    return files;
}

//==============================================================================
void OrbitChopProcessor::getStateInformation (juce::MemoryBlock& block)
{
    auto state = params.copyState();
    state.removeChild (state.getChildWithName ("Chops"), nullptr);
    juce::ValueTree chops ("Chops");
    chops.setProperty ("file", sourceFile.getFullPathName(), nullptr);
    const auto v = engine.snapshot();
    juce::StringArray list;
    for (int i = 0; i < v.count; ++i) 
    {
        const auto& x = v.slices[(size_t) i];
        juce::StringArray f { juce::String (x.start), juce::String (x.end) };
        for (float y : { x.tune, x.levelDb, x.pan, x.cutoff, x.reso, x.attackMs, x.releaseMs, x.reverse ? 1.0f : 0.0f }) f.add (juce::String (y, 4));
        list.add (f.joinIntoString (":"));
    }
    chops.setProperty ("version", 3, nullptr);
    chops.setProperty ("bpmFrom", (int) from, nullptr);
    chops.setProperty ("bpm", bpm, nullptr);
    chops.setProperty ("slices", list.joinIntoString (" "), nullptr);
    state.appendChild (chops, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, block);
}

void OrbitChopProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType (params.state.getType())) return;
    const auto chops = state.getChildWithName ("Chops");
    const juce::String path = chops["file"];
    std::vector<Slice> slices;
    for (auto& t : juce::StringArray::fromTokens (chops["slices"].toString(), " ", ""))
    {
        const auto f = juce::StringArray::fromTokens (t, ":", "");
        if (f.size() < 2) continue;
        Slice x; x.start = f[0].getIntValue(); x.end = f[1].getIntValue();
        if (f.size() >= 10)
        {
            float* to[] { &x.tune, &x.levelDb, &x.pan, &x.cutoff, &x.reso, &x.attackMs, &x.releaseMs };
            for (int k = 0; k < 7; ++k) *to[k] = f[k + 2].getFloatValue();
            x.reverse = f[9].getFloatValue() > 0.5f;
        }
        slices.push_back (x);
    }
    state.removeChild (chops, nullptr);
    for (int i = state.getNumChildren(); --i >= 0;)              // a setting that is not a number goes back to its default
        if (const auto c = state.getChild (i); c.hasProperty ("value") && ! std::isfinite ((double) c["value"])) state.removeChild (i, nullptr);
    auto old = [&state] (const char* id, double otherwise) { const auto c = state.getChildWithProperty ("id", id); return c.isValid() ? (double) c["value"] : otherwise; };
    const bool followed = old ("follow", 0) > 0.5, flexed = std::abs (old ("flex", 100) - 100) > 0.05;
    params.replaceState (state);
    if ((int) chops["version"] < 3) set ("tempo", followed ? 1.0f : flexed ? 2.0f : 0.0f);      // two controls became one
    if ((int) chops["version"] < 2)              // earlier builds saved these as defaults nobody chose
    {
        set ("keepLength", 0); set ("velocity", 0.5f);
    }
    if (path.isNotEmpty() && juce::File::isAbsolutePath (path)) 
    {
        const int source = chops.getProperty ("bpmFrom", (int) detected);
        load (juce::File (path), slices, chops["bpm"], source >= unknown && source <= typed ? (BpmFrom) source : detected);
    }
}

juce::AudioProcessorEditor* OrbitChopProcessor::createEditor() { return new OrbitChopEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()     { return new OrbitChopProcessor(); }
