#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

//==============================================================================
// NumDrums: numpad keys (0-9 and ".") -> MIDI out. No audio.
//
// 11 keys. Each key has a note + octave, and is in one of two modes:
//   Hit     : key down = note on, key up = note off          (the old "numkeys")
//   Pattern : key down = a looping pattern at that key's note,
//             key up   = pattern stops                        (the old "PatternKeys")
//
// A pattern is 4 bars of exactly ONE BEAT each. Each bar has a subdivision (1-8
// notes spread evenly over the beat) and 8 note slots with on/off + velocity.
// A bar switched off is skipped; at least one bar stays on.
//
// Key numbering everywhere: 0..9 = the digit keys, 10 = the "." key.
//==============================================================================
class NumDrumsProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numKeys  = 11;
    static constexpr int numBars  = 4;
    static constexpr int maxSteps = 8;

    NumDrumsProcessor();
    ~NumDrumsProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NumDrums"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Parameter IDs (the editor uses these too)
    static juce::String keyNoteId (int key) { return "k" + juce::String (key) + "Note"; }   // choice 0-11 = C..B
    static juce::String keyOctId  (int key) { return "k" + juce::String (key) + "Oct"; }    // choice 0-10 = octave -2..8
    static juce::String keyModeId (int key) { return "k" + juce::String (key) + "Mode"; }   // bool: false = Hit, true = Pattern

    static juce::String barOnId   (int key, int bar)           { return "k" + juce::String (key) + "b" + juce::String (bar) + "On"; }
    static juce::String barSubId  (int key, int bar)           { return "k" + juce::String (key) + "b" + juce::String (bar) + "Sub"; }
    static juce::String stepOnId  (int key, int bar, int step) { return "k" + juce::String (key) + "b" + juce::String (bar) + "s" + juce::String (step) + "On"; }
    static juce::String stepVelId (int key, int bar, int step) { return "k" + juce::String (key) + "b" + juce::String (bar) + "s" + juce::String (step) + "Vel"; }

    static juce::String keyName (int key)  { return key == 10 ? juce::String (".") : juce::String (key); }
    static juce::String midiNoteName (int midi);            // 42 -> "F#1"

    // The MIDI note a key currently sends (read from its note + octave dropdowns)
    int getKeyMidiNote (int key) const;

    // Preset files: the same XML the host gets from getStateInformation, saved as <name>.ndpreset
    // in  Documents/Past Tense Studios/NumDrums/Presets
    static juce::File getPresetFolder();        // creates the folder if it doesn't exist yet
    bool savePreset (const juce::File& file);
    bool loadPreset (const juce::File& file);

    juce::AudioProcessorValueTreeState apvts;   // everything that is saved lives here

    // Called from the UI (message thread) when a key goes down / up. Mouse and keyboard both use this.
    void keyEvent (int key, bool down);

    // For the pattern editor's running light: bar * maxSteps + step, or -1. One per key.
    std::atomic<int> playingIndex[numKeys];

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Cached pointers so processBlock doesn't do string lookups
    std::atomic<float>* noteParam[numKeys] {};
    std::atomic<float>* octParam[numKeys]  {};
    std::atomic<float>* modeParam[numKeys] {};
    std::atomic<float>* barOnParam[numKeys][numBars]  {};
    std::atomic<float>* barSubParam[numKeys][numBars] {};
    std::atomic<float>* stepOnParam[numKeys][numBars][maxSteps]  {};
    std::atomic<float>* stepVelParam[numKeys][numBars][maxSteps] {};

    // ---- UI -> audio thread queue of key presses/releases (like a Java BlockingQueue, but lock-free) ----
    struct KeyEvent { int key; bool down; };
    static constexpr int fifoSize = 256;
    juce::AbstractFifo fifo { fifoSize };
    KeyEvent fifoBuffer[fifoSize];

    // ---- engine state, one per key ----
    struct PendingOff { int note; double timeBeats; };

    struct KeyState
    {
        bool   down        = false;
        bool   pattern     = false;     // mode captured at key-down
        bool   hitSounding = false;     // a Hit-mode note-on is waiting for its note-off
        int    note        = 60;        // note captured at key-down
        double patternPos  = 0.0;       // beats since the pattern started
        juce::Array<PendingOff> pending;    // pattern note-offs we still owe
    };

    KeyState keys[numKeys];
    double sampleRate = 44100.0;

    static constexpr int    midiChannel  = 1;
    static constexpr int    hitVelocity  = 100;     // same as the HISE numkeys (Synth.playNote (note, 100))
    static constexpr double gateFraction = 0.5;     // pattern note length = 50% of its step

    void pressKey   (int key, juce::MidiBuffer& out);
    void releaseKey (int key, juce::MidiBuffer& out);
    void silenceKey (int key, int samplePos, juce::MidiBuffer& out);   // note-offs for anything still sounding
    void generatePattern (int key, int numSamples, double beatsPerSample, juce::MidiBuffer& out);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NumDrumsProcessor)
};
