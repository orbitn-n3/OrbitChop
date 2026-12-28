#include "../Source/Engine.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace orbitchop;
static int checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); std::exit (1); } } while (0)
static bool near (double a, double b, double tol) { return std::abs (a - b) <= tol; }
constexpr double SR = 48000;
// decaying noise bursts at the given times over a quiet hum
static std::vector<float> song (double secs, const std::vector<double>& hits)
{
    std::vector<float> x ((size_t) (secs * SR)); unsigned r = 1;
    for (size_t i = 0; i < x.size(); ++i) x[i] = 0.01f * std::sin (0.02f * (float) i);
    for (double h : hits) for (int i = 0; i < 9000; ++i) { size_t p = (size_t) (h * SR) + (size_t) i; if (p >= x.size()) break;
        r = r * 1664525u + 1013904223u; x[p] += 0.6f * std::exp (-(float) i / 2500.0f) * ((float) (r >> 16) / 32768.0f - 1.0f); }
    return x;
}
static AudioPtr make (const std::vector<float>& x, double rate = SR)
{ auto a = std::make_shared<Audio>(); a->allocate ((int) x.size(), rate); for (size_t i = 0; i < x.size(); ++i) { a->ch[0][i] = a->ch[1][i] = x[i]; a->addPeak ((int) i); } a->length = (int) x.size(); return a; }
struct Rig
{
    Engine e; Settings s; std::vector<float> l, r, outL; int block = 256; bool host = false; long now = 0;
    Rig() { e.prepare (SR); l.resize (4096); r.resize (4096); }
    // run `n` samples; taps = absolute sample positions relative to this call
    void run (int n, std::vector<Event> ev = {}, const std::vector<float>* sc = nullptr, size_t scPos = 0)
    {
        for (int d = 0; d < n; d += block)
        {
            const int m = std::min (block, n - d); std::vector<Event> now_;
            for (auto x : ev) if (x.offset >= d && x.offset < d + m) { x.offset -= d; now_.push_back (x); }
            float* o[2] { l.data(), r.data() }; std::vector<float> z ((size_t) m, 0.0f);
            if (sc) for (int i = 0; i < m; ++i) if (scPos + (size_t) (d + i) < sc->size()) z[(size_t) i] = (*sc)[scPos + (size_t) (d + i)];
            const float* in[2] { z.data(), z.data() };
            e.process (sc ? in : nullptr, sc ? 2 : 0, o, 2, m, now_.data(), (int) now_.size(), s, host, true);
            outL.insert (outL.end(), l.begin(), l.begin() + m);
        }
    }
    static Event on (int at, int pad, int vel = 127) { return { at, Event::noteOn, kFirstNote + pad, vel }; }
    static Event off (int at, int pad) { return { at, Event::noteOff, kFirstNote + pad, 0 }; }
    static Event cc (int at, int n, int v) { return { at, Event::control, n, v }; }
};

