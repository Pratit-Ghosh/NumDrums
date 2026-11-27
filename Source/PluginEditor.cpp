#include "PluginEditor.h"
#include "Skin.h"
#include <BinaryData.h>

namespace
{
    // The four 808 key colours
    enum KeyColour { red = 0, orange, yellow, white, numKeyColours };

    const juce::Colour palette[numKeyColours] =
    {
        juce::Colour (0xffc92a3c),   // red
        juce::Colour (0xffe36d2b),   // orange
        juce::Colour (0xffd5c83a),   // yellow
        juce::Colour (0xffdedac4)    // cream white
    };

    // Colour of each group of 4 keys in each bar: { keys 1-4, keys 5-8 }
    const int groupColour[NumDrumsProcessor::numBars][2] =
    {
        { red,    orange },     // bar 1
        { yellow, white  },     // bar 2
        { orange, red    },     // bar 3
        { white,  yellow }      // bar 4
    };

    juce::Image loadPatternStrip (int colour)
    {
        switch (colour)
        {
            case red:    return juce::ImageFileFormat::loadFrom (BinaryData::key_red_png,    BinaryData::key_red_pngSize);
            case orange: return juce::ImageFileFormat::loadFrom (BinaryData::key_orange_png, BinaryData::key_orange_pngSize);
            case yellow: return juce::ImageFileFormat::loadFrom (BinaryData::key_yellow_png, BinaryData::key_yellow_pngSize);
            default:     return juce::ImageFileFormat::loadFrom (BinaryData::key_white_png,  BinaryData::key_white_pngSize);
        }
    }

    // numpad key artwork: key 0..9 = the digits, 10 = "."
    juce::Image loadNumKeyStrip (int key)
    {
        switch (key)
        {
            case 0:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_0_png,      BinaryData::numkey_0_pngSize);
            case 1:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_1_png,      BinaryData::numkey_1_pngSize);
            case 2:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_2_png,      BinaryData::numkey_2_pngSize);
            case 3:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_3_png,      BinaryData::numkey_3_pngSize);
            case 4:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_4_png,      BinaryData::numkey_4_pngSize);
            case 5:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_5_png,      BinaryData::numkey_5_pngSize);
            case 6:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_6_png,      BinaryData::numkey_6_pngSize);
            case 7:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_7_png,      BinaryData::numkey_7_pngSize);
            case 8:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_8_png,      BinaryData::numkey_8_pngSize);
            case 9:  return juce::ImageFileFormat::loadFrom (BinaryData::numkey_9_png,      BinaryData::numkey_9_pngSize);
            default: return juce::ImageFileFormat::loadFrom (BinaryData::numkey_period_png, BinaryData::numkey_period_pngSize);
        }
    }

    // typed character -> numkey index (same rule as the HISE script: "0".."9" and ".")
    int keyIndexForCharacter (juce::juce_wchar c)
    {
        if (c >= '0' && c <= '9') return (int) (c - '0');
        if (c == '.')             return 10;
        return -1;
    }

    juce::Image loadButtonStrip (bool presets)
    {
        return presets ? juce::ImageFileFormat::loadFrom (BinaryData::btn_presets_png, BinaryData::btn_presets_pngSize)
                       : juce::ImageFileFormat::loadFrom (BinaryData::btn_edit_png,    BinaryData::btn_edit_pngSize);
    }

    // Is the computer key for numpad key idx physically down right now? Checks BOTH the top-row key and
    // the numpad key, so it doesn't matter which one was pressed or how the OS reports its key code.
    bool isNumKeyPhysicallyDown (int idx)
    {
        static const int numpadCodes[NumDrumsProcessor::numKeys] =
        {
            juce::KeyPress::numberPad0, juce::KeyPress::numberPad1, juce::KeyPress::numberPad2,
            juce::KeyPress::numberPad3, juce::KeyPress::numberPad4, juce::KeyPress::numberPad5,
            juce::KeyPress::numberPad6, juce::KeyPress::numberPad7, juce::KeyPress::numberPad8,
            juce::KeyPress::numberPad9, juce::KeyPress::numberPadDecimalPoint
        };

        const int topRow = (idx == 10) ? (int) '.' : (int) '0' + idx;
        return juce::KeyPress::isKeyCurrentlyDown (topRow) || juce::KeyPress::isKeyCurrentlyDown (numpadCodes[idx]);
    }

    // If the OS never confirmed the key was down (so we can't poll it), release after this long with no key-repeat
    constexpr juce::uint32 fallbackReleaseMs = 700;

    // window background: the skin image stretched to fill (falls back to a plain gradient)
    void paintBackground (juce::Graphics& g, const juce::Image& image, juce::Rectangle<int> bounds)
    {
        if (image.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (image, bounds.toFloat(), juce::RectanglePlacement::stretchToFit);
            return;
        }

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c3034), 0.0f, 0.0f,
                                                 juce::Colour (0xff1b1d20), 0.0f, (float) bounds.getHeight(), false));
        g.fillAll();
    }

    constexpr int panelHeaderHeight = 56;
}

