#include "PresetBar.h"
#include "Presets.h"

using namespace juce;

PresetBar::PresetBar (RoboPitchProcessor& p) : proc (p)
{
    addAndMakeVisible (prevButton);
    addAndMakeVisible (nextButton);
    addAndMakeVisible (saveButton);
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (+1); };
    saveButton.onClick = [this] { if (onSaveRequested) onSaveRequested(); };
    prevButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    saveButton.setTooltip ("Save the current sound as a user preset");
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void PresetBar::resized()
{
    auto b = getLocalBounds();
    prevButton.setBounds (b.removeFromLeft (34));
    saveButton.setBounds (b.removeFromRight (58));
    b.removeFromRight (6);
    nextButton.setBounds (b.removeFromRight (34));
    b.reduce (6, 0);
    nameArea = b;
}

void PresetBar::tick (float dt)
{
    const int counter = proc.getPresetChangeCounter();
    const bool dirty = proc.isPresetDirty();
    if (counter != seenCounter) { seenCounter = counter; flash = 1.0f; }
    if (dirty != seenDirty) { seenDirty = dirty; repaint(); }
    if (flash > 0.0f)
    {
        flash = jmax (0.0f, flash - dt * 2.0f);
        repaint (nameArea);
    }
}

//==============================================================================
Array<PresetBar::Entry> PresetBar::entries() const
{
    Array<Entry> list;
    const auto& factory = RoboPresets::all();
    for (int i = 0; i < (int) factory.size(); ++i)
        list.add ({ false, i, {}, factory[(size_t) i].name });
    for (auto& f : proc.getUserPresets())
        list.add ({ true, -1, f, f.getFileNameWithoutExtension() });
    return list;
}

int PresetBar::currentEntry (const Array<Entry>& list) const
{
    if (! proc.isPresetUser())
        return proc.getCurrentProgram();
    for (int i = 0; i < list.size(); ++i)
        if (list[i].user && list[i].name == proc.getPresetName())
            return i;
    return -1;
}

void PresetBar::load (const Entry& e)
{
    if (e.user) proc.loadUserPreset (e.file);
    else        proc.loadFactoryPreset (e.index);
    repaint();
}

void PresetBar::stepPreset (int delta)
{
    const auto list = entries();
    if (list.isEmpty()) return;
    const int cur = currentEntry (list);
    const int next = cur < 0 ? 0 : (cur + delta + list.size()) % list.size();
    load (list[next]);
}

void PresetBar::showMenu()
{
    const auto list = entries();
    const int cur = currentEntry (list);

    PopupMenu menu;
    menu.addSectionHeader ("FACTORY");
    for (int i = 0; i < list.size(); ++i)
        if (! list[i].user)
            menu.addItem (i + 1, String (i + 1).paddedLeft ('0', 2) + "   " + list[i].name, true, i == cur);

    bool anyUser = false;
    for (int i = 0; i < list.size(); ++i)
    {
        if (! list[i].user) continue;
        if (! anyUser) { menu.addSectionHeader ("USER"); anyUser = true; }
        menu.addItem (i + 1, list[i].name, true, i == cur);
    }

    menu.addSeparator();
    menu.addItem (10001, "Save preset as...");
    menu.addItem (10002, "Open user preset folder");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
        [this, list] (int result)
        {
            if (result == 10001) { if (onSaveRequested) onSaveRequested(); return; }
            if (result == 10002)
            {
                auto folder = RoboPitchProcessor::getUserPresetFolder();
                folder.createDirectory();
                folder.startAsProcess();
                return;
            }
            if (result > 0 && result <= list.size())
                load (list[result - 1]);
        });
}

void PresetBar::mouseDown (const MouseEvent& e)
{
    if (nameArea.contains (e.getPosition()))
        showMenu();
}

//==============================================================================
void PresetBar::paint (Graphics& g)
{
    using namespace Robo;
    const auto r = nameArea.toFloat();
    const bool hover = isMouseOver (false) && nameArea.contains (getMouseXYRelative());

    g.setColour (bg0);
    g.fillRoundedRectangle (r, 8.0f);
    if (flash > 0.0f)
    {
        g.setColour (cyan.withAlpha (0.15f * flash));
        g.fillRoundedRectangle (r, 8.0f);
    }
    g.setColour (hover ? cyan.withAlpha (0.8f) : edgeHi);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.2f);

    const auto list = entries();
    const int cur = currentEntry (list);
    const int factoryCount = (int) RoboPresets::all().size();

    String category;
    if (! proc.isPresetUser()) category = "FACTORY " + String (cur + 1).paddedLeft ('0', 2) + "/" + String (factoryCount);
    else                       category = "USER";

    g.setFont (font (9.5f, true, 0.3f));
    g.setColour (proc.isPresetUser() ? magenta : cyan.withAlpha (0.8f));
    g.drawText (category, r.reduced (12.0f, 3.0f).withHeight (12.0f).translated (0.0f, 2.0f), Justification::centredLeft);

    String name = proc.getPresetName();
    if (proc.isPresetDirty()) name << " *";
    g.setFont (font (17.0f, true, 0.06f));
    g.setColour (text);
    g.drawText (name, r.reduced (12.0f, 0.0f).withTrimmedTop (12.0f).withTrimmedRight (16.0f), Justification::centredLeft, true);

    // caret
    Path caret;
    const float cx = r.getRight() - 14.0f, cy = r.getCentreY();
    caret.startNewSubPath (cx - 4.0f, cy - 2.0f);
    caret.lineTo (cx, cy + 2.5f);
    caret.lineTo (cx + 4.0f, cy - 2.0f);
    glowStroke (g, caret, cyan, 1.5f, hover ? 1.0f : 0.4f);
}

String PresetBar::getTooltip()
{
    const int cur = proc.getCurrentProgram();
    if (! proc.isPresetUser() && isPositiveAndBelow (cur, (int) RoboPresets::all().size()))
        return String (RoboPresets::all()[(size_t) cur].blurb) + "  (click for the preset list)";
    return "Click for the preset list";
}
