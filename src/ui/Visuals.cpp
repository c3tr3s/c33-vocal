#include "Visuals.h"
#include "../dsp/Mapping.h"
#include "../dsp/Basics.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Color.h"

namespace c33ui
{
namespace
{
    void fft (std::vector<std::complex<float>>& a)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const float ang = -2.0f * juce::MathConstants<float>::pi / (float) len;
            const std::complex<float> wl (std::cos (ang), std::sin (ang));
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<float> w (1.0f, 0.0f);
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const auto u = a[i + k], v = a[i + k + len / 2] * w;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                    w *= wl;
                }
            }
        }
    }

    float biquadMagDb (const c33::BiquadCoeffs& c, double hz, double sr)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * hz / sr;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        const auto h = (c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2);
        return (float) (20.0 * std::log10 (std::max (std::abs (h), 1.0e-9)));
    }

    void drawLabel (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c, float size = 11.0f,
                    juce::Justification j = juce::Justification::centred)
    {
        g.setColour (c);
        g.setFont (font (size, true));
        g.drawText (t, r, j);
    }
}

void Visual::drawFrame (juce::Graphics& g, juce::Colour accent)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    juce::ColourGradient grad (col::panel2, r.getX(), r.getY(), col::bg.brighter (0.03f), r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (accent.withAlpha (0.25f));
    g.drawRoundedRectangle (r, 10.0f, 1.0f);
}

//==============================================================================
SpectrumEq::SpectrumEq (C33VocalProcessor& p) : Visual (p)
{
    window.resize (fftSize);
    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (fftSize - 1));
    fftBuf.resize (fftSize);
    cbuf.resize (fftSize);
    preDb.assign (numBins, -120.0f);
    postDb.assign (numBins, -120.0f);
}

void SpectrumEq::computeSpectrum (AudioTap& tapA, AudioTap* tapB, std::vector<float>& smoothed)
{
    tapA.readLatest (fftBuf.data(), fftSize);
    if (tapB != nullptr)
    {
        std::vector<float> other ((size_t) fftSize);
        tapB->readLatest (other.data(), fftSize);
        for (int i = 0; i < fftSize; ++i) fftBuf[(size_t) i] = 0.5f * (fftBuf[(size_t) i] + other[(size_t) i]);
    }
    for (int i = 0; i < fftSize; ++i) cbuf[(size_t) i] = { fftBuf[(size_t) i] * window[(size_t) i], 0.0f };
    fft (cbuf);
    const double sr = std::max (1.0, proc.getSampleRate());
    for (int b = 1; b < numBins; ++b)
    {
        const float mag = std::abs (cbuf[(size_t) b]) * 4.0f / (float) fftSize;
        const double hz = (double) b * sr / fftSize;
        float db = juce::Decibels::gainToDecibels (mag, -120.0f) + 4.5f * (float) std::log2 (std::max (hz, 20.0) / 1000.0);
        auto& s = smoothed[(size_t) b];
        s = db > s ? db : s + (db - s) * 0.25f;   // sube rápido, cae suave
    }
}

void SpectrumEq::update()
{
    if (proc.getSampleRate() <= 0) return;
    computeSpectrum (proc.tapPre, nullptr, preDb);
    computeSpectrum (proc.tapPostL, &proc.tapPostR, postDb);
    repaint();
}

float SpectrumEq::xForHz (double hz) const
{
    const auto p = plot();
    return p.getX() + p.getWidth() * (float) (std::log (hz / 20.0) / std::log (1000.0));
}
double SpectrumEq::hzForX (float x) const
{
    const auto p = plot();
    return 20.0 * std::pow (1000.0, juce::jlimit (0.0, 1.0, (double) ((x - p.getX()) / p.getWidth())));
}
float SpectrumEq::yForDb (float db) const { const auto p = plot(); return p.getCentreY() - db / 15.0f * p.getHeight() * 0.5f; }
float SpectrumEq::dbForY (float y) const  { const auto p = plot(); return (p.getCentreY() - y) / (p.getHeight() * 0.5f) * 15.0f; }
float SpectrumEq::yForSpectrum (float db) const
{
    const auto p = plot();
    return p.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 84.0f) * p.getHeight();
}

juce::Colour bandColour (int band)
{
    const juce::uint32 c[10] = { 0xffff6b6b, 0xffff8a3d, 0xfff5b942, 0xffe8d84a, 0xff9be15d,
                                 0xff4fd6a0, 0xff35c9f2, 0xff5b8cff, 0xff9b7bff, 0xffd77bff };
    return juce::Colour (c[juce::jlimit (0, 9, band)]);
}

std::array<SpectrumEq::Node, 10> SpectrumEq::nodes() const
{
    std::array<Node, 10> ns;
    const char* names[10] = { "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" };
    for (int b = 0; b < 10; ++b)
        ns[(size_t) b] = { juce::String (names[b]), ParamID::eq[b], bandColour (b), c33::map::colorHz (b), param (ParamID::eq[b]) };
    return ns;
}

float SpectrumEq::eqResponseDb (double hz) const
{
    if (! paramB (ParamID::eqOn)) return 0.0f;
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    using c33::FilterType; using c33::makeBiquad; namespace m = c33::map;
    float db = 0.0f;
    const int hpf = paramI (ParamID::hpf);
    if (hpf > 0)
    {
        db += biquadMagDb (makeBiquad (FilterType::HighPass, sr, m::hpfHz (hpf), 0.5412), hz, sr);
        db += biquadMagDb (makeBiquad (FilterType::HighPass, sr, m::hpfHz (hpf), 1.3066), hz, sr);
    }
    for (int b = 0; b < m::colorBands; ++b)
    {
        const float g = param (ParamID::eq[b]);
        if (std::fabs (g) > 0.01f) db += biquadMagDb (m::colorCoeffs (b, g, sr), hz, sr);
    }
    return db;
}

