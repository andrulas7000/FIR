// FIR editor, included at the end of Plugin.cpp.
// Left: plugin browser, always visible. Right: top bar (wordmark, PLUG-IN / CORRECCIÓN tabs, status, macros) over
// either the child's own editor or the correction page: control strip, three plots, status bar. Macros open as an overlay.
#pragma once

namespace ui
{
// Muted browns, red accent: corrected signal = red, plugin solo = amber, original = warm grey.
const Colour bgTop { 0xff261f1c }, bgBottom { 0xff110d0c }, panel { 0xff211b18 }, raised { 0xff332925 },
    box { 0xff1e1816 }, plotBg { 0xff0f0c0b }, plotBg2 { 0xff171211 },
    text { 0xffece5df }, dim { 0xff9e9088 }, faint { 0xff655a54 },
    accent { 0xffe8483f }, amber { 0xffe0a35a }, grey { 0xffa39c96 }, warn { 0xfff0b54a }, bad { 0xffff3d3d }, good { 0xff9cc46b };

inline Font font (float h, bool bold = false) { return Font (FontOptions (h, bold ? Font::bold : Font::plain)); }

// Thin line with a soft glow under it.
inline void glow (Graphics& g, const Path& p, Colour c, float w = 1.6f)
{
    g.setColour (c.withAlpha (0.12f));
    g.strokePath (p, PathStrokeType (w * 4, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (c);
    g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
}

inline void panelBox (Graphics& g, Rectangle<float> r, Colour fill, float radius = 8)
{
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0, 2), radius);
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);
    g.setColour (Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1);
}
} // namespace ui

//==============================================================================
struct Look : LookAndFeel_V4
{
    Look()
    {
        using namespace ui;
        setColour (ResizableWindow::backgroundColourId, bgBottom);
        setColour (ComboBox::textColourId, text);
        setColour (PopupMenu::backgroundColourId, Colour (0xff251e1b));
        setColour (PopupMenu::textColourId, text);
        setColour (PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.22f));
        setColour (PopupMenu::highlightedTextColourId, text);
        setColour (TextEditor::backgroundColourId, panel);
        setColour (TextEditor::textColourId, text);
        setColour (TextEditor::outlineColourId, Colours::white.withAlpha (0.07f));
        setColour (TextEditor::focusedOutlineColourId, accent.withAlpha (0.6f));
        setColour (ListBox::backgroundColourId, Colours::transparentBlack);
        setColour (Label::textColourId, text);
        setColour (TextButton::textColourOffId, text);
        setColour (TextButton::textColourOnId, Colour (0xfffff4ec));
        setColour (TooltipWindow::backgroundColourId, raised);
        setColour (TooltipWindow::textColourId, text);
        setColour (TooltipWindow::outlineColourId, faint);
        setColour (ScrollBar::thumbColourId, faint);
        setColour (CaretComponent::caretColourId, accent);
    }

    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) override
    {
        auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4);
        const float r = jmin (b.getWidth(), b.getHeight()) / 2, ang = a0 + pos * (a1 - a0);
        const float from = s.getProperties()["bipolar"] ? (a0 + a1) / 2 : a0;
        const auto c = b.getCentre();
        const PathStrokeType stroke (3, PathStrokeType::curved, PathStrokeType::rounded);

        Path track, val;
        track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, a1, true);
        val.addCentredArc (c.x, c.y, r - 3, r - 3, 0, jmin (from, ang), jmax (from, ang), true);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.strokePath (track, stroke);
        g.setColour (ui::accent.withAlpha (0.18f));
        g.strokePath (val, PathStrokeType (8, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (ui::accent);
        g.strokePath (val, stroke);

        const float kr = r - 10;
        g.setColour (Colours::black.withAlpha (0.4f));
        g.fillEllipse (c.x - kr, c.y - kr + 2, kr * 2, kr * 2);
        g.setGradientFill (ColourGradient (ui::raised.brighter (0.2f), c.x, c.y - kr, ui::panel.darker (0.3f), c.x, c.y + kr, false));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1);
        g.setColour (ui::text);
        g.drawLine ({ c.getPointOnCircumference (kr * 0.3f, ang), c.getPointOnCircumference (kr * 0.82f, ang) }, 2.2f);
    }

    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        if (b.getProperties()["tab"]) // main tabs: just an underline
        {
            if (b.getToggleState() || over)
            {
                g.setColour (b.getToggleState() ? ui::accent : ui::faint);
                g.fillRoundedRectangle (r.removeFromBottom (3).reduced (10, 0), 1.5f);
            }
            return;
        }
        const bool on = b.getToggleState(), primary = b.getProperties()["primary"];
        auto fill = on ? ui::accent : primary ? ui::accent.withAlpha (0.16f) : ui::panel;
        if (! b.isEnabled())
            fill = fill.withMultipliedAlpha (0.4f);
        else if (down)
            fill = fill.darker (0.15f);
        else if (over)
            fill = fill.brighter (0.1f);
        Path p;
        const bool l = b.isConnectedOnLeft(), rt = b.isConnectedOnRight();
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5, 5, ! l, ! rt, ! l, ! rt);
        g.setColour (fill);
        g.fillPath (p);
        g.setColour (on || primary ? ui::accent.withAlpha (0.6f) : Colours::white.withAlpha (0.07f));
        g.strokePath (p, PathStrokeType (1));
    }

    Font getTextButtonFont (TextButton& b, int) override { return b.getProperties()["tab"] ? ui::font (13.5f, true) : ui::font (13.5f); }

    void drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box) override
    {
        auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (ui::panel.brighter (box.isMouseOver (true) ? 0.06f : 0.0f));
        g.fillRoundedRectangle (r, 5);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (r, 5, 1);
        Path arrow;
        const float ax = (float) w - 14, ay = (float) h * 0.5f;
        arrow.startNewSubPath (ax - 4, ay - 2);
        arrow.lineTo (ax, ay + 2);
        arrow.lineTo (ax + 4, ay - 2);
        g.setColour (ui::dim);
        g.strokePath (arrow, PathStrokeType (1.5f));
    }

    Font getComboBoxFont (ComboBox&) override { return ui::font (13.5f); }
    Font getPopupMenuFont() override { return ui::font (14.0f); }

    void positionComboBoxText (ComboBox& box, Label& l) override
    {
        l.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
        l.setFont (getComboBoxFont (box));
    }

    // A/B switch: amber = listening to the plugin alone.
    void drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        auto sw = r.removeFromLeft (40).withSizeKeepingCentre (36, 20);
        const bool on = b.getToggleState();
        g.setColour (on ? ui::amber.withAlpha (0.9f) : ui::panel.brighter (over ? 0.12f : 0.0f));
        g.fillRoundedRectangle (sw, 10);
        g.setColour (Colours::white.withAlpha (0.1f));
        g.drawRoundedRectangle (sw, 10, 1);
        const float d = 16;
        g.setColour (ui::text);
        g.fillEllipse (on ? sw.getRight() - d - 2 : sw.getX() + 2, sw.getCentreY() - d / 2, d, d);
        g.setFont (ui::font (13.5f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (6), Justification::centredLeft);
    }
};

