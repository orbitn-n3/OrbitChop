// Shows OrbitChop on the MPC Studio mk2's display (upper 160 x 60; the control surface script owns the rest).
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Lang.h"

class MpcScreen
{
public:
    static constexpr int W = 160, H = 60;

    static juce::Image render (const orbitchop::Engine::Snapshot& v, bool chopMode, bool keys = false, double pitch = 0, bool padStarts = true, bool warped = false)
    {
        using juce::Colour; using juce::String;
        auto utf = [] (const char* s) { return String::fromUTF8 (s); };
        auto font = [] (float h) { return juce::Font (juce::FontOptions (h, juce::Font::bold)); };
        juce::Image img (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
        juce::Graphics g (img);
        g.fillAll (Colour (palette[0]));

        String title; Colour c (palette[2]);
        if (v.armed)          { title = tr ("Ready to record"); c = Colour (palette[9]); }
        else if (v.recording) { title = utf ("● ") + tr ("Record"); c = Colour (palette[9]); }
        else if (v.length == 0) title = "OrbitChop";
        else if (keys)        { title = tr ("16 level tune"); c = Colour (palette[6]); }
        else if (chopMode)    { title = tr ("Chopping"); c = Colour (palette[6]); }
        else                    title = v.selected >= 0 ? tr ("Chop") + " " + String (v.selected + 1) : String ("OrbitChop");
        g.setFont (font (13)); g.setColour (c); g.drawText (title, 5, 1, 80, 15, juce::Justification::centredLeft);
        g.setColour (Colour (palette[2]));
        if (v.audio != nullptr)
        {
            String right = v.recording ? String (v.length / v.audio->rate, 1) + tr ("sec") : String();
            if (! v.recording && v.selected >= 0 && ! chopMode) right = String ((v.endOf (v.selected) - v.slices[(size_t) v.selected].start) / v.audio->rate, 2) + tr ("sec");
            else if (v.count > 0) right << "  x" << v.count;
            const double st = pitch + (v.selected >= 0 ? v.slices[(size_t) v.selected].tune : 0.0f);
            if (! v.recording && ! chopMode && std::abs (st) > 0.004) right = (st > 0 ? "+" : "") + String (st, std::abs (st - std::round (st)) < 0.005 ? 0 : 2) + "  " + right;
            g.drawText (right.trim(), 75, 1, 80, 15, juce::Justification::centredRight);
        }
        if (v.audio == nullptr || v.length == 0)
        {
            g.setFont (font (14)); g.setColour (Colour (palette[3]));
            g.drawText (v.armed ? tr ("Play Logic") : tr ("No sound yet"), 0, 20, W, 34, juce::Justification::centred);
            return img;
        }

        // While recording the newest eight seconds scroll by; a chop being played is shown with its surroundings
        double from = 0, span = v.length;
        if (v.recording) { span = 8.0 * v.audio->rate; from = juce::jmax (0.0, v.length - span); }
        else if (! v.playing && ! chopMode && v.selected >= 0)
        {
            const double a = v.slices[(size_t) v.selected].start, len = juce::jmax (1.0, v.endOf (v.selected) - a);
            span = juce::jmin ((double) v.length, len * 2); from = juce::jlimit (0.0, v.length - span, a - len / 2);
        }
        auto x = [&] (double s) { return (int) std::floor ((s - from) / span * W); };
        const int top = 18, h = H - top - 1, mid = top + h / 2;
        if (v.selected >= 0 && ! v.recording)
        {
            const int x0 = x (v.slices[(size_t) v.selected].start), x1 = x (v.endOf (v.selected));
            g.setColour (Colour (palette[4])); g.fillRect (x0, top, juce::jmax (1, x1 - x0), h);
        }
        g.setColour (Colour (palette[warped ? 13 : 11]));          // light blue means stretched, as on the MPC
        const auto& pk = v.audio->peaks;
        for (int i = 0; i < W; ++i)
        {
            const double s0 = from + i * span / W, s1 = juce::jmin ((double) v.length, s0 + span / W);
            if (s0 >= v.length) break;
            float p = 0;
            for (int k = (int) s0 / orbitchop::kPeakHop; k <= juce::jmin ((int) pk.size() - 1, (int) s1 / orbitchop::kPeakHop); ++k) p = juce::jmax (p, pk[(size_t) k]);
            const int y = juce::jmax (1, juce::roundToInt (juce::jmin (1.0f, p) * (float) h * 0.48f));
            g.fillRect (i, mid - y, 1, y * 2);
        }
        for (int i = 0; i < v.count; ++i)
        {
            const int p = x (v.slices[(size_t) i].start);
            if (p < 0 || p >= W) continue;
            g.setColour (Colour (palette[i == v.selected ? 6 : 3])); g.fillRect (p, top, 1, h);
        }
        if (chopMode && ! v.playing && ! v.recording && v.count == 0)
        {
            g.setColour (Colour (palette[0])); g.fillRect (0, 28, W, 22);
            g.setColour (Colour (palette[6])); g.setFont (font (13)); g.drawText (tr (padStarts ? "Hit a pad to start" : "Tune: play, pads: cut"), 0, 28, W, 22, juce::Justification::centred);
        }
        if (v.playing || v.recording) { g.setColour (Colour (palette[9])); g.fillRect (juce::jlimit (0, W - 2, x (v.position)), top - 2, 2, h + 2); }
        return img;
    }

    // Three SysEx messages (without F0/F7), each a 16 colour PNG stored uncompressed: the format the display is known to accept
    static std::vector<std::vector<juce::uint8>> encode (const juce::Image& img)
    {
        std::vector<std::vector<juce::uint8>> out;
        for (int x : { 0, 60, 120 }) out.push_back (tile (img, x, x == 120 ? 40 : 60));
        return out;
    }

    // Sends only when something changed, plus once a second so the picture returns after the script showed a message
    void show (const juce::Image& img)
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (output == nullptr)
        {
            if (lastTry != 0 && now - lastTry < 3000) return;
            lastTry = now;
            for (auto& d : juce::MidiOutput::getAvailableDevices())
                if (d.name.contains ("MPC Public")) { output = juce::MidiOutput::openDevice (d.identifier); break; }
            if (output == nullptr) return;
        }
        auto tiles = encode (img);
        const bool all = now - lastFull > 1000;
        if (all) lastFull = now;
        for (size_t i = 0; i < tiles.size(); ++i)
            if (all || i >= sent.size() || tiles[i] != sent[i])
                output->sendMessageNow (juce::MidiMessage::createSysExMessage (tiles[i].data(), (int) tiles[i].size()));
        sent = std::move (tiles);
    }
    bool connected() const { return output != nullptr; }

private:
    using Bytes = std::vector<juce::uint8>;
    static constexpr juce::uint32 palette[16] {
        0xff0c0d10, 0xff303239, 0xff9a9da6, 0xfff0f0f1,  0xff4a3512, 0xffb2741e, 0xffffa62b,  0xff5c1718, 0xffa0282a, 0xffff4a4d,
        0xff55585f, 0xffc8c9cc, 0xff3c5670, 0xff7fb4e6, 0xff1c2530, 0xff000000 };

