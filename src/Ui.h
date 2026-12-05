// FIR editor, included at the end of Plugin.cpp.
// Layout: top bar (plugin, measurement), one large display (wave / phase / group delay),
// bottom strip (correction controls, read-outs). Browser and macros open as overlay panels.
#pragma once

namespace ui
{
const Colour bgTop { 0xff222a35 }, bgBottom { 0xff12161c }, panel { 0xff1c222b }, raised { 0xff28303c },
    text { 0xffdde3ea }, dim { 0xff8591a0 }, faint { 0xff4a5361 },
    accent { 0xff45d3e6 }, orange { 0xffffa24a }, grey { 0xff9aa3ae }, warn { 0xffffc145 }, bad { 0xffff6161 }, good { 0xff62d48f };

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
        setColour (PopupMenu::backgroundColourId, Colour (0xff1f2630));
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
        setColour (TextButton::textColourOnId, Colour (0xff0d1116));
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

    Font getTextButtonFont (TextButton&, int) override { return ui::font (13.5f); }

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

    // A/B switch: orange = listening to the plugin alone.
    void drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        auto sw = r.removeFromLeft (40).withSizeKeepingCentre (36, 20);
        const bool on = b.getToggleState();
        g.setColour (on ? ui::orange.withAlpha (0.9f) : ui::panel.brighter (over ? 0.12f : 0.0f));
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
// The big display: test square (original / plugin solo / corrected), excess phase or group delay.
struct Display : Component
{
    std::shared_ptr<Analysis> a;
    String message;
    int view = 0;
    TextButton tabs[3] { TextButton ("Onda"), TextButton ("Fase"), TextButton ("Retardo de grupo") };

    Display()
    {
        for (int i = 0; i < 3; ++i)
        {
            tabs[i].setConnectedEdges ((i > 0 ? Button::ConnectedOnLeft : 0) | (i < 2 ? Button::ConnectedOnRight : 0));
            tabs[i].onClick = [this, i] { setView (i); };
            addAndMakeVisible (tabs[i]);
        }
        tabs[0].setTooltip ("Cuadrada de 100 Hz: original (gris), plugin solo (naranja), corregida (cian)");
        tabs[1].setTooltip ("Fase en exceso (sin la latencia pura) del plugin y de la cadena corregida"_u);
        tabs[2].setTooltip ("Retardo de grupo del plugin y de la cadena corregida");
        setView (0);
    }

    void setView (int v)
    {
        view = v;
        for (int i = 0; i < 3; ++i)
            tabs[i].setToggleState (i == v, dontSendNotification);
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12).removeFromTop (26);
        for (auto& t : tabs)
            t.setBounds (r.removeFromLeft (&t == &tabs[2] ? 130 : 70));
    }

    void paint (Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setGradientFill (ColourGradient (Colour (0xff10151c), 0, 0, Colour (0xff0a0d12), 0, bounds.getHeight(), false));
        g.fillRoundedRectangle (bounds, 10);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 10, 1);

        auto plot = getLocalBounds().reduced (16).withTrimmedTop (40).withTrimmedBottom (22).withTrimmedLeft (36).toFloat();
        if (a == nullptr)
        {
            g.setColour (ui::dim);
            g.setFont (ui::font (16.0f));
            g.drawFittedText (message, getLocalBounds().reduced (40), Justification::centred, 3);
            return;
        }
        if (view == 0)
            drawWave (g, plot);
        else
            drawCurves (g, plot, view == 1);
        drawStats (g);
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
        ui::glow (g, path (a->sqSolo), ui::orange);
        ui::glow (g, corr, ui::accent, 1.8f);

