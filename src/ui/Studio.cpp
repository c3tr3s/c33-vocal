#include "Studio.h"

namespace c33ui
{
namespace
{
    const juce::Colour teal = col::studio;

    juce::File rendersFolder()
    {
        auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("C33 Vocal").getChildFile ("Renders");
        f.createDirectory();
        return f;
    }

    // WAV estéreo de 24 bits
    bool writeWav24 (const juce::File& file, const std::vector<float>& L, const std::vector<float>& R, double sr)
    {
        juce::FileOutputStream out (file);
        if (! out.openedOk()) return false;
        out.setPosition (0); out.truncate();
        const juce::uint32 frames = (juce::uint32) L.size(), dataBytes = frames * 6;
        out.write ("RIFF", 4); out.writeInt ((int) (36 + dataBytes)); out.write ("WAVE", 4);
        out.write ("fmt ", 4); out.writeInt (16); out.writeShort (1); out.writeShort (2);
        out.writeInt ((int) sr); out.writeInt ((int) sr * 6); out.writeShort (6); out.writeShort (24);
        out.write ("data", 4); out.writeInt ((int) dataBytes);
        for (juce::uint32 i = 0; i < frames; ++i)
            for (float v : { L[i], R[i] })
            {
                const int s = juce::jlimit (-8388608, 8388607, (int) std::lround (v * 8388607.0f));
                const char b[3] = { (char) (s & 0xff), (char) ((s >> 8) & 0xff), (char) ((s >> 16) & 0xff) };
                out.write (b, 3);
            }
        out.flush();
        return true;
    }
}

//==============================================================================
StudioPanel::StudioPanel (C33VocalProcessor& p) : proc (p)
{
    auto& s = proc.apvts;
    captureButton.setButtonText (utf8 ("● Capturar"));
    stopButton.setButtonText (utf8 ("■ Parar"));
    listenButton.setButtonText (utf8 ("▶ Escuchar"));
    folderButton.setButtonText (utf8 ("Abrir carpeta"));
    captureButton.setTooltip (utf8 ("Pulsa y dale al play en FL. Empieza un compás antes de la frase. Para al parar FL."));
    listenButton.setTooltip (utf8 ("Escucha la pre-reverb entrando en tu frase (con FL parado)."));
    folderButton.setTooltip (utf8 ("Abre la carpeta donde se guardan los WAV exportados."));
    captureButton.onClick = [this] { proc.armCapture(); repaint(); };
    stopButton.onClick = [this] { proc.stopCapture(); proc.stopPreview(); };
    listenButton.onClick = [this]
    {
        if (clip.empty() || ! proc.beginPreviewWrite()) return;
        // render + la voz original desde la entrada, para oír cómo desemboca
        const size_t n = std::min (proc.previewL.size(), clip.L.size() + (size_t) (selB - selA) + (size_t) sr);
        std::fill (proc.previewL.begin(), proc.previewL.begin() + (long) n, 0.0f);
        std::fill (proc.previewR.begin(), proc.previewR.begin() + (long) n, 0.0f);
        for (size_t i = 0; i < clip.L.size() && i < n; ++i) { proc.previewL[i] += 0.6f * clip.L[i]; proc.previewR[i] += 0.6f * clip.R[i]; }
        const long long voiceAt = selA - clip.startOffset;       // posición de la frase dentro del clip
        for (long long k = 0; selA + k < (long long) cap.size() && voiceAt + k < (long long) n; ++k)
            if (voiceAt + k >= 0) { proc.previewL[(size_t) (voiceAt + k)] += cap[(size_t) (selA + k)]; proc.previewR[(size_t) (voiceAt + k)] += cap[(size_t) (selA + k)]; }
        proc.endPreviewWrite ((int) n);
    };
    folderButton.onClick = [] { rendersFolder().revealToUser(); };
    for (auto* b : { &captureButton, &stopButton, &listenButton, &folderButton }) addAndMakeVisible (*b);

    space = std::make_unique<Segmented> (s, ParamID::stSpace, "Tipo de reverb para la pre-reverb.", teal);
    rise = std::make_unique<Knob> (s, ParamID::stRise, "Subida", "Cuánto antes de la frase empieza a crecer.", teal);
    tone = std::make_unique<Knob> (s, ParamID::stTone, "Tono", "Oscura o brillante.", teal);
    lowCut = std::make_unique<Knob> (s, ParamID::stLowCut, "Low cut", "Quita graves de la pre-reverb para que no embarre.", teal);
    highCut = std::make_unique<Knob> (s, ParamID::stHighCut, "High cut", "Quita agudos: más oscura y lejana.", teal);
    cut = std::make_unique<Toggle> (s, ParamID::stCut, "Cortar al entrar la voz", "Encendido: el clip acaba justo cuando empiezas a cantar.", teal);
    for (juce::Component* c : { (juce::Component*) space.get(), (juce::Component*) rise.get(), (juce::Component*) tone.get(),
                                (juce::Component*) lowCut.get(), (juce::Component*) highCut.get(), (juce::Component*) cut.get() })
        addAndMakeVisible (*c);
    addAndMakeVisible (wave);
    handle.setTooltip (utf8 ("Arrastra desde aquí a la playlist de FL. Suéltalo en el compás que indica."));
    addAndMakeVisible (handle);
    startTimerHz (20);
}

StudioPanel::~StudioPanel() { stopTimer(); }

float StudioPanel::settingsHash() const
{
    auto f = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    return f (ParamID::stSpace) * 1.0f + f (ParamID::stRise) * 3.1f + f (ParamID::stTone) * 7.3f
         + f (ParamID::stLowCut) * 0.011f + f (ParamID::stHighCut) * 0.00013f + f (ParamID::stCut) * 17.0f
         + (float) selA * 1.0e-5f + (float) selB * 3.0e-6f;
}

void StudioPanel::timerCallback()
{
    const int st = proc.captureState.load();
    if (st != lastState)
    {
        if (st == C33VocalProcessor::capDone) loadCapture();
        lastState = st;
        repaint();
    }
    if (st == C33VocalProcessor::capRecording) repaint();

    const float h = settingsHash();
    if (std::fabs (h - lastHash) > 1.0e-6f) { lastHash = h; renderCountdown = 3; }
    if (renderCountdown > 0 && --renderCountdown == 0) render();
}

void StudioPanel::loadCapture()
{
    const int len = proc.captureLength.load();
    cap.assign (proc.captureBuffer.begin(), proc.captureBuffer.begin() + len);
    sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    startPpq = proc.captureStartPpq; bpm = proc.captureBpm; beatsPerBar = proc.captureBeatsPerBar; hasPpq = proc.captureHasPpq;
    // selección inicial: la primera frase
    const long long on = c33::findOnset (cap, sr);
    if (on >= 0) { selA = on; selB = c33::findPhraseEnd (cap, sr, on); }
    else { selA = 0; selB = (long long) cap.size(); }
    lastHash = -1.0f;
    ++dataVersion;
}

void StudioPanel::render()
{
    ++dataVersion;
    if (cap.empty()) { clip = {}; repaint(); return; }
    auto f = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    c33::PreReverbSettings s;
    s.space = juce::roundToInt (f (ParamID::stSpace));
    s.riseSeconds = f (ParamID::stRise);
    s.tone = f (ParamID::stTone);
    s.lowCut = f (ParamID::stLowCut);
    s.highCut = f (ParamID::stHighCut);
    s.cutAtOnset = f (ParamID::stCut) > 0.5f;
    clip = c33::renderPreReverb (cap, sr, selA, selB, s);

    // alinea el inicio del clip a un tiempo exacto del compás para colocarlo con el imán de FL
    padSamples = 0;
    if (hasPpq && ! clip.empty())
    {
        const double beatsPerSample = bpm / 60.0 / sr;
        const double clipPpq = startPpq + (double) clip.startOffset * beatsPerSample;
        const double pad = clipPpq - std::floor (clipPpq + 1.0e-9);
        padSamples = (long long) std::llround (pad / beatsPerSample);
        if (padSamples > 0)
        {
            clip.L.insert (clip.L.begin(), (size_t) padSamples, 0.0f);
            clip.R.insert (clip.R.begin(), (size_t) padSamples, 0.0f);
            clip.startOffset -= padSamples;
        }
    }
    repaint();
}

juce::String StudioPanel::placementText() const
{
    if (clip.empty()) return {};
    if (! hasPpq) return utf8 ("Colócalo para que acabe justo donde empieza la frase.");
    const double ppq = startPpq + (double) clip.startOffset * bpm / 60.0 / sr;
    const int beat = (int) std::llround (ppq);
    const int bar = beat / beatsPerBar + 1, inBar = beat % beatsPerBar + 1;
    return utf8 ("Suéltalo en el compás ") + juce::String (bar) + ", tiempo " + juce::String (inBar);
}

juce::String StudioPanel::statusText() const
{
    switch (proc.captureState.load())
    {
        case C33VocalProcessor::capArmed:     return utf8 ("Preparado: dale al play en FL");
        case C33VocalProcessor::capRecording: return utf8 ("Capturando ") + juce::String (proc.captureLength.load() / std::max (1.0, proc.getSampleRate()), 1) + " s";
        case C33VocalProcessor::capDone:      return cap.empty() ? utf8 ("Captura vacía") : utf8 ("Captura de ") + juce::String ((double) cap.size() / sr, 1) + " s";
        default:                              return utf8 ("Sin captura");
    }
}

juce::File StudioPanel::writeWav()
{
    if (clip.empty()) return {};
    juce::String where = "sin-posicion";
    if (hasPpq)
    {
        const double ppq = startPpq + (double) clip.startOffset * bpm / 60.0 / sr;
        const int beat = (int) std::llround (ppq);
        where = "compas " + juce::String (beat / beatsPerBar + 1) + "-" + juce::String (beat % beatsPerBar + 1);
    }
    auto file = rendersFolder().getChildFile ("C33 PreReverb " + where + " " + juce::Time::getCurrentTime().formatted ("%H%M%S") + ".wav");
    return writeWav24 (file, clip.L, clip.R, sr) ? file : juce::File();
}

void StudioPanel::paint (juce::Graphics& g)
{
    auto r = infoArea;
    g.setColour (col::text);
    g.setFont (font (14.0f, true));
    g.drawText (statusText(), r.removeFromTop (22), juce::Justification::centredLeft);
    g.setColour (teal);
    g.setFont (font (13.0f, true));
    g.drawText (placementText(), r.removeFromTop (20), juce::Justification::centredLeft);
}

void StudioPanel::resized()
{
    auto b = getLocalBounds();
    auto top = b.removeFromTop (40);
    captureButton.setBounds (top.removeFromLeft (140).reduced (0, 2));
    top.removeFromLeft (8);
    stopButton.setBounds (top.removeFromLeft (110).reduced (0, 2));
    top.removeFromLeft (16);
    infoArea = top;
    b.removeFromTop (8);

    auto bottom = b.removeFromBottom (130);
    wave.setBounds (b);

    bottom.removeFromTop (8);
    auto right = bottom.removeFromRight (250);
    handle.setBounds (right.removeFromTop (64));
    right.removeFromTop (8);
    listenButton.setBounds (right.removeFromLeft (120).removeFromTop (34));
    right.removeFromLeft (10);
    folderButton.setBounds (right.removeFromTop (34));

    bottom.removeFromRight (20);
    auto left = bottom.removeFromLeft (230);
    space->setBounds (left.removeFromTop (36));
    left.removeFromTop (12);
    cut->setBounds (left.removeFromTop (32));
    const int kw = std::min (108, bottom.getWidth() / 4);
    for (auto* k : { rise.get(), tone.get(), lowCut.get(), highCut.get() })
        k->setBounds (bottom.removeFromLeft (kw).withSizeKeepingCentre (kw, std::min (122, bottom.getHeight())));
}

//==============================================================================
double StudioPanel::Wave::sampleAtX (float x) const
{
    const long long from = std::min (0LL, owner.clip.empty() ? 0LL : owner.clip.startOffset);
    const long long to = std::max<long long> ((long long) owner.cap.size(), 1);
    return (double) from + (double) (to - from) * juce::jlimit (0.0, 1.0, (double) (x / (float) getWidth()));
}

float StudioPanel::Wave::xAtSample (double s) const
{
    const long long from = std::min (0LL, owner.clip.empty() ? 0LL : owner.clip.startOffset);
    const long long to = std::max<long long> ((long long) owner.cap.size(), 1);
    return (float) ((s - (double) from) / (double) (to - from)) * (float) getWidth();
}

void StudioPanel::Wave::rebuildPeaks()
{
    const int w = std::max (1, getWidth());
    peaksWidth = w; peaksVersion = owner.dataVersion;
    capPeaks.assign ((size_t) w, -1.0f);
    clipPeaks.assign ((size_t) w, -1.0f);
    capMax = 1.0e-6f;
    for (float v : owner.cap) capMax = std::max (capMax, std::fabs (v));
    const long long nCap = (long long) owner.cap.size(), nClip = (long long) owner.clip.L.size();
    for (int x = 0; x < w; ++x)
    {
        const double s0 = sampleAtX ((float) x), s1 = sampleAtX ((float) x + 1);
        if (s1 >= 0 && s0 < (double) nCap)
        {
            float m = 0.0f;
            for (long long i = std::max (0LL, (long long) s0); i < std::min (nCap, (long long) s1 + 1); ++i)
                m = std::max (m, std::fabs (owner.cap[(size_t) i]));
            capPeaks[(size_t) x] = m;
        }
        const double c0 = s0 - (double) owner.clip.startOffset, c1 = s1 - (double) owner.clip.startOffset;
        if (nClip > 0 && c1 >= 0 && c0 < (double) nClip)
        {
            float m = 0.0f;
            for (long long i = std::max (0LL, (long long) c0); i < std::min (nClip, (long long) c1 + 1); ++i)
                m = std::max (m, std::fabs (owner.clip.L[(size_t) i]));
            clipPeaks[(size_t) x] = m;
        }
    }
}

void StudioPanel::Wave::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (col::panel2);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (teal.withAlpha (0.3f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    if (owner.cap.empty())
    {
        g.setColour (col::textDim);
        g.setFont (font (14.0f, true));
        g.drawFittedText (utf8 ("1. Pulsa ● Capturar\n2. Dale al play en FL un compás antes de la frase\n3. Para FL cuando acabe la frase"),
                          getLocalBounds().reduced (20), juce::Justification::centred, 3);
        return;
    }
    const float mid = r.getCentreY(), h = r.getHeight() * 0.42f;
    if (peaksWidth != getWidth() || peaksVersion != owner.dataVersion) rebuildPeaks();

    // rejilla de compases
    if (owner.hasPpq)
    {
        const double samplesPerBeat = owner.sr * 60.0 / owner.bpm;
        const double firstBeat = std::ceil (owner.startPpq + sampleAtX (0) / samplesPerBeat);
        for (double beat = firstBeat;; beat += 1.0)
        {
            const double s = (beat - owner.startPpq) * samplesPerBeat;
            const float x = xAtSample (s);
            if (x > r.getRight()) break;
            const bool barLine = std::fmod (beat, (double) owner.beatsPerBar) < 0.5;
            g.setColour (barLine ? col::edge.brighter (0.4f) : col::grid);
            g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
            if (barLine)
            {
                g.setColour (col::textDim);
                g.setFont (font (10.5f, true));
                g.drawText (juce::String ((int) (beat / owner.beatsPerBar) + 1), juce::Rectangle<float> (x + 3, r.getY() + 2, 30, 12), juce::Justification::left);
            }
        }
    }

    // selección
    const float xa = xAtSample ((double) owner.selA), xb = xAtSample ((double) owner.selB);
    g.setColour (teal.withAlpha (0.12f));
    g.fillRect (xa, r.getY(), xb - xa, r.getHeight());
    g.setColour (teal);
    g.fillRect (xa - 1.0f, r.getY(), 2.0f, r.getHeight());
    g.fillRect (xb - 1.0f, r.getY(), 2.0f, r.getHeight());

    // pre-reverb renderizada
    if (! owner.clip.empty())
    {
        juce::Path p;
        const int w = (int) clipPeaks.size();
        const size_t n = owner.clip.L.size();
        bool started = false;
        for (int x = 0; x < w; ++x)
        {
            const float m = clipPeaks[(size_t) x];
            if (m < 0.0f) continue;
            if (! started) { p.startNewSubPath ((float) x, mid); started = true; }
            p.lineTo ((float) x, mid - m * h);
        }
        if (started)
        {
            p.lineTo (xAtSample ((double) owner.clip.startOffset + (double) n), mid);
            p.closeSubPath();
            juce::Path mirrored (p);
            mirrored.applyTransform (juce::AffineTransform::verticalFlip (2.0f * mid));
            g.setColour (teal.withAlpha (0.55f));
            g.fillPath (p); g.fillPath (mirrored);
        }
    }

    // la voz capturada
    g.setColour (col::text.withAlpha (0.85f));
    for (int x = 0; x < (int) capPeaks.size(); ++x)
    {
        const float m = capPeaks[(size_t) x];
        if (m < 0.0f) continue;
        const float hh = m / capMax * h;
        g.drawVerticalLine (x, mid - hh, mid + hh);
    }

    g.setColour (col::textDim);
    g.setFont (font (11.0f, true));
    g.drawText (utf8 ("Blanco: tu voz · Turquesa: pre-reverb · Arrastra para elegir la frase"), r.reduced (10, 6), juce::Justification::bottomLeft);
}

void StudioPanel::Wave::mouseMove (const juce::MouseEvent& e)
{
    const float xa = xAtSample ((double) owner.selA), xb = xAtSample ((double) owner.selB);
    const bool edge = std::fabs (e.position.x - xa) < 6 || std::fabs (e.position.x - xb) < 6;
    setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::IBeamCursor);
}

void StudioPanel::Wave::mouseDown (const juce::MouseEvent& e)
{
    if (owner.cap.empty()) return;
    const float xa = xAtSample ((double) owner.selA), xb = xAtSample ((double) owner.selB);
    if (std::fabs (e.position.x - xa) < 6) dragMode = 1;
    else if (std::fabs (e.position.x - xb) < 6) dragMode = 2;
    else { dragMode = 3; anchor = (long long) sampleAtX (e.position.x); }
}

void StudioPanel::Wave::mouseDrag (const juce::MouseEvent& e)
{
    if (owner.cap.empty()) return;
    const long long s = juce::jlimit (0LL, (long long) owner.cap.size(), (long long) sampleAtX (e.position.x));
    if (dragMode == 1) owner.selA = std::min (s, owner.selB - 1);
    else if (dragMode == 2) owner.selB = std::max (s, owner.selA + 1);
    else if (dragMode == 3) { owner.selA = std::min (anchor, s); owner.selB = std::max (anchor, s); }
    repaint();
}

void StudioPanel::Wave::mouseUp (const juce::MouseEvent&) { dragMode = 0; }

void StudioPanel::DragHandle::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool ready = ! owner.clip.empty();
    g.setColour (ready ? teal.withAlpha (0.2f) : col::track);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (ready ? teal : col::edge);
    g.drawRoundedRectangle (r, 12.0f, 1.6f);
    g.setColour (ready ? col::text : col::textDim);
    g.setFont (font (15.0f, true));
    g.drawText (utf8 ("⇢  Arrastra a FL"), r.withTrimmedBottom (r.getHeight() * 0.4f), juce::Justification::centredBottom);
    g.setFont (font (11.0f, true));
    g.setColour (ready ? teal : col::textDim);
    g.drawText (ready ? utf8 ("WAV de la pre-reverb") : utf8 ("primero captura una frase"), r.withTrimmedTop (r.getHeight() * 0.6f),
                juce::Justification::centredTop);
}

void StudioPanel::DragHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || owner.clip.empty() || e.getDistanceFromDragStart() < 6) return;
    const auto file = owner.writeWav();
    if (! file.existsAsFile()) return;
    dragging = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; });
}
}
