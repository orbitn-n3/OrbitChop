// OrbitChop engine: capture or preview audio, chop it by tapping pads, play the chops.
// Plain C++ so it can be tested without a host.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

namespace orbitchop
{
constexpr int kMaxSlices = 64;     // four banks of 16 pads
constexpr int kFirstNote = 36;     // C1 = pad 1
constexpr int kPeakHop   = 256;    // samples per overview peak

struct Audio
{
    std::vector<float> ch[2];
    std::vector<float> peaks;
    std::atomic<int> length { 0 };
    double rate = 44100.0;

    void allocate (int samples, double r)
    {
        rate = r;
        for (auto& c : ch) c.assign ((size_t) samples, 0.0f);
        peaks.assign ((size_t) (samples / kPeakHop + 1), 0.0f);
        length = 0;
    }
    int capacity() const { return (int) ch[0].size(); }
    void addPeak (int i)
    {
        auto& p = peaks[(size_t) (i / kPeakHop)];
        p = std::max (p, std::max (std::abs (ch[0][(size_t) i]), std::abs (ch[1][(size_t) i])));
    }
};
using AudioPtr = std::shared_ptr<Audio>;

struct Slice
{
    int  start = 0;
    int  end   = -1;        // -1: up to the next slice
    bool rough = false;     // tapped, not yet snapped to an onset

    // pad settings
    float tune = 0, levelDb = 0, pan = 0;           // semitones, dB, -1..1
    float cutoff = 1, reso = 0;                     // 0..1; cutoff 1 = filter off
    float attackMs = 0, releaseMs = 0;
    bool  reverse = false;
    int endOr (int next) const { return end > start ? end : next; }

