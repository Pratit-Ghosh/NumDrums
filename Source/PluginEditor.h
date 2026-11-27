#pragma once

#include "PluginProcessor.h"

//==============================================================================
// Draws one frame of a vertical filmstrip (equally tall frames, top to bottom)
// into 'bounds', keeping the artwork's proportions.
//==============================================================================
inline void drawFilmstripFrame (juce::Graphics& g, const juce::Image& strip, int numFrames,
                                int frame, juce::Rectangle<float> bounds)
{
    const int fw = strip.getWidth();
    const int fh = strip.getHeight() / juce::jmax (1, numFrames);
    const int f  = juce::jlimit (0, juce::jmax (1, numFrames) - 1, frame);

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (strip.getClippedImage ({ 0, f * fh, fw, fh }), bounds,
                 juce::RectanglePlacement::centred);
}

//==============================================================================
// A main-panel numpad key. Filmstrip frames, top to bottom: 0 = up, 1 = pressed.
// Pressed by the mouse OR by the computer keyboard (the editor calls setKeyboardHeld).
// In Edit mode a click does not play the key; it asks the editor to open the key's panel.
//==============================================================================
class NumKey : public juce::Component
{
public:
    std::function<void (bool)> onPressChanged;   // fires when the key goes down / up (mouse or keyboard)
    std::function<void()>      onEditClick;      // fires on a click while in Edit mode

    void setFilmstrip (const juce::Image& strip, int numFrames = 2)
    {
        filmstrip = strip;
        frames = juce::jmax (1, numFrames);
        repaint();
    }

    // width / height of one frame, so the editor can lay the key out without stretching it
    float getAspect() const
    {
        if (! filmstrip.isValid())
            return 1.0f;
        return (float) filmstrip.getWidth() / ((float) filmstrip.getHeight() / (float) frames);
    }

    void setEditMode (bool shouldEdit)
    {
        editMode = shouldEdit;
        setMouseCursor (shouldEdit ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    void setKeyboardHeld (bool held) { keyboardHeld = held; update(); }
    bool isPressed() const           { return pressed; }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        if (filmstrip.isValid())
        {
            drawFilmstripFrame (g, filmstrip, frames, pressed ? 1 : 0, bounds);
        }
        else
        {
            g.setColour (pressed ? juce::Colour (0xff2a2a2a) : juce::Colour (0xff3c3c3c));
            g.fillRoundedRectangle (bounds.reduced (3.0f), 10.0f);
        }

        if (editMode)       // orange outline = "click me to edit"
        {
            g.setColour (juce::Colour (0xffe36d2b).withAlpha (hover ? 0.95f : 0.5f));
            g.drawRoundedRectangle (bounds.reduced (2.0f), 12.0f, hover ? 3.0f : 2.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (editMode)
        {
            if (onEditClick)
                onEditClick();
            return;
        }

        if (e.mods.isLeftButtonDown())
        {
            mouseHeld = true;
            update();
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (mouseHeld)
        {
            mouseHeld = false;
            update();
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true;  if (editMode) repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hover = false; if (editMode) repaint(); }

private:
    void update()
    {
        const bool now = mouseHeld || keyboardHeld;
        if (now == pressed)
            return;

        pressed = now;
        repaint();

        if (onPressChanged)
            onPressChanged (pressed);
    }

    juce::Image filmstrip;
    int  frames = 2;
    bool mouseHeld = false, keyboardHeld = false, pressed = false;
    bool editMode = false, hover = false;
};

//==============================================================================
// "Presets" / "Edit" style button: dark plate, LED on the left, small grey text.
//==============================================================================
class LedButton : public juce::Button
{
public:
    explicit LedButton (const juce::String& label) : juce::Button (label)
    {
        setClickingTogglesState (true);
    }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        const bool enabled = isEnabled();
        const bool on      = getToggleState();
        const float alpha  = enabled ? 1.0f : 0.4f;

        auto r = getLocalBounds().toFloat().reduced (1.0f);

        g.setColour (juce::Colour (isDown ? 0xff222527 : 0xff2b2e31).withAlpha (alpha));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (isOver && enabled ? 0xff7a7f84 : 0xff55595d).withAlpha (alpha));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);

        // LED
        const float d = 12.0f;
        const juce::Point<float> c (r.getX() + 16.0f, r.getCentreY());
        g.setColour (juce::Colour (0xff111213));
        g.fillEllipse (juce::Rectangle<float> (d + 4.0f, d + 4.0f).withCentre (c));

        if (on && enabled)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff2a1a).withAlpha (0.5f), c.x, c.y,
                                                     juce::Colour (0xffff2a1a).withAlpha (0.0f), c.x + 14.0f, c.y, true));
            g.fillEllipse (juce::Rectangle<float> (28.0f, 28.0f).withCentre (c));
        }

        g.setColour (on ? juce::Colour (0xffff2a1a) : juce::Colour (0xff3a1a1c));
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c));

        g.setColour (juce::Colour (0xffc8cdd1).withAlpha (alpha));
        g.setFont (juce::Font (juce::FontOptions (14.0f)));
        g.drawText (getButtonText(), getLocalBounds().withTrimmedLeft (32), juce::Justification::centredLeft);
    }
};

