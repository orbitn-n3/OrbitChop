#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "MpcScreen.h"
#include "Analysis.h"
#include "Lang.h"

class OrbitChopProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    enum BpmFrom { unknown, detected, project, typed };       // where the sample's tempo comes from

    OrbitChopProcessor();
    ~OrbitChopProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                             { return true; }
    const juce::String getName() const override                 { return "OrbitChop"; }
    bool acceptsMidi() const override                           { return true; }
    bool producesMidi() const override                          { return false; }
    double getTailLengthSeconds() const override                { return 0.0; }
    int getNumPrograms() override                               { return 1; }
    int getCurrentProgram() override                            { return 0; }
    void setCurrentProgram (int) override                       {}
    const juce::String getProgramName (int) override            { return {}; }
    void changeProgramName (int, const juce::String&) override  {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // message thread
    void load (const juce::File&, std::vector<orbitchop::Slice> slices = {}, double knownBpm = 0, BpmFrom = detected);
    void toggleRecord();
    void toggleChop();
    void autoChop (float sensitivity);
    void equalChop (int parts);
    juce::StringArray exportSlices();          // writes WAVs, returns their paths
    orbitchop::Settings settings() const;
    float get (const char* id) const                  { return params.getRawParameterValue (id)->load(); }
    void  set (const char* id, float value);          // with host notification

    // key, tempo and length
    orbitchop::analysis::Key sampleKey() const;         // chosen by hand, or detected
    orbitchop::analysis::Key songKey() const;
    void   listenForKey();                            // finds the song's key from the side-chain
    bool   isListening() const                        { return listening; }
    double sampleBpm() const                          { return bpm; }
    void   setSampleBpm (double b)                    { bpm = usableBpm (b); from = typed; }
    double lengthRatio() const;
    enum Tempo { original, followLogic, byHand };     // one choice, like the Warp control of an MPC: Off, Seq or a percentage
    Tempo  tempoMode() const                          { return (Tempo) (int) get ("tempo"); }
    BpmFrom bpmFrom() const                           { return bpm > 0 ? from : unknown; }
    bool   isWarped() const                           { return std::abs (lengthRatio() - 1.0) > 0.0005 || (get ("keepLength") > 0.5f && std::abs (totalPitch()) > 0.0005); }
    double totalPitch() const;
    // A pad's pitch is the pitch of all pads plus its own offset. Everything shown and edited is the sum.
    double allPitch() const                           { return get ("pitch") + get ("fine") * 0.01; }
    double padPitch (const orbitchop::Slice& s) const   { return allPitch() + s.tune; }
    void   setPadPitch (int pad, double semitones)
    {
        const float own = (float) (juce::jlimit (-24.0, 24.0, semitones) - allPitch());
        engine.editSlice (pad, [own] (orbitchop::Slice& s) { s.tune = std::abs (own) < 0.001f ? 0.0f : own; });
    }
    // Normally pitch is speed, as on an MPC: nothing is re-rendered and hits keep their punch.
    // Following the tempo needs a fixed length, so it switches this on by itself.
    bool   keepsLength() const                        { return get ("keepLength") > 0.5f || tempoMode() == followLogic; }
    bool   pitchPerPad = false;                       // the pitch buttons act on the last pad instead of all
    bool   isRendering() const                        { return rendering; }
    std::atomic<double> hostBpm { 0 };
    orbitchop::analysis::Key detectedKey;

    orbitchop::Engine engine;
    juce::AudioProcessorValueTreeState params;
    std::atomic<float> sidechainLevel { 0.0f };
    std::atomic<bool>  sidechainConnected { false };
    juce::File   sourceFile;
    juce::String message;                      // shown in the status line

private:
    void timerCallback() override;
    void saveRecording();
    static bool writeWav (const juce::File&, const float* const* channels, int samples, double rate);
    static juce::File folder (const juce::String& name);

    void updateMpcScreen();
    void updateWarp();
    void updateKeys();
    void analyse (orbitchop::AudioPtr, double knownBpm, BpmFrom);
    BpmFrom from = unknown;
    static double usableBpm (double b)                { return std::isfinite (b) && b >= 1.0 ? std::min (b, 400.0) : 0.0; }      // 0: not known
    void listen (const juce::AudioBuffer<float>&, int channels, int n);

    double bpm = 0;
    std::atomic<float> keyShift { 0 };
    std::array<std::atomic<int>, 16> keyOffsets;
    // re-rendering at another pitch or length
    orbitchop::AudioPtr warpSource; double warpSemis = 0, warpRatio = 1, wantSemis = 0, wantRatio = 1; int settled = 0;
    std::shared_ptr<std::atomic<bool>> cancelWarp;
    bool rendering = false;
    juce::ThreadPool warpPool { 1 };
    // listening for the song's key
    juce::SpinLock listenLock; orbitchop::AudioPtr listenBuffer; bool listening = false;

    static std::atomic<OrbitChopProcessor*> screenOwner;     // the instance played last gets the MPC's display
    std::atomic<juce::uint32> lastPlayed { 0 };
    MpcScreen mpc;
    int ticks = 0;

    juce::AudioFormatManager formats;
    juce::ThreadPool pool { 1 };
    std::array<orbitchop::Event, 512> events;
    JUCE_DECLARE_WEAK_REFERENCEABLE (OrbitChopProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OrbitChopProcessor)
};