    // Saved projects can be damaged: brings every value back to something playable
    void sanitise (int length)
    {
        auto fix = [] (float& x, float lo, float hi, float otherwise) { x = std::isfinite (x) ? std::clamp (x, lo, hi) : otherwise; };
        fix (tune, -48, 48, 0); fix (levelDb, -60, 24, 0); fix (pan, -1, 1, 0); fix (cutoff, 0, 1, 1); fix (reso, 0, 1, 0);
        fix (attackMs, 0, 10000, 0); fix (releaseMs, 0, 10000, 0);
        start = std::clamp (start, 0, std::max (0, length - 1));
        end = end > start ? std::min (end, length) : -1;
        if (end <= start) end = -1;
    }
};

// The whole sample re-rendered at another pitch and/or tempo
struct Warp { AudioPtr audio; const Audio* source = nullptr; double ratio = 1, semis = 0; };   // ratio: output length / input length

// Commands from the MPC Studio script: control changes, or notes 0-9 (velocity = value)
enum Command { cmdChop = 102, cmdPlay, cmdRecord, cmdTrimStart, cmdTrimEnd, cmdDelete, cmdRepeat, cmdDivision, cmdKeys, cmdTune, cmdLast = cmdTune };

struct Event { int offset = 0; enum Type { noteOn, noteOff, control } type = noteOn; int number = 0; int value = 0; };

struct Settings
{
    bool  padStarts = true;                 // chop mode: the first pad hit starts the music
    bool  chop = false, oneShot = true, mono = true, snap = true;
    float pitch = 0.0f, velocity = 0.5f, tapMs = 10.0f, gain = 1.0f;    // pitch: everything together, in semitones
    bool  keys = false;                     // the 16 pads play the selected chop at 16 pitches
    std::array<int, 16> keyOffsets { -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8 };   // pad 8 = original
    int   vintage = 0;                      // 1: MPC60 style, 2: SP-1200 style
    bool  repeat = false; int division = 4; float swing = 0.5f;
    double bpm = 120, ppq = 0; bool hostPlaying = false;
};
// Note repeat steps in quarter notes: 1/4 1/4T 1/8 1/8T 1/16 1/16T 1/32 1/32T
constexpr std::array<double, 8> kDivisions { 1.0, 2.0 / 3, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125, 1.0 / 12 };

//==============================================================================
namespace onset
{
    struct Level { float all = 0, high = 0; };       // whole band, and what changes quickly (sticks, plucks, consonants)
    inline Level energy (const Audio& a, int from, int to)
    {
        from = std::max (0, from); to = std::min (to, a.length.load());
        if (to <= from) return {};
        Level e; const auto &l = a.ch[0], &r = a.ch[1];
        for (int i = from; i < to; ++i)
        {
            const float m = l[(size_t) i] + r[(size_t) i], q = i > 1 ? m - 2 * (l[(size_t) i - 1] + r[(size_t) i - 1]) + l[(size_t) i - 2] + r[(size_t) i - 2] : 0.0f;
            e.all += m * m; e.high += q * q;
        }
        e.all /= (float) (to - from); e.high /= (float) (to - from);
        return e;
    }
    // Rise in dB around sample p: the 5 ms after it against the 12 ms before it.
    // A hit under sustained chords hardly changes the level, but it stands out in the quick changes.
    inline float rise (const Audio& a, int p)
    {
        const int post = (int) (a.rate * 0.005), pre = (int) (a.rate * 0.012);
        const float floor = 1.0e-7f;
        const auto x = energy (a, p, p + post);
        if (x.all < 1.0e-5f) return 0.0f;
        const auto y = energy (a, p - pre, p);
        const float full = 10.0f * std::log10 ((x.all + floor) / (y.all + floor));
        const float high = x.high > 1.0e-6f ? 10.0f * std::log10 ((x.high + floor) / (y.high + floor)) : 0.0f;
        return std::max (full, 0.8f * high);
    }
    // Refine a coarse position to where the level first jumps
    inline int refine (const Audio& a, int p)
    {
        const int hop = std::max (1, (int) (a.rate * 0.0005)), span = (int) (a.rate * 0.006);
        int best = p; float bestRise = -1.0f;
        for (int q = std::max (0, p - span); q <= std::min (a.length.load() - 1, p + span); q += hop)
            if (const float r = rise (a, q); r > bestRise) { bestRise = r; best = q; }
        return std::max (0, best - hop);        // keep the very first edge of the hit
    }
    inline int snap (const Audio& a, int tapped, double beforeMs = 70.0, double afterMs = 35.0)
    {
        const int hop = std::max (1, (int) (a.rate * 0.002));
        const int before = (int) (a.rate * beforeMs * 0.001), after = (int) (a.rate * afterMs * 0.001);
        int best = -1; float bestScore = 0.0f;
        for (int q = std::max (0, tapped - before); q <= std::min (a.length.load() - 1, tapped + after); q += hop)
        {
            const float r = rise (a, q);
            if (r < 6.0f) continue;
            const float d = (float) std::abs (q - tapped) / (float) (q < tapped ? before : after);
            const float score = std::min (r, 40.0f) * (1.0f - 0.5f * d);
            if (score > bestScore) { bestScore = score; best = q; }
        }
        return best < 0 ? tapped : refine (a, best);
    }
    // sensitivity 0..1; returns at most maxCount positions in time order
    inline std::vector<int> find (const Audio& a, float sensitivity, int maxCount = kMaxSlices)
    {
        const int hop = std::max (1, (int) (a.rate * 0.004)), len = a.length.load();
        const int gap = std::max (1, (int) (a.rate * 0.09) / hop);
        const float threshold = 14.0f - 10.0f * sensitivity;
        std::vector<float> r;
        for (int p = 0; p < len; p += hop) r.push_back (rise (a, p));
        std::vector<std::pair<float, int>> hits;
        for (int i = 0; i < (int) r.size(); ++i)
        {
            if (r[(size_t) i] < threshold) continue;
            bool top = true;
            for (int k = std::max (0, i - gap); k <= std::min ((int) r.size() - 1, i + gap) && top; ++k)
                top = r[(size_t) k] < r[(size_t) i] || (r[(size_t) k] == r[(size_t) i] && k >= i);
            if (top) hits.push_back ({ r[(size_t) i], refine (a, i * hop) });
        }
        std::sort (hits.begin(), hits.end(), [] (auto& x, auto& y) { return x.first > y.first; });
        if ((int) hits.size() > maxCount) hits.resize ((size_t) maxCount);
        std::vector<int> out;
        for (auto& h : hits) out.push_back (h.second);
        std::sort (out.begin(), out.end());
        return out;
    }
}

//==============================================================================
class Engine
{
public:
    // What the UI needs, copied under the lock
    struct Snapshot
    {
        AudioPtr audio;
        std::array<Slice, kMaxSlices> slices;
        int  count = 0, selected = -1, length = 0;
        bool playing = false, armed = false, recording = false;
        double position = 0;
        std::array<bool, kMaxSlices> sounding {};
        bool repeating = false, warped = false;
        int endOf (int i) const { return endOfSlice (slices, count, i, length); }
    };