//==============================================================================
// PatternPanel
//==============================================================================
PatternPanel::PatternPanel (NumDrumsProcessor& p) : proc (p)
{
    juce::StringArray subdivisions;
    for (int i = 1; i <= NumDrumsProcessor::maxSteps; ++i)
        subdivisions.add (juce::String (i));

    juce::Image strips[numKeyColours];
    for (int k = 0; k < numKeyColours; ++k)
        strips[k] = loadPatternStrip (k);

    backgroundImage = juce::ImageFileFormat::loadFrom (BinaryData::bg_pattern_png, BinaryData::bg_pattern_pngSize);

    // header
    keyLabel.setFont (juce::Font (juce::FontOptions (28.0f, juce::Font::bold)));
    keyLabel.setColour (juce::Label::textColourId, juce::Colour (0xffd5d9dc));
    keyLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (keyLabel);

    sendsLabel.setFont (juce::Font (juce::FontOptions (18.0f)));
    sendsLabel.setColour (juce::Label::textColourId, juce::Colour (0xff3aa0d0));
    sendsLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (sendsLabel);

    addAndMakeVisible (modeSwitch);

    closeButton.onClick = [this]
    {
        hidePanel();
        if (onClose)
            onClose();
    };
    addAndMakeVisible (closeButton);

    // the four bar rows (same as PatternKeys)
    for (int b = 0; b < NumDrumsProcessor::numBars; ++b)
    {
        auto& ui = bars[b];

        ui.title.setText ("Bar " + juce::String (b + 1), juce::dontSendNotification);
        ui.title.setFont (ui.title.getFont().withHeight (22.0f).boldened());
        ui.title.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (ui.title);

        ui.subCaption.setText ("Subdivision", juce::dontSendNotification);
        ui.subCaption.setFont (ui.subCaption.getFont().withHeight (12.0f));
        addAndMakeVisible (ui.subCaption);

        addAndMakeVisible (ui.barOn);
        ui.subBox.addItemList (subdivisions, 1);        // item IDs 1..8
        ui.subBox.setWantsKeyboardFocus (false);
        addAndMakeVisible (ui.subBox);

        for (int i = 0; i < NumDrumsProcessor::maxSteps; ++i)
        {
            ui.stepOn[i].setFilmstrip (strips[groupColour[b][i / 4]]);
            addAndMakeVisible (ui.stepOn[i]);
            addAndMakeVisible (ui.vel[i]);
        }
    }
}

PatternPanel::~PatternPanel()
{
    stopTimer();
    detachAll();
}

void PatternPanel::detachAll()
{
    modeAtt.reset();

    for (auto& ui : bars)
    {
        ui.barOnAtt.reset();
        ui.subAtt.reset();

        for (int i = 0; i < NumDrumsProcessor::maxSteps; ++i)
        {
            ui.stepOnAtt[i].reset();
            ui.velAtt[i].reset();
        }
    }
}