void SpectrumEq::paint (juce::Graphics& g)
{
    drawFrame (g, col::eq);
    const auto p = plot();
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;

    // rejilla
    g.setFont (font (10.5f));
    for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xForHz (hz);
        g.setColour (col::grid);
        g.drawVerticalLine ((int) x, p.getY(), p.getBottom());
        g.setColour (col::textDim.withAlpha (0.7f));
        g.drawText (hz >= 1000 ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz), juce::Rectangle<float> (x - 20, p.getBottom() + 1, 40, 13), juce::Justification::centred);
    }
    for (float db : { -12.0f, -6.0f, 6.0f, 12.0f })
    {
        g.setColour (col::grid);
        g.drawHorizontalLine ((int) yForDb (db), p.getX(), p.getRight());
        g.setColour (col::textDim.withAlpha (0.6f));
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (p.getRight() - 28, yForDb (db) - 7, 26, 13), juce::Justification::centredRight);
    }
    g.setColour (col::edge.brighter (0.2f));
    g.drawHorizontalLine ((int) yForDb (0.0f), p.getX(), p.getRight());

    // espectros: entrada (gris) y salida (cian)
    auto specPath = [&] (const std::vector<float>& d, bool closed)
    {
        juce::Path path;
        const int steps = (int) p.getWidth() / 2;
        for (int i = 0; i <= steps; ++i)
        {
            const float x = p.getX() + p.getWidth() * (float) i / (float) steps;
            const double hz = hzForX (x);
            const double binF = hz * fftSize / sr;
            const int b0 = juce::jlimit (1, numBins - 1, (int) binF);
            const int b1 = juce::jlimit (1, numBins - 1, (int) (hzForX (x + p.getWidth() / (float) steps) * fftSize / sr));
            float v = -120.0f;
            for (int b = b0; b <= std::max (b0, b1); ++b) v = std::max (v, d[(size_t) b]);
            const float y = yForSpectrum (v);
            if (i == 0) path.startNewSubPath (x, closed ? p.getBottom() : y);
            if (i == 0 && closed) path.lineTo (x, y); else path.lineTo (x, y);
        }
        if (closed) { path.lineTo (p.getRight(), p.getBottom()); path.closeSubPath(); }
        return path;
    };
    g.setColour (col::textDim.withAlpha (0.18f));
    g.fillPath (specPath (preDb, true));
    {
        auto post = specPath (postDb, true);
        juce::ColourGradient grad (col::eq.withAlpha (0.35f), p.getX(), p.getY(), col::eq.withAlpha (0.05f), p.getX(), p.getBottom(), false);
        g.setGradientFill (grad);
        g.fillPath (post);
        g.setColour (col::eq.withAlpha (0.45f));
        g.strokePath (specPath (postDb, false), juce::PathStrokeType (1.0f));
    }

    // curva de EQ
    {
        juce::Path curve;
        const int steps = (int) p.getWidth();
        for (int i = 0; i <= steps; ++i)
        {
            const float x = p.getX() + (float) i;
            const float y = juce::jlimit (p.getY(), p.getBottom(), yForDb (eqResponseDb (hzForX (x))));
            if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
        }
        juce::Path fill (curve);
        fill.lineTo (p.getRight(), yForDb (0)); fill.lineTo (p.getX(), yForDb (0)); fill.closeSubPath();
        g.setColour (col::eq.withAlpha (0.10f));
        g.fillPath (fill);
        g.setColour (paramB (ParamID::eqOn) ? col::text : col::textDim);
        g.strokePath (curve, juce::PathStrokeType (2.2f));
    }

    // nodos (uno por banda)
    const auto ns = nodes();
    for (int i = 0; i < (int) ns.size(); ++i)
    {
        const auto& n = ns[(size_t) i];
        const float x = xForHz (n.hz);
        const float y = yForDb (n.db);
        const bool hot = (i == hover || i == dragging);
        const bool on = std::fabs (n.db) > 0.05f;
        const float r = hot ? 9.0f : 7.0f;
        if (on || hot)
        {
            g.setColour (n.colour.withAlpha (0.22f));
            g.fillEllipse (x - r - 4, y - r - 4, 2 * (r + 4), 2 * (r + 4));
        }
        g.setColour (on ? n.colour : n.colour.withAlpha (0.35f));
        g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
        if (hot)
        {
            const juce::String value = n.name + " Hz   " + (n.db >= 0 ? "+" : "") + juce::String (n.db, 1) + " dB";
            auto box = juce::Rectangle<float> (x - 70, y - 44, 140, 28);
            if (box.getY() < p.getY()) box.setY (y + 14);
            box = box.constrainedWithin (p);
            g.setColour (col::bg.withAlpha (0.92f));
            g.fillRoundedRectangle (box, 6.0f);
            g.setColour (n.colour);
            g.drawRoundedRectangle (box, 6.0f, 1.0f);
            drawLabel (g, value, box, col::text, 11.5f);
        }
    }

    if (! paramB (ParamID::eqOn))
        drawLabel (g, "EQ APAGADO", p.withHeight (30), col::textDim, 13.0f);

    drawLabel (g, utf8 ("Gris: tu voz · Cian: después de C33 · Arrastra un punto arriba o abajo"), juce::Rectangle<float> (p).removeFromTop (18).withTrimmedLeft (8),
               col::textDim, 11.0f, juce::Justification::centredLeft);
}