//==============================================================================
// Row of buttons bound to an AudioParameterChoice.
struct Segmented : Component
{
    OwnedArray<TextButton> buttons;
    std::unique_ptr<ParameterAttachment> att;

    Segmented (RangedAudioParameter& p, const StringArray& labels, const StringArray& tips = {})
    {
        for (int i = 0; i < labels.size(); ++i)
        {
            auto* b = buttons.add (new TextButton (labels[i], tips[i]));
            b->setConnectedEdges ((i > 0 ? Button::ConnectedOnLeft : 0) | (i < labels.size() - 1 ? Button::ConnectedOnRight : 0));
            b->onClick = [this, i] { att->setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (b);
        }
        att = std::make_unique<ParameterAttachment> (p, [this] (float v)
                                                     {
                                                         for (int k = 0; k < buttons.size(); ++k)
                                                             buttons[k]->setToggleState (k == roundToInt (v), dontSendNotification);
                                                     });
        att->sendInitialUpdate();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        const int w = r.getWidth() / jmax (1, buttons.size());
        for (auto* b : buttons)
            b->setBounds (b == buttons.getLast() ? r : r.removeFromLeft (w));
    }
};

struct Knob : Component
{
    Slider s { Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox };
    String name;
    std::function<String (double)> fmt;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> att;

    Knob (AudioProcessorValueTreeState& st, const String& id, const String& n, bool bipolar, std::function<String (double)> f)
        : name (n), fmt (std::move (f))
    {
        s.getProperties().set ("bipolar", bipolar);
        s.onValueChange = [this] { repaint(); };
        att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (st, id, s);
        auto* p = st.getParameter (id);
        s.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        s.setTooltip (n + ": arrastra, doble clic = valor por defecto"_u);
        addAndMakeVisible (s);
    }

    void resized() override { s.setBounds (getLocalBounds().withTrimmedBottom (32)); }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().removeFromBottom (32);
        g.setColour (ui::text);
        g.setFont (ui::font (13.5f));
        g.drawText (fmt (s.getValue()), r.removeFromTop (16), Justification::centred);
        g.setColour (ui::dim);
        g.setFont (ui::font (11.5f));
        g.drawText (name, r, Justification::centred);
    }
};

struct Pill : Component, SettableTooltipClient
{
    String label;
    Colour colour = ui::dim;

    void set (const String& l, Colour c, const String& tip)
    {
        if (l != label || c != colour)
            repaint();
        label = l, colour = c;
        setTooltip (tip);
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (colour.withAlpha (0.12f));
        g.fillRoundedRectangle (r, r.getHeight() / 2);
        g.setColour (colour.withAlpha (0.5f));
        g.drawRoundedRectangle (r, r.getHeight() / 2, 1);
        g.setColour (colour);
        g.fillEllipse (r.getX() + 12, r.getCentreY() - 4, 8, 8);
        g.setColour (ui::text);
        g.setFont (ui::font (13.0f));
        g.drawText (label, r.withTrimmedLeft (28).withTrimmedRight (10), Justification::centredLeft, true);
    }
};

//==============================================================================
// Verification area, all at once: the test square on top (original / plugin solo / corrected, stats in the corner),
// excess phase and group delay below.
struct Display : Component
{
    std::shared_ptr<Analysis> a;
    String message;