    void prepare (double sampleRate)
    {
        const Guard g (*this);
        rate = sampleRate;
        for (auto& v : voices) v.active = false;
        pendingCount = heldCount = 0; repeatHeld = false;
    }

    //================================================================ audio thread
    // in may be null (no side-chain). Output is overwritten.
    void process (const float* const* in, int inChannels, float* const* out, int outChannels, int n,
                  const Event* events, int numEvents, const Settings& s, bool hostPlaying, bool hostHasTransport)
    {
        for (int c = 0; c < outChannels; ++c) std::fill (out[c], out[c] + n, 0.0f);

        if (! tryLockBriefly())        // never lose a tap: keep the events for the next block
        {
            for (int i = 0; i < numEvents && pendingCount < (int) pending.size(); ++i) pending[(size_t) pendingCount++] = events[i];
            return;
        }
        const int late = pendingCount;
        pendingCount = 0;
        for (int i = 0; i < late; ++i) { auto e = pending[(size_t) i]; handle (e, s, 0); }

        if (armed && ! recording && (hostPlaying || ! hostHasTransport)) { recording = true; armed = false; }
        if (recording && hostHasTransport && ! hostPlaying) finishRecording();

        int done = 0;
        for (int i = 0; i <= numEvents; ++i)
        {
            const int until = i < numEvents ? std::clamp (events[i].offset, done, n) : n;
            while (done < until)
            {
                const int tick = nextRepeat (s, done, until);           // fires repeats that are due now
                advance (in, inChannels, out, outChannels, done, tick - done, s);
                done = tick;
            }
            if (i < numEvents) handle (events[i], s, done);
        }
        if (s.vintage > 0) age (out, outChannels, n, s.vintage);
        unlock();
    }

    //================================================================ message thread
    Snapshot snapshot()
    {
        const Guard g (*this);
        Snapshot r;
        r.audio = audio; r.slices = slices; r.count = count; r.selected = selected;
        r.length = audio ? audio->length.load() : 0;
        r.playing = playing; r.armed = armed; r.recording = recording;
        r.repeating = repeatHeld; r.warped = warp.audio != nullptr;
        r.position = recording ? (double) r.length : position;
        for (auto& v : voices) if (v.active && ! v.releasing && v.slice < kMaxSlices) r.sounding[(size_t) v.slice] = true;
        return r;
    }

    void setAudio (AudioPtr a, const std::vector<Slice>& newSlices = {})
    {
        {
            const Guard g (*this);
            audio.swap (a);
            stopEverything();
            warp = {}; oldWarp = {};
            count = 0;
            for (auto& s : newSlices) if (count < kMaxSlices) { slices[(size_t) count] = s; slices[(size_t) count++].sanitise (lengthLocked()); }
            std::stable_sort (slices.begin(), slices.begin() + count, [] (const Slice& x, const Slice& y) { return x.start < y.start; });
            selected = count > 0 ? 0 : -1;
        }                               // the old audio is freed here, outside the lock
    }

    void setWarp (Warp w)
    {
        Warp dead;
        {
            const Guard g (*this);
            if (w.audio != nullptr && w.source != audio.get()) return;
            dead = oldWarp;
            for (auto& v : voices) if (v.active && dead.audio != nullptr && v.src == dead.audio.get()) v.active = false;
            oldWarp = warp; warp = std::move (w);
            previewEnv = 0;             // fade in again instead of clicking
        }
    }
    void collectGarbage()
    {
        Warp dead;
        const Guard g (*this);
        for (auto& v : voices) if (v.active && v.src == oldWarp.audio.get()) return;
        std::swap (dead, oldWarp);
        trash = std::move (dead);       // freed by the next call, never while the audio thread waits
    }
    Warp currentWarp() { const Guard g (*this); return warp; }
    void editSlice (int i, const std::function<void (Slice&)>& f) { const Guard g (*this); if (i >= 0 && i < count) { const auto k = slices[(size_t) i]; f (slices[(size_t) i]); slices[(size_t) i].start = k.start; slices[(size_t) i].end = k.end; slices[(size_t) i].rough = k.rough; } }

