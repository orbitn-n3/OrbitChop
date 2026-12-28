// Key, tuning and tempo detection.
#pragma once
#include <complex>
#include "Engine.h"

namespace orbitchop::analysis
{
struct Key { int tonic = -1; bool minor = false; float cents = 0, confidence = 0; bool valid() const { return tonic >= 0; } };

inline void fft (std::vector<std::complex<float>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2 * 3.14159265358979 / (double) len;
        std::vector<std::complex<float>> w (len / 2);
        for (size_t k = 0; k < len / 2; ++k) w[k] = { (float) std::cos (ang * (double) k), (float) std::sin (ang * (double) k) };
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * w[k]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
    }
}

inline Key findKey (const Audio& a, double maxSeconds = 120)
{
    const int factor = std::max (1, (int) std::lround (a.rate / 11025.0));
    const double sr = a.rate / factor;
    const int len = (int) std::min ((double) a.length.load(), maxSeconds * a.rate) / factor;
    constexpr int N = 8192;
    if (len < N / 2) return {};
    std::vector<float> x ((size_t) std::max (len, N), 0.0f);
    for (int i = 0; i < len; ++i) { float m = 0; for (int k = 0; k < factor; ++k) m += a.ch[0][(size_t) (i * factor + k)] + a.ch[1][(size_t) (i * factor + k)]; x[(size_t) i] = m / (float) factor; }

    struct Peak { float midi, weight; };
    std::vector<Peak> peaks;
    std::vector<std::complex<float>> f (N);
    std::vector<float> mag (N / 2);
    for (size_t at = 0; at + N <= x.size(); at += N / 2)
    {
        for (int i = 0; i < N; ++i) f[(size_t) i] = x[at + (size_t) i] * (0.5f - 0.5f * std::cos (2.0f * 3.14159265f * (float) i / N));
        fft (f);
        float top = 0;
        for (int i = 0; i < N / 2; ++i) { mag[(size_t) i] = std::abs (f[(size_t) i]); top = std::max (top, mag[(size_t) i]); }
        if (top < 0.5f) continue;                                                   // silence
        const size_t frame = peaks.size();
        for (int i = (int) (60 * N / sr); i < (int) (1700 * N / sr) && i + 1 < N / 2; ++i)
        {
            const float l = mag[(size_t) i - 1], m = mag[(size_t) i], r = mag[(size_t) i + 1];
            if (m < l || m <= r || m < top * 0.03f) continue;
            const float d = 0.5f * (l - r) / (l - 2 * m + r);
            peaks.push_back ({ 69.0f + 12.0f * std::log2 ((float) ((i + d) * sr / N) / 440.0f), std::sqrt (m / top) });
        }
        // Overtones are not notes: weaken peaks that sit on a multiple of a lower, comparable one
        for (size_t i = peaks.size(); i-- > frame;)
            for (size_t k = frame; k < i; ++k)
                for (float h : { 12.0f, 19.02f, 24.0f, 27.86f, 31.02f })
                    if (std::abs (peaks[i].midi - peaks[k].midi - h) < 0.35f && peaks[k].weight > peaks[i].weight * 0.8f) { peaks[i].weight *= 0.3f; k = i - 1; break; }
    }
    if (peaks.empty()) return {};

    double re = 0, im = 0;
    for (auto& p : peaks) { const double t = 2 * 3.14159265358979 * (p.midi - std::floor (p.midi)); re += p.weight * std::cos (t); im += p.weight * std::sin (t); }
    const float off = (float) (std::atan2 (im, re) / (2 * 3.14159265358979));      // -0.5..0.5 semitones
    std::array<double, 12> chroma {};
    for (auto& p : peaks) chroma[(size_t) (((int) std::lround (p.midi - off) % 12 + 12) % 12)] += p.weight;

    {   // steady noise and drums fill all twelve bins alike
        const auto [lo, hi] = std::minmax_element (chroma.begin(), chroma.end());
        double sum = 0; for (double c : chroma) sum += c;
        if ((*hi - *lo) / (sum / 12) < 0.9) return {};
    }
    for (auto& c : chroma) c = std::pow (c, 0.7);                               // which notes occur, more than how loud

    // Albrecht & Shanahan (2013) key profiles
    static constexpr double major[12] { .238, .006, .111, .006, .137, .094, .016, .214, .009, .080, .008, .081 };
    static constexpr double minor[12] { .220, .006, .104, .123, .019, .103, .012, .214, .062, .022, .061, .052 };
    auto correlate = [&] (bool m, int t, double inScale)
    {
        const double* p = m ? minor : major;
        auto weight = [&] (int i) { return p[i] + (p[i] > 0.02 ? inScale : 0.0); };
        double mx = 0, my = 0, xy = 0, xx = 0, yy = 0;
        for (int i = 0; i < 12; ++i) { mx += chroma[(size_t) i] / 12; my += weight (i) / 12; }
        for (int i = 0; i < 12; ++i) { const double u = chroma[(size_t) ((i + t) % 12)] - mx, v = weight (i) - my; xy += u * v; xx += u * u; yy += v * v; }
        return xy / std::sqrt (xx * yy + 1e-20);
    };
    // First which seven notes are in use (a major key and its relative minor share them), then which of the two it is
    Key k; double best = -2, second = -2; int set = 0;
    for (int t = 0; t < 12; ++t)
    {
        const double c = std::max (correlate (false, t, 0.5), correlate (true, (t + 9) % 12, 0.5));
        if (c > best) { second = best; best = c; set = t; } else second = std::max (second, c);
    }
    k.minor = correlate (true, (set + 9) % 12, 0.06) > correlate (false, set, 0.06);
    k.tonic = k.minor ? (set + 9) % 12 : set;
    k.cents = off * 100.0f; k.confidence = (float) (best - second);
    if (best < 0.3) return {};                                                     // drums or noise: no key
    return k;
}

