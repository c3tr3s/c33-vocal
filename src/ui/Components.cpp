#include "Components.h"

namespace c33ui
{
juce::Font font (float h, bool bold)
{
    auto o = juce::FontOptions().withHeight (h);
    if (bold) o = o.withStyle ("Bold");
    return juce::Font (o);
}

juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

void drawSeedOfLife (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float thickness)
{
    g.setColour (colour);
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, thickness);
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 6.0f;
        g.drawEllipse (c.x + r * std::cos (a) - r, c.y + r * std::sin (a) - r, 2 * r, 2 * r, thickness);
    }
    g.drawEllipse (c.x - 2 * r, c.y - 2 * r, 4 * r, 4 * r, thickness);
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::ComboBox::backgroundColourId, col::track);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::outlineColourId, col::edge);
    setColour (juce::ComboBox::arrowColourId, col::gold);
    setColour (juce::PopupMenu::backgroundColourId, col::panel2);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::gold.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, col::text);
    setColour (juce::TextButton::buttonColourId, col::track);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TooltipWindow::backgroundColourId, col::panel2);
    setColour (juce::TooltipWindow::textColourId, col::text);
    setColour (juce::TooltipWindow::outlineColourId, col::edge);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::textColourId, col::text);
    l->setColour (juce::TextEditor::backgroundColourId, col::panel2);
    l->setColour (juce::TextEditor::outlineColourId, col::edge);
    l->setFont (font (13.0f, true));
    return l;
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, juce::Slider& s)
{
    const auto accent = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("accent", (juce::int64) col::gold.getARGB()));
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const bool enabled = s.isEnabled();

    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float r = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float lineW = std::max (3.0f, r * 0.11f);
    const float arcR = r - lineW * 0.5f;

    juce::Path trackArc;
    trackArc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, end, true);
    g.setColour (col::track);
    g.strokePath (trackArc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float angle = start + pos * (end - start);
    const float from = bipolar ? (start + end) * 0.5f : start;
    if (bipolar)   // marca del centro (cero / 50)
    {
        g.setColour (col::textDim.brighter (0.4f));
        g.drawLine ({ c.getPointOnCircumference (arcR - lineW * 0.9f, from), c.getPointOnCircumference (arcR + lineW * 0.9f, from) }, 1.6f);
    }
    if (std::fabs (angle - from) > 0.001f)
    {
        juce::Path v;
        v.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, std::min (from, angle), std::max (from, angle), true);
        const auto ac = enabled ? accent : accent.withSaturation (0.1f).withAlpha (0.5f);
        g.setColour (ac.withAlpha (0.25f));
        g.strokePath (v, juce::PathStrokeType (lineW * 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (ac);
        g.strokePath (v, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float bodyR = arcR - lineW * 1.6f;
    juce::ColourGradient grad (col::panel2.brighter (0.25f), c.x, c.y - bodyR, col::panel, c.x, c.y + bodyR, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - bodyR, c.y - bodyR, 2 * bodyR, 2 * bodyR);
    g.setColour (col::edge.brighter (0.3f));
    g.drawEllipse (c.x - bodyR, c.y - bodyR, 2 * bodyR, 2 * bodyR, 1.0f);

    const auto p1 = c.getPointOnCircumference (bodyR * 0.35f, angle);
    const auto p2 = c.getPointOnCircumference (bodyR * 0.85f, angle);
    g.setColour (enabled ? col::text : col::textDim);
    g.drawLine ({ p1, p2 }, 2.4f);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto accent = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("accent", (juce::int64) col::gold.getARGB()));
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();

    g.setColour (on ? accent.withAlpha (0.2f) : col::track);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? accent : (highlighted ? col::textDim : col::edge.brighter (0.4f)));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);

    // interruptor deslizante
    const float sw = 26.0f, sh = 14.0f;
    auto sr = juce::Rectangle<float> (r.getX() + 10.0f, r.getCentreY() - sh * 0.5f, sw, sh);
    g.setColour (on ? accent : col::edge.brighter (0.2f));
    g.fillRoundedRectangle (sr, sh * 0.5f);
    const float knobX = on ? sr.getRight() - sh + 2.0f : sr.getX() + 2.0f;
    g.setColour (on ? col::bg : col::textDim);
    g.fillEllipse (knobX, sr.getY() + 2.0f, sh - 4.0f, sh - 4.0f);

    g.setColour (on ? col::text : col::textDim);
    g.setFont (font (13.0f, true));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (sw + 16.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (col::panel2);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (col::edge.brighter (0.3f));
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 5.0f, ay - 2.5f, ax + 5.0f, ay - 2.5f, ax, ay + 3.5f);
    g.setColour (col::gold);
    g.fillPath (arrow);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? col::gold.withAlpha (0.3f) : (over ? col::panel2.brighter (0.15f) : col::panel2));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (col::edge.brighter (0.3f));
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (col::gold);
    g.setFont (font (16.0f, true));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* n, const char* tip,
            juce::Colour accent, bool bipolar)
    : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow),
      name (utf8 (n)),
      attachment (s, paramId, slider)
{
    slider.getProperties().set ("accent", (juce::int64) accent.getARGB());
    slider.getProperties().set ("bipolar", bipolar);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, col::text);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
    slider.setTooltip (utf8 (tip));
    slider.setMouseDragSensitivity (220);
    if (auto* p = s.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (20));
}

