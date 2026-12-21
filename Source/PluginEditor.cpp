#include "PluginEditor.h"

using namespace vortex;
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;

// ============================================================================ utilidades de texto
juce::Font vortexFont (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

float vortexTextWidth (const juce::Font& f, const juce::String& s)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, s, 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

void drawSpacedText (Graphics& g, const juce::String& s, Rectangle<float> area, const juce::Font& f,
                     float spacing, juce::Justification just)
{
    std::vector<float> w;
    float total = 0.0f;
    for (int i = 0; i < s.length(); ++i)
    {
        const auto ch = s.substring (i, i + 1);
        const float cw = ch == " " ? f.getHeight() * 0.32f : vortexTextWidth (f, ch);
        w.push_back (cw);
        total += cw + (i + 1 < s.length() ? spacing : 0.0f);
    }
    float x = area.getX();
    if (just.testFlags (juce::Justification::horizontallyCentred)) x = area.getCentreX() - total * 0.5f;
    else if (just.testFlags (juce::Justification::right)) x = area.getRight() - total;

    g.setFont (f);
    for (int i = 0; i < s.length(); ++i)
    {
        g.drawText (s.substring (i, i + 1), Rectangle<float> (x - 2.0f, area.getY(), w[(size_t) i] + 4.0f, area.getHeight()),
                    juce::Justification::centred, false);
        x += w[(size_t) i] + spacing;
    }
}

// ============================================================================ estilo
VortexLookAndFeel::VortexLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, vcol::panel2);
    setColour (juce::ComboBox::textColourId, vcol::text);
    setColour (juce::ComboBox::outlineColourId, vcol::line);
    setColour (juce::ComboBox::arrowColourId, vcol::purple);
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff12121f));
    setColour (juce::PopupMenu::textColourId, vcol::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, vcol::purple.withAlpha (0.55f));
    setColour (juce::PopupMenu::highlightedTextColourId, vcol::text);
    setColour (juce::PopupMenu::headerTextColourId, vcol::dim);
    setColour (juce::TextButton::buttonColourId, vcol::panel2);
    setColour (juce::TextButton::buttonOnColourId, vcol::purple);
    setColour (juce::TextButton::textColourOffId, vcol::text);
    setColour (juce::TextButton::textColourOnId, vcol::text);
}

void VortexLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1,
                                          juce::Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const float ang = a0 + pos * (a1 - a0);
    const float tr = r - 3.0f;

    g.setGradientFill (juce::ColourGradient (Colour (0xff23233a), c.x, c.y - r, vcol::bg, c.x, c.y + r, false));
    g.fillEllipse (c.x - r * 0.7f, c.y - r * 0.7f, r * 1.4f, r * 1.4f);
    g.setColour (vcol::line);
    g.drawEllipse (c.x - r * 0.7f, c.y - r * 0.7f, r * 1.4f, r * 1.4f, 1.0f);

    juce::Path track;
    track.addCentredArc (c.x, c.y, tr, tr, 0.0f, a0, a1, true);
    g.setColour (Colour (0xff25253d));
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (pos > 0.002f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, tr, tr, 0.0f, a0, ang, true);
        g.setColour (accent.withAlpha (0.22f));
        g.strokePath (val, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Path p;
    p.addRoundedRectangle (-1.5f, -r * 0.62f, 3.0f, r * 0.42f, 1.5f);
    p.applyTransform (juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    g.setColour (vcol::text);
    g.fillPath (p);
}

// ============================================================================ mando
KnobComp::KnobComp()
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void KnobComp::setAccent (Colour c)
{
    accent = c;
    slider.setColour (juce::Slider::rotarySliderFillColourId, c);
    repaint();
}

void KnobComp::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (16);
    b.removeFromBottom (18);
    slider.setBounds (b);
}

void KnobComp::paint (Graphics& g)
{
    g.setColour (vcol::dim);
    drawSpacedText (g, label, Rectangle<float> (0, 0, (float) getWidth(), 16), vortexFont (10.5f, true), 1.4f,
                    juce::Justification::centred);
    g.setColour (vcol::text);
    g.setFont (vortexFont (12.0f));
    g.drawText (valueText ? valueText() : slider.getTextFromValue (slider.getValue()),
                Rectangle<int> (0, getHeight() - 18, getWidth(), 18), juce::Justification::centred);
}