    static Bytes tile (const juce::Image& img, int x0, int w)
    {
        const juce::Image::BitmapData px (img, juce::Image::BitmapData::readOnly);
        Bytes raw;
        for (int y = 0; y < H; ++y)
        {
            raw.push_back (0);
            for (int x = 0; x < w; x += 2) raw.push_back ((juce::uint8) (nearest (px.getPixelColour (x0 + x, y)) * 16 + nearest (px.getPixelColour (x0 + x + 1, y))));
        }
        juce::uint32 s1 = 1, s2 = 0;
        for (auto b : raw) { s1 = (s1 + b) % 65521; s2 = (s2 + s1) % 65521; }
        const auto n = (int) raw.size();
        Bytes idat { 0x78, 1, 1, lo (n), hi (n), lo (~n), hi (~n) };
        idat.insert (idat.end(), raw.begin(), raw.end());
        for (auto v : { s2 >> 8, s2, s1 >> 8, s1 }) idat.push_back ((juce::uint8) v);
        Bytes colours;
        for (auto p : palette) for (int s : { 16, 8, 0 }) colours.push_back ((juce::uint8) (p >> s));

        Bytes png { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 };
        chunk (png, "IHDR", { 0, 0, 0, (juce::uint8) w, 0, 0, 0, H, 4, 3, 0, 0, 0 });
        chunk (png, "PLTE", colours); chunk (png, "IDAT", idat); chunk (png, "IEND", {});

        Bytes body { 0x20, (juce::uint8) x0, 0, 0, 0, lo ((int) png.size()), hi ((int) png.size()) };
        body.insert (body.end(), png.begin(), png.end());
        const int size = (int) (body.size() + (body.size() + 6) / 7);
        Bytes m { 0x47, 0x7F, 0x4A, 0x04, (juce::uint8) (size >> 7), (juce::uint8) (size & 127) };
        for (size_t i = 0; i < body.size(); i += 7)
        {
            const auto at = m.size(); m.push_back (0);
            for (size_t k = i; k < std::min (i + 7, body.size()); ++k) { m[at] |= (juce::uint8) ((body[k] >> 7) << (k - i)); m.push_back (body[k] & 127); }
        }
        return m;
    }
    static juce::uint8 lo (int v) { return (juce::uint8) (v & 255); }
    static juce::uint8 hi (int v) { return (juce::uint8) ((v >> 8) & 255); }
    static int nearest (juce::Colour c)
    {
        int best = 0, distance = 1 << 30;
        for (int i = 0; i < 16; ++i)
        {
            const juce::Colour p (palette[i]);
            const int r = p.getRed() - c.getRed(), g = p.getGreen() - c.getGreen(), b = p.getBlue() - c.getBlue(), d = r * r + g * g + b * b;
            if (d < distance) { distance = d; best = i; }
        }
        return best;
    }
    static void chunk (Bytes& png, const char* kind, const Bytes& data)
    {
        auto word = [&png] (juce::uint32 v) { for (int s : { 24, 16, 8, 0 }) png.push_back ((juce::uint8) (v >> s)); };
        word ((juce::uint32) data.size());
        const auto start = png.size();
        png.insert (png.end(), kind, kind + 4); png.insert (png.end(), data.begin(), data.end());
        juce::uint32 crc = 0xffffffff;
        for (auto i = start; i < png.size(); ++i) { crc ^= png[i]; for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0u); }
        word (~crc);
    }

    std::unique_ptr<juce::MidiOutput> output;
    std::vector<Bytes> sent;
    juce::uint32 lastTry = 0, lastFull = 0;
};