        g.setColour (ui::faint);
        g.setFont (ui::font (11.0f));
        g.drawText ("2 periodos · 20 ms"_u, r.toNearestInt().removeFromBottom (14).translated (0, 18), Justification::centredRight);
    }

    void drawCurves (Graphics& g, Rectangle<float> r, bool phase)
    {
        const auto& f = a->freqs;
        const auto& p = phase ? a->phasePlugin : a->gdPlugin;
        const auto& c = phase ? a->phaseChain : a->gdChain;
        if (f.size() < 2)
            return;
        auto xOf = [&] (float hz) { return r.getX() + r.getWidth() * std::log (hz / f.front()) / std::log (f.back() / f.front()); };

        float lo = 1e9f, hi = -1e9f;
        const float clamp = phase ? 1e9f : 50.0f;
        for (auto* v : { &p, &c })
            for (float s : *v)
                if (std::isfinite (s))
                    lo = jmin (lo, jmax (s, -clamp)), hi = jmax (hi, jmin (s, clamp));
        const float pad = jmax (1.0f, (hi - lo) * 0.1f);
        lo -= pad, hi += pad;
        auto yOf = [&] (float v) { return jmap (jlimit (lo, hi, v), lo, hi, r.getBottom(), r.getY()); };

        // Mode C: where the boost limit kicks in.
        bool any = false;
        for (size_t i = 0; i + 1 < f.size(); ++i)
            if (a->regularized[i])
            {
                g.setColour (ui::warn.withAlpha (0.08f));
                g.fillRect (Rectangle<float>::leftTopRightBottom (xOf (f[i]), r.getY(), xOf (f[i + 1]), r.getBottom()));
                any = true;
            }

        g.setFont (ui::font (11.0f));
        for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            if (hz < f.front() || hz > f.back())
                continue;
            g.setColour (Colours::white.withAlpha (0.05f));
            g.drawVerticalLine ((int) xOf (hz), r.getY(), r.getBottom());
            g.setColour (ui::faint);
            g.drawText (hz >= 1000 ? String (hz / 1000, 0) + "k" : String (hz, 0), (int) xOf (hz) - 20, (int) r.getBottom() + 4, 40, 14, Justification::centred);
        }
        for (int i = 0; i <= 4; ++i)
        {
            const float v = lo + (hi - lo) * (float) i / 4;
            g.setColour (Colours::white.withAlpha (0.05f));
            g.drawHorizontalLine ((int) yOf (v), r.getX(), r.getRight());
            g.setColour (ui::faint);
            g.drawText (phase ? String (roundToInt (v)) : String (v, 1), (int) r.getX() - 40, (int) yOf (v) - 7, 34, 14, Justification::centredRight);
        }
        g.setColour (ui::dim);
        g.drawText (phase ? "grados"_u : "ms", (int) r.getX() - 40, (int) r.getY() - 22, 60, 14, Justification::left);
        if (any)
        {
            g.setColour (ui::warn.withAlpha (0.85f));
            g.drawText ("zona sombreada: boost limitado (modo C)", (int) r.getX() + 30, (int) r.getY() - 22, 300, 14, Justification::left);
        }

        auto curve = [&] (const std::vector<float>& v)
        {
            Path path;
            for (size_t i = 0; i < v.size(); ++i)
                i == 0 ? path.startNewSubPath (xOf (f[i]), yOf (v[i])) : path.lineTo (xOf (f[i]), yOf (v[i]));
            return path;
        };
        ui::glow (g, curve (p), ui::orange);
        ui::glow (g, curve (c), ui::accent, 1.8f);
    }

    void drawStats (Graphics& g)
    {
        auto box = getLocalBounds().reduced (12).removeFromTop (70).removeFromRight (380).toFloat();
        ui::panelBox (g, box, Colour (0xcc161b23), 8);
        auto rows = box.reduced (12, 8);
        auto row = [&] (Colour c, const String& name, const pl::Levels& lv, const String& extra)
        {
            auto line = rows.removeFromTop (18);
            g.setColour (c);
            g.fillEllipse (line.getX(), line.getCentreY() - 3.5f, 7, 7);
            g.setColour (ui::text);
            g.setFont (ui::font (12.5f));
            g.drawText (name, line.withTrimmedLeft (14).removeFromLeft (100), Justification::centredLeft);
            g.setColour (ui::dim);
            g.drawText ("crest " + String (lv.crestDb, 2) + " dB" + extra, line.withTrimmedLeft (114), Justification::centredLeft);
        };
        row (ui::grey, "Original", a->lvOrig, {});
        row (ui::orange, "Plugin solo", a->lvSolo, "   ·   null "_u + String (a->nullSolo, 1) + " dB");
        row (ui::accent, "Corregido", a->lvCorr, "   ·   null "_u + String (a->nullCorr, 1) + " dB");
    }
};

