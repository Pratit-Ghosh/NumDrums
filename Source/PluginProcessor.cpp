#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // Default note + octave dropdown for each key (index 0..9 = digits, 10 = "."), taken from the numkeys screenshot.
    // note index 0-11 = C..B; octave index 0-10 = octave -2..8 (so index 3 = octave 1)
    constexpr int defaultNoteIndex[NumDrumsProcessor::numKeys] = { 0, 4, 2, 6, 0, 5, 7, 1, 3, 5, 10 };
    constexpr int defaultOctIndex [NumDrumsProcessor::numKeys] = { 3, 3, 3, 3, 4, 3, 3, 4, 4, 4,  3 };

    const char* const noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NumDrumsProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray notes, octaves, subdivisions;
    for (auto* n : noteNames)             notes.add (n);
    for (int o = -2; o <= 8; ++o)         octaves.add (String (o));
    for (int i = 1; i <= maxSteps; ++i)   subdivisions.add (String (i));

    for (int key = 0; key < numKeys; ++key)
    {
        const String keyLabel = "Key " + keyName (key);

        layout.add (std::make_unique<AudioParameterChoice> (
            ParameterID { keyNoteId (key), 1 }, keyLabel + " Note", notes, defaultNoteIndex[key]));

        layout.add (std::make_unique<AudioParameterChoice> (
            ParameterID { keyOctId (key), 1 }, keyLabel + " Octave", octaves, defaultOctIndex[key]));

        layout.add (std::make_unique<AudioParameterBool> (
            ParameterID { keyModeId (key), 1 }, keyLabel + " Pattern Mode", false));      // false = Hit

        // The pattern parameters are saved in presets but hidden from DAW automation lists
        // (there are 11 x 72 of them, which would flood the host's parameter list).
        const auto boolAttrs = AudioParameterBoolAttributes().withAutomatable (false);
        const auto intAttrs  = AudioParameterIntAttributes().withAutomatable (false);
        const auto choiceAttrs = AudioParameterChoiceAttributes().withAutomatable (false);

        for (int bar = 0; bar < numBars; ++bar)
        {
            const String barName = keyLabel + " Bar " + String (bar + 1);

            // bars 1-2 start on, bars 3-4 start off
            layout.add (std::make_unique<AudioParameterBool> (
                ParameterID { barOnId (key, bar), 1 }, barName + " On", bar < 2, boolAttrs));

            layout.add (std::make_unique<AudioParameterChoice> (
                ParameterID { barSubId (key, bar), 1 }, barName + " Subdivision", subdivisions, 3, choiceAttrs)); // index 3 = "4"

            for (int step = 0; step < maxSteps; ++step)
            {
                const String stepName = barName + " Note " + String (step + 1);

                layout.add (std::make_unique<AudioParameterBool> (
                    ParameterID { stepOnId (key, bar, step), 1 }, stepName + " On", true, boolAttrs));

                layout.add (std::make_unique<AudioParameterInt> (
                    ParameterID { stepVelId (key, bar, step), 1 }, stepName + " Velocity", 1, 127, 100, intAttrs));
            }
        }
    }

    return layout;
}

//==============================================================================
NumDrumsProcessor::NumDrumsProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (int key = 0; key < numKeys; ++key)
    {
        playingIndex[key].store (-1);

        noteParam[key] = apvts.getRawParameterValue (keyNoteId (key));
        octParam[key]  = apvts.getRawParameterValue (keyOctId (key));
        modeParam[key] = apvts.getRawParameterValue (keyModeId (key));

        for (int bar = 0; bar < numBars; ++bar)
        {
            barOnParam[key][bar]  = apvts.getRawParameterValue (barOnId (key, bar));
            barSubParam[key][bar] = apvts.getRawParameterValue (barSubId (key, bar));

            for (int step = 0; step < maxSteps; ++step)
            {
                stepOnParam[key][bar][step]  = apvts.getRawParameterValue (stepOnId (key, bar, step));
                stepVelParam[key][bar][step] = apvts.getRawParameterValue (stepVelId (key, bar, step));
            }
        }
    }
}

void NumDrumsProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    fifo.reset();

    for (int key = 0; key < numKeys; ++key)
    {
        keys[key].down = false;
        keys[key].pattern = false;
        keys[key].hitSounding = false;
        keys[key].patternPos = 0.0;
        keys[key].pending.clear();
        playingIndex[key].store (-1);
    }
}

bool NumDrumsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

//==============================================================================
juce::String NumDrumsProcessor::midiNoteName (int midi)
{
    midi = juce::jlimit (0, 127, midi);
    return juce::String (noteNames[midi % 12]) + juce::String (midi / 12 - 2);   // 36 -> "C1", 42 -> "F#1"
}

int NumDrumsProcessor::getKeyMidiNote (int key) const
{
    const int n = (int) noteParam[key]->load();     // 0..11
    const int o = (int) octParam[key]->load();      // 0..10  (= octave -2..8)
    return juce::jlimit (0, 127, o * 12 + n);       // same formula as the HISE script
}

//==============================================================================
void NumDrumsProcessor::keyEvent (int key, bool down)
{
    if (key < 0 || key >= numKeys)
        return;

    int start1, size1, start2, size2;
    fifo.prepareToWrite (1, start1, size1, start2, size2);

    if (size1 > 0)
    {
        fifoBuffer[start1] = { key, down };
        fifo.finishedWrite (1);
    }
}

void NumDrumsProcessor::silenceKey (int key, int samplePos, juce::MidiBuffer& out)
{
    auto& k = keys[key];

    if (k.hitSounding)
        out.addEvent (juce::MidiMessage::noteOff (midiChannel, k.note), samplePos);

    for (const auto& p : k.pending)
        out.addEvent (juce::MidiMessage::noteOff (midiChannel, p.note), samplePos);

    k.hitSounding = false;
    k.pending.clear();
}

void NumDrumsProcessor::pressKey (int key, juce::MidiBuffer& out)
{
    auto& k = keys[key];

    if (k.down)                         // already down (e.g. mouse + keyboard at once): ignore
        return;

    silenceKey (key, 0, out);           // cut anything left over

    k.down    = true;
    k.note    = getKeyMidiNote (key);   // note and mode are captured at key-down
    k.pattern = modeParam[key]->load() >= 0.5f;

    if (k.pattern)
    {
        k.patternPos = 0.0;             // pattern restarts immediately, beat 0 = the key press
    }
    else
    {
        out.addEvent (juce::MidiMessage::noteOn (midiChannel, k.note, (juce::uint8) hitVelocity), 0);
        k.hitSounding = true;
    }
}

void NumDrumsProcessor::releaseKey (int key, juce::MidiBuffer& out)
{
    auto& k = keys[key];

    if (! k.down)
        return;

    silenceKey (key, 0, out);
    k.down = false;
    k.pattern = false;
    playingIndex[key].store (-1);
}