void PatternPanel::showKey (int key)
{
    detachAll();
    currentKey = key;

    modeAtt = std::make_unique<ButtonAtt> (proc.apvts, NumDrumsProcessor::keyModeId (key), modeSwitch);

    for (int b = 0; b < NumDrumsProcessor::numBars; ++b)
    {
        auto& ui = bars[b];

        ui.barOnAtt = std::make_unique<ButtonAtt> (proc.apvts, NumDrumsProcessor::barOnId (key, b), ui.barOn);
        ui.subAtt   = std::make_unique<ComboAtt>  (proc.apvts, NumDrumsProcessor::barSubId (key, b), ui.subBox);

        for (int i = 0; i < NumDrumsProcessor::maxSteps; ++i)
        {
            ui.stepOnAtt[i] = std::make_unique<ButtonAtt> (proc.apvts, NumDrumsProcessor::stepOnId (key, b, i), ui.stepOn[i]);
            ui.velAtt[i]    = std::make_unique<SliderAtt> (proc.apvts, NumDrumsProcessor::stepVelId (key, b, i), ui.vel[i]);
        }
    }

    keyLabel.setText ("Key " + NumDrumsProcessor::keyName (key), juce::dontSendNotification);

    setVisible (true);
    toFront (false);
    startTimerHz (30);
    timerCallback();
}

void PatternPanel::hidePanel()
{
    stopTimer();
    setVisible (false);
}

//==============================================================================
juce::Rectangle<int> PatternPanel::getRowBounds (int bar) const
{
    auto area = getLocalBounds().reduced (14);
    area.removeFromTop (panelHeaderHeight);

    const int rowH = area.getHeight() / NumDrumsProcessor::numBars;
    area.removeFromTop (rowH * bar);
    return area.removeFromTop (rowH).reduced (0, 4);
}

void PatternPanel::paint (juce::Graphics& g)
{
    paintBackground (g, backgroundImage, getLocalBounds());

    // 4-colour stripe under the header
    if (Skin::drawPatternStripe)
    {
        const int stripeW = (getWidth() - 28) / NumDrumsProcessor::numBars;
        for (int b = 0; b < NumDrumsProcessor::numBars; ++b)
        {
            g.setColour (palette[b]);
            g.fillRect (14 + b * stripeW, 14 + panelHeaderHeight - 4, stripeW, 3);
        }
    }

    // row panels
    if (Skin::drawPatternRows)
    {
        for (int b = 0; b < NumDrumsProcessor::numBars; ++b)
        {
            auto row = getRowBounds (b).toFloat();
            g.setColour (juce::Colour (0xff353b40));
            g.fillRoundedRectangle (row, 8.0f);
            g.setColour (juce::Colour (0xff15181a));
            g.drawRoundedRectangle (row, 8.0f, 1.0f);
        }
    }
}

void PatternPanel::resized()
{
    // header: [Key N] [Sends X] [HIT|PATTERN] ............ [Close]
    {
        auto header = getLocalBounds().reduced (14).removeFromTop (panelHeaderHeight - 6);

        closeButton.setBounds (header.removeFromRight (90).withSizeKeepingCentre (90, 30));
        keyLabel.setBounds (header.removeFromLeft (120));
        sendsLabel.setBounds (header.removeFromLeft (150));
        modeSwitch.setBounds (header.removeFromLeft (200).withSizeKeepingCentre (200, 32));
    }

    for (int b = 0; b < NumDrumsProcessor::numBars; ++b)
    {
        auto& ui = bars[b];
        auto row = getRowBounds (b).reduced (10, 8);

        // left: tick box + "Bar N"
        auto left = row.removeFromLeft (80);
        ui.barOn.setBounds (left.removeFromTop (26).removeFromLeft (28));
        ui.title.setBounds (left);

        // right: subdivision dropdown
        auto right = row.removeFromRight (92);
        auto rightMid = right.withSizeKeepingCentre (right.getWidth(), 20 + 28);
        ui.subCaption.setBounds (rightMid.removeFromTop (20));
        ui.subBox.setBounds (rightMid.removeFromLeft (76));

        // middle: 8 keys, each with its velocity box underneath
        const int colW = row.getWidth() / NumDrumsProcessor::maxSteps;
        for (int i = 0; i < NumDrumsProcessor::maxSteps; ++i)
        {
            auto cell = row.removeFromLeft (colW).reduced (4, 0);
            ui.vel[i].setBounds (cell.removeFromBottom (24));
            cell.removeFromBottom (4);
            ui.stepOn[i].setBounds (cell);
        }
    }
}

