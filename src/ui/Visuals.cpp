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
    otherBuf.resize (fftSize);
    cbuf.resize (fftSize);
    preDb.assign (numBins, -120.0f);
    postDb.assign (numBins, -120.0f);
}

void SpectrumEq::computeSpectrum (AudioTap& tapA, AudioTap* tapB, std::vector<float>& smoothed)
{
    tapA.readLatest (fftBuf.data(), fftSize);
    if (tapB != nullptr)
    {
        tapB->readLatest (otherBuf.data(), fftSize);
        for (int i = 0; i < fftSize; ++i) fftBuf[(size_t) i] = 0.5f * (fftBuf[(size_t) i] + otherBuf[(size_t) i]);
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
    ensureCurve();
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

void SpectrumEq::ensureCurve()
{
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const int steps = std::max (1, (int) plot().getWidth());
    std::array<float, 14> key {};
    key[0] = param (ParamID::eqOn); key[1] = param (ParamID::hpf);
    for (int b = 0; b < 10; ++b) key[(size_t) b + 2] = param (ParamID::eq[b]);
    key[12] = (float) sr; key[13] = (float) steps;
    if (key == curveKey && (int) curveDb.size() == steps + 1) return;
    curveKey = key;

    using c33::FilterType; using c33::makeBiquad; namespace m = c33::map;
    std::array<c33::BiquadCoeffs, 12> cs {};
    int n = 0;
    if (paramB (ParamID::eqOn))
    {
        const int hpf = paramI (ParamID::hpf);
        if (hpf > 0)
        {
            cs[(size_t) n++] = makeBiquad (FilterType::HighPass, sr, m::hpfHz (hpf), 0.5412);
            cs[(size_t) n++] = makeBiquad (FilterType::HighPass, sr, m::hpfHz (hpf), 1.3066);
        }
        for (int b = 0; b < m::colorBands; ++b)
        {
            const float g = param (ParamID::eq[b]);
            if (std::fabs (g) > 0.01f) cs[(size_t) n++] = m::colorCoeffs (b, g, sr);
        }
    }
    curveDb.assign ((size_t) steps + 1, 0.0f);   // solo cuando cambia algo (no es hilo de audio)
    for (int i = 0; i <= steps; ++i)
    {
        const double hz = hzForX (plot().getX() + (float) i);
        float db = 0.0f;
        for (int k = 0; k < n; ++k) db += biquadMagDb (cs[(size_t) k], hz, sr);
        curveDb[(size_t) i] = db;
    }
}

void SpectrumEq::paint (juce::Graphics& g)
{
    drawFrame (g, col::eq);
    const auto p = plot();
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    ensureCurve();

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
            if (i == 0) { path.startNewSubPath (x, closed ? p.getBottom() : y); if (closed) path.lineTo (x, y); }
            else path.lineTo (x, y);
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
        const int steps = (int) curveDb.size() - 1;
        for (int i = 0; i <= steps; ++i)
        {
            const float x = p.getX() + (float) i;
            const float y = juce::jlimit (p.getY(), p.getBottom(), yForDb (curveDb[(size_t) i]));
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
        drawLabel (g, juce::String (juce::roundToInt (c.ratio)) + ":1", { sq.getRight() - 44, sq.getY() + 2, 42, 14 }, col::dyn, 11.0f, juce::Justification::centredRight);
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
    const float maxT = type == 3 ? 8.0f : 5.0f;

    auto xT = [&] (float t) { return area.getX() + area.getWidth() * t / maxT; };
    g.setColour (col::grid);
    for (int s = 1; s < (int) maxT; ++s) g.drawVerticalLine ((int) xT ((float) s), area.getY(), area.getBottom());
    g.setFont (font (10.0f));
    for (int s = 0; s <= (int) maxT; ++s)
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
        const bool barStart = b % 4 == 0;
        g.setColour (barStart ? col::edge.brighter (0.3f) : col::grid);
        g.drawVerticalLine ((int) xT (b * beat), area.getY(), area.getBottom());
        if (b == 8) break;
        // tiempos 1-2-3-4 de cada compás; el 1 resaltado
        drawLabel (g, juce::String (b % 4 + 1), { xT (b * beat) + 3, axis.getY(), 16, 14 }, barStart ? col::space : col::textDim, 10.5f, juce::Justification::centredLeft);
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
                   + juce::String (juce::roundToInt (bpm)) + " BPM  ·  2 compases", top, col::textDim.brighter (0.2f), 11.0f, juce::Justification::centredLeft);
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

void CleanMeters::update()
{
    auto follow = [] (float& v, float target) { v += (target - v) * 0.25f; };
    follow (lev, proc.meterLeveler.load());
    follow (room, proc.meterRoom.load());
    follow (harsh, proc.meterHarsh.load());
    repaint();
}

void CleanMeters::paint (juce::Graphics& g)
{
    drawFrame (g, col::pre);
    auto area = getLocalBounds().toFloat().reduced (16.0f, 12.0f);
    drawLabel (g, utf8 ("Lo que CLEAN está corrigiendo ahora mismo"), area.removeFromTop (20), col::textDim.brighter (0.2f), 11.5f, juce::Justification::centredLeft);
    area.removeFromTop (6);
    const float rowH = area.getHeight() / 3.0f;

    auto bar = [&] (const juce::String& name, const juce::String& hint, float value, float range, bool bipolar, juce::Colour c)
    {
        auto r = area.removeFromTop (rowH).reduced (0, 6);
        auto head = r.removeFromTop (18);
        drawLabel (g, name, head.removeFromLeft (head.getWidth() * 0.6f), col::text, 13.0f, juce::Justification::centredLeft);
        drawLabel (g, (value >= 0.05f && bipolar ? "+" : (bipolar ? "" : (value > 0.05f ? "-" : ""))) + juce::String (std::fabs (value) < 0.05f ? 0.0f : (bipolar ? value : value), 1) + " dB",
                   head, c, 13.0f, juce::Justification::centredRight);
        auto hintR = r.removeFromBottom (14);
        drawLabel (g, hint, hintR, col::textDim, 10.5f, juce::Justification::centredLeft);
        auto track = r.withSizeKeepingCentre (r.getWidth(), 12.0f);
        g.setColour (col::track); g.fillRoundedRectangle (track, 6.0f);
        if (bipolar)
        {
            const float mid = track.getCentreX();
            const float w = track.getWidth() * 0.5f * juce::jlimit (-1.0f, 1.0f, value / range);
            g.setColour (c); g.fillRoundedRectangle (w >= 0 ? juce::Rectangle<float> (mid, track.getY(), w, track.getHeight())
                                                            : juce::Rectangle<float> (mid + w, track.getY(), -w, track.getHeight()), 6.0f);
            g.setColour (col::textDim); g.fillRect (mid - 1.0f, track.getY() - 3, 2.0f, track.getHeight() + 6);
        }
        else
        {
            const float w = track.getWidth() * juce::jlimit (0.0f, 1.0f, value / range);
            g.setColour (c); g.fillRoundedRectangle (track.withWidth (w), 6.0f);
        }
    };
    bar ("Nivelador", utf8 ("Sube o baja tu voz hacia -18 dBFS antes de comprimir"), lev, 12.0f, true, col::pre);
    bar ("Sala", utf8 ("Quita el sonido a habitación (180-350 Hz) solo cuando sobra"), room, 12.0f, false, col::bandMud);
    bar ("Aspereza", utf8 ("Suaviza la dureza del micro (2,5-4,2 kHz) solo cuando aparece"), harsh, 12.0f, false, col::bandPres);
}

//==============================================================================
void DoublerVisual::update()
{
    const float v = paramB (ParamID::dblOn) ? juce::Decibels::gainToDecibels (proc.meterDoubler.load(), -60.0f) : -60.0f;
    level = v > level ? v : level - 1.5f;
    if (v >= hold) { hold = v; holdCounter = 40; }
    else if (--holdCounter <= 0) hold = std::max (-60.0f, hold - 0.8f);
    repaint();
}

void DoublerVisual::paint (juce::Graphics& g)
{
    drawFrame (g, col::doubler);
    const bool on = paramB (ParamID::dblOn);
    const auto ac = on ? col::doubler : col::textDim;
    auto area = getLocalBounds().toFloat().reduced (14.0f, 10.0f);

    // medidor vertical a la derecha
    auto meterCol = area.removeFromRight (44);
    area.removeFromRight (14);
    // sobres: izquierda = voces, derecha = formantes
    auto voices = area.removeFromLeft (area.getWidth() * 0.5f - 8.0f);
    area.removeFromLeft (16);
    auto env = area;

    const float detune = param (ParamID::dblDetune), mix = param (ParamID::dblMix), delayMs = param (ParamID::dblDelay);
    const float formant = param (ParamID::dblFormant);
    const int oct = paramI (ParamID::dblOctave);

    //---- voces
    {
        drawLabel (g, "Las voces", voices.removeFromTop (18), col::textDim.brighter (0.2f), 11.5f, juce::Justification::centredLeft);
        auto foot = voices.removeFromBottom (18);
        const float cx = voices.getCentreX(), colGap = voices.getWidth() * 0.31f;
        const float xs[3] = { cx - colGap, cx, cx + colGap };
        const float maxH = voices.getHeight() - 48.0f;
        const float base = voices.getBottom() - 4.0f;
        const juce::String octTxt = oct == 1 ? utf8 ("  ·  -1 oct") : (oct == 2 ? utf8 ("  ·  +1 oct") : juce::String());
        const juce::String dt = juce::String (detune, 1);

        g.setColour (col::grid);
        g.drawHorizontalLine ((int) base, voices.getX(), voices.getRight());
        for (int v = 0; v < 3; ++v)
        {
            const bool centre = v == 1;
            const float h = centre ? maxH : maxH * (0.22f + 0.78f * std::sqrt (mix));
            const float w = centre ? 34.0f : 28.0f;
            const auto c = centre ? col::text : ac;
            juce::Rectangle<float> bar (xs[v] - w * 0.5f, base - h, w, h);
            // ondas que salen de las voces laterales
            if (! centre)
                for (int k = 1; k <= 2; ++k)
                {
                    g.setColour (c.withAlpha (on ? 0.20f / (float) k : 0.06f));
                    g.drawRoundedRectangle (bar.expanded ((float) k * 7.0f, (float) k * 3.5f), 10.0f, 1.2f);
                }
            g.setColour (c.withAlpha (centre ? 0.9f : (on ? 0.75f : 0.3f)));
            g.fillRoundedRectangle (bar, 8.0f);

            const juce::String top = centre ? utf8 ("TU VOZ") : (v == 0 ? "+" + dt + " ct" : "-" + dt + " ct");
            drawLabel (g, top, { xs[v] - 60, bar.getY() - 40, 120, 20 }, centre ? col::text : ac, centre ? 13.0f : 17.0f);
            drawLabel (g, centre ? utf8 ("sin tocar") : (v == 0 ? utf8 ("izquierda") : utf8 ("derecha")) + octTxt,
                       { xs[v] - 80, bar.getY() - 21, 160, 16 }, col::textDim, 11.0f);
        }
        const juce::String late = utf8 ("L  ·  +") + juce::String (juce::roundToInt (delayMs)) + " ms";
        drawLabel (g, late, foot.removeFromLeft (voices.getWidth() / 3.0f), col::textDim, 11.0f);
        drawLabel (g, "C", foot.removeFromLeft (voices.getWidth() / 3.0f), col::textDim, 11.0f);
        drawLabel (g, utf8 ("R  ·  +") + juce::String (juce::roundToInt (delayMs)) + " ms", foot, col::textDim, 11.0f);
    }

    //---- envolvente de formantes
    {
        drawLabel (g, utf8 ("Formantes: antes y después"), env.removeFromTop (18), col::textDim.brighter (0.2f), 11.5f, juce::Justification::centredLeft);
        auto axis = env.removeFromBottom (16);
        const auto plotR = env.reduced (4.0f, 6.0f);
        auto xF = [&] (double hz) { return plotR.getX() + plotR.getWidth() * (float) (std::log (hz / 100.0) / std::log (80.0)); };
        auto envDb = [] (double hz, double ratio)
        {
            // tres formantes de una vocal "a" (Hz) con su anchura en octavas
            const double f[3] = { 650.0, 1250.0, 2700.0 }, a[3] = { 1.0, 0.8, 0.55 }, bw[3] = { 0.30, 0.32, 0.36 };
            double v = 0.0;
            for (int k = 0; k < 3; ++k)
            {
                const double d = std::log2 (hz / (f[k] * ratio)) / bw[k];
                v += a[k] * std::exp (-0.5 * d * d);
            }
            return v - 0.12 * std::log2 (hz / 300.0);   // caída suave hacia agudos
        };
        const double ratio = std::pow (2.0, (double) formant / 12.0);
        auto yOf = [&] (double v) { return plotR.getBottom() - plotR.getHeight() * (float) juce::jlimit (0.0, 1.0, 0.08 + 0.78 * v); };

        g.setColour (col::grid);
        for (double hz : { 200.0, 500.0, 1000.0, 2000.0, 5000.0 })
        {
            g.drawVerticalLine ((int) xF (hz), plotR.getY(), plotR.getBottom());
            drawLabel (g, hz >= 1000 ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz),
                       { xF (hz) - 20, axis.getY(), 40, 14 }, col::textDim, 10.0f);
        }
        juce::Path before, after;
        const int steps = 160;
        for (int i = 0; i <= steps; ++i)
        {
            const double hz = 100.0 * std::pow (80.0, (double) i / steps);
            const float x = xF (hz);
            if (i == 0) { before.startNewSubPath (x, yOf (envDb (hz, 1.0))); after.startNewSubPath (x, yOf (envDb (hz, ratio))); }
            else        { before.lineTo (x, yOf (envDb (hz, 1.0)));          after.lineTo (x, yOf (envDb (hz, ratio))); }
        }
        juce::Path fill (after);
        fill.lineTo (plotR.getRight(), plotR.getBottom()); fill.lineTo (plotR.getX(), plotR.getBottom()); fill.closeSubPath();
        g.setColour (ac.withAlpha (on ? 0.20f : 0.07f)); g.fillPath (fill);
        g.setColour (col::textDim.withAlpha (0.8f)); g.strokePath (before, juce::PathStrokeType (1.8f));
        g.setColour (ac); g.strokePath (after, juce::PathStrokeType (2.6f));

        const juce::String fTxt = (formant > 0.05f ? "+" : "") + juce::String (formant, 1) + " st";
        const juce::String what = formant < -0.05f ? utf8 ("voz más grande y grave") : (formant > 0.05f ? utf8 ("voz más fina") : utf8 ("sin cambio"));
        drawLabel (g, fTxt + "  ·  " + what, juce::Rectangle<float> (plotR.getRight() - 250, plotR.getY() - 2, 250, 16),
                   ac, 12.5f, juce::Justification::centredRight);
        // leyenda
        g.setColour (col::textDim.withAlpha (0.8f)); g.fillRoundedRectangle (plotR.getX() + 6, plotR.getY() + 5, 12, 4, 2.0f);
        drawLabel (g, "Antes", { plotR.getX() + 22, plotR.getY() - 2, 50, 16 }, col::textDim, 10.5f, juce::Justification::centredLeft);
        g.setColour (ac); g.fillRoundedRectangle (plotR.getX() + 76, plotR.getY() + 5, 12, 4, 2.0f);
        drawLabel (g, utf8 ("Después"), { plotR.getX() + 92, plotR.getY() - 2, 60, 16 }, ac, 10.5f, juce::Justification::centredLeft);
    }

    //---- medidor
    {
        drawLabel (g, "DOBLES", meterCol.removeFromTop (18), col::textDim, 10.5f);
        auto dbR = meterCol.removeFromBottom (18);
        drawLabel (g, on ? juce::String (juce::roundToInt (hold)) + " dB" : juce::String ("--"), dbR, col::text, 11.0f);
        auto bar = meterCol.withSizeKeepingCentre (18.0f, meterCol.getHeight());
        g.setColour (col::track); g.fillRoundedRectangle (bar, 5.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (level + 60.0f) / 60.0f);
        g.setColour (ac);
        g.fillRoundedRectangle (bar.withTop (bar.getBottom() - bar.getHeight() * frac), 5.0f);
        const float hy = bar.getBottom() - bar.getHeight() * juce::jlimit (0.0f, 1.0f, (hold + 60.0f) / 60.0f);
        g.setColour (col::text); g.fillRect (bar.getX() - 2, hy - 1, bar.getWidth() + 4, 2.0f);
    }

    if (! on)
    {
        const auto pill = getLocalBounds().toFloat().withSizeKeepingCentre (230, 30);
        g.setColour (col::bg.withAlpha (0.85f)); g.fillRoundedRectangle (pill, 15.0f);
        drawLabel (g, "DOBLADOR APAGADO", pill, col::textDim, 13.0f);
    }
}
}