// ============================================================================ visualizador
void VortexVisualizer::update()
{
    const uint32_t gc = tap.grainCount.load (std::memory_order_relaxed);
    const uint32_t d = gc - lastGrains;
    lastGrains = gc;
    grainsPerSec += 0.2f * ((float) d * 30.0f - grainsPerSec);

    const float pan = tap.lastPan.load (std::memory_order_relaxed);
    const float pitch = tap.lastPitch.load (std::memory_order_relaxed);
    const float size = tap.lastSize.load (std::memory_order_relaxed);
    const int spawns = (int) std::min<uint32_t> (d, 14u);
    for (int i = 0; i < spawns; ++i)
    {
        Particle p;
        const float base = juce::MathConstants<float>::halfPi - pan * juce::MathConstants<float>::halfPi
                           + (rng.nextFloat() - 0.5f) * 0.5f;
        p.angle = rng.nextBool() ? base : -base;
        p.radius = 0.60f + pitch * 0.15f + (rng.nextFloat() - 0.5f) * 0.06f;
        p.vr = 0.004f + rng.nextFloat() * 0.009f;
        p.va = (rng.nextFloat() - 0.5f) * 0.03f + 0.006f;
        p.life = 1.0f;
        p.size = 1.5f + std::min (4.0f, size * 14.0f);
        p.colour = pitch > 0.08f ? vcol::green : (pitch < -0.08f ? vcol::cyan : vcol::purple.brighter (0.3f));
        particles.push_back (p);
    }
    if (particles.size() > 500) particles.erase (particles.begin(), particles.begin() + (long) (particles.size() - 500));
    for (auto& p : particles) { p.radius += p.vr; p.angle += p.va; p.life -= 0.028f; }
    particles.erase (std::remove_if (particles.begin(), particles.end(), [] (const Particle& p) { return p.life <= 0.0f; }),
                     particles.end());

    level = std::max (level * 0.86f, tap.outLevel.load (std::memory_order_relaxed));
    phase += 0.004f + level * 0.03f;
    repaint();
}

void VortexVisualizer::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    juce::Path clip;
    clip.addRoundedRectangle (b, 10.0f);
    g.saveState();
    g.reduceClipRegion (clip);

    g.setColour (vcol::bg);
    g.fillRect (b);
    const auto c = b.getCentre();
    const float R = std::min (b.getWidth(), b.getHeight()) * 0.44f;

    g.setGradientFill (juce::ColourGradient (vcol::purple.withAlpha (0.20f + level * 0.35f), c.x, c.y,
                                             juce::Colours::transparentBlack, c.x, c.y + R * 1.6f, true));
    g.fillRect (b);

    // geometria tipo cymatics
    for (int k = 0; k < 3; ++k)
    {
        const int sides = 5 + k * 2;
        const float rad = R * (0.30f + 0.17f * (float) k) * (1.0f + 0.14f * level);
        const float rot = phase * ((k & 1) ? -1.0f : 1.0f) * (0.8f + 0.4f * (float) k);
        juce::Path poly;
        for (int i = 0; i <= sides; ++i)
        {
            const float a = rot + (float) i * juce::MathConstants<float>::twoPi / (float) sides;
            const juce::Point<float> p (c.x + std::cos (a) * rad, c.y + std::sin (a) * rad);
            if (i == 0) poly.startNewSubPath (p); else poly.lineTo (p);
        }
        g.setColour ((k == 1 ? vcol::green : vcol::purple).withAlpha (0.28f));
        g.strokePath (poly, juce::PathStrokeType (1.0f));
    }

    // forma de onda real de la salida, en polar
    constexpr int N = vortex::VisualTap::kScope;
    const int w = tap.scopeWrite.load (std::memory_order_acquire);
    juce::Path wave, wave2;
    for (int i = 0; i <= N; ++i)
    {
        const float s = juce::jlimit (-1.0f, 1.0f, tap.scope[(size_t) ((w + i) % N)].load (std::memory_order_relaxed) * 2.4f);
        const float a = (float) i / (float) N * juce::MathConstants<float>::twoPi + phase * 0.6f;
        const float r1 = R * 0.58f + s * R * 0.40f;
        const float r2 = R * 0.46f - s * R * 0.26f;
        const juce::Point<float> p1 (c.x + std::cos (a) * r1, c.y + std::sin (a) * r1);
        const juce::Point<float> p2 (c.x + std::cos (a + 3.14159f) * r2, c.y + std::sin (a + 3.14159f) * r2);
        if (i == 0) { wave.startNewSubPath (p1); wave2.startNewSubPath (p2); }
        else { wave.lineTo (p1); wave2.lineTo (p2); }
    }
    wave.closeSubPath();
    wave2.closeSubPath();
    g.setColour (vcol::purple.withAlpha (0.20f));
    g.strokePath (wave2, juce::PathStrokeType (5.0f));
    g.setColour (vcol::purple.brighter (0.4f).withAlpha (0.85f));
    g.strokePath (wave2, juce::PathStrokeType (1.2f));
    g.setColour (vcol::green.withAlpha (0.13f));
    g.strokePath (wave, juce::PathStrokeType (9.0f));
    g.setColour (vcol::green.withAlpha (0.32f));
    g.strokePath (wave, juce::PathStrokeType (4.0f));
    g.setColour (vcol::green);
    g.strokePath (wave, juce::PathStrokeType (1.5f));

    // granos reales (cada particula = un grano que el motor acaba de lanzar)
    for (const auto& p : particles)
    {
        const juce::Point<float> pt (c.x + std::cos (p.angle) * p.radius * R, c.y + std::sin (p.angle) * p.radius * R);
        g.setColour (p.colour.withAlpha (p.life * 0.18f));
        g.fillEllipse (pt.x - p.size * 1.8f, pt.y - p.size * 1.8f, p.size * 3.6f, p.size * 3.6f);
        g.setColour (p.colour.withAlpha (p.life * 0.95f));
        g.fillEllipse (pt.x - p.size * 0.5f, pt.y - p.size * 0.5f, p.size, p.size);
    }

    // nucleo
    const float core = R * (0.13f + 0.12f * level);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.9f), c.x, c.y,
                                             vcol::purple.withAlpha (0.0f), c.x + core * 2.2f, c.y, true));
    g.fillEllipse (c.x - core * 2.2f, c.y - core * 2.2f, core * 4.4f, core * 4.4f);

    // texto
    g.setColour (vcol::dim);
    g.setFont (vortexFont (11.0f, true));
    g.drawText ("GRAIN FIELD   " + juce::String ((int) grainsPerSec) + " grains/s", b.reduced (12.0f, 8.0f).toNearestInt(),
                juce::Justification::bottomLeft);
    const float db = level > 0.00001f ? 20.0f * std::log10 (level) : -99.0f;
    g.drawText ("OUT  " + (db < -90.0f ? juce::String ("-inf") : juce::String (db, 1)) + " dB",
                b.reduced (12.0f, 8.0f).toNearestInt(), juce::Justification::bottomRight);
    g.restoreState();
    g.setColour (vcol::line);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
}