    static void caption (Graphics& g, Rectangle<int> r, const String& title, const String& right, Colour rightColour = ui::faint)
    {
        g.setFont (ui::font (10.5f, true));
        g.setColour (ui::dim);
        g.drawText (title, r, Justification::centredLeft);
        g.setFont (ui::font (10.5f));
        g.setColour (rightColour);
        g.drawText (right, r, Justification::centredRight);
    }

    void paint (Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour (ui::box);
        g.fillRoundedRectangle (bounds, 8);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 8, 1);

        auto r = getLocalBounds().reduced (9);
        auto wave = r.removeFromTop (r.getHeight() * 53 / 100);
        r.removeFromTop (9);
        auto phase = r.removeFromLeft ((r.getWidth() - 9) / 2);
        r.removeFromLeft (9);
        for (auto p : { wave, phase, r })
        {
            g.setColour (p == wave ? ui::plotBg : ui::plotBg2);
            g.fillRoundedRectangle (p.toFloat(), 6);
        }
        if (a == nullptr)
        {
            g.setColour (ui::dim);
            g.setFont (ui::font (16.0f));
            g.drawFittedText (message, wave.reduced (40), Justification::centred, 3);
            return;
        }

        caption (g, wave.reduced (10, 6).removeFromTop (16), "ONDA  ·  cuadrada 100 Hz"_u, {});
        drawWave (g, wave.reduced (12).withTrimmedTop (64).withTrimmedBottom (14).toFloat());
        drawStats (g, wave);
        drawCurves (g, phase, true);
        drawCurves (g, r, false);
    }

    void drawWave (Graphics& g, Rectangle<float> r)
    {
        float scale = 0.01f;
        for (auto* v : { &a->sqOrig, &a->sqSolo, &a->sqCorr })
            for (float s : *v)
                scale = jmax (scale, std::abs (s));
        scale *= 1.15f;
        auto yOf = [&] (float v) { return r.getCentreY() - v / scale * r.getHeight() / 2; };

        g.setColour (Colours::white.withAlpha (0.05f));
        for (float v : { -0.5f, 0.5f })
            g.drawHorizontalLine ((int) yOf (v * scale), r.getX(), r.getRight());
        g.setColour (Colours::white.withAlpha (0.1f));
        g.drawHorizontalLine ((int) yOf (0), r.getX(), r.getRight());

        auto path = [&] (const std::vector<float>& v)
        {
            Path p;
            for (size_t i = 0; i < v.size(); ++i)
            {
                const float x = r.getX() + r.getWidth() * (float) i / (float) (v.size() - 1);
                i == 0 ? p.startNewSubPath (x, yOf (v[i])) : p.lineTo (x, yOf (v[i]));
            }
            return p;
        };
        auto corr = path (a->sqCorr);
        Path fill (corr);
        fill.lineTo (r.getRight(), yOf (0));
        fill.lineTo (r.getX(), yOf (0));
        fill.closeSubPath();
        g.setColour (ui::accent.withAlpha (0.07f));
        g.fillPath (fill);

        g.setColour (ui::grey.withAlpha (0.6f));
        g.strokePath (path (a->sqOrig), PathStrokeType (1.2f));
        ui::glow (g, path (a->sqSolo), ui::amber);
        ui::glow (g, corr, ui::accent, 1.8f);

        g.setColour (ui::faint);
        g.setFont (ui::font (11.0f));
        g.drawText ("2 periodos · 20 ms"_u, r.toNearestInt().removeFromBottom (14).translated (0, 18), Justification::centredRight);
    }

    // One small log-frequency panel: plugin (amber) vs corrected chain (red). Range in the caption, no y labels.
    void drawCurves (Graphics& g, Rectangle<int> panel, bool phase)
    {
        const auto& f = a->freqs;
        const auto& p = phase ? a->phasePlugin : a->gdPlugin;
        const auto& c = phase ? a->phaseChain : a->gdChain;
        if (f.size() < 2)
            return;

        float lo = 1e9f, hi = -1e9f;
        const float clamp = phase ? 1e9f : 50.0f;
        for (auto* v : { &p, &c })
            for (float s : *v)
                if (std::isfinite (s))
                    lo = jmin (lo, jmax (s, -clamp)), hi = jmax (hi, jmin (s, clamp));
        auto range = phase ? String (roundToInt (hi)) + " … "_u + String (roundToInt (lo)) + "°"_u
                           : String (std::abs (lo) < 0.05f ? 0.0f : lo, 1) + " … "_u + String (hi, 1) + " ms";

        bool any = false;
        for (bool b : a->regularized)
            any = any || b;
        caption (g, panel.reduced (10, 6).removeFromTop (16), phase ? "FASE" : "RETARDO DE GRUPO",
                 any ? "boost limitado (modo C)   ·   "_u + range : range, any ? ui::warn.withAlpha (0.85f) : ui::faint);

        auto r = panel.reduced (10).withTrimmedTop (22).withTrimmedBottom (16).toFloat();
        const float pad = jmax (1.0f, (hi - lo) * 0.08f);
        lo -= pad, hi += pad;
        auto xOf = [&] (float hz) { return r.getX() + r.getWidth() * std::log (hz / f.front()) / std::log (f.back() / f.front()); };
        auto yOf = [&] (float v) { return jmap (jlimit (lo, hi, v), lo, hi, r.getBottom(), r.getY()); };

        // Mode C: where the boost limit kicks in.
        for (size_t i = 0; i + 1 < f.size(); ++i)
            if (a->regularized[i])
            {
                g.setColour (ui::warn.withAlpha (0.08f));
                g.fillRect (Rectangle<float>::leftTopRightBottom (xOf (f[i]), r.getY(), xOf (f[i + 1]), r.getBottom()));
            }

        g.setFont (ui::font (10.5f));
        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            if (hz < f.front() || hz > f.back())
                continue;
            g.setColour (Colours::white.withAlpha (0.06f));
            g.drawVerticalLine ((int) xOf (hz), r.getY(), r.getBottom());
            g.setColour (ui::faint);
            g.drawText (hz >= 1000 ? String (hz / 1000, 0) + "k" : String (hz, 0), (int) xOf (hz) - 20, (int) r.getBottom() + 3, 40, 13, Justification::centred);
        }

        auto curve = [&] (const std::vector<float>& v)
        {
            Path path;
            for (size_t i = 0; i < v.size(); ++i)
                i == 0 ? path.startNewSubPath (xOf (f[i]), yOf (v[i])) : path.lineTo (xOf (f[i]), yOf (v[i]));
            return path;
        };
        ui::glow (g, curve (p), ui::amber);
        ui::glow (g, curve (c), ui::accent, 1.8f);
    }

    // Discreet legend in the wave panel's top-right corner.
    void drawStats (Graphics& g, Rectangle<int> wave)
    {
        auto box = wave.reduced (8).removeFromTop (58).removeFromRight (310).toFloat();
        g.setColour (ui::box.withAlpha (0.92f));
        g.fillRoundedRectangle (box, 6);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (box.reduced (0.5f), 6, 1);
        auto rows = box.reduced (10, 5);
        auto row = [&] (Colour c, const String& name, const pl::Levels& lv, const String& extra)
        {
            auto line = rows.removeFromTop (16);
            g.setColour (c);
            g.fillEllipse (line.getX(), line.getCentreY() - 3, 6, 6);
            g.setColour (ui::text);
            g.setFont (ui::font (11.5f));
            g.drawText (name, line.withTrimmedLeft (12).removeFromLeft (86), Justification::centredLeft);
            g.setColour (ui::dim);
            g.drawText ("crest " + String (lv.crestDb, 2) + " dB" + extra, line.withTrimmedLeft (98), Justification::centredLeft);
        };
        row (ui::grey, "Original", a->lvOrig, {});
        row (ui::amber, "Plugin solo", a->lvSolo, "  ·  null "_u + String (a->nullSolo, 1) + " dB");
        row (ui::accent, "Corregido", a->lvCorr, "  ·  null "_u + String (a->nullCorr, 1) + " dB");
    }
};