    // Plays one chop exactly as the pads would and returns it (for export)
    static std::array<std::vector<float>, 2> bounce (const Snapshot& v, Warp w, int i, Settings s)
    {
        Engine e; e.prepare (v.audio->rate); e.audio = v.audio; e.slices = v.slices; e.count = v.count; e.warp = std::move (w);
        s.chop = s.keys = s.repeat = false; s.oneShot = true; s.velocity = 0; s.gain = 1;
        std::array<std::vector<float>, 2> r;
        std::array<float, 256> l, rr; float* out[2] { l.data(), rr.data() };
        Event on; on.number = kFirstNote + i; on.value = 127;
        for (int guard = 0; guard < 200000; ++guard)
        {
            e.process (nullptr, 0, out, 2, 256, &on, guard == 0 ? 1 : 0, s, false, false);
            r[0].insert (r[0].end(), l.begin(), l.end()); r[1].insert (r[1].end(), rr.begin(), rr.end());
            if (std::none_of (e.voices.begin(), e.voices.end(), [] (auto& x) { return x.active; })) break;
        }
        size_t n = r[0].size(); while (n > 1 && r[0][n - 1] == 0.0f && r[1][n - 1] == 0.0f) --n;
        r[0].resize (n); r[1].resize (n);
        return r;
    }

    void arm (double seconds)           // allocates, so message thread only
    {
        auto a = std::make_shared<Audio>();
        double r; { const Guard g (*this); r = rate; }
        a->allocate ((int) (seconds * r), r);
        setAudio (a);
        const Guard g (*this);
        armed = true;
    }
    void stopRecording()  { const Guard g (*this); armed = false; if (recording) finishRecording(); }
    bool takeRecordingFinished() { return recordingFinished.exchange (false); }

    void setPlaying (bool p) { const Guard g (*this); setPlayingLocked (p); }
    void seek (double p)     { const Guard g (*this); position = std::clamp (p, 0.0, (double) lengthLocked()); }

    void setSlices (const std::vector<int>& starts)
    {
        const Guard g (*this);
        killVoices(); count = 0;
        for (int p : starts) insert (p, false);
        selected = count > 0 ? 0 : -1;
    }
    int  addSlice (int p)      { const Guard g (*this); return insert (p, false); }
    void removeSlice (int i)   { const Guard g (*this); removeLocked (i); }
    void removeNewest()        { const Guard g (*this); if (newest >= 0) removeLocked (newest); else removeLocked (count - 1); }
    void clearSlices()         { const Guard g (*this); killVoices(); count = 0; selected = newest = -1; if (! playing) position = 0; }
    void select (int i)        { const Guard g (*this); if (i >= 0 && i < count) selected = i; }
    void moveStart (int i, int p) { const Guard g (*this); moveStartLocked (i, p); }
    void moveEnd   (int i, int p) { const Guard g (*this); moveEndLocked (i, p); }
    void trigger (int i, bool down, const Settings& s)
    {
        const Guard g (*this);
        if (down) startVoice (i, 100, kFirstNote + i, s); else if (! s.oneShot) releaseNote (kFirstNote + i);
    }

    // Snap freshly tapped slices to nearby hits once enough audio after them exists
    void snapTappedSlices (bool enabled)
    {
        AudioPtr a; std::array<Slice, kMaxSlices> copy; int n; bool rec;
        { const Guard g (*this); a = audio; copy = slices; n = count; rec = recording; }
        if (! a) return;
        for (int i = 0; i < n; ++i)
        {
            const auto& s = copy[(size_t) i];
            if (! s.rough || (rec && s.start + (int) (a->rate * 0.045) > a->length.load())) continue;
            const int p = enabled ? onset::snap (*a, s.start) : s.start;
            const Guard g (*this);
            if (audio != a) return;
            for (int k = 0; k < count; ++k)
                if (slices[(size_t) k].rough && slices[(size_t) k].start == s.start)
                {
                    slices[(size_t) k].rough = false;
                    moveStartLocked (k, p);
                    break;
                }
        }
    }