// ============================================================================ cadena
Rectangle<int> ChainView::cardRect (int pos) const { return { x0 + pos * (cardW + gap), y0, cardW, cardH }; }

Rectangle<int> ChainView::iconRect (int pos, int which) const
{
    const auto r = cardRect (pos);
    if (which == 0) return { r.getX() + 8, r.getY() + 7, 16, 16 };
    if (which == 1) return { r.getRight() - 46, r.getY() + 7, 16, 16 };
    return { r.getRight() - 25, r.getY() + 7, 16, 16 };
}

ChainView::Hit ChainView::hitTest (juce::Point<int> pt, int& pos) const
{
    const int count = (int) proc.getOrder().size();
    for (int i = 0; i < count; ++i)
    {
        if (iconRect (i, 0).expanded (3).contains (pt)) { pos = i; return Hit::Bypass; }
        if (iconRect (i, 1).expanded (3).contains (pt)) { pos = i; return Hit::Dup; }
        if (iconRect (i, 2).expanded (3).contains (pt)) { pos = i; return Hit::Remove; }
        if (cardRect (i).contains (pt)) { pos = i; return Hit::Card; }
    }
    if (count < kMaxSlots && cardRect (count).contains (pt)) { pos = count; return Hit::Add; }
    return Hit::None;
}

void ChainView::select (int slot)
{
    selectedSlot = slot;
    repaint();
    if (onSelectionChanged) onSelectionChanged();
}