//==============================================================================
struct Browser : Component, private ListBoxModel
{
    PhaseLock& proc;
    TextEditor search;
    ListBox list { {}, this };
    TextButton scan { "Escanear…"_u }, load { "Cargar" };
    Array<PluginDescription> shown;
    std::function<void()> onDone;

    explicit Browser (PhaseLock& p) : proc (p)
    {
        search.setTextToShowWhenEmpty ("Buscar plugin…"_u, ui::faint);
        search.setFont (ui::font (13.5f));
        search.setIndents (8, 6);
        search.onTextChange = [this] { refresh(); };
        search.onReturnKey = [this] { loadSelected(); };
        list.setRowHeight (24);
        load.onClick = [this] { loadSelected(); };
        load.setTooltip ("Carga el plugin seleccionado (también con doble clic)");
        scan.setTooltip ("Abre el escáner; usa Options… → Scan for new or updated plug-ins. Cada archivo se escanea en un proceso aparte."_u);
        scan.onClick = [this] { openScanner(); };
        for (auto* c : std::initializer_list<Component*> { &search, &list, &scan, &load })
            addAndMakeVisible (c);
    }

    void refresh()
    {
        shown.clear();
        const auto q = search.getText().trim();
        for (auto& d : proc.host->list.getTypes())
            if (q.isEmpty() || d.name.containsIgnoreCase (q) || d.manufacturerName.containsIgnoreCase (q))
                shown.add (d);
        list.updateContent();
        list.repaint();
    }