void SpectrumEq::mouseMove (const juce::MouseEvent& e)
{
    const auto ns = nodes();
    int best = -1; float bestD = 22.0f;
    for (int i = 0; i < (int) ns.size(); ++i)
    {
        const float d = std::fabs (e.position.x - xForHz (ns[(size_t) i].hz));
        if (d < bestD) { bestD = d; best = i; }
    }
    if (best != hover) { hover = best; repaint(); }
    setMouseCursor (hover >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void SpectrumEq::mouseDown (const juce::MouseEvent& e)
{
    mouseMove (e);
    dragging = hover;
    if (dragging >= 0)
        if (auto* prm = proc.apvts.getParameter (ParamID::eq[dragging])) prm->beginChangeGesture();
    mouseDrag (e);
}

void SpectrumEq::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    if (auto* prm = proc.apvts.getParameter (ParamID::eq[dragging]))
        prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (-12.0f, 12.0f, std::round (dbForY (e.position.y) * 2.0f) / 2.0f)));
    repaint();
}

void SpectrumEq::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        if (auto* prm = proc.apvts.getParameter (ParamID::eq[dragging])) prm->endChangeGesture();
    dragging = -1;
}

void SpectrumEq::mouseDoubleClick (const juce::MouseEvent& e)
{
    mouseMove (e);
    if (hover >= 0)
        if (auto* prm = proc.apvts.getParameter (ParamID::eq[hover])) prm->setValueNotifyingHost (prm->getDefaultValue());
}

//==============================================================================
void DynamicsHistory::update()
{
    inDb[(size_t) head]  = juce::Decibels::gainToDecibels (proc.meterIn.load(), -60.0f);
    outDb[(size_t) head] = juce::Decibels::gainToDecibels (proc.meterOut.load(), -60.0f);
    grDb[(size_t) head]  = proc.meterComp.load();
    essDb[(size_t) head] = proc.meterDeess.load();
    head = (head + 1) % N;
    repaint();
}

void DynamicsHistory::paint (juce::Graphics& g)
{
    drawFrame (g, col::dyn);
    auto area = getLocalBounds().toFloat().reduced (12.0f, 10.0f);
    auto legend = area.removeFromTop (18);
    auto grArea = area.removeFromBottom (area.getHeight() * 0.36f);
    area.removeFromBottom (6);
    const auto lv = area;

    auto yLevel = [&] (float db) { return lv.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * lv.getHeight(); };
    auto yGr = [&] (float db) { return grArea.getY() + juce::jlimit (0.0f, 1.0f, db / 20.0f) * grArea.getHeight(); };
    auto xAt = [&] (int i) { return lv.getX() + lv.getWidth() * (float) i / (float) (N - 1); };

    // rejilla
    g.setFont (font (10.0f));
    for (float db : { -48.0f, -36.0f, -24.0f, -12.0f, 0.0f })
    {
        g.setColour (col::grid); g.drawHorizontalLine ((int) yLevel (db), lv.getX(), lv.getRight());
        g.setColour (col::textDim.withAlpha (0.6f));
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (lv.getRight() - 30, yLevel (db) - 12, 28, 12), juce::Justification::centredRight);
    }

    juce::Path inP, outP, grP, essP;
    inP.startNewSubPath (lv.getX(), lv.getBottom());
    grP.startNewSubPath (grArea.getX(), grArea.getY());
    essP.startNewSubPath (grArea.getX(), grArea.getY());
    for (int k = 0; k < N; ++k)
    {
        const int i = (head + k) % N;
        const float x = xAt (k);
        inP.lineTo (x, yLevel (inDb[(size_t) i]));
        if (k == 0) outP.startNewSubPath (x, yLevel (outDb[(size_t) i])); else outP.lineTo (x, yLevel (outDb[(size_t) i]));
        grP.lineTo (x, yGr (grDb[(size_t) i]));
        essP.lineTo (x, yGr (essDb[(size_t) i]));
    }
    inP.lineTo (lv.getRight(), lv.getBottom()); inP.closeSubPath();
    grP.lineTo (grArea.getRight(), grArea.getY()); grP.closeSubPath();
    essP.lineTo (grArea.getRight(), grArea.getY()); essP.closeSubPath();

    g.setColour (col::textDim.withAlpha (0.28f));
    g.fillPath (inP);
    g.setColour (col::dyn);
    g.strokePath (outP, juce::PathStrokeType (1.8f));

    // umbral del compresor
    if (paramB (ParamID::dynOn) && param (ParamID::comp) > 0.001f)
    {
        const float thr = c33::map::compThreshold (param (ParamID::comp));
        const float y = yLevel (thr);
        juce::Path dash; dash.startNewSubPath (lv.getX(), y); dash.lineTo (lv.getRight(), y);
        juce::Path dashed; const float pat[] = { 6.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, dash, pat, 2);
        g.setColour (col::dyn.withAlpha (0.8f));
        g.fillPath (dashed);
        drawLabel (g, "Umbral " + juce::String ((int) thr) + " dB", { lv.getX() + 6, y - 15, 120, 13 }, col::dyn, 10.5f, juce::Justification::centredLeft);
    }

    // reducción de ganancia
    g.setColour (col::panel);
    g.fillRoundedRectangle (grArea, 6.0f);
    g.setColour (col::dyn.withAlpha (0.55f));
    g.fillPath (grP);
    g.setColour (col::eq.withAlpha (0.6f));
    g.fillPath (essP);
    for (float db : { 6.0f, 12.0f })
    {
        g.setColour (col::grid); g.drawHorizontalLine ((int) yGr (db), grArea.getX(), grArea.getRight());
        drawLabel (g, "-" + juce::String ((int) db), { grArea.getRight() - 30, yGr (db) - 12, 28, 12 }, col::textDim, 10.0f, juce::Justification::centredRight);
    }
    const float nowGr = grDb[(size_t) ((head + N - 1) % N)];
    drawLabel (g, utf8 ("Compresión  -") + juce::String (nowGr, 1) + " dB", grArea.removeFromBottom (16).withTrimmedLeft (6), col::text, 11.0f, juce::Justification::centredLeft);

    // leyenda
    auto lg = legend;
    auto item = [&] (juce::Colour c, const juce::String& t, float w)
    {
        auto it = lg.removeFromLeft (w);
        g.setColour (c); g.fillRoundedRectangle (it.removeFromLeft (12).withSizeKeepingCentre (12, 6), 2.0f);
        drawLabel (g, t, it.withTrimmedLeft (6), col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
    };
    item (col::textDim, "Entrada", 90);
    item (col::dyn, "Salida", 80);
    item (col::dyn.withAlpha (0.55f), utf8 ("Compresión"), 110);
    item (col::eq.withAlpha (0.6f), "De-esser", 100);
}

