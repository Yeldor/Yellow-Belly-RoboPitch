#pragma once

#include <JuceHeader.h>
#include <cstring>

//==============================================================================
/** Colours, fonts and drawing helpers shared by every RoboPitch component. */
namespace Robo
{
    using juce::Colour;

    // The live palette. These are roles, not fixed colours: a theme rewrites
    // them, and everything reads them at paint time. ("cyan", "magenta" ...
    // are the Neon names; in the calm themes they are shades of one hue.)
    inline Colour bg0      { 0xff05060a };
    inline Colour bg1      { 0xff0a0d16 };
    inline Colour panel    { 0xff0c1019 };
    inline Colour panelHi  { 0xff131a28 };
    inline Colour edge     { 0xff1d2638 };
    inline Colour edgeHi   { 0xff2c3a56 };
    inline Colour grid     { 0xff141b2a };
    inline Colour cyan     { 0xff00f0ff };
    inline Colour magenta  { 0xffff2bd6 };
    inline Colour mint     { 0xff3dffb5 };
    inline Colour amber    { 0xffffb020 };
    inline Colour hot      { 0xffff2b6a };
    inline Colour text     { 0xffd9e4ff };
    inline Colour textDim  { 0xff66789a };
    inline Colour textFaint{ 0xff34405a };
    inline juce::uint32 pitchStops[5] { 0xff6a4dff, 0xff0096ff, 0xff00ffd0, 0xffffb000, 0xffff2b8a };

    /** Bumped on every theme change; caches compare against it. */
    inline std::atomic<int> themeVersion { 1 };

    struct ThemeDef
    {
        const char* name;
        juce::uint32 bg0, bg1, panel, panelHi, edge, edgeHi, grid;
        juce::uint32 cyan, magenta, mint, amber, hot;
        juce::uint32 text, textDim, textFaint;
        juce::uint32 pitch[5];   // colours at -24, -12, 0, +12, +24 st
    };

    inline const std::vector<ThemeDef>& themes()
    {
        static const std::vector<ThemeDef> list
        {
            { "Neon",
              0xff05060a, 0xff0a0d16, 0xff0c1019, 0xff131a28, 0xff1d2638, 0xff2c3a56, 0xff141b2a,
              0xff00f0ff, 0xffff2bd6, 0xff3dffb5, 0xffffb020, 0xffff2b6a,
              0xffd9e4ff, 0xff66789a, 0xff34405a,
              { 0xff6a4dff, 0xff0096ff, 0xff00ffd0, 0xffffb000, 0xffff2b8a } },

            { "Mono Cyan",
              0xff04080b, 0xff081016, 0xff0a1319, 0xff102029, 0xff17303b, 0xff21485a, 0xff0f1f27,
              0xff4fd8e8, 0xff2aa7b8, 0xff7fe9f2, 0xff3cc3d4, 0xffbff6fb,
              0xffd6f4f8, 0xff5d8a95, 0xff2c4a53,
              { 0xff0e4450, 0xff17798a, 0xff2bc4d6, 0xff86e8f3, 0xffeafdff } },

            { "Amber CRT",
              0xff080502, 0xff0f0a04, 0xff120c05, 0xff1c1408, 0xff2c1f0d, 0xff453016, 0xff1a1207,
              0xffffb020, 0xffd98b14, 0xffffcf66, 0xffffa000, 0xffff6a1a,
              0xffffdcaa, 0xff9a7444, 0xff4e3a20,
              { 0xff5a2d00, 0xffa35a00, 0xffff9d00, 0xffffc766, 0xfffff1d6 } },

            { "Graphite",
              0xff0a0b0d, 0xff111215, 0xff14161a, 0xff1c1f24, 0xff272b31, 0xff3a3f47, 0xff1a1c20,
              0xff8fb3ff, 0xff9aa1ac, 0xffc9ced6, 0xffb3b8c1, 0xffff6b6b,
              0xffe7e9ed, 0xff7a808a, 0xff3f444c,
              { 0xff3a4250, 0xff5d6b85, 0xff8fb3ff, 0xffc4d6ff, 0xffffffff } },

            { "Mint Night",
              0xff040906, 0xff08100c, 0xff0a140f, 0xff102019, 0xff183025, 0xff234836, 0xff0f1e17,
              0xff3dffb5, 0xff22c48a, 0xff9cffd8, 0xff5fe8b0, 0xffd8ff6a,
              0xffdcfff0, 0xff5f9a82, 0xff2e4d40,
              { 0xff0b3b2a, 0xff138a5e, 0xff3dffb5, 0xff9cffd8, 0xffeafff7 } },

            { "Rose",
              0xff0a0508, 0xff12090e, 0xff160b11, 0xff22111a, 0xff351a28, 0xff52273d, 0xff1d0f17,
              0xffff5fa2, 0xffd13f80, 0xffffa3c8, 0xffff7eb3, 0xffffd166,
              0xffffe3ef, 0xff9a6a80, 0xff4d3341,
              { 0xff4a1030, 0xffa02060, 0xffff5fa2, 0xffffa3c8, 0xffffe9f2 } },
        };
        return list;
    }