void Knob::paint (juce::Graphics& g)
{
    auto top = getLocalBounds().removeFromTop (18);
    g.setFont (font (13.0f, true));
    const int tw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name);
    const int x = (getWidth() - tw) / 2;
    g.setColour (col::textDim.brighter (0.3f));
    g.drawText (name, x, top.getY(), tw + 4, top.getHeight(), juce::Justification::centredLeft);
}

//==============================================================================
void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto accent = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("accent", (juce::int64) col::gold.getARGB()));
    const auto r = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float cx = r.getCentreX();
    const float midY = r.getY() + r.getHeight() * 0.5f;
    // carril
    g.setColour (col::track);
    g.fillRoundedRectangle (cx - 3.0f, r.getY(), 6.0f, r.getHeight(), 3.0f);
    // marcas cada 6 dB
    g.setColour (col::edge.brighter (0.2f));
    for (int k = 0; k <= 4; ++k)
    {
        const float yy = r.getY() + r.getHeight() * (float) k / 4.0f;
        g.drawHorizontalLine ((int) yy, cx - (k == 2 ? 12.0f : 8.0f), cx + (k == 2 ? 12.0f : 8.0f));
    }
    // relleno desde el centro
    const float top = std::min (pos, midY), bottom = std::max (pos, midY);
    g.setColour (accent.withAlpha (s.isEnabled() ? 0.9f : 0.3f));
    g.fillRoundedRectangle (cx - 3.0f, top, 6.0f, bottom - top, 3.0f);
    // tirador
    const auto thumb = juce::Rectangle<float> (cx - 14.0f, pos - 7.0f, 28.0f, 14.0f);
    g.setColour (col::panel2.brighter (0.35f));
    g.fillRoundedRectangle (thumb, 4.0f);
    g.setColour (accent);
    g.drawRoundedRectangle (thumb, 4.0f, 1.4f);
    g.fillRect (thumb.withSizeKeepingCentre (16.0f, 2.0f));
}

//==============================================================================
MacroKnob::MacroKnob (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* n, const char* c,
                      const char* tip, juce::Colour a)
    : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox),
      name (utf8 (n)), caption (utf8 (c)), accent (a), attachment (s, paramId, slider)
{
    slider.getProperties().set ("accent", (juce::int64) accent.getARGB());
    slider.getProperties().set ("bipolar", true);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setMouseDragSensitivity (200);
    slider.setDoubleClickReturnValue (true, 0.5);
    slider.setTooltip (utf8 (tip));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    setTooltip (utf8 (tip));
}

void MacroKnob::resized()
{
    const int side = std::min (getHeight() - 8, 66);
    slider.setBounds (8, (getHeight() - side) / 2, side, side);
}