// Semitones that move a sample from one key to another the short way; minor and its relative major count as the same
inline double shiftBetween (Key from, Key to)
{
    if (! from.valid() || ! to.valid()) return 0;
    auto rel = [] (Key k) { return k.minor ? k.tonic + 3 : k.tonic; };
    int d = from.minor == to.minor ? to.tonic - from.tonic : rel (to) - rel (from);
    d = ((d % 12) + 12) % 12;
    return d > 6 ? d - 12 : d;
}

inline double findTempo (const Audio& a, double maxSeconds = 90)
{
    const int hop = std::max (1, (int) (a.rate * 0.005));
    const int frames = (int) (std::min ((double) a.length.load(), maxSeconds * a.rate) / hop);
    if (frames < 600) return 0;                                                    // needs three seconds
    std::vector<float> e ((size_t) frames), o ((size_t) frames, 0.0f);
    for (int i = 0; i < frames; ++i) { float s = 0; for (int k = 0; k < hop; ++k) { const float m = a.ch[0][(size_t) (i * hop + k)] + a.ch[1][(size_t) (i * hop + k)]; s += m * m; } e[(size_t) i] = std::log10 (1.0e-6f + s / (float) hop); }
    float mean = 0;
    for (int i = 2; i < frames; ++i) { o[(size_t) i] = std::max (0.0f, e[(size_t) i] - e[(size_t) i - 2]); mean += o[(size_t) i] / (float) frames; }
    for (auto& v : o) v -= mean;
    auto ac = [&] (double lag) { const int l = (int) lag; const double f = lag - l; double s0 = 0, s1 = 0; for (int i = 0; i + l + 1 < frames; ++i) { s0 += o[(size_t) i] * o[(size_t) (i + l)]; s1 += o[(size_t) i] * o[(size_t) (i + l + 1)]; } return (s0 * (1 - f) + s1 * f) / (frames - l); };
    const double perMinute = 60.0 * a.rate / hop;
    double best = 0, bpm = 0;
    for (double b = 70; b <= 165; b *= 1.004)
    {
        const double lag = perMinute / b, bias = std::exp (-0.5 * std::pow (std::log2 (b / 110.0) / 0.9, 2.0));
        const double s = (ac (lag) + ac (lag * 2) + ac (lag * 4) + ac (lag * 8)) * bias;
        if (s > best) { best = s; bpm = b; }
    }
    if (best <= 0 || ac (0) <= 0 || best / ac (0) < 0.08) return 0;
    double fine = bpm, top = -1;                                                   // long lags pin the value down
    const int beats = std::max (4, (int) std::min (32.0, frames / (perMinute / bpm) / 2));
    for (double b = bpm * 0.985; b <= bpm * 1.015; b += 0.02) { double s = 0; for (int m = 4; m <= beats; m += 4) s += ac (perMinute / b * m); if (s > top) { top = s; fine = b; } }
    return std::abs (fine - std::round (fine)) < 0.12 ? std::round (fine) : fine;
}
}