void ChainView::drawCard (Graphics& g, Rectangle<int> r, int slot, int pos, bool ghost)
{
    const int type = proc.slotType (slot);
    const auto col = vcol::forType (type);
    const bool sel = slot == selectedSlot, byp = proc.isBypassed (slot);
    const float alpha = (byp ? 0.45f : 1.0f) * (ghost ? 0.85f : 1.0f);
    const auto rf = r.toFloat();

    if (sel)
    {
        g.setColour (col.withAlpha (0.16f));
        g.fillRoundedRectangle (rf.expanded (3.0f), 11.0f);
    }
    g.setColour (vcol::panel2);
    g.fillRoundedRectangle (rf, 8.0f);
    g.setColour (sel ? col : vcol::line);
    g.drawRoundedRectangle (rf.reduced (0.5f), 8.0f, sel ? 1.8f : 1.0f);

    // iconos: bypass, duplicar, quitar
    const auto ib = Rectangle<float> ((float) r.getX() + 8, (float) r.getY() + 7, 16, 16);
    g.setColour ((byp ? vcol::dim : vcol::green).withAlpha (0.9f));
    g.drawEllipse (ib.reduced (2.5f), 1.5f);
    g.drawLine (ib.getCentreX(), ib.getY() + 1.5f, ib.getCentreX(), ib.getCentreY() - 1.0f, 1.5f);
    const auto id = Rectangle<float> ((float) r.getRight() - 46, (float) r.getY() + 7, 16, 16).reduced (2.0f);
    g.setColour (vcol::dim);
    g.drawRect (id.translated (3.0f, -3.0f).withSize (9.0f, 9.0f), 1.3f);
    g.drawRect (id.translated (0.0f, 2.0f).withSize (9.0f, 9.0f), 1.3f);
    const auto ix = Rectangle<float> ((float) r.getRight() - 25, (float) r.getY() + 7, 16, 16).reduced (4.0f);
    g.drawLine (ix.getX(), ix.getY(), ix.getRight(), ix.getBottom(), 1.5f);
    g.drawLine (ix.getX(), ix.getBottom(), ix.getRight(), ix.getY(), 1.5f);

    g.setColour (col.withAlpha (alpha));
    drawSpacedText (g, moduleName (type), Rectangle<float> (rf.getX(), rf.getY() + 28.0f, rf.getWidth(), 22.0f),
                    vortexFont (15.0f, true), 1.6f, juce::Justification::centred);
    g.setColour (vcol::dim.withAlpha (alpha));
    g.setFont (vortexFont (9.0f));
    g.drawText (moduleTagline (type), Rectangle<int> (r.getX() + 4, r.getY() + 50, r.getWidth() - 8, 14),
                juce::Justification::centred);

    // posicion + barra de mezcla
    g.setColour (vcol::dim);
    g.setFont (vortexFont (10.0f, true));
    g.drawText (juce::String (pos + 1).paddedLeft ('0', 2), Rectangle<int> (r.getX() + 9, r.getBottom() - 16, 20, 12),
                juce::Justification::centredLeft);
    const float mix = proc.apvts.getRawParameterValue (VortexProcessor::slotId (slot, "mix"))->load();
    const auto bar = Rectangle<float> ((float) r.getX() + 32, (float) r.getBottom() - 11, (float) r.getWidth() - 44, 3.0f);
    g.setColour (vcol::line);
    g.fillRoundedRectangle (bar, 1.5f);
    g.setColour (col.withAlpha (alpha));
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * mix), 1.5f);
}

void ChainView::paint (Graphics& g)
{
    const auto order = proc.getOrder();
    const int count = (int) order.size();

    std::vector<int> vis = order;
    int draggedSlot = -1;
    if (dragging && dragPos >= 0 && dragPos < count)
    {
        draggedSlot = order[(size_t) dragPos];
        vis.erase (vis.begin() + dragPos);
        vis.insert (vis.begin() + juce::jlimit (0, count - 1, dropPos), draggedSlot);
    }

    for (int i = 0; i < count; ++i)
    {
        if (i + 1 < count)
        {
            const auto a = cardRect (i), bnext = cardRect (i + 1);
            const float y = (float) a.getCentreY();
            g.setColour (vcol::line.brighter (0.4f));
            g.drawLine ((float) a.getRight() + 1.0f, y, (float) bnext.getX() - 1.0f, y, 1.3f);
            g.drawLine ((float) bnext.getX() - 5.0f, y - 3.5f, (float) bnext.getX() - 1.0f, y, 1.3f);
            g.drawLine ((float) bnext.getX() - 5.0f, y + 3.5f, (float) bnext.getX() - 1.0f, y, 1.3f);
        }
        if (vis[(size_t) i] == draggedSlot)
        {
            juce::Path p, dashed;
            p.addRoundedRectangle (cardRect (i).toFloat().reduced (1.0f), 8.0f);
            const float dashes[] = { 5.0f, 4.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, p, dashes, 2);
            g.setColour (vcol::purple);
            g.fillPath (dashed);
        }
        else
            drawCard (g, cardRect (i), vis[(size_t) i], i, false);
    }

    if (count < kMaxSlots)
    {
        const auto r = cardRect (count);
        juce::Path p, dashed;
        p.addRoundedRectangle (r.toFloat().reduced (1.0f), 8.0f);
        const float dashes[] = { 4.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, p, dashes, 2);
        g.setColour (vcol::dim.withAlpha (0.7f));
        g.fillPath (dashed);
        g.setFont (vortexFont (26.0f));
        g.drawText ("+", r.withTrimmedBottom (14), juce::Justification::centred);
        g.setFont (vortexFont (10.0f, true));
        g.drawText ("ADD MODULE", r.withTrimmedTop (r.getHeight() - 26), juce::Justification::centred);
    }

    if (dragging && draggedSlot >= 0)
    {
        auto r = cardRect (0).withX (dragPt.x - cardW / 2).withY (y0 - 4);
        drawCard (g, r, draggedSlot, dragPos, true);
    }
}