//==============================================================================
// Runs ~30x a second while the panel is open: shows what the key sends, greys out
// everything in Hit mode, greys out unused slots, locks the last bar that is on,
// and moves the running light.
void PatternPanel::timerCallback()
{
    auto value = [this] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };

    sendsLabel.setText ("Sends " + NumDrumsProcessor::midiNoteName (proc.getKeyMidiNote (currentKey)),
                        juce::dontSendNotification);

    const bool patternMode = value (NumDrumsProcessor::keyModeId (currentKey)) > 0.5f;

    int numOn = 0;
    for (int b = 0; b < NumDrumsProcessor::numBars; ++b)
        if (value (NumDrumsProcessor::barOnId (currentKey, b)) > 0.5f)
            ++numOn;

    bool forcedFirst = false;
    if (numOn == 0)                         // e.g. a preset with every bar off
    {
        if (auto* p = proc.apvts.getParameter (NumDrumsProcessor::barOnId (currentKey, 0)))
            p->setValueNotifyingHost (1.0f);
        forcedFirst = true;
        numOn = 1;
    }

    const int playing = patternMode ? proc.playingIndex[currentKey].load() : -1;

    for (int b = 0; b < NumDrumsProcessor::numBars; ++b)
    {
        const bool barOn = value (NumDrumsProcessor::barOnId (currentKey, b)) > 0.5f || (forcedFirst && b == 0);
        const int  sub   = (int) value (NumDrumsProcessor::barSubId (currentKey, b)) + 1;

        bars[b].barOn.setEnabled (patternMode && ! (barOn && numOn == 1));   // last bar standing can't be turned off
        bars[b].subBox.setEnabled (patternMode && barOn);

        for (int i = 0; i < NumDrumsProcessor::maxSteps; ++i)
        {
            const bool enabled = patternMode && barOn && i < sub;
            bars[b].stepOn[i].setEnabled (enabled);
            bars[b].vel[i].setEnabled (enabled);
            bars[b].stepOn[i].setRunning (enabled && playing == b * NumDrumsProcessor::maxSteps + i);
        }
    }
}

//==============================================================================
// PresetPanel
//==============================================================================
PresetPanel::PresetPanel (NumDrumsProcessor& p) : proc (p)
{
    list.setRowHeight (26);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff15181a));
    list.setColour (juce::ListBox::outlineColourId,    juce::Colour (0xff5a5f64));
    list.setOutlineThickness (1);
    list.setWantsKeyboardFocus (false);
    addAndMakeVisible (list);

    nameEditor.setTextToShowWhenEmpty ("preset name", juce::Colour (0xff80868b));
    nameEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff1b2024));
    nameEditor.setColour (juce::TextEditor::textColourId,       juce::Colour (0xffd5d9dc));
    nameEditor.setColour (juce::TextEditor::outlineColourId,    juce::Colour (0xff5a5f64));
    nameEditor.onTextChange = [this] { pendingOverwrite = {}; pendingDelete = {}; };
    addAndMakeVisible (nameEditor);

    saveButton.onClick   = [this] { saveCurrent(); };
    loadButton.onClick   = [this] { loadSelected(); };
    deleteButton.onClick = [this] { deleteSelected(); };
    for (auto* b : { &saveButton, &loadButton, &deleteButton })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    statusLabel.setFont (juce::Font (juce::FontOptions (13.0f)));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff3aa0d0));
    addAndMakeVisible (statusLabel);

    refresh();
}