//==============================================================================
struct Browser : Component, private ListBoxModel
{
    PhaseLock& proc;
    TextEditor search;
    ListBox list { {}, this };
    TextButton scan { "Escanear…"_u }, load { "Cargar" }, close { "Cerrar" };
    Array<PluginDescription> shown;
    std::function<void()> onDone;

    explicit Browser (PhaseLock& p) : proc (p)
    {
        search.setTextToShowWhenEmpty ("Buscar por nombre o fabricante"_u, ui::faint);
        search.setFont (ui::font (14.0f));
        search.onTextChange = [this] { refresh(); };
        search.onReturnKey = [this] { loadSelected(); };
        list.setRowHeight (28);
        load.getProperties().set ("primary", true);
        load.setColour (TextButton::textColourOffId, ui::accent);
        load.onClick = [this] { loadSelected(); };
        scan.setTooltip ("Abre el escáner; usa Opciones → escanear. Cada archivo se escanea en un proceso aparte."_u);
        scan.onClick = [this] { openScanner(); };
        close.onClick = [this] { setVisible (false); };
        for (auto* c : std::initializer_list<Component*> { &search, &list, &scan, &load, &close })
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
        ui::panelBox (g, getLocalBounds().toFloat().reduced (1), Colour (0xff1b212a), 10);
        g.setColour (ui::text);
        g.setFont (ui::font (15.0f, true));
        g.drawText ("Plugins", 18, 12, 200, 22, Justification::centredLeft);
        if (shown.isEmpty())
        {
            g.setColour (ui::dim);
            g.setFont (ui::font (13.5f));
            g.drawFittedText (proc.host->list.getNumTypes() == 0 ? "La lista está vacía: pulsa Escanear…"_u : "Ningún resultado"_u,
                              list.getBounds().reduced (20), Justification::centred, 2);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        auto head = r.removeFromTop (26);
        close.setBounds (head.removeFromRight (70));
        r.removeFromTop (10);
        search.setBounds (r.removeFromTop (30));
        r.removeFromTop (8);
        auto foot = r.removeFromBottom (30);
        load.setBounds (foot.removeFromRight (110));
        foot.removeFromRight (8);
        scan.setBounds (foot.removeFromRight (110));
        r.removeFromBottom (8);
        list.setBounds (r);
    }

    void loadSelected()
    {
        const int row = shown.size() == 1 ? 0 : list.getSelectedRow();
        if (isPositiveAndBelow (row, shown.size()) && proc.loadChild (shown[row]))
        {
            setVisible (false);
            if (onDone)
                onDone();
        }
    }

    void openScanner()
    {
        DialogWindow::LaunchOptions o;
        auto* pl = new PluginListComponent (proc.host->formats, proc.host->list, proc.host->deadMansPedal(), proc.host->props.getUserSettings(), true);
        pl->setSize (680, 500);
        o.content.setOwned (pl);
        o.dialogTitle = "Plugins (Opciones → escanear)"_u;
        o.useNativeTitleBar = true;
        o.resizable = true;
        o.launchAsync();
    }

    int getNumRows() override { return shown.size(); }

    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (! isPositiveAndBelow (row, shown.size()))
            return;
        if (selected)
        {
            g.setColour (ui::accent.withAlpha (0.16f));
            g.fillRoundedRectangle (2, 1, (float) w - 4, (float) h - 2, 5);
        }
        auto& d = shown.getReference (row);
        g.setColour (ui::text);
        g.setFont (ui::font (14.0f));
        g.drawText (d.name, 12, 0, w - 170, h, Justification::centredLeft, true);
        g.setColour (ui::dim);
        g.setFont (ui::font (12.0f));
        g.drawText (d.manufacturerName + "  ·  "_u + d.pluginFormatName, w - 165, 0, 155, h, Justification::centredRight, true);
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
        ui::panelBox (g, getLocalBounds().toFloat().reduced (1), Colour (0xff1b212a), 10);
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
class Editor : public AudioProcessorEditor, private ChangeListener, private Timer
{
public:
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

        pluginBtn.onClick = [this] { browser.setVisible (! browser.isVisible()); macros.setVisible (false); browser.refresh(); browser.search.grabKeyboardFocus(); };
        pluginBtn.setTooltip ("Elegir o cambiar el plugin");
        editorBtn.onClick = [this] { proc.showChildEditor(); };
        editorBtn.setTooltip ("Abre el editor del plugin en una ventana propia");
        learnBtn.getProperties().set ("primary", true);
        learnBtn.setColour (TextButton::textColourOffId, ui::accent);
        learnBtn.onClick = [this] { proc.learn(); };
        learnBtn.setTooltip ("Mide el plugin (en una segunda instancia, sin cortar el audio) y diseña el FIR");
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
        macrosBtn.onClick = [this] { macros.setVisible (! macros.isVisible()); browser.setVisible (false); };

        for (auto* c : std::initializer_list<Component*> { &pluginBtn, &editorBtn, &learnBtn, &mixBox, &methodBox, &pill, &display, &mode,
                                                           &lengthBox, &gainMode, &gmax, &trim, &ab, &macrosBtn })
            addAndMakeVisible (c);
        addChildComponent (browser);
        addChildComponent (macros);
        browser.onDone = [this] { refreshChild(); };

        proc.addChangeListener (this);
        proc.host->list.addChangeListener (this);
        browser.refresh();
        refreshChild();
        browser.setVisible (proc.child == nullptr);
        setResizable (true, true);
        setResizeLimits (980, 640, 2200, 1400);
        setSize (1080, 720);
        startTimer (200);
    }

    ~Editor() override
    {
        proc.removeChangeListener (this);
        proc.host->list.removeChangeListener (this);
        setLookAndFeel (nullptr);
    }

    void showMacros (bool show) { macros.setVisible (show); browser.setVisible (false); }
    void showBrowser (bool show) { browser.setVisible (show); macros.setVisible (false); }
    void showView (int v) { display.setView (v); }

    void paint (Graphics& g) override
    {
        g.setGradientFill (ColourGradient (ui::bgTop, 0, 0, ui::bgBottom, 0, (float) getHeight(), false));
        g.fillAll();

        // Wordmark
        g.setColour (ui::text);
        g.setFont (ui::font (26.0f, true));
        g.drawText ("FIR", 18, 12, 60, 30, Justification::centredLeft);
        g.setColour (ui::accent);
        g.fillEllipse (68, 33, 6, 6);
        g.setColour (ui::dim);
        g.setFont (ui::font (10.5f));
        g.drawText ("PHASE CORRECTION", 80, 22, 120, 14, Justification::centredLeft);

        // Bottom strip
        ui::panelBox (g, strip.toFloat(), Colour (0xff181d25), 10);
        g.setFont (ui::font (10.5f, true));
        for (auto& [r, t] : captions)
        {
            g.setColour (ui::dim);
            g.drawText (t, r, Justification::centredLeft);
        }
        g.setColour (Colours::white.withAlpha (0.06f));
        for (int x : dividers)
            g.drawVerticalLine (x, (float) strip.getY() + 14, (float) strip.getBottom() - 14);

        // Read-outs
        auto rr = readouts;
        auto line = [&] (const String& k, const String& v)
        {
            auto l = rr.removeFromTop (21);
            g.setColour (ui::dim);
            g.setFont (ui::font (11.0f, true));
            g.drawText (k, l.removeFromLeft (66), Justification::centredLeft);
            g.setColour (ui::text);
            g.setFont (ui::font (13.0f));
            g.drawText (v, l, Justification::centredLeft, true);
        };
        const auto st = proc.currentSettings();
        const int D = st.length - st.length / 8;
        const double fs = proc.learned ? proc.learned->sampleRate : (proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0);
        auto ms = [fs] (int n) { return String (1000.0 * n / fs, 1) + " ms"; };
        if (proc.learned)
        {
            const int tot = proc.learned->latency() + D;
            line ("LATENCIA", String (tot) + " · "_u + ms (tot));
            line ("PLUGIN", String (proc.learned->latencyReported) + " rep. · "_u + String (proc.learned->latencyMeasured[0]) + " medida");
        }
        else
        {
            line ("LATENCIA", proc.child ? String (proc.child->getLatencySamples()) + " (sin FIR)" : String ("—"_u));
            line ("PLUGIN", "sin medir");
        }
        line ("FIR", "+" + String (D) + " · "_u + ms (D));
        auto dB = [] (double v) { return (v >= 0 ? "+" : "") + String (v, 2) + " dB"; };
        line ("GANANCIA", proc.analysis ? dB (proc.analysis->gainDb) + "  (solo " + dB (proc.analysis->soloGainDb) + ")" : String ("—"_u));
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (56).reduced (16, 12);
        top.removeFromLeft (190);
        pluginBtn.setBounds (top.removeFromLeft (240));
        top.removeFromLeft (8);
        editorBtn.setBounds (top.removeFromLeft (74));
        learnBtn.setBounds (top.removeFromRight (92));
        top.removeFromRight (8);
        methodBox.setBounds (top.removeFromRight (120));
        top.removeFromRight (6);
        mixBox.setBounds (top.removeFromRight (jmin (230, top.getWidth() - 170)));
        top.removeFromRight (12);
        pill.setBounds (top.removeFromRight (jmin (170, top.getWidth())));

        strip = r.removeFromBottom (168).reduced (16, 12);
        display.setBounds (r.reduced (16, 0));
        browser.setBounds (display.getBounds().reduced (8).withWidth (jmin (460, display.getWidth() - 24)));
        macros.setBounds (display.getBounds().reduced (8));

        captions.clear();
        dividers.clear();
        auto s = strip.reduced (18, 14);
        auto section = [&] (int w, const String& caption)
        {
            auto c = s.removeFromLeft (w);
            captions.push_back ({ c.removeFromTop (16), caption });
            c.removeFromTop (6);
            s.removeFromLeft (16);
            dividers.push_back (s.getX() - 8);
            return c;
        };
        auto c1 = section (300, "MODO DE CORRECCIÓN"_u);
        mode.setBounds (c1.removeFromTop (30));
        c1.removeFromTop (10);
        lengthBox.setBounds (c1.removeFromLeft (100).removeFromTop (28));
        c1.removeFromLeft (8);
        gainMode.setBounds (c1.removeFromTop (28));

        auto c2 = section (190, "NIVEL");
        gmax.setBounds (c2.removeFromLeft (95));
        trim.setBounds (c2.removeFromLeft (95));

        auto c3 = section (120, "A / B");
        ab.setBounds (c3.removeFromTop (30));

        macrosBtn.setBounds (s.removeFromRight (84).withSizeKeepingCentre (84, 32));
        s.removeFromRight (16);
        captions.push_back ({ s.removeFromTop (16), "ESTADO" });
        s.removeFromTop (6);
        readouts = s;
    }

private:
    PhaseLock& proc;
    Look look;
    TooltipWindow tips { this, 500 };
    TextButton pluginBtn, editorBtn { "Editor" }, learnBtn { "Learn" }, macrosBtn { "Macros" };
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
    Rectangle<int> strip, readouts;
    std::vector<std::pair<Rectangle<int>, String>> captions;
    std::vector<int> dividers;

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
            pill.set (proc.learning() ? "Midiendo…"_u : "Analizando…"_u, ui::accent, proc.info());
        else if (proc.learnError.isNotEmpty())
            pill.set ("Error", ui::bad, proc.learnError);
        else if (L == nullptr)
            pill.set ("Sin medir", ui::warn, "Elige el parámetro de mix y pulsa Learn");
        else if (proc.relearnReason.isNotEmpty())
            pill.set ("Re-learn", ui::warn, proc.info());
        else if (L->nonlinear())
            pill.set ("No lineal", ui::bad, proc.info());
        else if (L->leaks())
            pill.set ("Fuga L↔R"_u, ui::warn, proc.info());
        else
            pill.set ("Corrección OK"_u, ui::good, proc.info());

        learnBtn.setEnabled (c != nullptr && ! proc.busy());
        if (display.a != proc.analysis)
            display.a = proc.analysis;
        display.message = browser.isVisible() ? String()
                        : c == nullptr       ? "Elige un plugin para empezar"
                        : proc.busy()   ? "Midiendo el plugin…"_u
                                        : "Pulsa Learn para medir el plugin con su mix al 0 %";
        display.repaint();
        repaint (strip);
    }

    void refreshChild()
    {
        auto* c = proc.child.get();
        pluginBtn.setButtonText (c ? c->getName() + "   ▾"_u : "Elegir plugin…"_u);
        editorBtn.setEnabled (c != nullptr);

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
        timerCallback();
        repaint();
    }
};

AudioProcessorEditor* PhaseLock::createEditor() { return new Editor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PhaseLock(); }