    std::atomic<int> requests { 0 };    // bit per command that must run on the message thread
    static constexpr int requestChop = 1, requestRecord = 2, requestKeys = 4;
    std::atomic<int> divisionRequest { -1 };

    static int endOfSlice (const std::array<Slice, kMaxSlices>& s, int count, int i, int length)
    {
        if (i < 0 || i >= count) return 0;
        const auto& x = s[(size_t) i];
        if (x.end > x.start) return std::min (x.end, length);
        return i + 1 < count ? s[(size_t) i + 1].start : length;
    }

private:
    struct Voice
    {
        bool active = false, releasing = false, reverse = false;
        int slice = 0, note = 0, end = 0;               // end: where to stop, in src samples
        const Audio* src = nullptr;
        double pos = 0, inc = 0;
        float gain[2] { 0, 0 }, env = 0, up = 1, down = 1, choke = 1, tail = 0;
        float g = 0, k = 1, z[2][2] {};                 // low-pass, off when g is 0
        void cut() { releasing = true; down = choke; }  // stop now, without a click
    };
    struct Held { int note = -1, velocity = 0; };

    struct Guard
    {
        explicit Guard (Engine& en) : e (en) { while (e.flag.test_and_set (std::memory_order_acquire)) std::this_thread::yield(); }
        ~Guard() { e.unlock(); }
        Engine& e;
    };
    void unlock() { flag.clear (std::memory_order_release); }
    bool tryLockBriefly()
    {
        for (int i = 0; i < 4000; ++i) if (! flag.test_and_set (std::memory_order_acquire)) return true;
        return false;
    }

    int lengthLocked() const { return audio ? audio->length.load() : 0; }

    void setPlayingLocked (bool p)
    {
        if (p && (! audio || recording || armed)) return;
        if (p && position >= lengthLocked() - 1) position = 0;
        if (p) killVoices();
        playing = p;
    }
    void killVoices() { for (auto& v : voices) if (v.active) v.cut(); }
    void stopEverything()
    {
        for (auto& v : voices) v.active = false;
        playing = armed = recording = false; position = 0; newest = -1; previewEnv = 0; heldCount = 0;
    }
    void finishRecording() { recording = false; position = 0; recordingFinished = true; }

    int insert (int p, bool rough)
    {
        p = std::clamp (p, 0, std::max (0, lengthLocked() - 1));
        const int minGap = audio ? (int) (audio->rate * 0.02) : 0;
        if (count >= kMaxSlices || ! audio) return -1;
        int i = 0;
        while (i < count && slices[(size_t) i].start < p) ++i;
        if ((i < count && slices[(size_t) i].start - p < minGap) || (i > 0 && p - slices[(size_t) i - 1].start < minGap)) return -1;
        for (int k = count; k > i; --k) slices[(size_t) k] = slices[(size_t) k - 1];
        slices[(size_t) i] = {};
        slices[(size_t) i].start = p; slices[(size_t) i].rough = rough;
        ++count; selected = newest = i;
        return i;
    }
    void removeLocked (int i)
    {
        if (i < 0 || i >= count) return;
        for (int k = i; k + 1 < count; ++k) slices[(size_t) k] = slices[(size_t) k + 1];
        --count; newest = -1;
        selected = count == 0 ? -1 : std::min (i, count - 1);
    }
    void moveStartLocked (int i, int p)
    {
        if (i < 0 || i >= count) return;
        const int gap = 32;
        const int lo = i > 0 ? slices[(size_t) i - 1].start + gap : 0;
        const int hi = endOfSlice (slices, count, i, lengthLocked()) - gap;
        if (hi >= lo) slices[(size_t) i].start = std::clamp (p, lo, hi);
    }
    void moveEndLocked (int i, int p)
    {
        if (i < 0 || i >= count) return;
        const int len = lengthLocked(), lo = slices[(size_t) i].start + 32;
        if (lo < len) slices[(size_t) i].end = std::clamp (p, lo, len);
    }