void PresetPanel::say (const juce::String& message)
{
    statusLabel.setText (message, juce::dontSendNotification);
}

void PresetPanel::refresh()
{
    files = NumDrumsProcessor::getPresetFolder().findChildFiles (juce::File::findFiles, false, "*.ndpreset");

    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
    });

    list.updateContent();
    list.repaint();

    const bool hasSelection = list.getSelectedRow() >= 0;
    loadButton.setEnabled (hasSelection);
    deleteButton.setEnabled (hasSelection);
}

void PresetPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xf0202326));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (juce::Colour (0xff5a5f64));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

    g.setColour (juce::Colour (0xffd5d9dc));
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
    g.drawText ("PRESETS", 14, 8, 200, 26, juce::Justification::centredLeft);
}

void PresetPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (30);                                   // title

    statusLabel.setBounds (r.removeFromBottom (22));
    r.removeFromBottom (4);

    auto row = r.removeFromBottom (30);                     // [ name .............. ] [Save] [Load] [Delete]
    deleteButton.setBounds (row.removeFromRight (70));
    row.removeFromRight (4);
    loadButton.setBounds (row.removeFromRight (70));
    row.removeFromRight (4);
    saveButton.setBounds (row.removeFromRight (70));
    row.removeFromRight (6);
    nameEditor.setBounds (row);

    r.removeFromBottom (8);
    list.setBounds (r);
}

void PresetPanel::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (! juce::isPositiveAndBelow (row, files.size()))
        return;

    if (selected)
    {
        g.setColour (juce::Colour (0xff3aa0d0).withAlpha (0.35f));
        g.fillRect (0, 0, width, height);
    }

    g.setColour (juce::Colour (0xffd5d9dc));
    g.setFont (juce::Font (juce::FontOptions (15.0f)));
    g.drawText (files[row].getFileNameWithoutExtension(), 10, 0, width - 20, height, juce::Justification::centredLeft);
}

void PresetPanel::selectedRowsChanged (int lastRowSelected)
{
    pendingOverwrite = {};
    pendingDelete = {};

    const bool valid = juce::isPositiveAndBelow (lastRowSelected, files.size());
    loadButton.setEnabled (valid);
    deleteButton.setEnabled (valid);

    if (valid)
        nameEditor.setText (files[lastRowSelected].getFileNameWithoutExtension(), false);
}

void PresetPanel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    list.selectRow (row);
    loadSelected();
}

void PresetPanel::loadSelected()
{
    const int row = list.getSelectedRow();
    if (! juce::isPositiveAndBelow (row, files.size()))
        return;

    const auto file = files[row];
    say (proc.loadPreset (file) ? "Loaded \"" + file.getFileNameWithoutExtension() + "\""
                                : "Could not load that file");
}

void PresetPanel::saveCurrent()
{
    const auto name = juce::File::createLegalFileName (nameEditor.getText().trim());
    if (name.isEmpty())
    {
        say ("Type a name first");
        return;
    }

    const auto file = NumDrumsProcessor::getPresetFolder().getChildFile (name + ".ndpreset");

    if (file.existsAsFile() && pendingOverwrite != name)    // first click: ask by saying so
    {
        pendingOverwrite = name;
        say ("\"" + name + "\" exists. Click Save again to overwrite it");
        return;
    }

    pendingOverwrite = {};

    if (proc.savePreset (file))
    {
        say ("Saved \"" + name + "\"");
        refresh();

        for (int i = 0; i < files.size(); ++i)              // select the file we just saved
            if (files[i] == file)
                list.selectRow (i);
    }
    else
    {
        say ("Could not save (is the folder writable?)");
    }
}

