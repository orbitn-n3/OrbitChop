// Pitch and length changes in studio quality, using the time/pitch unit that ships with macOS (offline).
#pragma once
#include <AudioToolbox/AudioToolbox.h>
#include "Engine.h"

namespace orbitchop
{
// ratio: new length / old length. Returns null when cancelled or unavailable.
inline AudioPtr stretch (const Audio& in, double semis, double ratio, const std::atomic<bool>& cancel)
{
    const int len = in.length.load();
    if (len <= 0) return nullptr;
    AudioComponentDescription d { kAudioUnitType_FormatConverter, kAudioUnitSubType_NewTimePitch, kAudioUnitManufacturer_Apple, 0, 0 };
    AudioUnit unit = nullptr;
    auto* comp = AudioComponentFindNext (nullptr, &d);
    if (comp == nullptr || AudioComponentInstanceNew (comp, &unit) != noErr) return nullptr;
    struct Closer { AudioUnit u; ~Closer() { AudioUnitUninitialize (u); AudioComponentInstanceDispose (u); } } closer { unit };

    AudioStreamBasicDescription f {};
    f.mSampleRate = in.rate; f.mFormatID = kAudioFormatLinearPCM; f.mFormatFlags = kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved;
    f.mBytesPerPacket = f.mBytesPerFrame = 4; f.mFramesPerPacket = 1; f.mChannelsPerFrame = 2; f.mBitsPerChannel = 32;
    constexpr UInt32 block = 4096; UInt32 maxFrames = block;
    struct Feed { const Audio* a; int pos, len; } feed { &in, 0, len };
    AURenderCallbackStruct cb { [] (void* ref, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 n, AudioBufferList* io) -> OSStatus
    {
        auto& s = *static_cast<Feed*> (ref);
        const int m = std::clamp (s.len - s.pos, 0, (int) n);
        for (UInt32 c = 0; c < io->mNumberBuffers; ++c)
        {
            auto* out = static_cast<float*> (io->mBuffers[c].mData);
            if (m > 0) std::copy_n (s.a->ch[std::min (c, (UInt32) 1)].data() + s.pos, m, out);
            std::fill (out + m, out + n, 0.0f);
        }
        s.pos += (int) n;
        return noErr;
    }, &feed };
    auto set = [unit] (AudioUnitPropertyID p, AudioUnitScope scope, const void* v, UInt32 size) { return AudioUnitSetProperty (unit, p, scope, 0, v, size) == noErr; };
    if (! set (kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, &f, sizeof f) || ! set (kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, &f, sizeof f)
        || ! set (kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, &maxFrames, sizeof maxFrames) || ! set (kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, &cb, sizeof cb)) return nullptr;
    AudioUnitSetParameter (unit, kNewTimePitchParam_Rate, kAudioUnitScope_Global, 0, (float) (1.0 / ratio), 0);
    AudioUnitSetParameter (unit, kNewTimePitchParam_Pitch, kAudioUnitScope_Global, 0, (float) (semis * 100.0), 0);
    if (AudioUnitInitialize (unit) != noErr) return nullptr;
    Float64 latency = 0; UInt32 size = sizeof latency;
    AudioUnitGetProperty (unit, kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0, &latency, &size);

    auto out = std::make_shared<Audio>();
    const int total = std::max (1, (int) std::lround (len * ratio));
    out->allocate (total, in.rate);
    std::vector<float> l (block), r (block);
    struct { AudioBufferList list; AudioBuffer second; } io;
    AudioTimeStamp ts {}; ts.mFlags = kAudioTimeStampSampleTimeValid;
    long long at = -(long long) std::llround (latency * in.rate);
    while (at < total)
    {
        if (cancel) return nullptr;
        io.list.mNumberBuffers = 2;
        io.list.mBuffers[0] = { 1, block * 4, l.data() }; (&io.list.mBuffers[0])[1] = { 1, block * 4, r.data() };
        AudioUnitRenderActionFlags flags = 0;
        if (AudioUnitRender (unit, &flags, &ts, 0, block, &io.list) != noErr) return nullptr;
        ts.mSampleTime += block;
        const auto* pl = static_cast<float*> (io.list.mBuffers[0].mData); const auto* pr = static_cast<float*> ((&io.list.mBuffers[0])[1].mData);
        for (UInt32 i = 0; i < block; ++i, ++at) if (at >= 0 && at < total) { out->ch[0][(size_t) at] = pl[i]; out->ch[1][(size_t) at] = pr[i]; }
    }
    out->length = total;
    return out;
}
}