void MacroKnob::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (col::panel2);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (accent.withAlpha (0.35f));
    g.drawRoundedRectangle (r, 12.0f, 1.0f);

    auto t = getLocalBounds().withTrimmedLeft (slider.getRight() + 6).withTrimmedRight (8).toFloat();
    const int pct = juce::roundToInt ((float) slider.getValue() * 100.0f);
    const int d = pct - 50;
    g.setColour (accent);
    g.setFont (font (14.0f, true));
    g.drawFittedText (name, t.removeFromTop (r.getHeight() * 0.38f).withTrimmedTop (8.0f).toNearestInt(), juce::Justification::bottomLeft, 1);
    g.setColour (d == 0 ? col::textDim : col::text);
    g.setFont (font (19.0f, true));
    g.drawText (d == 0 ? utf8 ("Preset") : (d > 0 ? "+" : "") + juce::String (d), t.removeFromTop (r.getHeight() * 0.30f).toNearestInt(),
                juce::Justification::centredLeft);
    g.setColour (col::textDim);
    g.setFont (font (11.5f));
    g.drawFittedText (caption, t.toNearestInt(), juce::Justification::topLeft, 1);
}

Fader::Fader (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& l, const char* tip, juce::Colour accent)
    : slider (juce::Slider::LinearVertical, juce::Slider::TextBoxBelow), label (l), attachment (s, paramId, slider)
{
    slider.getProperties().set ("accent", (juce::int64) accent.getARGB());
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, col::text);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 18);
    slider.setTooltip (utf8 (tip));
    if (auto* p = s.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);
}

void Fader::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (18)); }

void Fader::paint (juce::Graphics& g)
{
    g.setColour (col::textDim.brighter (0.3f));
    g.setFont (font (12.0f, true));
    g.drawText (label, getLocalBounds().removeFromTop (16), juce::Justification::centred);
}

//==============================================================================
Toggle::Toggle (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* n, const char* tip, juce::Colour accent)
    : attachment (s, paramId, button)
{
    button.setButtonText (utf8 (n));
    button.setTooltip (utf8 (tip));
    button.getProperties().set ("accent", (juce::int64) accent.getARGB());
    addAndMakeVisible (button);
}

//==============================================================================
Segmented::Segmented (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* tip, juce::Colour a,
                      juce::StringArray l)
    : accent (a)
{
    param = s.getParameter (paramId);
    if (l.isEmpty())
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (param))
            l = c->choices;
    labels = l;
    setTooltip (utf8 (tip));
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        selected = juce::roundToInt (v);
        repaint();
    });
    attachment->sendInitialUpdate();
}

int Segmented::indexAt (juce::Point<int> p) const
{
    if (labels.isEmpty()) return -1;
    return juce::jlimit (0, labels.size() - 1, p.x * labels.size() / std::max (1, getWidth()));
}

void Segmented::mouseDown (const juce::MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    if (i >= 0 && attachment != nullptr) attachment->setValueAsCompleteGesture ((float) i);
}

void Segmented::mouseMove (const juce::MouseEvent& e) { hover = indexAt (e.getPosition()); repaint(); }

void Segmented::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (col::panel2);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (col::edge.brighter (0.2f));
    g.drawRoundedRectangle (r, 8.0f, 1.0f);

    const int n = labels.size();
    if (n == 0) return;
    const float w = r.getWidth() / (float) n;
    g.setFont (font (n > 4 ? 12.0f : 13.0f, true));
    for (int i = 0; i < n; ++i)
    {
        auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (3.0f);
        if (i == selected)
        {
            g.setColour (accent.withAlpha (0.9f));
            g.fillRoundedRectangle (cell, 6.0f);
            g.setColour (col::bg);
        }
        else
        {
            if (i == hover) { g.setColour (col::track.brighter (0.1f)); g.fillRoundedRectangle (cell, 6.0f); }
            g.setColour (col::textDim.brighter (0.2f));
        }
        g.drawText (labels[i], cell, juce::Justification::centred);
    }
}
}