    void startVoice (int i, int velocity, int note, const Settings& s, float extra = 0)
    {
        if (i < 0 || i >= count || ! audio) return;
        if (! s.keys) selected = i;
        Voice* target = nullptr;
        for (auto& v : voices)
        {
            if (v.active && (s.mono || v.note == note)) v.cut();
            if (! v.active && target == nullptr) target = &v;
        }
        if (target == nullptr) target = &*std::min_element (voices.begin(), voices.end(), [] (auto& a, auto& b) { return a.env < b.env; });

        const auto& sl = slices[(size_t) i];
        const bool warped = warpReady();
        const double ratio = warped ? warp.ratio : 1.0;
        // Whatever the warp does not contain (or while it is still being rendered) is done by resampling
        const double semis = sl.tune + extra + s.pitch - (warped ? warp.semis : 0.0);
        Voice v;
        v.active = true; v.slice = i; v.note = note; v.reverse = sl.reverse;
        v.src = warped ? warp.audio.get() : audio.get();
        v.inc = v.src->rate / rate * std::exp2 (semis / 12.0);
        const double limit = v.src->length.load();
        const double a = std::min (limit, sl.start * ratio), b = std::min (limit, endOfSlice (slices, count, i, lengthLocked()) * ratio);
        v.pos = v.reverse ? std::max (a, b - 1) : a;
        v.end = (int) (v.reverse ? a : b);
        const float ms = (float) (rate * 0.001);
        v.up = 1.0f / std::max (1.0f, ms * std::max (1.0f, sl.attackMs));
        v.choke = 1.0f / (ms * 5.0f);
        v.tail = ms * std::max (5.0f, sl.releaseMs);
        v.down = 1.0f / v.tail;
        const float g = (1.0f - s.velocity + s.velocity * (float) velocity / 127.0f) * std::pow (10.0f, sl.levelDb / 20.0f);
        v.gain[0] = g * std::min (1.0f, 1.0f - sl.pan); v.gain[1] = g * std::min (1.0f, 1.0f + sl.pan);
        if (sl.cutoff < 0.995f)
        {
            const double hz = std::min (60.0 * std::exp2 (8.4 * sl.cutoff), rate * 0.45);
            v.g = (float) std::tan (3.14159265358979 * hz / rate); v.k = 2.0f - 1.9f * std::clamp (sl.reso, 0.0f, 1.0f);
        }
        *target = v;
    }
    void releaseNote (int note) { for (auto& v : voices) if (v.active && v.note == note) v.releasing = true; }

    void playPad (int note, int velocity, const Settings& s)
    {
        const int pad = note - kFirstNote;
        if (s.keys) startVoice (selected, velocity, note, s, (float) s.keyOffsets[(size_t) (pad % 16)]);
        else        startVoice (pad, velocity, note, s);
    }

    //---------------------------------------------------------------- note repeat
    static double stepPos (long long k, double d, double swing) { return (double) k * d + (k % 2 != 0 ? (swing - 0.5) * 2.0 * d : 0.0); }
    int nextRepeat (const Settings& s, int from, int until)
    {
        const bool on = s.repeat || repeatHeld;
        const double perSample = std::max (1.0, s.bpm) / 60.0 / rate;
        if (! on || heldCount == 0) { freePpq = 0; lastStep = kNoStep; return until; }
        const double d = kDivisions[(size_t) std::clamp (s.division, 0, 7)], now = s.hostPlaying ? s.ppq + from * perSample : freePpq;
        if (s.division != lastDivision || s.hostPlaying != lastHost || (lastStep != kNoStep && std::abs (stepPos (lastStep, d, s.swing) - now) > 2.5 * d)) lastStep = kNoStep;   // loop jump
        lastDivision = s.division; lastHost = s.hostPlaying;
        long long k = (long long) std::floor (now / d) - 1;
        while (stepPos (k, d, s.swing) < now - perSample * 0.75 || (lastStep != kNoStep && k <= lastStep)) ++k;
        int at = from + std::max (0, (int) std::ceil ((stepPos (k, d, s.swing) - now) / perSample - 0.25));
        if (at <= from)
        {
            for (int i = 0; i < heldCount; ++i) playPad (held[(size_t) i].note, held[(size_t) i].velocity, s);
            lastStep = k; ++k;
            at = from + std::max (1, (int) std::ceil ((stepPos (k, d, s.swing) - now) / perSample - 0.25));
        }
        at = std::min (at, until);
        freePpq = now + (at - from) * perSample;
        return at;
    }