    void paint (Graphics& g) override
    {
        g.setColour (ui::box);
        g.fillRoundedRectangle (list.getBounds().toFloat(), 6);
        if (shown.isEmpty())
        {
            g.setColour (ui::dim);
            g.setFont (ui::font (13.0f));
            g.drawFittedText (proc.host->list.getNumTypes() == 0 ? "La lista está vacía: pulsa Escanear…"_u : "Ningún resultado"_u,
                              list.getBounds().reduced (20), Justification::centred, 3);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (28);
        scan.setBounds (head.removeFromRight (84));
        head.removeFromRight (6);
        search.setBounds (head);
        r.removeFromTop (6);
        load.setBounds (r.removeFromBottom (28));
        r.removeFromBottom (6);
        list.setBounds (r);
    }

    void loadSelected()
    {
        const int row = shown.size() == 1 ? 0 : list.getSelectedRow();
        if (isPositiveAndBelow (row, shown.size()) && proc.loadChild (shown[row]) && onDone)
            onDone();
    }

    void openScanner()
    {
        DialogWindow::LaunchOptions o;
        auto* pl = new PluginListComponent (proc.host->formats, proc.host->list, proc.host->deadMansPedal(), proc.host->props.getUserSettings(), true);
        pl->setSize (680, 500);
        o.content.setOwned (pl);
        o.dialogTitle = "Plugins (Options… → Scan for new or updated plug-ins)"_u;
        o.useNativeTitleBar = true;
        o.resizable = true;
        o.launchAsync();
    }

    int getNumRows() override { return shown.size(); }

    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (! isPositiveAndBelow (row, shown.size()))
            return;
        auto& d = shown.getReference (row);
        const bool loaded = proc.child != nullptr && proc.child->getPluginDescription().isDuplicateOf (d);
        if (selected || loaded)
        {
            g.setColour (ui::accent.withAlpha (selected ? 0.18f : 0.08f));
            g.fillRect (0, 0, w, h);
        }
        g.setColour (ui::text);
        g.setFont (ui::font (13.0f, loaded));
        g.drawText (d.name, 8, 0, w - 130, h, Justification::centredLeft, true);
        g.setColour (ui::dim);
        g.setFont (ui::font (12.0f));
        g.drawText (d.pluginFormatName + "  " + d.manufacturerName, w - 122, 0, 114, h, Justification::centredRight, true);
    }

    void listBoxItemDoubleClicked (int, const MouseEvent&) override { loadSelected(); }
};

//==============================================================================
struct Macros : Component
{
    PhaseLock& proc;
    std::array<std::unique_ptr<Knob>, numMacros> knobs;
    std::array<ComboBox, numMacros> targets;
    TextButton close { "Cerrar" };

    explicit Macros (PhaseLock& p) : proc (p)
    {
        for (int i = 0; i < numMacros; ++i)
        {
            knobs[(size_t) i] = std::make_unique<Knob> (p.params, "macro" + String (i + 1), "Macro " + String (i + 1), false,
                                                        [] (double v) { return String (roundToInt (v * 100)) + " %"; });
            targets[(size_t) i].onChange = [this, i] { proc.setMacro (i, targets[(size_t) i].getSelectedId() - 2); };
            targets[(size_t) i].setTooltip ("Parámetro del plugin que mueve este macro (automatizable desde el DAW)"_u);
            addAndMakeVisible (*knobs[(size_t) i]);
            addAndMakeVisible (targets[(size_t) i]);
        }
        close.onClick = [this] { setVisible (false); };
        addAndMakeVisible (close);
    }

    void refresh()
    {
        auto* c = proc.child.get();
        for (size_t i = 0; i < numMacros; ++i)
        {
            auto& box = targets[i];
            box.clear (dontSendNotification);
            box.addItem ("Sin asignar", 1);
            if (c != nullptr)
            {
                auto& ps = c->getParameters();
                for (int k = 0; k < ps.size(); ++k)
                    box.addItem (ps[k]->getName (40), k + 2);
            }
            box.setSelectedId (proc.macroMap[i] + 2, dontSendNotification);
        }
    }

    void paint (Graphics& g) override
    {
        ui::panelBox (g, getLocalBounds().toFloat().reduced (1), ui::box, 10);
        g.setColour (ui::text);
        g.setFont (ui::font (15.0f, true));
        g.drawText ("Macros", 18, 12, 200, 22, Justification::centredLeft);
        g.setColour (ui::dim);
        g.setFont (ui::font (12.5f));
        g.drawText ("8 parámetros automatizables desde el DAW; asigna cada uno a un parámetro del plugin"_u, 100, 12, getWidth() - 200, 22,
                    Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        close.setBounds (r.removeFromTop (26).removeFromRight (70));
        r = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 170));
        const int w = r.getWidth() / numMacros;
        for (size_t i = 0; i < numMacros; ++i)
        {
            auto col = r.removeFromLeft (w).reduced (6, 0);
            targets[i].setBounds (col.removeFromBottom (26));
            col.removeFromBottom (6);
            knobs[i]->setBounds (col.withSizeKeepingCentre (jmin (col.getWidth(), 110), col.getHeight()));
        }
    }
};

//==============================================================================
class Editor : public AudioProcessorEditor, private ChangeListener, private Timer, private ComponentListener
{
public:
    static constexpr int sideW = 290, topH = 48, gap = 10; // browser column, top bar, spacing