//==============================================================================
void CompressorCurve::paint (juce::Graphics& g)
{
    drawFrame (g, col::dyn);
    auto area = getLocalBounds().toFloat().reduced (12.0f);
    drawLabel (g, "Curva", area.removeFromTop (16), col::textDim, 11.0f, juce::Justification::centredLeft);
    const float side = std::min (area.getWidth(), area.getHeight());
    const auto sq = area.withSizeKeepingCentre (side, side);
    auto px = [&] (float db) { return sq.getX() + (db + 60.0f) / 60.0f * sq.getWidth(); };
    auto py = [&] (float db) { return sq.getBottom() - (db + 60.0f) / 60.0f * sq.getHeight(); };

    g.setColour (col::grid);
    for (float db : { -48.0f, -36.0f, -24.0f, -12.0f }) { g.drawVerticalLine ((int) px (db), sq.getY(), sq.getBottom()); g.drawHorizontalLine ((int) py (db), sq.getX(), sq.getRight()); }
    g.setColour (col::edge.brighter (0.3f));
    g.drawLine (px (-60), py (-60), px (0), py (0), 1.0f);

    const bool on = paramB (ParamID::dynOn) && param (ParamID::comp) > 0.001f;
    c33::Compressor c; c.thr = c33::map::compThreshold (param (ParamID::comp)); c.ratio = param (ParamID::ratio); c.knee = 6.0f;
    juce::Path curve;
    for (int i = 0; i <= 120; ++i)
    {
        const float in = -60.0f + 0.5f * (float) i;
        const float out = on ? in - c.staticReduction (in) : in;
        if (i == 0) curve.startNewSubPath (px (in), py (out)); else curve.lineTo (px (in), py (out));
    }
    g.setColour (on ? col::dyn : col::textDim);
    g.strokePath (curve, juce::PathStrokeType (2.4f));

    const float lvl = juce::jlimit (-60.0f, 0.0f, level);
    const float outLvl = on ? lvl - c.staticReduction (lvl) : lvl;
    g.setColour (col::text);
    g.fillEllipse (px (lvl) - 5, py (outLvl) - 5, 10, 10);
    if (on)
        drawLabel (g, juce::String (c.ratio, 0) + ":1", { sq.getRight() - 44, sq.getY() + 2, 42, 14 }, col::dyn, 11.0f, juce::Justification::centredRight);
}