//==============================================================================
// Hit | Pattern switch. Toggle state OFF = Hit (left), ON = Pattern (right).
//==============================================================================
class ModeSwitch : public juce::Button
{
public:
    ModeSwitch() : juce::Button ("mode") { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool, bool) override
    {
        const bool pattern = getToggleState();
        const float alpha  = isEnabled() ? 1.0f : 0.4f;

        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colour (0xff15181a));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (juce::Colour (0xff5a5f64).withAlpha (alpha));
        g.drawRoundedRectangle (r, 7.0f, 1.0f);

        auto left  = r.withWidth (r.getWidth() * 0.5f);
        auto right = left.withX (r.getCentreX());

        // the "thumb" sits under the active side
        g.setColour ((pattern ? juce::Colour (0xffc92a3c) : juce::Colour (0xffd5c83a)).withAlpha (alpha));
        g.fillRoundedRectangle ((pattern ? right : left).reduced (3.0f), 5.0f);

        g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
        g.setColour ((pattern ? juce::Colour (0xff9aa0a5) : juce::Colour (0xff111111)).withAlpha (alpha));
        g.drawText ("HIT", left, juce::Justification::centred);
        g.setColour ((pattern ? juce::Colours::white : juce::Colour (0xff9aa0a5)).withAlpha (alpha));
        g.drawText ("PATTERN", right, juce::Justification::centred);
    }
};

//==============================================================================
// A pattern step key. Filmstrip frames, top to bottom:
//   0 = unused/greyed, 1 = note off, 2 = note on, 3 = running light
//==============================================================================
class StepButton : public juce::Button
{
public:
    StepButton() : juce::Button ("step") { setClickingTogglesState (true); }

    void setFilmstrip (const juce::Image& strip, int numFrames = 4)
    {
        filmstrip = strip;
        frames = juce::jmax (1, numFrames);
        repaint();
    }

    void setRunning (bool shouldBeRunning)
    {
        if (running != shouldBeRunning)
        {
            running = shouldBeRunning;
            repaint();
        }
    }

    void paintButton (juce::Graphics& g, bool, bool) override
    {
        const int frame = ! isEnabled()      ? 0
                        : running            ? 3
                        : getToggleState()   ? 2
                                             : 1;

        if (filmstrip.isValid())
        {
            drawFilmstripFrame (g, filmstrip, frames, frame, getLocalBounds().toFloat());
        }
        else
        {
            g.setColour (frame == 0 ? juce::Colours::darkgrey : frame == 1 ? juce::Colours::darkred : juce::Colours::red);
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f), 4.0f);
        }
    }

private:
    juce::Image filmstrip;
    int frames = 4;
    bool running = false;
};

//==============================================================================
// A number box you change by click-dragging UP/DOWN on it (double-click resets).
// It's a Slider underneath, so the parameter attachment works as normal.
//==============================================================================
class VelocityBox : public juce::Slider
{
public:
    VelocityBox()
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (200);          // pixels of dragging for the full 1-127 range
        setScrollWheelEnabled (true);
    }

    void paint (juce::Graphics& g) override
    {
        const bool enabled = isEnabled();
        auto r = getLocalBounds().toFloat().reduced (1.0f);

        g.setColour (juce::Colour (0xff1b2024));
        g.fillRoundedRectangle (r, 3.0f);

        const double lo = getMinimum(), hi = getMaximum();
        const float frac = hi > lo ? (float) ((getValue() - lo) / (hi - lo)) : 0.0f;
        g.setColour (juce::Colour (0xff3aa0d0).withAlpha (enabled ? 0.35f : 0.08f));
        g.fillRoundedRectangle (r.withTrimmedTop (r.getHeight() * (1.0f - frac)), 3.0f);

        g.setColour ((enabled && isMouseOverOrDragging()) ? juce::Colours::white
                                                          : juce::Colour (0xffb0b6bb).withAlpha (enabled ? 1.0f : 0.25f));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);

        g.setColour (juce::Colours::white.withAlpha (enabled ? 1.0f : 0.3f));
        g.setFont (15.0f);
        g.drawText (juce::String ((int) getValue()), getLocalBounds(), juce::Justification::centred);
    }
};