void ChainView::mouseDown (const juce::MouseEvent& e)
{
    int pos = -1;
    const auto order = proc.getOrder();
    const auto h = hitTest (e.getPosition(), pos);
    dragPos = -1;
    dragging = false;
    juce::Component::SafePointer<ChainView> safe (this);

    switch (h)
    {
        case Hit::Bypass:
            proc.setBypass (order[(size_t) pos], ! proc.isBypassed (order[(size_t) pos]));
            repaint();
            break;
        case Hit::Dup:
        {
            const int ns = proc.duplicateModule (order[(size_t) pos]);
            if (ns >= 0) select (ns);
            break;
        }
        case Hit::Remove:
        {
            const int slot = order[(size_t) pos];
            proc.removeModule (slot);
            if (selectedSlot == slot)
            {
                const auto now = proc.getOrder();
                select (now.empty() ? -1 : now[(size_t) std::min (pos, (int) now.size() - 1)]);
            }
            repaint();
            break;
        }
        case Hit::Add:
        {
            juce::PopupMenu m;
            m.addSectionHeader ("ADD MODULE");
            for (int t = Grain; t <= Fracture; ++t)
                m.addItem (t, juce::String (moduleName (t)) + "   -   " + moduleTagline (t));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                 .withTargetScreenArea (localAreaToGlobal (cardRect (pos))),
                             [safe] (int result)
                             {
                                 if (safe == nullptr || result <= 0) return;
                                 const int s = safe->proc.addModule (result);
                                 if (s >= 0) safe->select (s);
                             });
            break;
        }
        case Hit::Card:
            select (order[(size_t) pos]);
            dragPos = pos;
            dropPos = pos;
            downPt = e.getPosition();
            break;
        default: break;
    }
}

void ChainView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragPos < 0) return;
    if (! dragging && downPt.getDistanceFrom (e.getPosition()) > 6) dragging = true;
    if (dragging)
    {
        dragPt = e.getPosition();
        const int count = (int) proc.getOrder().size();
        dropPos = juce::jlimit (0, count - 1, (dragPt.x - x0) / (cardW + gap));
        repaint();
    }
}

void ChainView::mouseUp (const juce::MouseEvent&)
{
    if (dragging && dragPos >= 0 && dropPos != dragPos) proc.moveModule (dragPos, dropPos);
    dragging = false;
    dragPos = -1;
    repaint();
}

// ============================================================================ editor
VortexEditor::VortexEditor (VortexProcessor& p)
    : AudioProcessorEditor (&p), proc (p), visual (p.engine.tap), chain (p)
{
    setLookAndFeel (&laf);
    setSize (1080, 700);

    addAndMakeVisible (visual);
    addAndMakeVisible (chain);
    chain.onSelectionChanged = [this] { rebuildPanel(); };

    // cabecera
    for (auto* c : { (juce::Component*) &presetBox, (juce::Component*) &prevBtn, (juce::Component*) &nextBtn,
                     (juce::Component*) &saveBtn, (juce::Component*) &randBtn })
        addAndMakeVisible (c);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1000) { if (id - 1000 < userFiles.size()) proc.loadUserPreset (userFiles[id - 1000]); }
        else if (id >= 1) proc.loadFactoryPreset (id - 1);
    };
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (+1); };
    saveBtn.onClick = [this] { saveDialog(); };
    randBtn.onClick = [this] { proc.randomize(); };
    populatePresets();

    // rack
    for (auto& k : knobs) addChildComponent (k);

    // master
    inKnob.label = "INPUT";  wetKnob.label = "DRY / WET";  outKnob.label = "OUTPUT";
    inKnob.setAccent (vcol::cyan); wetKnob.setAccent (vcol::green); outKnob.setAccent (vcol::cyan);
    inKnob.valueText  = [this] { return juce::String (inKnob.slider.getValue(), 1) + " dB"; };
    outKnob.valueText = [this] { return juce::String (outKnob.slider.getValue(), 1) + " dB"; };
    wetKnob.valueText = [this] { return juce::String ((int) std::lround (wetKnob.slider.getValue() * 100.0)) + " %"; };
    for (auto* k : { &inKnob, &wetKnob, &outKnob }) addAndMakeVisible (k);
    inAtt = std::make_unique<SliderAtt> (proc.apvts, "input", inKnob.slider);
    wetAtt = std::make_unique<SliderAtt> (proc.apvts, "drywet", wetKnob.slider);
    outAtt = std::make_unique<SliderAtt> (proc.apvts, "output", outKnob.slider);

    for (int i = 0; i < kNumSyncModes; ++i) syncBox.addItem (syncName (i), i + 1);
    qualityBox.addItemList ({ "Eco", "Normal", "High" }, 1);
    addAndMakeVisible (syncBox);
    addAndMakeVisible (qualityBox);
    syncAtt = std::make_unique<ComboAtt> (proc.apvts, "sync", syncBox);
    qualityAtt = std::make_unique<ComboAtt> (proc.apvts, "quality", qualityBox);

    refreshStructure();
    startTimerHz (30);
}