    inline int& currentTheme() { static int index = 0; return index; }

    inline void applyTheme (int index)
    {
        const auto& list = themes();
        index = juce::jlimit (0, (int) list.size() - 1, index);
        const auto& t = list[(size_t) index];
        bg0 = Colour (t.bg0); bg1 = Colour (t.bg1); panel = Colour (t.panel); panelHi = Colour (t.panelHi);
        edge = Colour (t.edge); edgeHi = Colour (t.edgeHi); grid = Colour (t.grid);
        cyan = Colour (t.cyan); magenta = Colour (t.magenta); mint = Colour (t.mint); amber = Colour (t.amber); hot = Colour (t.hot);
        text = Colour (t.text); textDim = Colour (t.textDim); textFaint = Colour (t.textFaint);
        for (int i = 0; i < 5; ++i) pitchStops[i] = t.pitch[i];
        currentTheme() = index;
        ++themeVersion;
    }

    /** Global preferences (theme), shared by every instance and session.
        Opened only when needed: a PropertiesFile owns a timer thread, and as a
        global object it hung the DAW on exit if the plugin was still loaded. */
    inline juce::PropertiesFile::Options settingsFile()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "RoboPitch";
        o.folderName = "RoboPitch";
        o.filenameSuffix = "settings";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }

    inline void loadSavedTheme()
    {
        static bool loaded = false;
        if (loaded) return;
        loaded = true;
        const auto name = juce::PropertiesFile (settingsFile()).getValue ("theme", "Neon");
        const auto& list = themes();
        for (int i = 0; i < (int) list.size(); ++i)
            if (name == list[(size_t) i].name) { applyTheme (i); return; }
    }

    inline void chooseTheme (int index)
    {
        applyTheme (index);
        juce::PropertiesFile file (settingsFile());
        file.setValue ("theme", themes()[(size_t) currentTheme()].name);
        file.saveIfNeeded();
    }

    /** -24 st ... 0 ... +24 st through the theme's five pitch colours. */
    inline Colour pitchColour (float semis)
    {
        semis = juce::jlimit (-24.0f, 24.0f, semis);
        const float pos = (semis + 24.0f) / 12.0f;           // 0..4
        const int i = juce::jmin (3, (int) pos);
        return Colour (pitchStops[i]).interpolatedWith (Colour (pitchStops[i + 1]), pos - (float) i);
    }

    /** Accent colours are stored on components as a pointer to the palette
        entry (not a copy), so a theme change recolours them too. */
    inline void setAccent (juce::Component& c, const Colour& paletteEntry)
    {
        c.getProperties().set ("accentPtr", (juce::int64) (juce::pointer_sized_int) &paletteEntry);
    }

    inline Colour accentOf (const juce::Component& c, Colour fallback)
    {
        const auto v = c.getProperties()["accentPtr"];
        if (v.isVoid()) return fallback;
        return *reinterpret_cast<const Colour*> ((juce::pointer_sized_int) (juce::int64) v);
    }

    //--------------------------------------------------------------------------
    inline const juce::String& fontFamily()
    {
        static const juce::String family = []
        {
            const auto names = juce::Font::findAllTypefaceNames();
            for (auto* candidate : { "Bahnschrift", "DIN Alternate", "Avenir Next Condensed", "Segoe UI", "Helvetica Neue" })
                if (names.contains (candidate)) return juce::String (candidate);
            return juce::Font::getDefaultSansSerifFontName();
        }();
        return family;
    }

    inline juce::Font font (float height, bool bold = false, float kerning = 0.0f)
    {
        auto f = juce::Font (juce::FontOptions (fontFamily(), height, bold ? juce::Font::bold : juce::Font::plain));
        if (kerning != 0.0f) f = f.withExtraKerningFactor (kerning);
        return f;
    }

    /** Shrinks a font until the string fits in the given width. */
    inline juce::Font fitFont (juce::Font f, const juce::String& s, float width)
    {
        const float w = juce::GlyphArrangement::getStringWidth (f, s);
        if (w > width && w > 0.0f) f = f.withHeight (f.getHeight() * width / w);
        return f;
    }

    inline juce::Font mono (float height)
    {
        static const juce::String family = []
        {
            const auto names = juce::Font::findAllTypefaceNames();
            for (auto* candidate : { "Cascadia Mono", "Consolas", "Menlo", "SF Mono" })
                if (names.contains (candidate)) return juce::String (candidate);
            return juce::Font::getDefaultMonospacedFontName();
        }();
        return juce::Font (juce::FontOptions (family, height, juce::Font::plain));
    }

    //--------------------------------------------------------------------------
    /** Neon stroke: a few wide translucent passes under a crisp core. */
    inline void glowStroke (juce::Graphics& g, const juce::Path& p, Colour c, float width, float strength = 1.0f)
    {
        g.setColour (c.withAlpha (0.09f * strength));  g.strokePath (p, juce::PathStrokeType (width + 7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (c.withAlpha (0.22f * strength));  g.strokePath (p, juce::PathStrokeType (width + 2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (c);                               g.strokePath (p, juce::PathStrokeType (width,         juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    inline void glowDot (juce::Graphics& g, juce::Point<float> c, float r, Colour col, float strength = 1.0f)
    {
        juce::ColourGradient grad (col.withAlpha (0.55f * strength), c, col.withAlpha (0.0f), c.translated (r * 3.2f, 0.0f), true);
        g.setGradientFill (grad);
        g.fillEllipse (juce::Rectangle<float> (r * 6.4f, r * 6.4f).withCentre (c));
        g.setColour (col.brighter (0.4f));
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
    }

    /** Dark beveled panel with a faint inner glow, used by every section. */
    inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner = 14.0f, Colour accent = cyan)
    {
        juce::ColourGradient body (panelHi, r.getX(), r.getY(), panel, r.getX(), r.getBottom(), false);
        g.setGradientFill (body);
        g.fillRoundedRectangle (r, corner);

        juce::ColourGradient rim (edgeHi, r.getX(), r.getY(), edge.withAlpha (0.6f), r.getX(), r.getBottom(), false);
        g.setGradientFill (rim);
        g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.2f);

        // accent hairline along the top edge
        juce::ColourGradient hair (accent.withAlpha (0.0f), r.getX() + corner, r.getY(),
                                   accent.withAlpha (0.0f), r.getRight() - corner, r.getY(), false);
        hair.addColour (0.5, accent.withAlpha (0.55f));
        g.setGradientFill (hair);
        g.fillRect (r.getX() + corner, r.getY() + 0.5f, r.getWidth() - corner * 2.0f, 1.2f);
    }

    inline void panelTitle (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, Colour accent = cyan)
    {
        g.setFont (font (11.5f, true, 0.25f));
        g.setColour (accent.withAlpha (0.9f));
        g.fillRect (r.getX() + 14.0f, r.getY() + 13.0f, 3.0f, 10.0f);
        g.setColour (text.withAlpha (0.75f));
        g.drawText (title, juce::Rectangle<float> (r.getX() + 22.0f, r.getY() + 9.0f, 220.0f, 18.0f), juce::Justification::centredLeft);
    }

    //--------------------------------------------------------------------------
    /** Seven-segment readout. Handles 0-9, '-', '+', '.', ' ', and 'x'. Unlit
        segments are ghosted so it reads like real hardware. */
    inline void drawSegments (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> area,
                              Colour col, juce::Justification just = juce::Justification::centred, float glow = 1.0f)
    {
        static const juce::uint8 digitMask[10] { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };

        const float h = area.getHeight();
        const float cw = h * 0.52f, gap = h * 0.14f, dotW = h * 0.22f;
        const float t = juce::jmax (1.5f, h * 0.11f);

        float total = 0.0f;
        for (auto ch : s) total += (ch == '.' ? dotW : cw + gap);
        total -= gap;

        float x = area.getX();
        if (just.testFlags (juce::Justification::horizontallyCentred)) x = area.getCentreX() - total * 0.5f;
        else if (just.testFlags (juce::Justification::right))          x = area.getRight() - total;
        const float y = area.getY();

        auto seg = [&] (juce::Path& p, float x0, float y0, float x1, float y1)
        {
            const bool horiz = std::abs (y1 - y0) < 0.01f;
            const float ht = t * 0.5f;
            if (horiz)
            {
                p.startNewSubPath (x0 + ht, y0);
                p.lineTo (x0 + t, y0 - ht); p.lineTo (x1 - t, y0 - ht); p.lineTo (x1 - ht, y0);
                p.lineTo (x1 - t, y0 + ht); p.lineTo (x0 + t, y0 + ht); p.closeSubPath();
            }
            else
            {
                p.startNewSubPath (x0, y0 + ht);
                p.lineTo (x0 + ht, y0 + t); p.lineTo (x0 + ht, y1 - t); p.lineTo (x0, y1 - ht);
                p.lineTo (x0 - ht, y1 - t); p.lineTo (x0 - ht, y0 + t); p.closeSubPath();
            }
        };

        juce::Path lit, unlit;
        const auto shear = juce::AffineTransform::shear (-0.08f, 0.0f).translated (y * 0.08f + h * 0.08f, 0.0f);

        for (auto ch : s)
        {
            if (ch == '.')
            {
                lit.addEllipse (x + dotW * 0.5f - t * 0.6f, y + h - t * 1.2f, t * 1.2f, t * 1.2f);
                x += dotW;
                continue;
            }

            juce::uint8 mask = 0;
            if (ch >= '0' && ch <= '9') mask = digitMask[ch - '0'];
            else if (ch == '-')         mask = 0x40;

            const float x0 = x + t * 0.5f, x1 = x + cw - t * 0.5f;
            const float y0 = y + t * 0.5f, ym = y + h * 0.5f, y1 = y + h - t * 0.5f;

            juce::Path segs[7];
            seg (segs[0], x0, y0, x1, y0);   // a
            seg (segs[1], x1, y0, x1, ym);   // b
            seg (segs[2], x1, ym, x1, y1);   // c
            seg (segs[3], x0, y1, x1, y1);   // d
            seg (segs[4], x0, ym, x0, y1);   // e
            seg (segs[5], x0, y0, x0, ym);   // f
            seg (segs[6], x0, ym, x1, ym);   // g

            for (int i = 0; i < 7; ++i)
                ((mask >> i) & 1 ? lit : unlit).addPath (segs[i]);

            if (ch == '+')
            {
                const float cx = x + cw * 0.5f, cy = ym, arm = cw * 0.38f;
                juce::Path plus;
                plus.addRectangle (cx - arm, cy - t * 0.5f, arm * 2.0f, t);
                plus.addRectangle (cx - t * 0.5f, cy - arm, t, arm * 2.0f);
                lit.addPath (plus);
            }
            else if (ch == 'x')
            {
                const float cx = x + cw * 0.5f, cy = y + h * 0.68f, arm = cw * 0.3f;
                juce::Path cross;
                cross.startNewSubPath (cx - arm, cy - arm); cross.lineTo (cx + arm, cy + arm);
                cross.startNewSubPath (cx + arm, cy - arm); cross.lineTo (cx - arm, cy + arm);
                juce::Path stroked;
                juce::PathStrokeType (t * 0.8f).createStrokedPath (stroked, cross);
                lit.addPath (stroked);
            }
            x += cw + gap;
        }

        unlit.applyTransform (shear);
        lit.applyTransform (shear);

        g.setColour (col.withAlpha (0.07f));
        g.fillPath (unlit);

        if (glow > 0.0f)
        {
            // Cheap halo: one soft gradient behind the digits. (Stroking the
            // digit outlines for a glow cost ~1 ms per readout in Direct2D.)
            const auto hb = lit.getBounds().expanded (t * 2.0f);
            juce::ColourGradient halo (col.withAlpha (0.16f * glow), hb.getCentreX(), hb.getCentreY(),
                                       col.withAlpha (0.0f), hb.getRight(), hb.getCentreY(), true);
            g.setGradientFill (halo);
            g.fillRect (hb);
        }
        g.setColour (col);
        g.fillPath (lit);
    }

    inline juce::String signedSt (float v, int decimals = 1)
    {
        if (std::abs (v) < 0.5f * std::pow (10.0f, (float) -decimals)) v = 0.0f;
        return (v > 0.0f ? "+" : (v < 0.0f ? "-" : " ")) + juce::String (std::abs (v), decimals);
    }

    //--------------------------------------------------------------------------
    /** FNV-1a over a list of values: cheap cache keys for layers. */
    inline juce::int64 keyOf (std::initializer_list<double> values)
    {
        juce::uint64 h = 1469598103934665603ull;
        for (double v : values)
        {
            juce::uint64 bits;
            std::memcpy (&bits, &v, sizeof (bits));
            for (int i = 0; i < 8; ++i) { h ^= (bits >> (i * 8)) & 0xff; h *= 1099511628211ull; }
        }
        return (juce::int64) h;
    }

    /** A pre-rendered layer, drawn at the component's real on-screen pixel
        scale so it stays sharp at any editor size or display DPI. Re-rendered
        only when its key, size or scale changes. */
    struct LayerCache
    {
        juce::Image image;
        juce::int64 key = 0;
        float scale = 0.0f;
        int version = 0;
        juce::Rectangle<int> area;

        static float scaleFor (const juce::Component& c)
        {
            float s = juce::Component::getApproximateScaleFactorForComponent (&c);
            if (auto* peer = c.getPeer()) s *= (float) peer->getPlatformScaleFactor();
            return juce::jlimit (0.25f, 4.0f, s);
        }

        template <typename PaintFn>
        const juce::Image& ensure (const juce::Component& c, juce::Rectangle<int> r, juce::int64 newKey, PaintFn&& paintFn)
        {
            const float s = scaleFor (c);
            if (image.isNull() || newKey != key || std::abs (s - scale) > 0.001f || r != area || version != themeVersion.load())
            {
                version = themeVersion.load();
                const int w = juce::jmax (1, juce::roundToInt ((float) r.getWidth() * s));
                const int h = juce::jmax (1, juce::roundToInt ((float) r.getHeight() * s));
                // (Image::clear on a GPU bitmap round-trips through the CPU and is
                // far slower than a fresh allocation, so always allocate.)
                image = juce::Image (juce::Image::ARGB, w, h, true);
                key = newKey; scale = s; area = r;
                juce::Graphics ig (image);
                ig.addTransform (juce::AffineTransform::translation ((float) -r.getX(), (float) -r.getY()).scaled (s));
                paintFn (ig);
            }
            return image;
        }

        template <typename PaintFn>
        void draw (juce::Graphics& g, const juce::Component& c, juce::Rectangle<int> r, juce::int64 newKey, PaintFn&& paintFn)
        {
            ensure (c, r, newKey, std::forward<PaintFn> (paintFn));
            g.drawImage (image, r.toFloat());
        }
    };

    /** Text label that only re-shapes / re-renders when its content changes
        (JUCE 8 shapes text on every drawText call, which adds up at 60 fps). */
    struct TextCache
    {
        LayerCache cache;

        void draw (juce::Graphics& g, const juce::Component& c, const juce::String& s, juce::Rectangle<float> area,
                   const juce::Font& f, juce::Colour col, juce::Justification just)
        {
            if (s.isEmpty()) return;
            const auto r = area.getSmallestIntegerContainer();
            cache.draw (g, c, r, keyOf ({ (double) s.hashCode64(), (double) col.getARGB(), area.getX(), area.getY(), area.getWidth(),
                                          area.getHeight(), (double) f.getHeight(), (double) f.isBold(), (double) just.getFlags() }),
                        [&] (juce::Graphics& ig) { ig.setFont (f); ig.setColour (col); ig.drawText (s, area, just, true); });
        }
    };

    /** Seven-segment readout. These change nearly every frame while the pitch
        moves, so they are drawn directly (a cache would re-allocate a GPU
        bitmap on every change, which measured far slower). */
    struct SegmentReadout
    {
        void draw (juce::Graphics& g, const juce::Component&, const juce::String& s, juce::Rectangle<float> area,
                   juce::Colour col, juce::Justification just = juce::Justification::centred, float glow = 1.0f)
        {
            drawSegments (g, s, area, col, just, glow);
        }
    };
}

//==============================================================================
class RoboLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RoboLookAndFeel() { refreshColours(); }

    void refreshColours()
    {
        using namespace Robo;
        setColour (juce::PopupMenu::backgroundColourId, bg1);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, cyan.withAlpha (0.18f));
        setColour (juce::PopupMenu::highlightedTextColourId, cyan);
        setColour (juce::PopupMenu::headerTextColourId, magenta);
        setColour (juce::ComboBox::backgroundColourId, bg1);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::outlineColourId, edgeHi);
        setColour (juce::ComboBox::arrowColourId, cyan);
        setColour (juce::TooltipWindow::backgroundColourId, bg1);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, cyan.withAlpha (0.5f));
        setColour (juce::AlertWindow::backgroundColourId, bg1);
        setColour (juce::AlertWindow::textColourId, text);
        setColour (juce::AlertWindow::outlineColourId, cyan);
        setColour (juce::TextEditor::backgroundColourId, bg0);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, edgeHi);
        setColour (juce::TextEditor::focusedOutlineColourId, cyan);
        setColour (juce::TextButton::buttonColourId, panelHi);
        setColour (juce::TextButton::textColourOffId, text);
    }

    juce::Font getPopupMenuFont() override               { return Robo::font (15.0f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return Robo::font (14.0f, true, 0.08f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return Robo::font (13.0f, true, 0.1f); }
    juce::Font getAlertWindowMessageFont() override      { return Robo::font (15.0f); }
    juce::Font getAlertWindowTitleFont() override        { return Robo::font (18.0f, true); }
    juce::Font getLabelFont (juce::Label&) override      { return Robo::font (14.0f); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace Robo;
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const bool hover = s.isMouseOverOrDragging();
        const Colour accent = accentOf (s, cyan);
        const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const float angle = startAngle + pos * (endAngle - startAngle);

        const float arcR = radius - 3.0f;
        const float ledR = radius * 0.74f;
        const float kr   = radius * 0.60f;

        // track
        juce::Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (bg0);
        g.strokePath (track, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (edge);
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // value arc
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        if (std::abs (angle - from) > 0.01f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
            glowStroke (g, arc, accent.withMultipliedBrightness (hover ? 1.15f : 1.0f), 3.0f, hover ? 1.4f : 1.0f);
        }

        // LED ring
        const int leds = 21;
        for (int i = 0; i < leds; ++i)
        {
            const float a = startAngle + (endAngle - startAngle) * (float) i / (float) (leds - 1);
            const auto p = c.getPointOnCircumference (ledR, a);
            const bool lit = bipolar ? ((a >= juce::jmin (from, angle) - 0.001f) && (a <= juce::jmax (from, angle) + 0.001f))
                                     : (a <= angle + 0.001f);
            g.setColour (lit ? accent.withAlpha (0.9f) : edgeHi.withAlpha (0.5f));
            g.fillEllipse (p.x - 1.1f, p.y - 1.1f, 2.2f, 2.2f);
        }

        // knob body
        if (kr > 4.0f)
        {
            juce::ColourGradient shadow (juce::Colours::black.withAlpha (0.6f), c.x, c.y + kr * 0.3f,
                                         juce::Colours::transparentBlack, c.x, c.y + kr * 1.5f, true);
            g.setGradientFill (shadow);
            g.fillEllipse (juce::Rectangle<float> (kr * 3.0f, kr * 3.0f).withCentre (c.translated (0.0f, kr * 0.25f)));

            juce::ColourGradient body (Robo::edgeHi.brighter (0.1f), c.x - kr * 0.5f, c.y - kr * 0.8f,
                                       Robo::bg1, c.x + kr * 0.4f, c.y + kr, true);
            g.setGradientFill (body);
            g.fillEllipse (juce::Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (c));

            g.setColour (juce::Colours::white.withAlpha (hover ? 0.22f : 0.12f));
            g.drawEllipse (juce::Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (c).reduced (0.5f), 1.0f);

            // knurled ridges
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            for (int i = 0; i < 24; ++i)
            {
                const float a = angle + juce::MathConstants<float>::twoPi * (float) i / 24.0f;
                g.drawLine (juce::Line<float> (c.getPointOnCircumference (kr * 0.82f, a), c.getPointOnCircumference (kr * 0.97f, a)), 1.0f);
            }

            // pointer
            juce::Path ptr;
            ptr.startNewSubPath (c.getPointOnCircumference (kr * 0.25f, angle));
            ptr.lineTo (c.getPointOnCircumference (kr * 0.78f, angle));
            glowStroke (g, ptr, accent, 2.2f, 0.8f);
        }
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool down) override
    {
        using namespace Robo;
        const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
        const bool on = b.getToggleState();
        const Colour accent = accentOf (b, cyan);

        g.setColour (on ? accent.withAlpha (down ? 0.28f : 0.16f) : bg0.withAlpha (0.9f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? accent.withAlpha (hover ? 1.0f : 0.8f) : (hover ? edgeHi.brighter (0.4f) : edgeHi));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);

        const float led = r.getHeight() * 0.22f;
        const juce::Point<float> ledC (r.getX() + r.getHeight() * 0.5f + 2.0f, r.getCentreY());
        if (on) glowDot (g, ledC, led, accent);
        else { g.setColour (textFaint); g.fillEllipse (juce::Rectangle<float> (led * 2.0f, led * 2.0f).withCentre (ledC)); }

        g.setColour (on ? text : textDim);
        const auto textArea = r.withTrimmedLeft (r.getHeight() * 0.9f).withTrimmedRight (6.0f);
        g.setFont (fitFont (font (juce::jmin (13.0f, r.getHeight() * 0.5f), true, 0.08f), b.getButtonText(), textArea.getWidth()));
        g.drawText (b.getButtonText(), textArea, juce::Justification::centred);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const Colour&, bool hover, bool down) override
    {
        using namespace Robo;
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const Colour accent = accentOf (b, cyan);
        juce::ColourGradient body (panelHi.brighter (hover ? 0.15f : 0.0f), r.getX(), r.getY(), bg1, r.getX(), r.getBottom(), false);
        g.setGradientFill (body);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (accent.withAlpha (down ? 1.0f : hover ? 0.75f : 0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.2f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool hover, bool) override
    {
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (hover ? Robo::text : Robo::text.withAlpha (0.8f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace Robo;
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
        const bool hover = box.isMouseOver (true);
        g.setColour (bg0);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (hover ? cyan.withAlpha (0.8f) : edgeHi);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.2f);

        juce::Path arrow;
        const float ax = r.getRight() - 14.0f, ay = r.getCentreY();
        arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
        arrow.lineTo (ax, ay + 2.5f);
        arrow.lineTo (ax + 4.0f, ay - 2.0f);
        glowStroke (g, arrow, cyan, 1.5f, 0.6f);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centred);
    }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (Robo::bg1);
        g.setColour (Robo::cyan.withAlpha (0.35f));
        g.drawRect (0, 0, w, h, 1);
    }

    int getPopupMenuBorderSize() override { return 3; }
};