//==============================================================================
// The per-key pattern panel (the old PatternKeys editor, plus a header):
//   [Key 3]  [Sends F#1]  [ HIT | PATTERN ]                 [Close]
// It is one panel that gets re-pointed at whichever key was clicked (showKey).
// In Hit mode the pattern rows are greyed out because they don't apply.
//==============================================================================
class PatternPanel : public juce::Component,
                     private juce::Timer
{
public:
    explicit PatternPanel (NumDrumsProcessor&);
    ~PatternPanel() override;

    std::function<void()> onClose;

    void showKey (int key);
    void hidePanel();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    juce::Rectangle<int> getRowBounds (int bar) const;
    void detachAll();

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct BarUI
    {
        juce::Label title, subCaption;
        juce::ToggleButton barOn;
        juce::ComboBox subBox;
        StepButton  stepOn[NumDrumsProcessor::maxSteps];
        VelocityBox vel[NumDrumsProcessor::maxSteps];

        // Attachments are declared LAST so they are destroyed FIRST
        std::unique_ptr<ButtonAtt> barOnAtt;
        std::unique_ptr<ComboAtt>  subAtt;
        std::unique_ptr<ButtonAtt> stepOnAtt[NumDrumsProcessor::maxSteps];
        std::unique_ptr<SliderAtt> velAtt[NumDrumsProcessor::maxSteps];
    };

    NumDrumsProcessor& proc;
    int currentKey = 0;

    juce::Image backgroundImage;                            // Assets/bg_pattern.png
    juce::Label keyLabel, sendsLabel;
    ModeSwitch modeSwitch;
    juce::TextButton closeButton { "Close" };
    BarUI bars[NumDrumsProcessor::numBars];

    std::unique_ptr<ButtonAtt> modeAtt;     // after the components: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatternPanel)
};

//==============================================================================
// Preset browser: a list of preset files in the preset folder + a name box.
//   click a row = select it (its name goes in the box), double-click or Load = load it,
//   Save = save the current settings under the name in the box, Delete = delete the selected file.
// Overwriting and deleting ask you to click a second time (no pop-up windows inside the DAW).
//==============================================================================
class PresetPanel : public juce::Component,
                    private juce::ListBoxModel
{
public:
    explicit PresetPanel (NumDrumsProcessor&);

    void refresh();                         // re-read the folder

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    int  getNumRows() override { return files.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

    void loadSelected();
    void saveCurrent();
    void deleteSelected();
    void say (const juce::String& message);

    NumDrumsProcessor& proc;
    juce::Array<juce::File> files;
    juce::ListBox list { "presets", this };
    juce::TextEditor nameEditor;
    juce::TextButton saveButton { "Save" }, loadButton { "Load" }, deleteButton { "Delete" };
    juce::Label statusLabel;

    juce::String pendingOverwrite, pendingDelete;   // first click remembered here, second click does it

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetPanel)
};

//==============================================================================
// Main window: the numpad, Presets + Edit buttons, the vertical "NUMDRUMS" title.
// Keyboard: digits 0-9 and "." (matched by the typed character, like the HISE version)
// press the keys; releasing the physical key releases the note.
//==============================================================================
class NumDrumsEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit NumDrumsEditor (NumDrumsProcessor&);
    ~NumDrumsEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void mouseDown (const juce::MouseEvent&) override;     // any click in the window re-grabs keyboard focus

private:
    void timerCallback() override;
    void setEditMode (bool shouldEdit);
    void releaseKeysThatCameUp();

    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    NumDrumsProcessor& proc;

    NumKey keys[NumDrumsProcessor::numKeys];
    juce::ComboBox noteBox[NumDrumsProcessor::numKeys];
    juce::ComboBox octBox[NumDrumsProcessor::numKeys];
    LedButton presetsButton { "Presets" };
    LedButton editButton    { "Edit" };
    juce::Image backgroundImage;                            // Assets/bg_main.png
    PresetPanel presetPanel;                                // covers the key grid when the Presets button is on
    PatternPanel panel;                                     // covers the whole window when open

    int keyboardCode[NumDrumsProcessor::numKeys] {};        // physical key currently holding each numkey (0 = none)
    bool focusRequested = false;
    juce::Rectangle<int> titleBounds;

    // Attachments are declared LAST so they are destroyed FIRST
    std::unique_ptr<ComboAtt> noteAtt[NumDrumsProcessor::numKeys];
    std::unique_ptr<ComboAtt> octAtt[NumDrumsProcessor::numKeys];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NumDrumsEditor)
};