VortexEditor::~VortexEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VortexEditor::populatePresets()
{
    presetBox.clear (juce::dontSendNotification);
    presetIds.clear();
    const auto& fp = factoryPresets();
    presetBox.addSectionHeading ("FACTORY");
    for (int i = 0; i < (int) fp.size(); ++i)
    {
        presetBox.addItem (fp[(size_t) i].name, i + 1);
        presetIds.push_back (i + 1);
    }
    userFiles = proc.listUserPresets();
    if (! userFiles.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("USER");
        for (int i = 0; i < userFiles.size(); ++i)
        {
            presetBox.addItem (userFiles[i].getFileNameWithoutExtension(), 1000 + i);
            presetIds.push_back (1000 + i);
        }
    }
    shownPreset = proc.currentPresetName;
    presetBox.setText (shownPreset, juce::dontSendNotification);
}

void VortexEditor::stepPreset (int dir)
{
    if (presetIds.empty()) return;
    const int cur = presetBox.getSelectedId();
    int idx = -1;
    for (int i = 0; i < (int) presetIds.size(); ++i) if (presetIds[(size_t) i] == cur) idx = i;
    const int n = (int) presetIds.size();
    const int next = idx < 0 ? 0 : (idx + dir + n) % n;
    presetBox.setSelectedId (presetIds[(size_t) next], juce::sendNotification);
}

void VortexEditor::saveDialog()
{
    auto* w = new juce::AlertWindow ("Guardar preset", "Nombre del preset (se guarda en Documentos/VORTEX Audio/VORTEX/Presets):",
                                     juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.currentPresetName == "Random" ? juce::String ("Mi preset") : proc.currentPresetName);
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<VortexEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r == 1 && safe != nullptr)
            if (safe->proc.saveUserPreset (w->getTextEditorContents ("name")))
                safe->populatePresets();
    }), true);
}

void VortexEditor::refreshStructure()
{
    lastHash = proc.structureHash();
    const auto order = proc.getOrder();
    if (std::find (order.begin(), order.end(), chain.selectedSlot) == order.end())
        chain.selectedSlot = order.empty() ? -1 : order.front();
    rebuildPanel();
    chain.repaint();
}

void VortexEditor::rebuildPanel()
{
    for (auto& a : modAtt) a.reset();
    const int s = chain.selectedSlot;
    panelType = s >= 0 ? proc.slotType (s) : (int) Empty;

    if (panelType == Empty)
    {
        for (auto& k : knobs) k.setVisible (false);
        repaint (rackR);
        return;
    }
    const auto col = vcol::forType (panelType);
    for (int i = 0; i < 6; ++i)
    {
        auto& k = knobs[i];
        k.setAccent (col);
        k.setVisible (true);
        if (i < kParamsPerModule)
        {
            k.label = paramLabel (panelType, i);
            k.valueText = [this, i] { return juce::String (paramText (panelType, i, (float) knobs[i].slider.getValue())); };
            modAtt[i] = std::make_unique<SliderAtt> (proc.apvts, VortexProcessor::paramId (s, i), k.slider);
        }
        else
        {
            k.label = "MIX";
            k.valueText = [this] { return juce::String ((int) std::lround (knobs[5].slider.getValue() * 100.0)) + " %"; };
            modAtt[i] = std::make_unique<SliderAtt> (proc.apvts, VortexProcessor::slotId (s, "mix"), k.slider);
        }
        k.repaint();
    }
    repaint (rackR);
}