    void handle (const Event& e, const Settings& s, int)
    {
        if (e.type == Event::control)
        {
            const int ticks = e.value - 64;
            const int step = audio ? (int) (audio->rate * 0.002) : 0;       // 2 ms per jog click
            switch (e.number)
            {
                case cmdTrimStart: if (selected >= 0) moveStartLocked (selected, slices[(size_t) selected].start + ticks * step); break;
                case cmdTrimEnd:   if (selected >= 0) moveEndLocked (selected, endOfSlice (slices, count, selected, lengthLocked()) + ticks * step); break;
                case cmdChop:      if (e.value > 0) requests.fetch_or (requestChop); break;
                case cmdRecord:    if (e.value > 0) requests.fetch_or (requestRecord); break;
                case cmdPlay:      if (e.value > 0) setPlayingLocked (! playing); break;
                case cmdDelete:    if (e.value > 0) removeLocked (selected); break;
                case cmdRepeat:    repeatHeld = e.value > 0; break;
                case cmdDivision:  divisionRequest = std::clamp (e.value * 8 / 128, 0, 7); break;
                case cmdKeys:      if (e.value > 0) requests.fetch_or (requestKeys); break;
                case cmdTune:      if (selected >= 0) { auto& t = slices[(size_t) selected].tune; t = std::clamp (t + (float) ticks, -48.0f, 48.0f); } break;
                default: break;
            }
            return;
        }
        const int pad = e.number - kFirstNote;
        const auto drop = [this] (int note) { int n = 0; for (int i = 0; i < heldCount; ++i) if (held[(size_t) i].note != note) held[(size_t) n++] = held[(size_t) i]; heldCount = n; };
        if (e.type == Event::noteOff) { drop (e.number); if (! s.oneShot) releaseNote (e.number); return; }
        if (pad < 0 || pad >= kMaxSlices) return;

        if (recording || (s.chop && playing))           // the music is running: a tap cuts it here
        {
            const double now = recording ? (double) lengthLocked() : position;
            insert ((int) (now - s.tapMs * 0.001 * rate * (recording ? 1.0 : previewSpeed (s))), true);
        }
        else if (s.chop && s.padStarts && count == 0 && ! armed && lengthLocked() > 0)
        {
            setPlayingLocked (true);                    // from the start, or from where the waveform was clicked
            insert ((int) position, false);             // and this pad is the first chop
        }
        else
        {
            drop (e.number);
            if (heldCount < (int) held.size()) held[(size_t) heldCount++] = { e.number, e.value };
            // With note repeat running along with Logic the grid plays the pad; otherwise it sounds at once
            if (! ((s.repeat || repeatHeld) && (s.hostPlaying || heldCount == 1))) playPad (e.number, e.value, s);
        }
    }

    bool   warpReady() const { return warp.audio != nullptr && warp.source == audio.get(); }
    // Original samples per output sample while the whole sample is played: what you hear is what the pads will play
    double previewSpeed (const Settings& s) const
    {
        const double semis = s.pitch - (warpReady() ? warp.semis : 0.0);
        return audio->rate / rate * std::exp2 (semis / 12.0) / (warpReady() ? warp.ratio : 1.0);
    }

    static float read (const Audio& a_, int c, double p, int limit)     // 4-point Hermite
    {
        const auto& d = a_.ch[c];
        const int i = (int) p; const float f = (float) (p - i);
        auto at = [&] (int k) { return k < 0 || k >= limit ? 0.0f : d[(size_t) k]; };
        const float a = at (i - 1), b = at (i), x = at (i + 1), y = at (i + 2);
        const float c1 = 0.5f * (x - a), c2 = a - 2.5f * b + 2.0f * x - 0.5f * y, c3 = 0.5f * (y - a) + 1.5f * (b - x);
        return ((c3 * f + c2) * f + c1) * f + b;
    }