void PresetPanel::deleteSelected()
{
    const int row = list.getSelectedRow();
    if (! juce::isPositiveAndBelow (row, files.size()))
        return;

    const auto file = files[row];
    const auto name = file.getFileNameWithoutExtension();

    if (pendingDelete != name)                              // first click: ask by saying so
    {
        pendingDelete = name;
        say ("Click Delete again to delete \"" + name + "\"");
        return;
    }

    pendingDelete = {};
    say (file.deleteFile() ? "Deleted \"" + name + "\"" : "Could not delete that file");
    list.deselectAllRows();
    refresh();
}

//==============================================================================
// NumDrumsEditor
//==============================================================================
NumDrumsEditor::NumDrumsEditor (NumDrumsProcessor& p)
    : AudioProcessorEditor (&p), proc (p), presetPanel (p), panel (p)
{
    backgroundImage = juce::ImageFileFormat::loadFrom (BinaryData::bg_main_png, BinaryData::bg_main_pngSize);

    juce::StringArray notes, octaves;
    for (auto* n : { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" })
        notes.add (n);
    for (int o = -2; o <= 8; ++o)
        octaves.add (juce::String (o));

    auto styleBox = [this] (juce::ComboBox& box)
    {
        box.setLookAndFeel (&comboLook);
        box.setWantsKeyboardFocus (false);      // so the numpad keys keep reaching the editor
        box.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1b2024));
        box.setColour (juce::ComboBox::textColourId,       juce::Colour (0xffd5d9dc));
        box.setColour (juce::ComboBox::outlineColourId,    juce::Colour (0xff5a5f64));
        box.setColour (juce::ComboBox::arrowColourId,      juce::Colour (0xffd5d9dc));
    };

    for (int key = 0; key < NumDrumsProcessor::numKeys; ++key)
    {
        keys[key].setFilmstrip (loadNumKeyStrip (key), 2);
        keys[key].onPressChanged = [this, key] (bool down)
        {
            proc.keyEvent (key, down);
            ++(down ? dbgNoteOn : dbgNoteOff);
            showDebug ((down ? "note-on " : "note-off ") + NumDrumsProcessor::keyName (key));
        };
        keys[key].onEditClick = [this, key] { panel.showKey (key); };
        addAndMakeVisible (keys[key]);

        noteBox[key].addItemList (notes, 1);            // item IDs 1..12
        octBox[key].addItemList (octaves, 1);           // item IDs 1..11
        styleBox (noteBox[key]);
        styleBox (octBox[key]);
        addAndMakeVisible (noteBox[key]);
        addAndMakeVisible (octBox[key]);

        noteAtt[key] = std::make_unique<ComboAtt> (proc.apvts, NumDrumsProcessor::keyNoteId (key), noteBox[key]);
        octAtt[key]  = std::make_unique<ComboAtt> (proc.apvts, NumDrumsProcessor::keyOctId (key),  octBox[key]);
    }

    presetsButton.setFilmstrip (loadButtonStrip (true), 3);
    presetsButton.onClick = [this]
    {
        const bool show = presetsButton.getToggleState();
        presetPanel.setVisible (show);

        if (show)
        {
            presetPanel.refresh();
            presetPanel.toFront (false);
        }
    };
    addAndMakeVisible (presetsButton);

    editButton.setFilmstrip (loadButtonStrip (false), 3);
    editButton.onClick = [this] { setEditMode (editButton.getToggleState()); };
    addAndMakeVisible (editButton);

    addChildComponent (presetPanel);        // over the key grid, under the pattern panel
    addChildComponent (panel);              // added last = drawn on top; hidden until a key is clicked in Edit mode

    setWantsKeyboardFocus (true);
    addMouseListener (this, true);          // also hear mouse clicks on the child components

    setResizable (true, true);
    setResizeLimits (620, 534, 1440, 1240);
    getConstrainer()->setFixedAspectRatio ((double) Skin::defaultWidth / (double) Skin::defaultHeight);   // keeps skins undistorted
    setSize (Skin::defaultWidth, Skin::defaultHeight);

    startTimerHz (60);                      // polls for released numpad keys
    showDebug ("ready");
}