//==============================================================================
// Same pattern maths as PatternKeys, but per key and with that key's own note.
void NumDrumsProcessor::generatePattern (int key, int numSamples, double beatsPerSample, juce::MidiBuffer& out)
{
    auto& k = keys[key];

    const double pos0 = k.patternPos;
    const double pos1 = pos0 + numSamples * beatsPerSample;

    // A bar switched OFF is skipped completely (the loop gets shorter).
    // A bar that is ON but has every note off is a one-beat rest.
    int slotOfBar[numBars];
    int numOn = 0;
    for (int bar = 0; bar < numBars; ++bar)
        slotOfBar[bar] = (barOnParam[key][bar]->load() >= 0.5f) ? numOn++ : -1;

    if (numOn == 0)            // safety: never allow "all bars off"
    {
        slotOfBar[0] = 0;
        numOn = 1;
    }

    const double loopBeats = (double) numOn;    // 1 to 4 beats

    const int firstLoop = juce::jmax (0, (int) std::floor (pos0 / loopBeats));
    const int lastLoop  = (int) std::floor (pos1 / loopBeats);

    for (int loop = firstLoop; loop <= lastLoop; ++loop)
    {
        for (int bar = 0; bar < numBars; ++bar)
        {
            if (slotOfBar[bar] < 0)
                continue;

            const int sub = (int) barSubParam[key][bar]->load() + 1;     // choice index 0..7 -> 1..8

            for (int i = 0; i < sub && i < maxSteps; ++i)
            {
                if (stepOnParam[key][bar][i]->load() < 0.5f)
                    continue;

                const double t = loop * loopBeats + slotOfBar[bar] + (double) i / sub;   // time in beats
                if (t < pos0 || t >= pos1)
                    continue;

                const int offset = juce::jlimit (0, numSamples - 1,
                                                 (int) std::lround ((t - pos0) / beatsPerSample));
                const int vel = juce::jlimit (1, 127, (int) stepVelParam[key][bar][i]->load());

                out.addEvent (juce::MidiMessage::noteOn (midiChannel, k.note, (juce::uint8) vel), offset);
                k.pending.add ({ k.note, t + gateFraction / sub });
            }
        }
    }

    // note-offs that are due (they can land in a later block than their note-on)
    for (int n = k.pending.size(); --n >= 0;)
    {
        const auto p = k.pending.getUnchecked (n);

        if (p.timeBeats < pos1)
        {
            const int offset = juce::jlimit (0, numSamples - 1,
                                             (int) std::lround ((p.timeBeats - pos0) / beatsPerSample));
            out.addEvent (juce::MidiMessage::noteOff (midiChannel, p.note), offset);
            k.pending.remove (n);
        }
    }

    // tell the editor which step is "now" (for the running light)
    {
        const double loopPos = std::fmod (juce::jmax (0.0, pos0), loopBeats);
        const int slot = juce::jlimit (0, numOn - 1, (int) std::floor (loopPos));
        int index = -1;

        for (int bar = 0; bar < numBars; ++bar)
        {
            if (slotOfBar[bar] != slot)
                continue;

            const int sub  = (int) barSubParam[key][bar]->load() + 1;
            const int step = juce::jlimit (0, sub - 1, (int) std::floor ((loopPos - slot) * sub));
            index = bar * maxSteps + step;
        }

        playingIndex[key].store (index);
    }

    k.patternPos = pos1;
}

//==============================================================================
void NumDrumsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();                         // no internal sound

    const int numSamples = buffer.getNumSamples();

    // Tempo from the host (falls back to 120 if the host doesn't say)
    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto hostBpm = pos->getBpm())
                bpm = *hostBpm;
    if (bpm < 1.0)
        bpm = 120.0;

    const double beatsPerSample = bpm / 60.0 / sampleRate;

    juce::MidiBuffer out;

    // ---- 1. key presses/releases sent by the editor (mouse or numpad) ----
    {
        int start1, size1, start2, size2;
        fifo.prepareToRead (fifo.getNumReady(), start1, size1, start2, size2);

        for (int i = 0; i < size1; ++i)
        {
            const auto e = fifoBuffer[start1 + i];
            if (e.down) pressKey (e.key, out); else releaseKey (e.key, out);
        }
        for (int i = 0; i < size2; ++i)
        {
            const auto e = fifoBuffer[start2 + i];
            if (e.down) pressKey (e.key, out); else releaseKey (e.key, out);
        }

        fifo.finishedRead (size1 + size2);
    }

    // ---- 2. every key that is held in Pattern mode makes its notes for this block ----
    for (int key = 0; key < numKeys; ++key)
        if (keys[key].down && keys[key].pattern)
            generatePattern (key, numSamples, beatsPerSample, out);

    midi.swapWith (out);    // incoming MIDI is not passed through; only our output goes to the host
}

//==============================================================================
juce::AudioProcessorEditor* NumDrumsProcessor::createEditor()
{
    return new NumDrumsEditor (*this);
}

void NumDrumsProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void NumDrumsProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::File NumDrumsProcessor::getPresetFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("Past Tense Studios")
                   .getChildFile ("NumDrums")
                   .getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

bool NumDrumsProcessor::savePreset (const juce::File& file)
{
    if (auto xml = apvts.copyState().createXml())
        return xml->writeTo (file);

    return false;
}

bool NumDrumsProcessor::loadPreset (const juce::File& file)
{
    if (auto xml = juce::XmlDocument::parse (file))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            return true;
        }
    }

    return false;
}

// This creates the plugin object
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NumDrumsProcessor();
}