    void advance (const float* const* in, int inChannels, float* const* out, int outChannels, int from, int n, const Settings& s)
    {
        if (n <= 0) return;
        if (recording && audio)
        {
            int w = audio->length.load();
            const int room = std::min (n, audio->capacity() - w);
            for (int i = 0; i < room; ++i, ++w)
            {
                for (int c = 0; c < 2; ++c)
                    audio->ch[c][(size_t) w] = in != nullptr && inChannels > 0 ? in[std::min (c, inChannels - 1)][from + i] : 0.0f;
                audio->addPeak (w);
            }
            audio->length = w;
            if (room < n) finishRecording();
        }
        if (! audio) return;

        const int len = audio->length.load();
        const float up = 1.0f / (float) std::max (1.0, rate * 0.001), down = 1.0f / (float) std::max (1.0, rate * 0.005);
        const bool warped = warpReady();
        const double speed = previewSpeed (s), scale = warped ? warp.ratio : 1.0;
        const Audio& heard = warped ? *warp.audio : *audio;
        const int heardLength = heard.length.load();

        for (int i = from; i < from + n; ++i)
        {
            float mix[2] = { 0, 0 };
            if (playing && position >= len) playing = false;
            previewEnv = playing ? std::min (1.0f, previewEnv + up) : std::max (0.0f, previewEnv - down);
            if (previewEnv > 0 && position < len)
            {
                for (int c = 0; c < 2; ++c) mix[c] += read (heard, c, position * scale, heardLength) * previewEnv;
                position += speed;
            }
            for (auto& v : voices)
            {
                if (! v.active) continue;
                const double left = v.reverse ? v.pos - v.end : v.end - v.pos;
                if (! v.releasing && left <= v.inc * v.tail) v.releasing = true;            // fade into the end of the chop
                v.env = v.releasing ? v.env - v.down : std::min (1.0f, v.env + v.up);
                if (v.env <= 0 || left <= 0) { v.active = false; continue; }
                const int limit = v.src->length.load();
                for (int c = 0; c < 2; ++c)
                {
                    float x = read (*v.src, c, v.pos, limit);
                    if (v.g > 0)                                                            // state variable low-pass
                    {
                        auto& z = v.z[c];
                        const float a1 = 1.0f / (1.0f + v.g * (v.g + v.k)), v3 = x - z[1];
                        const float v1 = a1 * (z[0] + v.g * v3), v2 = z[1] + v.g * v1;
                        z[0] = 2.0f * v1 - z[0]; z[1] = 2.0f * v2 - z[1];
                        x = v2;
                    }
                    mix[c] += x * v.env * v.gain[c];
                }
                v.pos += v.reverse ? -v.inc : v.inc;
            }
            if (outChannels == 1) out[0][i] = 0.5f * (mix[0] + mix[1]) * s.gain;
            else for (int c = 0; c < std::min (outChannels, 2); ++c) out[c][i] = mix[c] * s.gain;
        }
    }

    // Old sampler converters: fewer bits, a lower sample rate, a gentle roll-off
    void age (float* const* out, int channels, int n, int kind)
    {
        const double step = (kind == 1 ? 40000.0 : 26040.0) / rate;
        const float levels = 2048.0f, a = 1.0f - std::exp (-2.0f * 3.14159265f * (kind == 1 ? 14000.0f : 9500.0f) / (float) rate);
        for (int i = 0; i < n; ++i)
        {
            agePhase += step;
            const bool take = agePhase >= 1.0;
            if (take) agePhase -= std::floor (agePhase);
            for (int c = 0; c < std::min (2, channels); ++c)
            {
                if (take || step >= 1.0) ageHold[c] = std::round (std::tanh (out[c][i] * 1.1f) / 1.1f * levels) / levels;
                ageLow[c] += a * (ageHold[c] - ageLow[c]);
                out[c][i] = ageLow[c];
            }
        }
    }

    std::atomic_flag flag = ATOMIC_FLAG_INIT;
    Warp warp, oldWarp, trash;
    static constexpr long long kNoStep = -(1LL << 60);
    std::array<Held, 16> held {};
    int heldCount = 0, lastDivision = -1;
    bool repeatHeld = false, lastHost = false;
    long long lastStep = kNoStep;
    double freePpq = 0, agePhase = 0;
    float ageHold[2] {}, ageLow[2] {};
    AudioPtr audio;
    std::array<Slice, kMaxSlices> slices {};
    std::array<Voice, 24> voices {};
    std::array<Event, 256> pending {};
    int count = 0, selected = -1, newest = -1, pendingCount = 0;
    bool playing = false, armed = false, recording = false;
    double position = 0, rate = 44100.0;
    float previewEnv = 0;
    std::atomic<bool> recordingFinished { false };
};
}