NumDrumsEditor::~NumDrumsEditor()
{
    stopTimer();

    for (int key = 0; key < NumDrumsProcessor::numKeys; ++key)
    {
        noteBox[key].setLookAndFeel (nullptr);
        octBox[key].setLookAndFeel (nullptr);
    }

    // never leave a note hanging if the window is closed while a key is down
    for (int key = 0; key < NumDrumsProcessor::numKeys; ++key)
        if (keys[key].isPressed())
            proc.keyEvent (key, false);
}

//==============================================================================
void NumDrumsEditor::setEditMode (bool shouldEdit)
{
    for (auto& k : keys)
        k.setEditMode (shouldEdit);
}

void NumDrumsEditor::mouseDown (const juce::MouseEvent& e)
{
    if (dynamic_cast<juce::TextEditor*> (e.originalComponent) != nullptr)
        return;                             // typing a preset name: leave the focus alone

    grabKeyboardFocus();
}

//==============================================================================
// Computer keyboard.
//
// Press:   keyPressed. The OS repeats it while the key is held; repeats are only noted, never re-trigger.
// Release: we ask the OS whether the physical key (top-row OR numpad version) is still down, both when a
//          key-up arrives (keyStateChanged) and 60x a second. If the OS couldn't confirm the key was down
//          at press time, we fall back to key-up events and a timeout instead.
//
// keyStateChanged returns true for our keys so JUCE does NOT forward the raw key to the host
// (otherwise Studio One would also run its own numpad shortcuts and could echo the keys back).
bool NumDrumsEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCtrlDown() || mods.isAltDown() || mods.isCommandDown())
        return false;                       // leave shortcuts to the host

    const int idx = keyIndexForCharacter (key.getTextCharacter());
    if (idx < 0)
        return false;

    const auto now = juce::Time::getMillisecondCounter();
    auto& k = kb[idx];

    if (! k.held)
    {
        k.held = true;
        k.pollTrusted = isNumKeyPhysicallyDown (idx);
        k.lastEventMs = now;
        ++dbgDown;
        keys[idx].setKeyboardHeld (true);
        showDebug ("DOWN " + NumDrumsProcessor::keyName (idx) + "  code=0x" + juce::String::toHexString (key.getKeyCode())
                   + "  os-confirms=" + (k.pollTrusted ? "yes" : "NO"));
    }
    else
    {
        k.lastEventMs = now;                // OS key-repeat
        ++dbgRepeat;
    }

    return true;
}

bool NumDrumsEditor::keyStateChanged (bool isKeyDown)
{
    bool ours = false;
    for (int idx = 0; idx < NumDrumsProcessor::numKeys; ++idx)
        if (kb[idx].held || isNumKeyPhysicallyDown (idx))
            ours = true;

    if (! isKeyDown)
        ++dbgKeyUpEvents;

    releaseKeysThatCameUp (! isKeyDown);
    return ours;
}

void NumDrumsEditor::releaseKeysThatCameUp (bool fromKeyUpEvent)
{
    const auto now = juce::Time::getMillisecondCounter();

    for (int idx = 0; idx < NumDrumsProcessor::numKeys; ++idx)
    {
        auto& k = kb[idx];
        if (! k.held)
            continue;

        const char* why = nullptr;

        if (k.pollTrusted)
        {
            if (! isNumKeyPhysicallyDown (idx))
            {
                why = "os";
                ++dbgRelPoll;
            }
        }
        else if (fromKeyUpEvent)
        {
            why = "key-up event";
            ++dbgRelEvent;
        }
        else if (now - k.lastEventMs > fallbackReleaseMs)
        {
            why = "timeout";
            ++dbgRelTimeout;
        }

        if (why != nullptr)
        {
            k.held = false;
            keys[idx].setKeyboardHeld (false);
            showDebug ("UP " + NumDrumsProcessor::keyName (idx) + "  (" + why + ")");
        }
    }
}