//==============================================================================
void ReverbShape::paint (juce::Graphics& g)
{
    drawFrame (g, col::space);
    auto area = getLocalBounds().toFloat().reduced (12.0f, 10.0f);
    auto top = area.removeFromTop (18);
    auto axis = area.removeFromBottom (14);
    const bool on = paramB (ParamID::revOn);
    const int type = paramI (ParamID::revType);
    const float rt = c33::map::reverbRt60 (type, param (ParamID::revSize));
    const float pre = c33::map::reverbPredelayMs (type) / 1000.0f;
    const float send = param (ParamID::revSend);
    const float tone = param (ParamID::revTone);
    const float duck = param (ParamID::revDuck);
    const float maxT = 5.0f;

    auto xT = [&] (float t) { return area.getX() + area.getWidth() * t / maxT; };
    g.setColour (col::grid);
    for (int s = 1; s < 5; ++s) g.drawVerticalLine ((int) xT ((float) s), area.getY(), area.getBottom());
    g.setFont (font (10.0f));
    for (int s = 0; s <= 5; ++s)
        drawLabel (g, juce::String (s) + " s", { xT ((float) s) - 14, axis.getY(), 28, 14 }, col::textDim, 10.0f);

    // la voz (bloque) y la cola
    const float h = area.getHeight() * (0.25f + 0.75f * std::sqrt (send));
    const auto base = area.getBottom();
    const auto c = on ? col::space.interpolatedWith (juce::Colours::white, tone * 0.45f) : col::textDim;
    juce::Path tail;
    tail.startNewSubPath (xT (pre), base);
    for (int i = 0; i <= 200; ++i)
    {
        const float t = pre + (maxT - pre) * (float) i / 200.0f;
        const float amp = std::pow (10.0f, -3.0f * (t - pre) / rt);         // -60 dB en rt segundos
        const float shaped = std::pow (amp, 0.35f);                          // escala visual
        const float attack = juce::jlimit (0.0f, 1.0f, (t - pre) / 0.04f);
        const float duckF = 1.0f - 0.6f * duck * (1.0f - juce::jlimit (0.0f, 1.0f, (t - 0.15f) / 0.6f));   // se aparta al principio, vuelve después
        tail.lineTo (xT (t), base - h * shaped * attack * duckF);
    }
    tail.lineTo (xT (maxT), base); tail.closeSubPath();
    juce::ColourGradient grad (c.withAlpha (0.55f), area.getX(), area.getY(), c.withAlpha (0.05f), xT (std::min (maxT, rt + pre)), area.getY(), false);
    g.setGradientFill (grad);
    g.fillPath (tail);
    g.setColour (c);
    g.strokePath (tail, juce::PathStrokeType (1.4f));

    drawLabel (g, utf8 ("Cola: ") + juce::String (rt, 1) + " s   Pre-delay: " + juce::String ((int) (pre * 1000)) + " ms",
               top, col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
    if (! on) drawLabel (g, "REVERB APAGADA", area, col::textDim, 13.0f);
}

void DelayTaps::paint (juce::Graphics& g)
{
    drawFrame (g, col::space);
    auto area = getLocalBounds().toFloat().reduced (12.0f, 10.0f);
    auto top = area.removeFromTop (18);
    auto axis = area.removeFromBottom (14);
    const bool on = paramB (ParamID::dlyOn);
    const double bpm = proc.currentBpm.load();
    const int div = paramI (ParamID::dlyDiv);
    const double T = c33::map::delaySeconds (bpm, div);
    const float fb = param (ParamID::dlyFb), send = param (ParamID::dlySend);
    const bool ping = paramB (ParamID::dlyPing);
    const double beat = 60.0 / std::max (40.0, bpm);
    const double maxT = beat * 8.0;      // dos compases
    auto xT = [&] (double t) { return area.getX() + area.getWidth() * (float) (t / maxT); };

    for (int b = 0; b <= 8; ++b)
    {
        g.setColour (b % 4 == 0 ? col::edge.brighter (0.3f) : col::grid);
        g.drawVerticalLine ((int) xT (b * beat), area.getY(), area.getBottom());
        drawLabel (g, b % 4 == 0 ? utf8 ("compás ") + juce::String (b / 4 + 1) : juce::String (b % 4 + 1),
                   juce::Rectangle<float> (xT (b * beat) - 30, axis.getY(), 60, 14).constrainedWithin (axis.withX (area.getX()).withWidth (area.getWidth())), col::textDim, 10.0f);
    }
    const float mid = area.getCentreY();
    g.setColour (col::edge);
    g.drawHorizontalLine ((int) mid, area.getX(), area.getRight());
    if (ping)
    {
        drawLabel (g, "L", { area.getX() + 2, area.getY(), 14, 14 }, col::textDim, 11.0f);
        drawLabel (g, "R", { area.getX() + 2, area.getBottom() - 14, 14, 14 }, col::textDim, 11.0f);
    }

    // la voz original
    g.setColour (col::text);
    g.fillRoundedRectangle (xT (0) - 3, area.getY() + 6, 6, area.getHeight() - 12, 3.0f);

    const auto c = on ? col::space.interpolatedWith (juce::Colours::white, param (ParamID::dlyTone) * 0.4f) : col::textDim;
    float amp = send;
    for (int k = 1; k < 40; ++k)
    {
        const double t = T * k;
        if (t > maxT || amp < 0.02f) break;
        const float x = xT (t);
        const float hh = (area.getHeight() * 0.5f - 6) * std::sqrt (amp);
        juce::Rectangle<float> bar;
        if (ping) bar = (k % 2 == 1) ? juce::Rectangle<float> (x - 4, mid - hh, 8, hh) : juce::Rectangle<float> (x - 4, mid, 8, hh);
        else      bar = { x - 4, mid - hh, 8, hh * 2 };
        g.setColour (c.withAlpha (0.25f)); g.fillRoundedRectangle (bar.expanded (3), 4.0f);
        g.setColour (c); g.fillRoundedRectangle (bar, 3.0f);
        amp *= (k == 1 && ping) ? 1.0f : std::max (fb, 0.0f);
        if (fb <= 0.001f) break;
    }

    const char* names[] = { "1/4", "1/8", "1/8 .", "1/16", "1/4 .", "1/2" };
    drawLabel (g, utf8 ("Eco cada ") + names[juce::jlimit (0, 5, div)] + " = " + juce::String ((int) (T * 1000.0)) + " ms a "
                   + juce::String (bpm, 0) + " BPM", top, col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
    if (! on) drawLabel (g, "DELAY APAGADO", area, col::textDim, 13.0f);
}

//==============================================================================
void SaturationCurve::paint (juce::Graphics& g)
{
    drawFrame (g, col::flavor);
    auto area = getLocalBounds().toFloat().reduced (12.0f);
    auto top = area.removeFromTop (18);
    const int mode = paramI (ParamID::flavorMode);
    const float drive = param (ParamID::flavorDrive), mix = param (ParamID::flavorMix);

    if (mode == 2)
    {
        // Teléfono: banda de frecuencias que deja pasar
        drawLabel (g, utf8 ("Teléfono: solo pasa de 420 Hz a 3.2 kHz"), top, col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
        auto xF = [&] (double hz) { return area.getX() + area.getWidth() * (float) (std::log (hz / 20.0) / std::log (1000.0)); };
        juce::Path resp;
        for (int i = 0; i <= 200; ++i)
        {
            const double hz = 20.0 * std::pow (1000.0, i / 200.0);
            const double lo = std::pow (hz / 420.0, 4.0), hi = std::pow (3200.0 / hz, 4.0);
            const float magWet = (float) (1.0 / std::sqrt ((1.0 + 1.0 / lo) * (1.0 + 1.0 / hi)));
            const float mag = mix * magWet + (1.0f - mix);
            const float y = area.getBottom() - mag * area.getHeight() * 0.85f;
            if (i == 0) resp.startNewSubPath (xF (hz), y); else resp.lineTo (xF (hz), y);
        }
        juce::Path fill (resp); fill.lineTo (area.getRight(), area.getBottom()); fill.lineTo (area.getX(), area.getBottom()); fill.closeSubPath();
        g.setColour (col::flavor.withAlpha (0.2f)); g.fillPath (fill);
        g.setColour (col::flavor); g.strokePath (resp, juce::PathStrokeType (2.2f));
        for (double hz : { 100.0, 1000.0, 10000.0 })
            drawLabel (g, hz >= 1000 ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz), { xF (hz) - 16, area.getBottom() - 14, 32, 14 }, col::textDim, 10.0f);
        return;
    }

    const float side = std::min (area.getWidth(), area.getHeight());
    const auto sq = area.withSizeKeepingCentre (side, side);
    g.setColour (col::grid);
    g.drawVerticalLine ((int) sq.getCentreX(), sq.getY(), sq.getBottom());
    g.drawHorizontalLine ((int) sq.getCentreY(), sq.getX(), sq.getRight());
    g.setColour (col::edge.brighter (0.3f));
    g.drawLine (sq.getX(), sq.getBottom(), sq.getRight(), sq.getY(), 1.0f);

    const float d = 1.0f + 14.0f * drive;
    const float m = mode == 1 ? mix : 0.0f;
    juce::Path curve;
    for (int i = 0; i <= 160; ++i)
    {
        const float x = -1.0f + 2.0f * (float) i / 160.0f;
        const float wet = std::tanh (d * x) / std::tanh (d);
        const float y = x + m * (wet - x);
        const float px = sq.getX() + (x + 1.0f) * 0.5f * sq.getWidth();
        const float py = sq.getBottom() - (y + 1.0f) * 0.5f * sq.getHeight();
        if (i == 0) curve.startNewSubPath (px, py); else curve.lineTo (px, py);
    }
    g.setColour (mode == 1 ? col::flavor : col::textDim);
    g.strokePath (curve, juce::PathStrokeType (2.6f));
    drawLabel (g, mode == 1 ? utf8 ("Saturación: cuanto más curva, más distorsión") : utf8 ("Sin efecto: la línea recta no cambia la voz"),
               top, col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
}

void StereoField::update()
{
    proc.tapPostL.readLatest (l.data(), N);
    proc.tapPostR.readLatest (r.data(), N);
    double num = 0, a = 0, b = 0;
    for (int i = 0; i < N; ++i) { num += l[(size_t) i] * r[(size_t) i]; a += l[(size_t) i] * l[(size_t) i]; b += r[(size_t) i] * r[(size_t) i]; }
    const float c = (a > 1e-9 && b > 1e-9) ? (float) (num / std::sqrt (a * b)) : 1.0f;
    correlation += (c - correlation) * 0.2f;
    repaint();
}

void StereoField::paint (juce::Graphics& g)
{
    drawFrame (g, col::flavor);
    auto area = getLocalBounds().toFloat().reduced (12.0f);
    auto top = area.removeFromTop (18);
    auto bottom = area.removeFromBottom (18);
    const float side = std::min (area.getWidth(), area.getHeight());
    const auto sq = area.withSizeKeepingCentre (side, side);
    const auto c = sq.getCentre();

    g.setColour (col::grid);
    g.drawEllipse (sq, 1.0f);
    g.drawLine (c.x, sq.getY(), c.x, sq.getBottom(), 1.0f);
    drawLabel (g, "L", { sq.getX() - 2, c.y - 7, 14, 14 }, col::textDim, 11.0f);
    drawLabel (g, "R", { sq.getRight() - 12, c.y - 7, 14, 14 }, col::textDim, 11.0f);

    double ms = 0.0;
    for (int i = 0; i < N; ++i) ms += 0.5 * (l[(size_t) i] * l[(size_t) i] + r[(size_t) i] * r[(size_t) i]);
    const float rms = (float) std::sqrt (ms / N);
    const float scale = (side * 0.16f) / std::max (rms, 0.01f);
    g.setColour (col::flavor.withAlpha (0.55f));
    for (int i = 0; i < N; i += 2)
    {
        const float m = (l[(size_t) i] + r[(size_t) i]) * 0.7071f, s = (r[(size_t) i] - l[(size_t) i]) * 0.7071f;
        const float px = juce::jlimit (sq.getX(), sq.getRight(), c.x + s * scale), py = juce::jlimit (sq.getY(), sq.getBottom(), c.y - m * scale);
        g.fillRect (px - 1.0f, py - 1.0f, 2.0f, 2.0f);
    }
    drawLabel (g, utf8 ("Más ancho = la voz ocupa más los lados"), top, col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
    drawLabel (g, utf8 ("Correlación ") + juce::String (correlation, 2) + (correlation < 0.2f ? utf8 ("  ¡cuidado en mono!") : juce::String()),
               bottom, correlation < 0.2f ? col::red : col::textDim, 11.0f);
}

//==============================================================================
void BigMeter::update()
{
    const float v = juce::Decibels::gainToDecibels (kind == Kind::Input ? proc.meterIn.load() : proc.meterOut.load(), -60.0f);
    level = v > level ? v : level - 1.2f;
    if (v >= hold) { hold = v; holdCounter = 45; }
    else if (--holdCounter <= 0) hold = std::max (-60.0f, hold - 0.8f);
    repaint();
}

void BigMeter::paint (juce::Graphics& g)
{
    const auto accent = kind == Kind::Input ? col::pre : col::out;
    drawFrame (g, accent);
    auto area = getLocalBounds().toFloat().reduced (14.0f, 12.0f);
    auto top = area.removeFromTop (20);
    auto scale = area.removeFromBottom (16);
    auto bar = area.withSizeKeepingCentre (area.getWidth(), std::min (area.getHeight(), 34.0f));
    auto xDb = [&] (float db) { return bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };

    g.setColour (col::track);
    g.fillRoundedRectangle (bar, 6.0f);

    if (kind == Kind::Input)
    {
        // zona ideal para los picos de la voz
        auto zone = juce::Rectangle<float> (xDb (-12.0f), bar.getY() - 6, xDb (-4.0f) - xDb (-12.0f), bar.getHeight() + 12);
        g.setColour (col::pre.withAlpha (0.18f)); g.fillRoundedRectangle (zone, 6.0f);
        g.setColour (col::pre.withAlpha (0.7f)); g.drawRoundedRectangle (zone, 6.0f, 1.2f);
        drawLabel (g, "ZONA IDEAL", { zone.getX(), zone.getY() - 16, zone.getWidth(), 14 }, col::pre, 10.5f);
    }
    else
    {
        const float ceil = param (ParamID::ceiling);
        g.setColour (col::red.withAlpha (0.9f));
        g.fillRect (xDb (ceil) - 1.0f, bar.getY() - 6, 2.0f, bar.getHeight() + 12);
        drawLabel (g, "Techo " + juce::String (ceil, 1), { xDb (ceil) - 60, bar.getY() - 20, 60, 14 }, col::red, 10.5f, juce::Justification::centredRight);
    }

    const auto fill = bar.withWidth (xDb (level) - bar.getX());
    juce::ColourGradient grad (accent.withAlpha (0.5f), bar.getX(), 0, accent, bar.getRight(), 0, false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (fill, 6.0f);
    g.setColour (col::text);
    g.fillRect (xDb (hold) - 1.0f, bar.getY(), 2.0f, bar.getHeight());

    for (int db = -60; db <= 0; db += 6)
        drawLabel (g, juce::String (db), { xDb ((float) db) - 14, scale.getY(), 28, 14 }, col::textDim, 10.0f);

    juce::String msg;
    if (kind == Kind::Input)
    {
        if (hold < -40.0f)      msg = utf8 ("Canta tu parte más fuerte para medir");
        else if (hold < -12.0f) msg = utf8 ("Muy bajo: sube ENTRADA");
        else if (hold > -4.0f)  msg = utf8 ("Muy alto: baja ENTRADA");
        else                    msg = utf8 ("Perfecto: la voz entra en su punto");
    }
    else
        msg = utf8 ("Pico ") + juce::String (hold, 1) + " dB";
    drawLabel (g, msg, top, (kind == Kind::Input && hold >= -12.0f && hold <= -4.0f) ? col::flavor : col::text, 13.0f, juce::Justification::centredLeft);
}

void VocalFxDiagram::update()
{
    const int c = proc.throwCount.load();
    if (lastCount >= 0 && c != lastCount) flash = 1.0f;
    lastCount = c;
    flash = std::max (0.0f, flash - 0.04f);
    repaint();
}

void VocalFxDiagram::paint (juce::Graphics& g)
{
    const bool pre = kind == Kind::PreReverb;
    const auto accent = pre ? juce::Colour (0xff4fd6c8) : juce::Colour (0xffff9f43);
    drawFrame (g, accent);
    auto area = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    auto top = area.removeFromTop (18);
    auto bottom = area.removeFromBottom (18);
    const bool on = paramB (pre ? ParamID::preRevOn : ParamID::throwOn);
    const auto c = on ? accent : col::textDim;
    const float base = area.getBottom() - 4.0f;
    const float h = area.getHeight() - 12.0f;

    // dos frases de voz
    auto phrase = [&] (float x0, float x1)
    {
        juce::Path pth;
        pth.startNewSubPath (x0, base);
        for (int i = 0; i <= 40; ++i)
        {
            const float t = (float) i / 40.0f;
            const float amp = 0.55f + 0.35f * std::sin (t * 19.0f) * std::sin (t * 3.0f);
            pth.lineTo (x0 + (x1 - x0) * t, base - h * 0.75f * amp * std::min (1.0f, std::min (t, 1.0f - t) * 12.0f));
        }
        pth.lineTo (x1, base); pth.closeSubPath();
        g.setColour (col::text.withAlpha (0.85f));
        g.fillPath (pth);
    };
    const float w = area.getWidth();
    const float p1a = area.getX() + w * 0.30f, p1b = area.getX() + w * 0.52f;
    const float p2a = area.getX() + w * 0.75f, p2b = area.getX() + w * 0.95f;

    if (pre)
    {
        const int len = paramI (ParamID::preRevLength);
        const float amount = param (ParamID::preRevAmount);
        const float span = w * (0.10f + 0.08f * (float) len);
        for (float start : { p1a, p2a })
        {
            juce::Path swell;
            swell.startNewSubPath (start - span * 1.6f, base);
            for (int i = 0; i <= 60; ++i)
            {
                const float t = (float) i / 60.0f;
                const float x = start - span * 1.6f * (1.0f - t);
                swell.lineTo (x, base - h * (0.2f + 0.7f * amount) * std::pow (t, 3.0f));
            }
            swell.lineTo (start, base); swell.closeSubPath();
            juce::ColourGradient grad (c.withAlpha (0.05f), start - span * 1.6f, 0, c.withAlpha (0.7f), start, 0, false);
            g.setGradientFill (grad); g.fillPath (swell);
        }
        phrase (p1a, p1b); phrase (p2a, p2b);
        drawLabel (g, utf8 ("La reverb crece al revés y desemboca en la frase"), top, col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
        drawLabel (g, utf8 ("Añade 1 s de latencia (FL la compensa): úsalo al mezclar, no al grabar"), bottom,
                   on ? accent : col::textDim, 11.0f, juce::Justification::centredLeft);
    }
    else
    {
        const int type = paramI (ParamID::throwType);
        const float amount = param (ParamID::throwAmount);
        phrase (area.getX() + w * 0.05f, p1b);
        // final de frase marcado
        g.setColour (c);
        g.drawVerticalLine ((int) p1b, area.getY() + 4, base);
        drawLabel (g, "fin de frase", { p1b - 40, area.getY(), 80, 14 }, c, 10.5f);
        if (type == 1 || type == 2)
        {
            juce::Path cloud;
            cloud.startNewSubPath (p1b + 10, base);
            for (int i = 0; i <= 60; ++i)
            {
                const float t = (float) i / 60.0f;
                cloud.lineTo (p1b + 10 + (area.getRight() - p1b - 10) * t, base - h * (0.25f + 0.6f * amount) * std::exp (-3.0f * t) * std::min (1.0f, t * 12.0f));
            }
            cloud.lineTo (area.getRight(), base); cloud.closeSubPath();
            g.setColour (c.withAlpha (0.35f)); g.fillPath (cloud);
        }
        if (type == 0 || type == 2)
        {
            float a = 0.85f;
            for (int k = 0; k < 6; ++k)
            {
                const float x = p1b + (area.getRight() - p1b) * (0.12f + 0.15f * (float) k);
                const float hh = h * (0.2f + 0.6f * amount) * a;
                g.setColour (c);
                g.fillRoundedRectangle (x - 4, base - hh, 8, hh, 3.0f);
                a *= 0.7f;
            }
        }
        // indicador en directo
        const bool phraseNow = proc.phraseActive.load();
        auto led = juce::Rectangle<float> (area.getRight() - 150, area.getY() + 2, 150, 18);
        g.setColour (phraseNow ? col::flavor : col::track);
        g.fillEllipse (led.getX(), led.getY() + 4, 10, 10);
        drawLabel (g, phraseNow ? utf8 ("Frase sonando") : utf8 ("Esperando frase"), led.withTrimmedLeft (16), col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
        if (flash > 0.0f)
        {
            g.setColour (accent.withAlpha (flash));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 10.0f, 3.0f);
            drawLabel (g, "THROW", { area.getRight() - 90, area.getY() + 24, 90, 20 }, accent.withAlpha (flash), 15.0f);
        }
        drawLabel (g, utf8 ("Al acabar cada frase, la última palabra se va al eco o a la reverb"), top, col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
        drawLabel (g, utf8 ("Usa el tiempo y las repeticiones del DELAY de SPACE"), bottom, col::textDim, 11.0f, juce::Justification::centredLeft);
    }
}

void TubeCurve::paint (juce::Graphics& g)
{
    drawFrame (g, col::pre);
    auto area = getLocalBounds().toFloat().reduced (12.0f);
    auto top = area.removeFromTop (18);
    const float tube = paramB (ParamID::preOn) ? param (ParamID::tube) : 0.0f;
    drawLabel (g, utf8 ("Tube: redondea la onda y añade calidez"), top, col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);

    // una onda de voz antes (gris) y después (naranja)
    juce::Path dry, wet;
    const float d = 1.0f + 2.5f * tube * 2.0f, bias = 0.18f;
    for (int i = 0; i <= 240; ++i)
    {
        const float t = (float) i / 240.0f;
        const float x = 0.9f * std::sin (juce::MathConstants<float>::twoPi * 2.0f * t) * (0.6f + 0.4f * std::sin (juce::MathConstants<float>::pi * t));
        const float w = (std::tanh (d * x + bias) - std::tanh (bias)) / std::tanh (d) ;
        const float y = x + tube * (w - x);
        const float px = area.getX() + area.getWidth() * t;
        if (i == 0) { dry.startNewSubPath (px, area.getCentreY() - x * area.getHeight() * 0.45f); wet.startNewSubPath (px, area.getCentreY() - y * area.getHeight() * 0.45f); }
        else        { dry.lineTo (px, area.getCentreY() - x * area.getHeight() * 0.45f);          wet.lineTo (px, area.getCentreY() - y * area.getHeight() * 0.45f); }
    }
    g.setColour (col::textDim.withAlpha (0.5f));
    g.strokePath (dry, juce::PathStrokeType (1.4f));
    g.setColour (col::pre);
    g.strokePath (wet, juce::PathStrokeType (2.4f));
}
}