int main()
{
    const std::vector<double> hits { 0.5, 1.0, 1.52, 2.0, 2.75 };
    const auto x = song (3.5, hits);

    {   // live capture through the side-chain, tapping late and early like a person
        Rig g; g.e.arm (10); CHECK (g.e.snapshot().armed);
        g.run (4800, {}, &x); CHECK (g.e.snapshot().length == 0);            // waits for Logic to play
        g.host = true; std::vector<Event> taps; const double err[] { 0.025, -0.012, 0.04, 0.0, 0.03 };
        for (int i = 0; i < 5; ++i) taps.push_back (Rig::on ((int) ((hits[(size_t) i] + err[i] + 0.010) * SR), i * 3));
        g.run ((int) (3.4 * SR), taps, &x);
        auto v = g.e.snapshot(); CHECK (v.recording); CHECK (v.count == 5);
        CHECK (v.slices[0].start == (int) ((hits[0] + err[0] + 0.010) * SR) - 480);   // sample accurate before snapping
        for (float o : g.outL) CHECK (o == 0.0f);                             // silent while capturing
        g.e.snapTappedSlices (true); v = g.e.snapshot();
        for (int i = 0; i < 5; ++i) CHECK (near (v.slices[(size_t) i].start / SR, hits[(size_t) i], 0.002));
        g.host = false; g.run (256); v = g.e.snapshot(); CHECK (! v.recording); CHECK (g.e.takeRecordingFinished()); CHECK (! g.e.takeRecordingFinished());
        CHECK (v.length == (int) (3.4 * SR));
        CHECK (v.audio->ch[0][30000] == x[30000]);                            // bit exact capture
        // pads now play the chops in order
        g.outL.clear(); g.run (12000, { Rig::on (100, 2) });
        for (int i = 0; i < 100; ++i) CHECK (g.outL[(size_t) i] == 0.0f);
        double dot = 0, aa = 0, bb = 0; for (int i = 200; i < 8000; ++i) { double a = g.outL[(size_t) i], b = x[(size_t) (v.slices[2].start + i - 100)]; dot += a * b; aa += a * a; bb += b * b; }
        CHECK (dot / std::sqrt (aa * bb) > 0.9999);
    }
    {   // chop mode: the first pad starts the music and is chop 1, further pads cut; an intro can be skipped by clicking
        Rig g; g.e.setAudio (make (x)); g.s.chop = true; g.s.tapMs = 0; g.block = 128;
        g.run (30000, { Rig::on (500, 3), Rig::on (20500, 9) }); auto v = g.e.snapshot(); CHECK (v.playing); CHECK (v.count == 2); CHECK (v.slices[0].start == 0); CHECK (near (v.slices[1].start, 20000, 1));
        CHECK (g.outL[400] == 0.0f); CHECK (near (g.outL[25000], x[24500], 1e-3));
        g.e.setPlaying (false); g.run (4096); g.run (512, { Rig::on (0, 1) }); CHECK (! g.e.snapshot().playing); CHECK (g.e.snapshot().sounding[1]);     // chops exist: pads play them
        g.run (100000); g.e.clearSlices(); g.e.seek (48000); g.run (1000, { Rig::on (0, 0) }); v = g.e.snapshot(); CHECK (v.playing); CHECK (v.slices[0].start == 48000);
        g.e.setPlaying (false); g.run (4096); g.e.clearSlices(); g.run (256, { Rig::on (0, 0) }); CHECK (g.e.snapshot().slices[0].start == 0);
    }
    {   // switched off, a pad never starts the music by itself
        Rig g; g.e.setAudio (make (x)); g.s.chop = true; g.s.padStarts = false; g.s.tapMs = 0;
        g.run (4096, { Rig::on (10, 0), Rig::on (900, 7) }); CHECK (! g.e.snapshot().playing); CHECK (g.e.snapshot().count == 0); g.e.setPlaying (true);
        g.run (48000, { Rig::on (10, 0), Rig::on (20010, 0), Rig::on (20300, 0), Rig::on (40010, 5) });
        auto v = g.e.snapshot(); CHECK (v.playing); CHECK (v.count == 3);      // 20300 is a double trigger
        CHECK (near (v.slices[0].start, 10, 10)); CHECK (near (v.slices[1].start, 20010, 1)); CHECK (near (v.slices[2].start, 40010, 1));
        g.e.snapTappedSlices (false); CHECK (near (g.e.snapshot().slices[1].start, 20010, 1));
        g.run (256, { Rig::cc (0, cmdPlay, 1) }); CHECK (! g.e.snapshot().playing);
        g.e.removeNewest(); CHECK (g.e.snapshot().count == 2);
        // jog trims the selected chop, delete removes it
        g.e.select (1); g.run (64, { Rig::cc (0, cmdTrimStart, 74) }); CHECK (near (g.e.snapshot().slices[1].start, 20970, 1));
        g.run (64, { Rig::cc (0, cmdTrimEnd, 54) }); v = g.e.snapshot(); CHECK (v.slices[1].end == v.length - 960); CHECK (v.endOf (0) == v.slices[1].start);
        g.run (64, { Rig::cc (0, cmdDelete, 1) }); CHECK (g.e.snapshot().count == 1);
        g.run (64, { Rig::cc (0, cmdChop, 127), Rig::cc (1, cmdRecord, 127) }); CHECK (g.e.requests.exchange (0) == 3);
    }
    {   // playing: slice end, gate, mono, velocity, pitch, foreign notes
        std::vector<float> dc (48000, 0.5f); Rig g; g.e.setAudio (make (dc)); g.e.setSlices ({ 0, 12000, 24000 });
        auto level = [&] (int i) { return g.outL[(size_t) i]; };
        g.s.velocity = 1; g.run (24000, { Rig::on (0, 0, 127) }); CHECK (near (level (6000), 0.5, 1e-3)); CHECK (level (12100) == 0.0f);
        float jump = 0; for (size_t i = 1; i < g.outL.size(); ++i) jump = std::max (jump, std::abs (g.outL[i] - g.outL[i - 1])); CHECK (jump < 0.02f);   // no clicks
        g.outL.clear(); g.run (6000, { Rig::on (0, 0, 64) }); CHECK (near (level (3000), 0.5 * 64 / 127, 1e-3)); g.run (12000);
        g.outL.clear(); g.run (9000, { Rig::on (0, 0), Rig::on (3000, 1) }); CHECK (near (level (6000), 0.5, 1e-3)); g.run (24000);
        g.s.mono = false; g.outL.clear(); g.run (9000, { Rig::on (0, 0), Rig::on (3000, 1) }); CHECK (near (level (6000), 1.0, 1e-3)); g.run (24000);
        g.s.oneShot = false; g.outL.clear(); g.run (9000, { Rig::on (0, 0), Rig::off (3000, 0) }); CHECK (level (3300) == 0.0f); g.run (24000);
        g.s.oneShot = true; g.s.pitch = 12; g.outL.clear(); g.run (12000, { Rig::on (0, 0) }); CHECK (near (level (5000), 0.5, 1e-3)); CHECK (level (6100) == 0.0f);
        g.outL.clear(); g.run (3000, { Rig::on (0, 40), Rig::on (0, -5), Rig::on (0, 3) }); for (float o : g.outL) CHECK (o == 0.0f);
    }
    {   // per-pad settings: tune, level, pan, reverse, filter, fades
        std::vector<float> ramp (48000); for (size_t i = 0; i < ramp.size(); ++i) ramp[i] = (float) i / 48000.0f;
        Rig g; g.s.velocity = 0; g.e.setAudio (make (ramp)); g.e.setSlices ({ 0, 24000 });
        auto set = [&] (std::function<void (Slice&)> f) { g.e.clearSlices(); g.e.setSlices ({ 0, 24000 }); g.e.editSlice (1, f); g.run (2048); g.outL.clear(); };
        set ([] (Slice& s) { s.reverse = true; }); g.run (6000, { Rig::on (0, 1) }); CHECK (near (g.outL[1000], (47999 - 1000) / 48000.0, 1e-3)); g.run (30000); CHECK (g.outL[25000] == 0.0f);
        set ([] (Slice& s) { s.tune = 12; }); g.run (6000, { Rig::on (0, 1) }); CHECK (near (g.outL[1000], (24000 + 2000) / 48000.0, 1e-3)); g.run (30000);
        set ([] (Slice& s) { s.levelDb = -6.0206f; s.pan = 1; }); g.run (6000, { Rig::on (0, 1) }); CHECK (g.outL[1000] == 0.0f); g.run (30000);
        set ([] (Slice& s) { s.levelDb = -6.0206f; }); g.run (6000, { Rig::on (0, 1) }); CHECK (near (g.outL[1000], 0.5 * 25000 / 48000.0, 1e-3)); g.run (30000);
        set ([] (Slice& s) { s.attackMs = 100; }); g.run (6000, { Rig::on (0, 1) }); CHECK (near (g.outL[2400], 0.5 * 26400 / 48000.0, 5e-3)); g.run (30000);
        std::vector<float> hiss (48000); for (size_t i = 0; i < hiss.size(); ++i) hiss[i] = (i & 1) ? 0.5f : -0.5f; g.e.setAudio (make (hiss));
        set ([] (Slice& s) { s.cutoff = 0.5f; }); g.run (6000, { Rig::on (0, 1) }); for (size_t i = 500; i < 5000; ++i) CHECK (std::abs (g.outL[i]) < 0.01f);
        g.e.editSlice (1, [] (Slice& s) { s.start = 5; s.end = 9; }); CHECK (g.e.snapshot().slices[1].start == 24000);
    }
    {   // the original sound: with no extras on, a pad is the plain sample, resampled for pitch and scaled by half-strength velocity
        Rig g; auto a = make (x); g.e.setAudio (a); g.e.setSlices ({ 23900, 90000 });
        for (float st : { 0.0f, -5.0f, 7.0f }) for (int vel : { 127, 30 })
        {
            g.run (100000); g.outL.clear(); g.s.pitch = st; g.run (12000, { Rig::on (0, 0, vel) });
            const double inc = std::exp2 (st / 12.0); const float gain = 0.5f + 0.5f * (float) vel / 127.0f; double err = 0, ref = 0;
            for (int i = 60; i < 11000; ++i) { const double p = 23900 + i * inc; const int k = (int) p; const float f = (float) (p - k); const float q0 = x[(size_t) k - 1], q1 = x[(size_t) k], q2 = x[(size_t) k + 1], q3 = x[(size_t) k + 2];
                const float want = gain * ((((0.5f * (q3 - q0) + 1.5f * (q1 - q2)) * f + (q0 - 2.5f * q1 + 2.0f * q2 - 0.5f * q3)) * f + 0.5f * (q2 - q0)) * f + q1); err += std::pow (g.outL[(size_t) i] - want, 2); ref += want * want; }
            CHECK (err < ref * 1e-9);
        }
    }
    {   // 16 pitches from one chop
        std::vector<float> ramp (48000); for (size_t i = 0; i < ramp.size(); ++i) ramp[i] = (float) i / 48000.0f;
        Rig g; g.s.velocity = 0; g.e.setAudio (make (ramp)); g.e.setSlices ({ 0, 4800 }); g.e.select (1); g.s.keys = true;
        g.run (3000, { Rig::on (0, 7) }); CHECK (near (g.outL[1000], 5800 / 48000.0, 1e-3)); g.run (48000); g.outL.clear();
        g.s.keyOffsets[14] = 12; g.run (3000, { Rig::on (0, 14) }); CHECK (near (g.outL[1000], 6800 / 48000.0, 1e-3)); CHECK (g.e.snapshot().selected == 1);
    }
    {   // the re-rendered version is used when present, resampling stands in until then
        std::vector<float> a_ (48000, 0.2f), b_ (24000, 0.4f); auto a = make (a_), b = make (b_);
        Rig g; g.s.velocity = 0; g.e.setAudio (a); g.e.setSlices ({ 0, 24000 }); Warp w; w.audio = b; w.source = a.get(); w.ratio = 0.5; w.semis = 3; g.s.pitch = 3; g.e.setWarp (w);
        g.run (11000, { Rig::on (0, 0) }); CHECK (near (g.outL[5000], 0.4, 1e-4)); g.run (3000); CHECK (g.outL[12100] == 0.0f);   // half as long, no resampling
        g.outL.clear(); g.run (2000, { Rig::on (0, 0) }); std::weak_ptr<Audio> watch = b; b.reset(); w = {}; g.e.setWarp ({}); g.e.collectGarbage(); CHECK (! watch.expired());   // still sounding
        g.run (20000); g.e.collectGarbage(); g.e.collectGarbage(); CHECK (watch.expired());
        g.outL.clear(); g.run (3000, { Rig::on (0, 0) }); CHECK (near (g.outL[1000], 0.2, 1e-4));
        w.audio = make (b_); w.source = nullptr; g.e.setWarp (w); CHECK (g.e.currentWarp().audio == nullptr);   // belongs to another sample
    }
    {   // playing the whole sample sounds like the pads: warped and pitched, with cuts still landing where they were heard
        std::vector<float> ramp (48000), fast (24000); for (size_t i = 0; i < ramp.size(); ++i) ramp[i] = (float) i / 48000.0f; for (size_t i = 0; i < fast.size(); ++i) fast[i] = (float) i / 24000.0f;
        auto a = make (ramp); Rig g; g.e.setAudio (a); Warp w; w.audio = make (fast); w.source = a.get(); w.ratio = 0.5; g.e.setWarp (w);
        g.s.chop = true; g.s.tapMs = 10; g.e.setPlaying (true); g.run (12000, { Rig::on (6000, 0) }); CHECK (near (g.outL[4000], 8000 / 48000.0, 1e-3)); CHECK (near (g.e.snapshot().position, 24000, 2));
        CHECK (near (g.e.snapshot().slices[0].start, 12000 - 960, 2));
        g.e.setWarp ({}); g.s.pitch = 12; g.outL.clear(); g.run (2000); CHECK (near (g.outL[1000], 26000 / 48000.0, 1e-3));
    }
    {   // note repeat: on Logic's grid with swing, straight from the hit when stopped
        std::vector<float> tick (48000 * 4, 0.0f); for (int i = 0; i < 200; ++i) tick[(size_t) i] = 0.8f;
        auto onsets = [] (const std::vector<float>& o) { std::vector<int> r; for (size_t i = 1; i < o.size(); ++i) if (o[i] > 0 && o[i - 1] <= 0) r.push_back ((int) i); return r; };
        for (int blk : { 64, 256, 1000 })
        {
            Rig g; g.block = blk; g.s.velocity = 0; g.s.bpm = 120; g.s.division = 4; g.e.setAudio (make (tick)); g.e.setSlices ({ 0, 300 }); g.s.repeat = true;   // 1/16 = 6000 samples
            auto play = [&] (int n, std::vector<Event> ev) { for (int d = 0; d < n; d += blk) { g.s.ppq = (3000 + g.now) / 24000.0; g.s.hostPlaying = g.host; std::vector<Event> e; for (auto q : ev) if (q.offset >= d && q.offset < d + blk) { q.offset -= d; e.push_back (q); } g.run (blk, e); g.now += blk; } };
            g.host = true; play (30000, { Rig::on (500, 0) }); auto o = onsets (g.outL); CHECK (o.size() >= 4); for (size_t i = 0; i < 4; ++i) CHECK (near (o[i], 3000 + 6000 * (double) i, 2));
            play (6000, { Rig::off (0, 0) }); const auto quiet = g.outL.size(); play (12000, {}); for (size_t i = quiet; i < g.outL.size(); ++i) CHECK (g.outL[i] == 0.0f);
            g.outL.clear(); g.host = false; play (20000, { Rig::on (700, 0) }); o = onsets (g.outL); CHECK (o.size() == 4); for (size_t i = 0; i < 4; ++i) CHECK (near (o[i], 700 + 6000 * (double) i, 2)); play (6000, { Rig::off (0, 0) });
            g.s.swing = 0.6f; g.outL.clear(); play (24000, { Rig::on (10, 0) }); o = onsets (g.outL); CHECK (o.size() >= 4); CHECK (near (o[1] - o[0], 7200, 2)); CHECK (near (o[2] - o[1], 4800, 2)); play (6000, { Rig::off (0, 0) });
            g.s.repeat = false; g.s.swing = 0.5f; g.outL.clear(); play (20000, { Rig::on (10, 0) }); CHECK (onsets (g.outL).size() == 1); play (2000, { Rig::cc (0, cmdRepeat, 127) }); play (12000, {}); CHECK (onsets (g.outL).size() >= 3);
        }
    }
    {   // export plays through the same path; vintage stays bounded and finite
        auto a = make (x); Rig g; g.e.setAudio (a); g.e.setSlices ({ 24000, 48000 }); g.e.editSlice (0, [] (Slice& s) { s.tune = 12; });
        auto b = Engine::bounce (g.e.snapshot(), {}, 0, g.s); CHECK (near ((double) b[0].size(), 12000, 260)); g.s.vintage = 2; b = Engine::bounce (g.e.snapshot(), {}, 1, g.s);
        for (float v : b[0]) CHECK (std::isfinite (v) && std::abs (v) < 1.5f);
    }
    {   // a 44.1 kHz file keeps its pitch in a 48 kHz project
        std::vector<float> sine (44100); for (size_t i = 0; i < sine.size(); ++i) sine[i] = std::sin (2 * 3.14159265 * 441 * (double) i / 44100);
        Rig g; g.e.setAudio (make (sine, 44100)); g.e.setSlices ({ 0 }); g.run (48000, { Rig::on (0, 0) });
        int cross = 0; for (int i = 4801; i < 43200; ++i) cross += g.outL[(size_t) i] >= 0 && g.outL[(size_t) i - 1] < 0; CHECK (near (cross / 0.8, 441, 2));
    }
    {   // drums under loud sustained chords: found automatically, and late taps still land on them
        std::vector<float> m ((size_t) (8 * SR)); unsigned r = 5; std::vector<double> at;
        for (size_t i = 0; i < m.size(); ++i) { const double t = (double) i / SR; for (double f : { 65.4, 130.8, 155.6, 196.0, 261.6, 311.1, 392.0 }) m[i] += (float) (0.09 * (std::sin (6.2831853 * f * t) + 0.4 * std::sin (12.5663706 * f * t))); }
        for (int h = 0; h < 15; ++h) { const double t0 = 0.4 + h * 0.5; at.push_back (t0); const bool snare = h % 2 != 0;
            for (int i = 0; i < 9600; ++i) { r = r * 1664525u + 1013904223u; const double t = i / SR, nz = (double) (r >> 16) / 32768 - 1; m[(size_t) (t0 * SR) + (size_t) i] += (float) (snare ? 0.3 * std::exp (-t * 22) * nz : 0.45 * std::exp (-t * 14) * std::sin (6.2831853 * (52 * t + 1.6 * (1 - std::exp (-t * 45)))) + 0.08 * std::exp (-t * 400) * nz); } }
        auto a = make (m); auto f = onset::find (*a, 0.5f); int found = 0; for (double t : at) found += std::any_of (f.begin(), f.end(), [t] (int p) { return near (p / SR, t, 0.004); });
        if (found < 15 || f.size() > 18) std::printf ("found %d of 15, %zu cuts\n", found, f.size());
        CHECK (found == 15); CHECK (f.size() <= 18);
        for (double t : at) for (double e : { -0.02, 0.015, 0.04 }) CHECK (near (onset::snap (*a, (int) ((t + e) * SR)) / SR, t, 0.004));
    }
    {   // automatic chopping, limits, full buffer
        auto a = make (x); auto f = onset::find (*a, 0.5f); if (f.size() != hits.size() + 1) for (int p : f) std::printf ("found %.3f\n", p / SR);
        CHECK (f.size() == hits.size() + 1); CHECK (f[0] == 0);              // the song's own beginning counts too
        for (size_t i = 0; i < hits.size(); ++i) CHECK (near (f[i + 1] / SR, hits[i], 0.002));
        Rig g; g.e.setAudio (a); std::vector<int> many; for (int i = 0; i < 100; ++i) many.push_back (i * 1600); g.e.setSlices (many); CHECK (g.e.snapshot().count == kMaxSlices);
        g.e.clearSlices(); CHECK (g.e.snapshot().count == 0); g.run (512, { Rig::on (0, 0) });
        g.e.arm (0.5); g.host = true; g.run (48000, { Rig::on (47000, 1) }, &x); auto v = g.e.snapshot(); CHECK (! v.recording); CHECK (v.length == 24000); CHECK (g.e.takeRecordingFinished());
    }
    {   // UI thread hammering the engine must never lose a tap
        Rig g; g.e.setAudio (make (std::vector<float> (48000 * 20, 0.1f))); g.s.chop = true; g.e.setPlaying (true);
        std::atomic<bool> stop { false }; std::thread ui ([&] { while (! stop) { auto v = g.e.snapshot(); g.e.snapTappedSlices (true); } });
        std::vector<Event> taps; for (int i = 0; i < 60; ++i) taps.push_back (Rig::on (2000 + i * 12000, i % 16));
        g.run (48000 * 16, taps); stop = true; ui.join(); CHECK (g.e.snapshot().count == 60);
    }
    {   // chops from a damaged project: whatever the numbers are, every pad stays inside the audio and the sound stays finite
        const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN(); std::vector<Slice> bad;
        auto add = [&] (int a, int b, float x, bool rev) { Slice s; s.start = a; s.end = b; s.tune = s.levelDb = s.pan = s.cutoff = s.reso = s.attackMs = s.releaseMs = x; s.reverse = rev; bad.push_back (s); };
        for (float x : { 0.0f, inf, -inf, nan, 1.0e30f, -1.0e30f }) for (bool rev : { false, true }) { add (-5000, 1 << 30, x, rev); add (std::numeric_limits<int>::max(), std::numeric_limits<int>::min(), x, rev); add (30000, 100, x, rev); add (std::numeric_limits<int>::min(), 5, x, rev); }
        for (int pass = 0; pass < 2; ++pass)
        {
            Rig g; g.s.mono = false; g.e.setAudio (pass ? make (x) : make (std::vector<float> (1, 0.5f)), bad); auto v = g.e.snapshot(); CHECK (v.count == (int) bad.size());
            for (int i = 0; i < v.count; ++i) { const auto& s = v.slices[(size_t) i]; CHECK (s.start >= 0 && s.start < v.length); CHECK (s.end == -1 || (s.end > s.start && s.end <= v.length)); CHECK (i == 0 || v.slices[(size_t) i - 1].start <= s.start);
                for (float y : { s.tune, s.levelDb, s.pan, s.cutoff, s.reso, s.attackMs, s.releaseMs }) CHECK (std::isfinite (y)); }
            for (int i = 0; i < v.count; ++i) g.run (2048, { Rig::on (0, i) });
            for (float y : g.outL) CHECK (std::isfinite (y));
            CHECK (Engine::bounce (v, {}, 0, g.s)[0].size() < 48000 * 60);
        }
        Slice good; good.start = 100; good.end = 9000; good.tune = -7.25f; good.levelDb = 6; good.pan = -1; good.cutoff = 0.3f; good.attackMs = 900; good.releaseMs = 2000; good.reverse = true;
        Rig g; g.e.setAudio (make (x), { good }); const auto s = g.e.snapshot().slices[0]; CHECK (s.start == 100 && s.end == 9000 && s.tune == -7.25f && s.levelDb == 6 && s.pan == -1 && s.cutoff == 0.3f && s.attackMs == 900 && s.releaseMs == 2000 && s.reverse);
    }
    {   // empty engine is safe
        Rig g; g.run (512, { Rig::on (0, 0), Rig::cc (1, cmdTrimStart, 70), Rig::cc (2, cmdPlay, 1), Rig::cc (3, cmdDelete, 1) }); g.e.snapTappedSlices (true); CHECK (g.e.snapshot().count == 0);
    }
    std::printf ("OK %d checks\n", checks);
}