    explicit Editor (PhaseLock& p)
        : AudioProcessorEditor (p), proc (p),
          mode (*p.params.getParameter ("mode"), { "A", "B", "C", "Off" },
                { "A · Reverse IR: fase 0, magnitud |H|² (método original)"_u,
                  "B · Phase only: fase 0, conserva la magnitud del plugin"_u,
                  "C · Full inverse: fase 0 y magnitud plana, con el boost limitado"_u,
                  "Off: solo el plugin, con la misma latencia (para comparar)" }),
          gainMode (*p.params.getParameter ("gainMode"), gainModeNames,
                    { "Iguala el RMS (por defecto)", "Iguala el pico", "Iguala la sonoridad (LUFS, K-weighting)" }),
          gmax (p.params, "gmax", "Boost máx. C"_u, false, [] (double v) { return "+" + String (v, 1) + " dB"; }),
          trim (p.params, "trim", "Ajuste fino", true, [] (double v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; }),
          browser (p), macros (p)
    {
        setLookAndFeel (&look);

        for (int i = 0; i < 2; ++i)
        {
            tabs[i].getProperties().set ("tab", true);
            tabs[i].setColour (TextButton::textColourOffId, ui::dim);
            tabs[i].setColour (TextButton::textColourOnId, ui::text);
            tabs[i].onClick = [this, i] { showTab (i); };
        }
        tabs[0].setTooltip ("El plugin cargado, con su propia interfaz"_u);
        tabs[1].setTooltip ("Medida, corrección de fase y verificación"_u);

        macrosBtn.onClick = [this] { showMacros (! macros.isVisible()); };
        macrosBtn.setTooltip ("8 macros automatizables, cada uno ligado a un parámetro del plugin"_u);
        macros.close.onClick = [this] { showMacros (false); };
        browser.onDone = [this] { refreshChild(); };

        learnBtn.getProperties().set ("primary", true);
        learnBtn.setColour (TextButton::textColourOffId, ui::text);
        learnBtn.onClick = [this] { proc.learn(); };
        learnBtn.setTooltip ("Mide el plugin (en una segunda instancia, sin cortar el audio) y diseña el FIR"_u);
        mixBox.onChange = [this]
        {
            const int id = mixBox.getSelectedId();
            proc.mixChoice = id == 1 ? -2 : id == 2 ? -1 : id - 3;
        };
        mixBox.setTooltip ("Parámetro de dry/wet del plugin: se pone a 0 en la instancia de medida"_u);
        methodBox.addItemList ({ "Barrido log", "Dirac" }, 1);
        methodBox.onChange = [this] { proc.useDirac = methodBox.getSelectedId() == 2; };
        methodBox.setTooltip ("Señal de medida: barrido logarítmico (Farina, recomendado) o impulso"_u);
        lengthBox.addItemList (lengthNames, 1);
        lengthAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.params, "length", lengthBox);
        lengthBox.setTooltip ("Longitud del FIR en muestras. Más largo = más preciso en graves, más latencia"_u);
        abAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.params, "ab", ab);
        ab.setTooltip ("Escucha el plugin sin corregir, con nivel igualado y la misma latencia");

        for (auto* c : std::initializer_list<Component*> { &browser, &tabs[0], &tabs[1], &macrosBtn, &pill })
            addAndMakeVisible (c);
        for (auto* c : correctionParts)
            addChildComponent (c);
        addChildComponent (macros);

        proc.addChangeListener (this);
        proc.host->list.addChangeListener (this);
        setResizable (true, true);
        browser.refresh();
        refreshChild(); // also lays out and sizes the window
        startTimer (200);
    }

    ~Editor() override
    {
        proc.removeChangeListener (this);
        proc.host->list.removeChangeListener (this);
        if (shown != nullptr)
            shown->removeComponentListener (this);
        proc.childEditor.reset(); // the plugin's UI only lives while ours does
        setLookAndFeel (nullptr);
    }

    void showTab (int t)
    {
        proc.editorTab = t;
        macros.setVisible (false);
        update();
    }

    void showMacros (bool show)
    {
        macros.setVisible (show);
        update();
    }

    void paint (Graphics& g) override
    {
        g.setGradientFill (ColourGradient (ui::bgTop, 0, 0, ui::bgBottom, 0, (float) getHeight(), false));
        g.fillAll();
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (topH - 4, (float) sideW, (float) getWidth() - gap);

        // Wordmark, just left of the tabs
        g.setColour (ui::text);
        g.setFont (ui::font (24.0f, true));
        g.drawText ("FIR", wordmark, Justification::centredLeft);
        g.setColour (ui::accent);
        g.fillEllipse ((float) wordmark.getX() + 46, (float) wordmark.getBottom() - 12, 6, 6);

        if (proc.editorTab == 0)
        {
            if (shown == nullptr && ! macros.isVisible())
            {
                g.setColour (ui::dim);
                g.setFont (ui::font (16.0f));
                g.drawFittedText (proc.child == nullptr ? "Elige un plugin en la lista de la izquierda" : "Este plugin no tiene interfaz propia",
                                  getLocalBounds().withTrimmedLeft (sideW).withTrimmedTop (topH), Justification::centred, 2);
            }
            return;
        }

        // Control strip: four numbered sections
        auto boxFill = [&g] (Rectangle<int> r)
        {
            g.setColour (ui::panel);
            g.fillRoundedRectangle (r.toFloat(), 8);
            g.setColour (Colours::white.withAlpha (0.06f));
            g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8, 1);
        };
        boxFill (strip);
        g.setFont (ui::font (10.5f, true));
        g.setColour (ui::dim);
        for (auto& [r, t] : captions)
            g.drawText (t, r, Justification::centredLeft);
        g.setColour (Colours::white.withAlpha (0.06f));
        for (int x : dividers)
            g.drawVerticalLine (x, (float) strip.getY() + 10, (float) strip.getBottom() - 10);

        // Status bar
        boxFill (status);
        auto rr = status.reduced (14, 0);
        auto item = [&] (const String& k, const String& v)
        {
            g.setFont (ui::font (10.5f, true));
            g.setColour (k == "ESTADO" ? ui::dim : ui::faint);
            const int kw = GlyphArrangement::getStringWidthInt (g.getCurrentFont(), k) + 8;
            g.drawText (k, rr.removeFromLeft (kw), Justification::centredLeft);
            g.setFont (ui::font (13.0f));
            g.setColour (ui::text);
            const int vw = GlyphArrangement::getStringWidthInt (g.getCurrentFont(), v);
            g.drawText (v, rr.removeFromLeft (vw), Justification::centredLeft, true);
            rr.removeFromLeft (26);
        };
        item ("ESTADO", {});
        const auto st = proc.currentSettings();
        const int D = st.length - st.length / 8;
        const double fs = proc.learned ? proc.learned->sampleRate : (proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0);
        auto ms = [fs] (int n) { return String (1000.0 * n / fs, 1) + " ms"; };
        if (proc.learned)
        {
            const int tot = proc.learned->latency() + D;
            item ("LATENCIA", String (tot) + " · "_u + ms (tot));
            item ("PLUGIN", String (proc.learned->latencyReported) + " rep. · "_u + String (proc.learned->latencyMeasured[0]) + " medida");
        }
        else
        {
            item ("LATENCIA", proc.child ? String (proc.child->getLatencySamples()) + " (sin FIR)" : String ("—"_u));
            item ("PLUGIN", "sin medir");
        }
        item ("FIR", "+" + String (D) + " · "_u + ms (D));
        auto dB = [] (double v) { return (v >= 0 ? "+" : "") + String (v, 2) + " dB"; };
        item ("GANANCIA", proc.analysis ? dB (proc.analysis->gainDb) : String ("—"_u));
    }

    void resized() override
    {
        auto r = getLocalBounds();
        browser.setBounds (r.removeFromLeft (sideW).reduced (gap).withTrimmedRight (0));
        r.removeFromRight (gap);

        auto top = r.removeFromTop (topH).withTrimmedBottom (6).withTrimmedTop (4);
        wordmark = top.removeFromLeft (70);
        for (auto& t : tabs)
            t.setBounds (top.removeFromLeft (GlyphArrangement::getStringWidthInt (ui::font (13.5f, true), t.getButtonText()) + 28));
        macrosBtn.setBounds (top.removeFromRight (90).withSizeKeepingCentre (90, 28));
        top.removeFromRight (gap);
        const int pw = jlimit (0, 170, top.getWidth());
        pill.setBounds (top.removeFromRight (pw).withSizeKeepingCentre (pw, 28));

        if (shown != nullptr)
            shown->setTopLeftPosition (sideW, topH);

        auto over = r.withTrimmedBottom (gap);
        if (proc.editorTab == 1)
        {
            corrSize = { getWidth(), getHeight() };
            layoutCorrection (r);
            over = display.getBounds();
        }
        macros.setBounds (over);
    }

