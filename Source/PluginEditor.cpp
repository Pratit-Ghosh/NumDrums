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

    // largest rectangle with the given width/height ratio that fits inside r, centred
    juce::Rectangle<int> fitAspect (juce::Rectangle<int> r, float aspect)
    {
        float w = (float) r.getWidth(), h = (float) r.getHeight();

        if (w / h > aspect) w = h * aspect;
        else                h = w / aspect;

        return juce::Rectangle<float> (w, h).withCentre (r.toFloat().getCentre()).toNearestInt();
    }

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

    auto styleBox = [] (juce::ComboBox& box)
    {
        box.setWantsKeyboardFocus (false);      // so the numpad keys keep reaching the editor
        box.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1b2024));
        box.setColour (juce::ComboBox::textColourId,       juce::Colour (0xffd5d9dc));
        box.setColour (juce::ComboBox::outlineColourId,    juce::Colour (0xff5a5f64));
        box.setColour (juce::ComboBox::arrowColourId,      juce::Colour (0xffd5d9dc));
    };

    for (int key = 0; key < NumDrumsProcessor::numKeys; ++key)
    {
        keys[key].setFilmstrip (loadNumKeyStrip (key), 2);
        keys[key].onPressChanged = [this, key] (bool down) { proc.keyEvent (key, down); };
        keys[key].onEditClick    = [this, key]             { panel.showKey (key); };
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

    editButton.onClick = [this] { setEditMode (editButton.getToggleState()); };
    addAndMakeVisible (editButton);

    addChildComponent (presetPanel);        // over the key grid, under the pattern panel
    addChildComponent (panel);              // added last = drawn on top; hidden until a key is clicked in Edit mode

    setWantsKeyboardFocus (true);
    addMouseListener (this, true);          // also hear mouse clicks on the child components

    setResizable (true, true);
    setResizeLimits (620, 506, 1520, 1241);
    getConstrainer()->setFixedAspectRatio ((double) Skin::defaultWidth / (double) Skin::defaultHeight);   // keeps skins undistorted
    setSize (Skin::defaultWidth, Skin::defaultHeight);

    startTimerHz (60);                      // polls for released numpad keys
}

NumDrumsEditor::~NumDrumsEditor()
{
    stopTimer();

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
bool NumDrumsEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCtrlDown() || mods.isAltDown() || mods.isCommandDown())
        return false;                       // leave shortcuts to the host

    const int idx = keyIndexForCharacter (key.getTextCharacter());
    if (idx < 0)
        return false;

    if (keyboardCode[idx] == 0)             // OS key-repeat sends keyPressed again while held: ignore those
    {
        keyboardCode[idx] = key.getKeyCode();
        keys[idx].setKeyboardHeld (true);
    }

    return true;
}

bool NumDrumsEditor::keyStateChanged (bool)
{
    releaseKeysThatCameUp();
    return false;
}

void NumDrumsEditor::releaseKeysThatCameUp()
{
    for (int idx = 0; idx < NumDrumsProcessor::numKeys; ++idx)
    {
        if (keyboardCode[idx] != 0 && ! juce::KeyPress::isKeyCurrentlyDown (keyboardCode[idx]))
        {
            keyboardCode[idx] = 0;
            keys[idx].setKeyboardHeld (false);
        }
    }
}

void NumDrumsEditor::timerCallback()
{
    // Some hosts don't forward key-up events, so also ask the OS whether each key is still down.
    releaseKeysThatCameUp();

    if (! focusRequested && isShowing())    // like keyPanel.grabFocus() in the HISE onInit
    {
        focusRequested = true;
        grabKeyboardFocus();
    }
}

//==============================================================================
void NumDrumsEditor::paint (juce::Graphics& g)
{
    paintBackground (g, backgroundImage, getLocalBounds());

    // vertical plugin name on the right
    auto strip = titleBounds.toFloat();
    if (strip.isEmpty())
        return;

    // 4-colour stripe down the strip's left edge
    if (Skin::drawTitleStripe)
    {
        const float segH = strip.getHeight() / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (palette[i]);
            g.fillRect (strip.getX(), strip.getY() + i * segH, 3.0f, segH);
        }
    }

    if (! Skin::drawTitle)
        return;

    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi,
                                                     strip.getCentreX(), strip.getCentreY()));

    const float size = juce::jmin (strip.getWidth() * 0.45f, strip.getHeight() / 8.5f);
    g.setColour (juce::Colour (0xffd5d9dc));
    g.setFont (juce::Font (juce::FontOptions (size, juce::Font::bold)).withExtraKerningFactor (0.10f));

    // after the rotation the text runs along the strip's height
    g.drawText ("NUMDRUMS",
                juce::Rectangle<float> (strip.getHeight(), strip.getWidth()).withCentre (strip.getCentre()),
                juce::Justification::centred, false);
}

void NumDrumsEditor::resized()
{
    panel.setBounds (getLocalBounds());

    auto area = getLocalBounds().reduced (14);

    auto header = area.removeFromTop (34);
    presetsButton.setBounds (header.removeFromLeft (120));
    header.removeFromLeft (8);
    editButton.setBounds (header.removeFromLeft (120));

    area.removeFromTop (6);
    titleBounds = area.removeFromRight (juce::roundToInt ((float) area.getWidth() * 0.24f));
    presetPanel.setBounds (area);

    // 4 rows x 3 columns, same arrangement as a numpad; the "0" key is two columns wide
    const int cellW = area.getWidth() / 3;
    const int cellH = area.getHeight() / 4;

    struct Slot { int key, row, col, span; };
    static const Slot slots[] =
    {
        { 7, 0, 0, 1 }, { 8, 0, 1, 1 }, { 9, 0, 2, 1 },
        { 4, 1, 0, 1 }, { 5, 1, 1, 1 }, { 6, 1, 2, 1 },
        { 1, 2, 0, 1 }, { 2, 2, 1, 1 }, { 3, 2, 2, 1 },
        { 0, 3, 0, 2 },                 { 10, 3, 2, 1 }
    };

    for (const auto& s : slots)
    {
        juce::Rectangle<int> cell (area.getX() + s.col * cellW, area.getY() + s.row * cellH, cellW * s.span, cellH);

        cell.removeFromBottom (28);                         // room for the note + octave dropdowns
        const auto keyRect = fitAspect (cell.reduced (8, 4), keys[s.key].getAspect());
        keys[s.key].setBounds (keyRect);

        auto combos = juce::Rectangle<int> (keyRect.getX(), keyRect.getBottom() + 4, keyRect.getWidth(), 22);
        noteBox[s.key].setBounds (combos.removeFromLeft (juce::roundToInt ((float) combos.getWidth() * 0.55f)));
        combos.removeFromLeft (3);
        octBox[s.key].setBounds (combos);
    }

    repaint();
}