void NumDrumsEditor::timerCallback()
{
    releaseKeysThatCameUp (false);

    if (! focusRequested && isShowing())    // like keyPanel.grabFocus() in the HISE onInit
    {
        focusRequested = true;
        grabKeyboardFocus();
    }
}

void NumDrumsEditor::showDebug (const juce::String& lastEvent)
{
    if (! Skin::showKeyDebug)
        return;

    debugText = "last: " + lastEvent
              + "   |   key-downs " + juce::String (dbgDown) + "  repeats " + juce::String (dbgRepeat)
              + "  key-up events " + juce::String (dbgKeyUpEvents)
              + "   |   released by: os " + juce::String (dbgRelPoll) + " / event " + juce::String (dbgRelEvent)
              + " / timeout " + juce::String (dbgRelTimeout)
              + "   |   note-on " + juce::String (dbgNoteOn) + "  note-off " + juce::String (dbgNoteOff);
    repaint();
}

//==============================================================================
void NumDrumsEditor::paint (juce::Graphics& g)
{
    paintBackground (g, backgroundImage, getLocalBounds());

    if (Skin::showKeyDebug)
    {
        const float s = (float) getWidth() / (float) Skin::defaultWidth;
        g.setColour (juce::Colour (0xffb0b6bb));
        g.setFont (juce::Font (juce::FontOptions (11.5f * s)));
        g.drawText (debugText, juce::Rectangle<float> (14.0f * s, (float) (Skin::defaultHeight - 26) * s,
                                                       (float) (Skin::defaultWidth - 28) * s, 20.0f * s),
                    juce::Justification::centredLeft, true);
    }
}

void NumDrumsEditor::resized()
{
    panel.setBounds (getLocalBounds());

    // everything below is laid out in design pixels (see Skin.h) and scaled with the window
    const float s = (float) getWidth() / (float) Skin::defaultWidth;
    auto scaled = [s] (int x, int y, int w, int h)
    {
        return juce::Rectangle<float> ((float) x * s, (float) y * s, (float) w * s, (float) h * s).toNearestInt();
    };

    presetsButton.setBounds (scaled (Skin::buttonX, Skin::buttonY, Skin::buttonW, Skin::buttonH));
    editButton.setBounds (scaled (Skin::buttonX + Skin::buttonW + Skin::buttonGap, Skin::buttonY,
                                  Skin::buttonW, Skin::buttonH));
    presetPanel.setBounds (scaled (Skin::presetX, Skin::presetY, Skin::presetW, Skin::presetH));

    // numpad arrangement; the "0" key is wide
    struct Slot { int key, row, col; };
    static const Slot slots[] =
    {
        { 7, 0, 0 }, { 8, 0, 1 }, { 9, 0, 2 },
        { 4, 1, 0 }, { 5, 1, 1 }, { 6, 1, 2 },
        { 1, 2, 0 }, { 2, 2, 1 }, { 3, 2, 2 },
        { 0, 3, 0 },              { 10, 3, 2 }
    };

    for (const auto& slot : slots)
    {
        const int x = Skin::gridX + slot.col * Skin::pitchX;
        const int y = Skin::gridY + slot.row * Skin::pitchY;
        const int w = (slot.key == 0) ? Skin::wideKeyW : Skin::keyW;

        keys[slot.key].setBounds (scaled (x, y, w, Skin::keyH));

        auto combos = scaled (x, y + Skin::keyH + Skin::comboGap, w, Skin::comboH);
        noteBox[slot.key].setBounds (combos.removeFromLeft (juce::roundToInt ((float) combos.getWidth() * 0.5f)));
        combos.removeFromLeft (juce::roundToInt (3.0f * s));
        octBox[slot.key].setBounds (combos);
    }
}