private:
    PhaseLock& proc;
    Look look;
    TooltipWindow tips { this, 500 };
    TextButton tabs[2] { TextButton ("PLUG-IN"), TextButton ("CORRECCIÓN"_u) };
    TextButton learnBtn { "Learn" }, macrosBtn { "Macros" };
    ComboBox mixBox, methodBox, lengthBox;
    Pill pill;
    Display display;
    Segmented mode, gainMode;
    Knob gmax, trim;
    ToggleButton ab { "Plugin solo" };
    Browser browser;
    Macros macros;
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> lengthAtt;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> abAtt;
    const std::vector<Component*> correctionParts { &display, &mixBox, &methodBox, &learnBtn, &mode, &lengthBox, &gainMode, &gmax, &trim, &ab };
    Component::SafePointer<AudioProcessorEditor> shown; // the plugin's editor, child of this one
    Point<int> corrSize { 1060, 760 };
    Rectangle<int> wordmark, strip, status;
    std::vector<std::pair<Rectangle<int>, String>> captions;
    std::vector<int> dividers;

    // Shows the current tab: the plugin's editor (window sized to it) or the correction page.
    void update()
    {
        const bool plug = proc.editorTab == 0;
        for (int i = 0; i < 2; ++i)
            tabs[i].setToggleState (i == proc.editorTab, dontSendNotification);
        for (auto* c : correctionParts)
            c->setVisible (! plug);

        auto* ed = plug ? proc.getChildEditor() : proc.childEditor.get();
        if (ed != shown.getComponent())
        {
            if (shown != nullptr)
                shown->removeComponentListener (this);
            shown = ed;
            if (ed != nullptr)
            {
                addChildComponent (ed);
                ed->addComponentListener (this);
            }
        }
        if (ed != nullptr)
            ed->setVisible (plug && ! macros.isVisible()); // a native plugin window would cover the overlay

        const auto target = corrSize; // setResizeLimits re-lays out and would overwrite it
        if (plug && ed != nullptr)
        {
            const int w = sideW + jmax (ed->getWidth(), 640), h = jmax (topH + ed->getHeight(), 560);
            setResizeLimits (w, h, w, h); // ponytail: fixed to the plugin's size; follow resizable plugins if asked
            setSize (w, h);
        }
        else
        {
            setResizeLimits (1000, 680, 2400, 1500);
            setSize (target.x, target.y);
        }
        resized();
        repaint();
    }

    void componentMovedOrResized (Component&, bool, bool wasResized) override
    {
        if (wasResized && proc.editorTab == 0)
            update();
    }

    void layoutCorrection (Rectangle<int> r)
    {
        status = r.removeFromBottom (44 + gap).withTrimmedBottom (gap);
        r.removeFromBottom (gap);
        strip = r.removeFromTop (112);
        r.removeFromTop (gap);
        display.setBounds (r);

        captions.clear();
        dividers.clear();
        auto s = strip.reduced (14, 10);
        auto section = [&] (int w, const String& caption)
        {
            auto c = s.removeFromLeft (w);
            captions.push_back ({ c.removeFromTop (16), caption });
            c.removeFromTop (6);
            s.removeFromLeft (24);
            dividers.push_back (s.getX() - 12);
            return c;
        };
        const int extra = jmax (0, s.getWidth() - 730); // wider windows: give it to the first two sections
        auto c0 = section (200 + extra / 2, "1 · MEDIDA"_u);
        mixBox.setBounds (c0.removeFromTop (28));
        c0.removeFromTop (6);
        auto row = c0.removeFromTop (28);
        learnBtn.setBounds (row.removeFromRight (84));
        row.removeFromRight (6);
        methodBox.setBounds (row);

        auto c1 = section (190 + extra / 2, "2 · CORRECCIÓN"_u);
        mode.setBounds (c1.removeFromTop (28));
        c1.removeFromTop (6);
        row = c1.removeFromTop (28);
        lengthBox.setBounds (row.removeFromLeft (84));
        row.removeFromLeft (6);
        gainMode.setBounds (row);

        auto c2 = section (140, "3 · NIVEL"_u);
        c2 = c2.withTrimmedTop (-6).withTrimmedBottom (-4);
        gmax.setBounds (c2.removeFromLeft (70));
        trim.setBounds (c2);

        auto c3 = s;
        captions.push_back ({ c3.removeFromTop (16), "4 · COMPARAR"_u });
        c3.removeFromTop (6);
        ab.setBounds (c3.removeFromTop (28));
    }

    void changeListenerCallback (ChangeBroadcaster* b) override
    {
        if (b == &proc.host->list)
            browser.refresh();
        else
            refreshChild();
    }

    void timerCallback() override
    {
        auto* c = proc.child.get();
        auto& L = proc.learned;
        if (c == nullptr)
            pill.set ("Sin plugin", ui::dim, {});
        else if (proc.busy())
            pill.set (proc.learning() ? "Midiendo…"_u : "Analizando…"_u, ui::amber, proc.info());
        else if (proc.learnError.isNotEmpty())
            pill.set ("Error", ui::bad, proc.learnError);
        else if (L == nullptr)
            pill.set ("Sin medir", ui::warn, "Ve a CORRECCIÓN, elige el parámetro de mix y pulsa Learn"_u);
        else if (proc.relearnReason.isNotEmpty())
            pill.set ("Re-learn", ui::warn, proc.info());
        else if (L->nonlinear())
            pill.set ("No lineal", ui::bad, proc.info());
        else if (L->leaks())
            pill.set ("Fuga L↔R"_u, ui::warn, proc.info());
        else
            pill.set ("Corrección OK"_u, ui::good, proc.info());

        learnBtn.setEnabled (c != nullptr && ! proc.busy());
        if (proc.editorTab == 0)
            return;
        if (display.a != proc.analysis)
            display.a = proc.analysis;
        display.message = c == nullptr ? "Elige un plugin en la lista de la izquierda"
                        : proc.busy()  ? "Midiendo el plugin…"_u
                                       : "Elige el parámetro de mix y pulsa Learn (1 · MEDIDA)"_u;
        display.repaint();
        repaint (status);
    }

    void refreshChild()
    {
        auto* c = proc.child.get();
        auto name = c ? c->getName().toUpperCase() : String();
        if (name.length() > 14)
            name = name.substring (0, 13).trimEnd() + "…"_u; // keeps room for the status pill
        tabs[0].setButtonText (c ? "PLUG-IN  ·  "_u + name : String ("PLUG-IN"));
        browser.list.repaint();

        mixBox.clear (dontSendNotification);
        const int autoIdx = c ? autoMixParam (*c) : -1;
        mixBox.addItem (autoIdx >= 0 ? "Mix auto: " + c->getParameters()[autoIdx]->getName (30) : String ("Mix: sin detectar"), 1);
        mixBox.addItem ("Mix: ya está a 0"_u, 2);
        if (c != nullptr)
        {
            auto& ps = c->getParameters();
            for (int k = 0; k < ps.size(); ++k)
                mixBox.addItem ("Mix: " + ps[k]->getName (40), k + 3);
        }
        mixBox.setSelectedId (proc.mixChoice == -2 ? 1 : proc.mixChoice == -1 ? 2 : proc.mixChoice + 3, dontSendNotification);
        methodBox.setSelectedId (proc.useDirac ? 2 : 1, dontSendNotification);
        macros.refresh();
        update();
        timerCallback();
    }
};

AudioProcessorEditor* PhaseLock::createEditor() { return new Editor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PhaseLock(); }