void VortexEditor::timerCallback()
{
    if (proc.structureHash() != lastHash) refreshStructure();
    if (proc.currentPresetName != shownPreset)
    {
        shownPreset = proc.currentPresetName;
        presetBox.setText (shownPreset, juce::dontSendNotification);
    }
    visual.update();
    chain.repaint();
    for (auto& k : knobs) if (k.isVisible()) k.repaint();
    inKnob.repaint(); wetKnob.repaint(); outKnob.repaint();

    inLevel = std::max (inLevel * 0.86f, proc.engine.tap.inLevel.load (std::memory_order_relaxed));
    outLevel = std::max (outLevel * 0.86f, proc.engine.tap.outLevel.load (std::memory_order_relaxed));
    repaint (meterR.expanded (2));
}

void VortexEditor::resized()
{
    const int top = 18;
    randBtn.setBounds (getWidth() - 20 - 92, top, 92, 30);
    saveBtn.setBounds (randBtn.getX() - 8 - 70, top, 70, 30);
    nextBtn.setBounds (saveBtn.getX() - 14 - 34, top, 34, 30);
    presetBox.setBounds (nextBtn.getX() - 4 - 250, top, 250, 30);
    prevBtn.setBounds (presetBox.getX() - 4 - 34, top, 34, 30);

    visualR = { 20, 86, 520, 298 };
    rackR = { 556, 86, 504, 298 };
    chainR = { 20, 396, 1040, 122 };
    masterR = { 20, 530, 1040, 152 };

    visual.setBounds (visualR.withTrimmedTop (28).reduced (12, 0).withTrimmedBottom (12));
    chain.setBounds (chainR);

    auto area = rackR.withTrimmedTop (66).reduced (14, 2);
    const int cw = area.getWidth() / 3, ch = area.getHeight() / 2;
    for (int i = 0; i < 6; ++i)
        knobs[i].setBounds (area.getX() + (i % 3) * cw + 10, area.getY() + (i / 3) * ch, cw - 20, ch - 4);

    const int ky = masterR.getY() + 28;
    inKnob.setBounds (masterR.getX() + 28, ky, 104, 116);
    wetKnob.setBounds (masterR.getX() + 148, ky, 104, 116);
    outKnob.setBounds (masterR.getX() + 268, ky, 104, 116);
    syncBox.setBounds (masterR.getX() + 430, masterR.getY() + 58, 130, 28);
    qualityBox.setBounds (masterR.getX() + 430, masterR.getY() + 108, 130, 28);
    meterR = { masterR.getRight() - 120, masterR.getY() + 34, 84, 96 };
}

void VortexEditor::drawPanel (Graphics& g, Rectangle<int> r, const juce::String& title)
{
    g.setColour (vcol::panel);
    g.fillRoundedRectangle (r.toFloat(), 12.0f);
    g.setColour (vcol::line);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 12.0f, 1.0f);
    g.setColour (vcol::dim);
    drawSpacedText (g, title, Rectangle<float> ((float) r.getX() + 16, (float) r.getY() + 8, 300, 16),
                    vortexFont (10.5f, true), 2.4f, juce::Justification::left);
}

void VortexEditor::paint (Graphics& g)
{
    g.fillAll (vcol::bg);
    g.setGradientFill (juce::ColourGradient (vcol::purple.withAlpha (0.16f), 140.0f, 0.0f,
                                             juce::Colours::transparentBlack, 140.0f, 280.0f, true));
    g.fillRect (getLocalBounds());
    g.setGradientFill (juce::ColourGradient (vcol::green.withAlpha (0.06f), (float) getWidth(), (float) getHeight(),
                                             juce::Colours::transparentBlack, (float) getWidth() - 400.0f, (float) getHeight() - 200.0f, true));
    g.fillRect (getLocalBounds());

    // logo
    {
        const juce::Point<float> c (50.0f, 38.0f);
        juce::Path star;
        for (int i = 0; i < 8; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::pi / 4.0f - juce::MathConstants<float>::halfPi;
            const float rr = (i & 1) ? 5.5f : 24.0f;
            const juce::Point<float> p (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr);
            if (i == 0) star.startNewSubPath (p); else star.lineTo (p);
        }
        star.closeSubPath();
        g.setGradientFill (juce::ColourGradient (vcol::cyan, c.x, c.y - 24, vcol::purple, c.x, c.y + 24, false));
        g.fillPath (star);
        juce::Path orbit;
        orbit.addEllipse (c.x - 29.0f, c.y - 10.0f, 58.0f, 20.0f);
        orbit.applyTransform (juce::AffineTransform::rotation (-0.5f, c.x, c.y));
        g.setColour (vcol::green.withAlpha (0.85f));
        g.strokePath (orbit, juce::PathStrokeType (1.4f));
    }
    g.setColour (vcol::text);
    drawSpacedText (g, "VORTEX", Rectangle<float> (92, 8, 300, 46), vortexFont (38.0f, true), 13.0f, juce::Justification::left);
    g.setColour (vcol::dim);
    drawSpacedText (g, "MULTI-GRANULAR EFFECTS", Rectangle<float> (94, 52, 300, 14), vortexFont (10.5f), 4.2f, juce::Justification::left);
    g.setColour (vcol::green);
    drawSpacedText (g, "EL SONIDO NO SE PROCESA. SE REINVENTA.", Rectangle<float> (94, 66, 400, 12), vortexFont (9.5f, true), 2.4f,
                    juce::Justification::left);

    drawPanel (g, visualR, "VISUAL ENGINE");
    drawPanel (g, rackR, "MODULE RACK");
    drawPanel (g, chainR, "MODULAR CHAIN   -   ARRASTRA PARA REORDENAR, EL ORDEN CAMBIA EL SONIDO");
    drawPanel (g, masterR, "MASTER");

    // cabecera del rack
    if (panelType != Empty)
    {
        const auto col = vcol::forType (panelType);
        g.setColour (col);
        drawSpacedText (g, moduleName (panelType), Rectangle<float> ((float) rackR.getX() + 16, (float) rackR.getY() + 28, 300, 28),
                        vortexFont (22.0f, true), 3.0f, juce::Justification::left);
        g.setColour (vcol::dim);
        g.setFont (vortexFont (12.0f));
        g.drawText (moduleTagline (panelType), Rectangle<int> (rackR.getRight() - 220, rackR.getY() + 32, 204, 20),
                    juce::Justification::centredRight);
    }
    else
    {
        g.setColour (vcol::dim);
        g.setFont (vortexFont (14.0f));
        g.drawText ("La cadena esta vacia. Pulsa + en MODULAR CHAIN para anadir un modulo.", rackR.reduced (30),
                    juce::Justification::centred);
    }

    // master: etiquetas
    g.setColour (vcol::dim);
    drawSpacedText (g, "SYNC (FRACTURE)", Rectangle<float> ((float) masterR.getX() + 430, (float) masterR.getY() + 38, 140, 16),
                    vortexFont (10.0f, true), 1.6f, juce::Justification::left);
    drawSpacedText (g, "QUALITY", Rectangle<float> ((float) masterR.getX() + 430, (float) masterR.getY() + 88, 140, 16),
                    vortexFont (10.0f, true), 1.6f, juce::Justification::left);
    g.setFont (vortexFont (11.0f));
    g.setColour (vcol::dim.withAlpha (0.8f));
    g.drawFittedText ("Cada modulo tiene su propio MIX. Duplica un modulo para usarlo varias veces con ajustes independientes. "
                      "Eco / Normal / High cambia el numero maximo de granos simultaneos.",
                      Rectangle<int> (masterR.getX() + 590, masterR.getY() + 40, 300, 90), juce::Justification::topLeft, 5);

    // medidores
    auto bar = [&] (Rectangle<int> r, float level, Colour c, const juce::String& name)
    {
        g.setColour (vcol::line);
        g.fillRoundedRectangle (r.toFloat(), 3.0f);
        const float db = level > 0.00001f ? 20.0f * std::log10 (level) : -90.0f;
        const float v = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -60.0f, 0.0f, 0.0f, 1.0f));
        auto fill = r.toFloat().withTrimmedTop (r.getHeight() * (1.0f - v));
        g.setGradientFill (juce::ColourGradient (vcol::purple, 0, (float) r.getBottom(), c, 0, (float) r.getY(), false));
        g.fillRoundedRectangle (fill, 3.0f);
        g.setColour (vcol::dim);
        g.setFont (vortexFont (10.0f, true));
        g.drawText (name, r.getX() - 10, r.getBottom() + 3, r.getWidth() + 20, 12, juce::Justification::centred);
    };
    bar ({ meterR.getX() + 14, meterR.getY(), 14, meterR.getHeight() - 16 }, inLevel, vcol::cyan, "IN");
    bar ({ meterR.getX() + 54, meterR.getY(), 14, meterR.getHeight() - 16 }, outLevel, vcol::green, "OUT");
}
