#include "VisualizerComponent.h"
#include "../Common/Localization.h"
#include <cmath>

namespace GuitarFixUI
{

VisualizerComponent::VisualizerComponent()
{
    waveBuffer.fill(0.0f);
    scGrHistory.fill(0.0f);
    compGrHistory.fill(0.0f);

    startTimerHz(30);
}

VisualizerComponent::~VisualizerComponent()
{
    stopTimer();
}

void VisualizerComponent::setMode(VisualizerMode newMode)
{
    mode = newMode;
    repaint();
}

void VisualizerComponent::timerCallback()
{
    animPhase += 0.08f;

    if (mode == VisualizerMode::Saturation)
    {
        // Waveform positive zero-crossing trigger for live saturation oscillation (from KickFixer Kick SAT)
        int trigIdx = 0;
        for (int i = 0; i < 60; ++i)
        {
            if (rawInWaveform[(size_t)i] <= 0.0f && rawInWaveform[(size_t)(i + 1)] > 0.0f)
            {
                trigIdx = i;
                break;
            }
        }

        const int usableWave = satWaveformSize - 60;
        for (int i = 0; i < usableWave; ++i)
        {
            float targetIn  = rawInWaveform[(size_t)(trigIdx + i)];
            float targetOut = rawOutWaveform[(size_t)(trigIdx + i)];
            displayInWaveform[(size_t)i]  = displayInWaveform[(size_t)i]  * 0.60f + targetIn  * 0.40f;
            displayOutWaveform[(size_t)i] = displayOutWaveform[(size_t)i] * 0.60f + targetOut * 0.40f;
        }
    }

    repaint();
}

void VisualizerComponent::pushSaturationSamples(const float* inSamples, const float* outSamples, int numSamples, float drive, float sub)
{
    tapeDrive = drive;
    subEnergy = sub;

    if (inSamples && numSamples > 0)
    {
        int count = std::min(numSamples, satWaveformSize);
        for (int i = 0; i < count; ++i)
        {
            rawInWaveform[(size_t)i] = inSamples[i];
            rawOutWaveform[(size_t)i] = outSamples ? outSamples[i] : inSamples[i];
        }
    }
}

void VisualizerComponent::pushSample(float sample)
{
    waveBuffer[waveWritePos] = sample;
    waveWritePos = (waveWritePos + 1) % waveSize;
}

void VisualizerComponent::updateSidechain(bool isKickLinked, float currentGrDb, float inWaveSample)
{
    kickLinked = isKickLinked;
    latestGrDb = currentGrDb;
    pushSample(inWaveSample);

    scGrHistory[scWritePos] = currentGrDb;
    scWritePos = (scWritePos + 1) % scHistorySize;
}

void VisualizerComponent::updateSaturation(float subRms, float clankRms, float gritRms, float peakL, float peakR)
{
    // Smooth decay
    const float decay = 0.88f;
    meterSubRms   = std::max(subRms,   meterSubRms   * decay);
    meterClankRms = std::max(clankRms, meterClankRms * decay);
    meterGritRms  = std::max(gritRms,  meterGritRms  * decay);
    meterPeakL    = std::max(peakL,    meterPeakL    * decay);
    meterPeakR    = std::max(peakR,    meterPeakR    * decay);
}

void VisualizerComponent::updateCompressor(float grDb, float inSample)
{
    compGR = grDb;
    pushSample(inSample);

    compGrHistory[compWritePos] = grDb;
    compWritePos = (compWritePos + 1) % compHistorySize;
}

void VisualizerComponent::setEQBands(const std::vector<EQBandNode>& bands)
{
    eqBands = bands;
    repaint();
}

void VisualizerComponent::updateEQBandGain(int bandIndex, float gainDb)
{
    if (bandIndex >= 0 && bandIndex < (int)eqBands.size())
    {
        eqBands[(size_t)bandIndex].gainDb = gainDb;
        repaint();
    }
}

void VisualizerComponent::updateEQBandFreq(int bandIndex, float freqHz)
{
    if (bandIndex >= 0 && bandIndex < (int)eqBands.size())
    {
        eqBands[(size_t)bandIndex].freqHz = freqHz;
        repaint();
    }
}

void VisualizerComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark Display Background
    juce::ColourGradient bgGrad(juce::Colour(0xff10151c), bounds.getCentreX(), bounds.getY(),
                                juce::Colour(0xff090d12), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bgGrad);
    g.fillRoundedRectangle(bounds, 8.0f);

    // Frame Border
    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, 1.0f);

    auto plotArea = bounds.reduced(10.0f, 8.0f);

    switch (mode)
    {
        case VisualizerMode::Sidechain:   drawSidechainView(g, plotArea); break;
        case VisualizerMode::Saturation:  drawSaturationView(g, plotArea); break;
        case VisualizerMode::Equalizer:   drawEqualizerView(g, bounds); break;
        case VisualizerMode::Compressor:  drawCompressorView(g, plotArea); break;
        case VisualizerMode::Waveform:
        default:                          drawWaveformView(g, plotArea); break;
    }
}

void VisualizerComponent::drawGrid(juce::Graphics& g, juce::Rectangle<float> plotArea)
{
    g.setColour(Colors::displayGrid);
    float midY = plotArea.getCentreY();
    g.drawHorizontalLine((int)std::round(midY), plotArea.getX(), plotArea.getRight());
    g.drawHorizontalLine((int)std::round(midY - plotArea.getHeight() * 0.28f), plotArea.getX(), plotArea.getRight());
    g.drawHorizontalLine((int)std::round(midY + plotArea.getHeight() * 0.28f), plotArea.getX(), plotArea.getRight());

    int numVLines = 8;
    for (int i = 1; i < numVLines; ++i)
    {
        float vx = plotArea.getX() + (float)i * (plotArea.getWidth() / (float)numVLines);
        g.drawVerticalLine((int)std::round(vx), plotArea.getY(), plotArea.getBottom());
    }
}

void VisualizerComponent::drawWaveformView(juce::Graphics& g, juce::Rectangle<float> plotArea)
{
    drawGrid(g, plotArea);

    juce::Path wavePath;
    bool first = true;
    float midY = plotArea.getCentreY();
    float ampH = plotArea.getHeight() * 0.42f;

    for (size_t i = 0; i < waveSize; ++i)
    {
        size_t idx = (waveWritePos + i) % waveSize;
        float x = plotArea.getX() + (float)i / (float)waveSize * plotArea.getWidth();
        float y = midY - waveBuffer[idx] * ampH;
        if (first) { wavePath.startNewSubPath(x, y); first = false; }
        else wavePath.lineTo(x, y);
    }

    g.setColour(Colors::neonCyan.withAlpha(0.85f));
    g.strokePath(wavePath, juce::PathStrokeType(1.6f));
}

void VisualizerComponent::drawSidechainView(juce::Graphics& g, juce::Rectangle<float> plotArea)
{
    drawGrid(g, plotArea);

    const float midY = plotArea.getCentreY();

    // 1. Subtle Bass Waveform in background
    juce::Path wavePath;
    bool first = true;
    for (size_t i = 0; i < waveSize; ++i)
    {
        size_t idx = (waveWritePos + i) % waveSize;
        float x = plotArea.getX() + (float)i / (float)waveSize * plotArea.getWidth();
        float y = midY - waveBuffer[idx] * (plotArea.getHeight() * 0.35f);
        if (first) { wavePath.startNewSubPath(x, y); first = false; }
        else wavePath.lineTo(x, y);
    }
    g.setColour(juce::Colour(0xff2d3b50).withAlpha(0.60f));
    g.strokePath(wavePath, juce::PathStrokeType(1.2f));

    // 2. Dynamic 65 Hz Ducking Gain Reduction Curve (0 to -5 dB)
    juce::Path grPath;
    first = true;
    float baselineY = plotArea.getY() + 30.0f;
    float maxH = plotArea.getHeight() - 44.0f;

    for (size_t i = 0; i < scHistorySize; ++i)
    {
        size_t idx = (scWritePos + i) % scHistorySize;
        float x = plotArea.getX() + (float)i / (float)scHistorySize * plotArea.getWidth();
        float grVal = std::clamp(std::abs(scGrHistory[idx]), 0.0f, 5.0f);
        float y = baselineY + (grVal / 5.0f) * maxH;
        if (first) { grPath.startNewSubPath(x, y); first = false; }
        else grPath.lineTo(x, y);
    }

    juce::Path fillPath = grPath;
    fillPath.lineTo(plotArea.getRight(), baselineY);
    fillPath.lineTo(plotArea.getX(), baselineY);
    fillPath.closeSubPath();

    juce::Colour traceCol = kickLinked ? Colors::neonCyan : juce::Colour(0xff556070);
    g.setColour(traceCol.withAlpha(0.20f));
    g.fillPath(fillPath);

    g.setColour(traceCol);
    g.strokePath(grPath, juce::PathStrokeType(2.0f));

    // 3. Status Badge Top-Right
    float badgeW = 150.0f;
    float badgeH = 26.0f;
    float badgeX = plotArea.getRight() - badgeW - 6.0f;
    float badgeY = plotArea.getY() + 6.0f;
    auto badgeRect = juce::Rectangle<float>(badgeX, badgeY, badgeW, badgeH);

    juce::Colour statusCol = kickLinked ? Colors::accentGreen : juce::Colour(0xff707a8a);
    g.setColour(juce::Colour(0xff0d131a));
    g.fillRoundedRectangle(badgeRect, 4.0f);
    g.setColour(statusCol.withAlpha(0.6f));
    g.drawRoundedRectangle(badgeRect, 4.0f, 1.0f);

    float dotSize = 7.0f;
    float dotX = badgeX + 10.0f;
    float dotY = badgeY + (badgeH - dotSize) * 0.5f;
    g.setColour(statusCol);
    g.fillEllipse(dotX, dotY, dotSize, dotSize);

    if (kickLinked)
    {
        float pulse = 0.7f + 0.3f * std::sin(animPhase * 3.5f);
        g.setColour(statusCol.withAlpha(0.4f * pulse));
        g.drawEllipse(dotX - 2.5f, dotY - 2.5f, dotSize + 5.0f, dotSize + 5.0f, 1.5f);
    }

    g.setFont(getUnifiedFont(11.5f, true));
    g.setColour(kickLinked ? juce::Colours::white : Colors::textMuted);

    juce::String badgeText;

    if (scSource == SidechainSource::Snare)
    {
        if (currentLanguage == 1) // ENG
        {
            badgeText = kickLinked ? "SNARE CONNECTED" : "SNARE STANDBY";
        }
        else // RUS
        {
            badgeText = kickLinked ? GUITARFIX_STR("СНЕЙР ПОДКЛЮЧЕН")
                                   : GUITARFIX_STR("СНЕЙР ОЖИДАНИЕ");
        }
    }
    else // Kick
    {
        if (currentLanguage == 1) // ENG
        {
            badgeText = kickLinked ? "KICK CONNECTED" : "KICK STANDBY";
        }
        else // RUS
        {
            badgeText = kickLinked ? GUITARFIX_STR("БОЧКА ПОДКЛЮЧЕНА")
                                   : GUITARFIX_STR("БОЧКА ОЖИДАНИЕ");
        }
    }

    g.drawText(badgeText,
               (int)(badgeX + 26.0f), (int)badgeY, (int)(badgeW - 30.0f), (int)badgeH, juce::Justification::centredLeft);
}

void VisualizerComponent::drawSaturationView(juce::Graphics& g, juce::Rectangle<float> plotArea)
{
    drawGrid(g, plotArea);

    float left = plotArea.getX();
    float right = plotArea.getRight();
    float top = plotArea.getY();
    float bottom = plotArea.getBottom();
    float height = plotArea.getHeight();
    float centreY = top + height * 0.5f;

    // Horizontal center zero line (from KickFixer Kick SAT)
    g.setColour(juce::Colour(0xff1a2130));
    g.drawHorizontalLine((int)centreY, left, right);

    // Dynamic Tape / Grit & Sub Heat Aura behind waveform (from KickFixer Kick SAT)
    if (tapeDrive > 0.02f || subEnergy > 0.02f)
    {
        if (tapeDrive > 0.02f)
        {
            float pulse = 0.8f + 0.2f * std::sin(animPhase * 5.0f);
            juce::ColourGradient tapeAura(juce::Colour(0xffff6600).withAlpha(0.25f * tapeDrive * pulse),
                                         plotArea.getCentreX(), centreY,
                                         juce::Colour(0x00000000), plotArea.getCentreX(), top, false);
            g.setGradientFill(tapeAura);
            g.fillRect(left, top, plotArea.getWidth(), centreY - top);
        }

        if (subEnergy > 0.02f)
        {
            float pulse = 0.8f + 0.2f * std::cos(animPhase * 4.5f);
            juce::ColourGradient subAura(juce::Colour(0xff00d4ff).withAlpha(0.25f * subEnergy * pulse),
                                        plotArea.getCentreX(), centreY,
                                        juce::Colour(0x00000000), plotArea.getCentreX(), bottom, false);
            g.setGradientFill(subAura);
            g.fillRect(left, centreY, plotArea.getWidth(), bottom - centreY);
        }
    }

    const int usableWave = satWaveformSize - 60;
    float maxAmpY = height * 0.44f;

    // Saturation amplitude expansion: visually gains prominent amplitude as Drive and Sub increase
    float satDriveNorm = std::clamp(tapeDrive, 0.0f, 1.0f);
    float satSubNorm   = std::clamp(subEnergy, 0.0f, 1.0f);
    float satAmpScale  = 1.0f + satDriveNorm * 0.85f + satSubNorm * 0.45f;

    juce::Path inPath;
    juce::Path outPath;

    for (int i = 0; i < usableWave; ++i)
    {
        float normX = (float)i / (float)(usableWave - 1);
        float px = left + normX * (right - left);
        float pyIn  = std::clamp(centreY - displayInWaveform[(size_t)i] * maxAmpY, top + 2.0f, bottom - 2.0f);
        float pyOut = std::clamp(centreY - (displayOutWaveform[(size_t)i] * satAmpScale) * maxAmpY, top + 2.0f, bottom - 2.0f);

        if (i == 0)
        {
            inPath.startNewSubPath(px, pyIn);
            outPath.startNewSubPath(px, pyOut);
        }
        else
        {
            inPath.lineTo(px, pyIn);
            outPath.lineTo(px, pyOut);
        }
    }

    // Difference shading between In and Out (Harmonics & Sub added)
    if (satDriveNorm > 0.02f || satSubNorm > 0.02f)
    {
        juce::Path diffPath(inPath);
        for (int i = usableWave - 1; i >= 0; --i)
        {
            float normX = (float)i / (float)(usableWave - 1);
            float px = left + normX * (right - left);
            float pyOut = std::clamp(centreY - (displayOutWaveform[(size_t)i] * satAmpScale) * maxAmpY, top + 2.0f, bottom - 2.0f);
            diffPath.lineTo(px, pyOut);
        }
        diffPath.closeSubPath();
        g.setColour(juce::Colour(0xffff9900).withAlpha(0.24f * (satDriveNorm + satSubNorm)));
        g.fillPath(diffPath);
    }

    // 1. Dry / Original Waveform (subtle ghost trace)
    g.setColour(juce::Colour(0x5588a0b8));
    g.strokePath(inPath, juce::PathStrokeType(1.2f));

    // 2. Saturated / Processed Waveform (glowing golden-amber neon, blooming with saturation)
    float glowThickness = 3.5f + satDriveNorm * 1.5f;
    g.setColour(juce::Colour(0x55ff8800).withAlpha(0.35f + satDriveNorm * 0.35f));
    g.strokePath(outPath, juce::PathStrokeType(glowThickness));

    float coreThickness = 1.8f + satDriveNorm * 0.6f;
    g.setColour(juce::Colour(0xffffb703));
    g.strokePath(outPath, juce::PathStrokeType(coreThickness));
}

static float freqToX(float freq, float width)
{
    float logMin = std::log10(20.0f);
    float logMax = std::log10(20000.0f);
    float norm = (std::log10(std::clamp(freq, 20.0f, 20000.0f)) - logMin) / (logMax - logMin);
    return norm * width;
}

static float gainToY(float gainDb, float height)
{
    float norm = (12.0f - std::clamp(gainDb, -12.0f, 12.0f)) / 24.0f;
    return norm * height;
}

static float yToGain(float y, float height)
{
    float norm = y / height;
    return 12.0f - norm * 24.0f;
}

void VisualizerComponent::drawEqualizerView(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const float padX = 36.0f;
    const float padY = 16.0f;
    auto plotArea = bounds.reduced(padX, padY);

    // EQ Frequency Grid (matching DrumFIX Kick EQ)
    const float freqs[] = { 25.0f, 60.0f, 250.0f, 800.0f, 3300.0f, 8000.0f, 11000.0f };
    const juce::String freqLabels[] = { "25", "60", "250", "800", "3.3k", "8k", "11k" };

    g.setFont(getUnifiedFont(11.0f, false));
    for (int i = 0; i < 7; ++i)
    {
        float fx = plotArea.getX() + freqToX(freqs[i], plotArea.getWidth());
        g.setColour(juce::Colour(0xff152531));
        g.drawLine(fx, plotArea.getY(), fx, plotArea.getBottom(), 1.0f);

        g.setColour(juce::Colour(0xff4a7280));
        g.drawText(freqLabels[i], (int)fx - 20, (int)plotArea.getBottom() + 2, 40, 12, juce::Justification::centred);
    }

    // Horizontal dB lines: +12, +6, 0, -6, -12
    const float dbLevels[] = { 12.0f, 6.0f, 0.0f, -6.0f, -12.0f };
    for (float db : dbLevels)
    {
        float ly = plotArea.getY() + gainToY(db, plotArea.getHeight());
        bool isZero = std::abs(db) < 0.01f;

        g.setColour(isZero ? juce::Colour(0xff223a4a) : juce::Colour(0xff152531));
        g.drawLine(plotArea.getX(), ly, plotArea.getRight(), ly, isZero ? 1.5f : 1.0f);

        g.setColour(juce::Colour(0xff4a7280));
        juce::String labelStr = (db > 0 ? "+" : "") + juce::String((int)db) + " dB";
        g.drawText(labelStr, 2, (int)ly - 6, (int)padX - 6, 12, juce::Justification::right);
    }

    // Draw Smooth EQ Composite Curve
    juce::Path curvePath;
    juce::Path fillPath;
    const int numSteps = 160;
    bool started = false;
    float bottomY = plotArea.getBottom();

    for (int i = 0; i <= numSteps; ++i)
    {
        float normX = (float)i / (float)numSteps;
        float px = plotArea.getX() + normX * plotArea.getWidth();

        float logMin = std::log10(20.0f);
        float logMax = std::log10(20000.0f);
        float f = std::pow(10.0f, logMin + normX * (logMax - logMin));

        float totalGain = 0.0f;

        // Hidden 20 Hz Sub HPF roll-off (18 dB/oct)
        if (f < 35.0f)
        {
            float octBelow = std::log2(35.0f / std::max(10.0f, f));
            totalGain -= octBelow * 18.0f;
        }

        // Sum Bass EQ bands
        for (const auto& band : eqBands)
        {
            if (band.freqHz <= 90.0f) // Body (80 Hz Low-Shelf)
            {
                if (f <= band.freqHz)
                    totalGain += band.gainDb;
                else
                {
                    float octDiff = std::log2(f / band.freqHz);
                    float weight = 1.0f / (1.0f + 2.0f * octDiff * octDiff);
                    totalGain += band.gainDb * weight;
                }
            }
            else // Peaking / Bell (De-box 500 Hz, Growl 1.3 kHz, Bite 2.5 kHz)
            {
                float octDiff = std::abs(std::log2(f / std::max(1.0f, band.freqHz)));
                float qFactor = (band.freqHz >= 1000.0f) ? 2.5f : 1.8f;
                float weight = 1.0f / (1.0f + qFactor * octDiff * octDiff);
                totalGain += band.gainDb * weight;
            }
        }

        // Variable High-Cut LPF (12.0 kHz down to 4.0 kHz)
        if (f > highCutFreqHz)
        {
            float octAbove = std::log2(f / highCutFreqHz);
            totalGain -= octAbove * 18.0f;
        }

        // Hardcoded or Variable Low-Cut HPF
        if (lowCutFreqHz > 10.0f && f < lowCutFreqHz)
        {
            float octBelow = std::log2(lowCutFreqHz / f);
            totalGain -= octBelow * 18.0f;
        }

        totalGain = juce::jlimit(-12.0f, 12.0f, totalGain);
        float py = plotArea.getY() + gainToY(totalGain, plotArea.getHeight());

        if (!started)
        {
            curvePath.startNewSubPath(px, py);
            fillPath.startNewSubPath(px, bottomY);
            fillPath.lineTo(px, py);
            started = true;
        }
        else
        {
            curvePath.lineTo(px, py);
            fillPath.lineTo(px, py);
        }
    }
    fillPath.lineTo(plotArea.getRight(), bottomY);
    fillPath.closeSubPath();

    // Shaded glowing area under curve
    juce::ColourGradient fillGrad(Colors::neonCyan.withAlpha(0.32f), plotArea.getCentreX(), plotArea.getY(),
                                 juce::Colour(0x0600a0b8), plotArea.getCentreX(), bottomY, false);
    g.setGradientFill(fillGrad);
    g.fillPath(fillPath);

    // Glowing EQ Stroke halo & core line
    g.setColour(Colors::neonCyan.withAlpha(0.35f));
    g.strokePath(curvePath, juce::PathStrokeType(6.0f));

    g.setColour(Colors::cyanBright);
    g.strokePath(curvePath, juce::PathStrokeType(3.0f));

    // Interactive Node Handles (matching DrumFIX Kick EQ)
    for (const auto& band : eqBands)
    {
        if (band.nodeColor.isTransparent())
            continue;

        float nx = plotArea.getX() + freqToX(band.freqHz, plotArea.getWidth());
        float ny = plotArea.getY() + gainToY(band.gainDb, plotArea.getHeight());

        // Outer glow ring
        g.setColour(band.nodeColor.withAlpha(band.isDragging ? 0.60f : 0.40f));
        float glowR = band.isDragging ? 12.0f : 9.0f;
        g.fillEllipse(nx - glowR, ny - glowR, glowR * 2.0f, glowR * 2.0f);

        // Inner core
        g.setColour(band.nodeColor);
        g.fillEllipse(nx - 5.0f, ny - 5.0f, 10.0f, 10.0f);

        // Center bright dot
        g.setColour(juce::Colours::white);
        g.fillEllipse(nx - 2.0f, ny - 2.0f, 4.0f, 4.0f);

        // Label above or below
        g.setFont(getUnifiedFont(11.0f, true));
        g.setColour(band.nodeColor);
        int textY = (band.gainDb >= 0.0f) ? (int)(ny - 20.0f) : (int)(ny + 8.0f);
        g.drawText(band.label, (int)nx - 25, textY, 50, 14, juce::Justification::centred);
    }
}

void VisualizerComponent::drawCompressorView(juce::Graphics& g, juce::Rectangle<float> plotArea)
{
    drawGrid(g, plotArea);

    float meterW = 32.0f;
    float traceW = plotArea.getWidth() - meterW - 16.0f;
    float traceX = plotArea.getX();
    float baselineY = plotArea.getY() + 30.0f;
    float maxH = plotArea.getHeight() - 44.0f;

    // Scrolling Gain Reduction trace (0 to -10 dB)
    juce::Path grPath;
    bool first = true;
    for (size_t i = 0; i < compHistorySize; ++i)
    {
        size_t idx = (compWritePos + i) % compHistorySize;
        float x = traceX + (float)i / (float)compHistorySize * traceW;
        float grVal = std::clamp(std::abs(compGrHistory[idx]), 0.0f, 10.0f);
        float y = baselineY + (grVal / 10.0f) * maxH;
        if (first) { grPath.startNewSubPath(x, y); first = false; }
        else grPath.lineTo(x, y);
    }

    juce::Path fillPath = grPath;
    fillPath.lineTo(traceX + traceW, baselineY);
    fillPath.lineTo(traceX, baselineY);
    fillPath.closeSubPath();

    g.setColour(Colors::accentRed.withAlpha(0.20f));
    g.fillPath(fillPath);
    g.setColour(Colors::accentRed);
    g.strokePath(grPath, juce::PathStrokeType(2.0f));

    // LED Bar Meter on right edge
    float meterX = plotArea.getRight() - meterW + 6.0f;
    float meterH = maxH;
    g.setColour(juce::Colour(0xff090c10));
    g.fillRoundedRectangle(meterX, baselineY, 14.0f, meterH, 2.0f);

    float normGR = std::clamp(std::abs(compGR) / 10.0f, 0.0f, 1.0f);
    if (normGR > 0.01f)
    {
        g.setColour(Colors::accentRed);
        g.fillRoundedRectangle(meterX, baselineY, 14.0f, normGR * meterH, 2.0f);
    }

    // Scale ticks
    g.setFont(getUnifiedFont(9.0f, false));
    g.setColour(Colors::textMuted);
    for (int db : { 0, -2, -4, -6, -8, -10 })
    {
        float ty = baselineY + (float)(-db) / 10.0f * meterH;
        g.drawText(juce::String(db), (int)meterX - 22, (int)ty - 5, 20, 10, juce::Justification::right);
    }
}

void VisualizerComponent::resized()
{
}

void VisualizerComponent::mouseDown(const juce::MouseEvent& e)
{
    if (mode != VisualizerMode::Equalizer) return;

    const float padX = 36.0f;
    const float padY = 16.0f;
    auto plotArea = getLocalBounds().toFloat().reduced(padX, padY);

    float mx = (float)e.x;
    float my = (float)e.y;

    draggedNodeIndex = -1;
    float bestDist = 20.0f;

    for (size_t i = 0; i < eqBands.size(); ++i)
    {
        float nx = plotArea.getX() + freqToX(eqBands[i].freqHz, plotArea.getWidth());
        float ny = plotArea.getY() + gainToY(eqBands[i].gainDb, plotArea.getHeight());
        float d = std::hypot(mx - nx, my - ny);
        if (d < bestDist)
        {
            bestDist = d;
            draggedNodeIndex = (int)i;
        }
    }

    if (draggedNodeIndex >= 0)
    {
        eqBands[(size_t)draggedNodeIndex].isDragging = true;
        repaint();
    }
}

void VisualizerComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (mode != VisualizerMode::Equalizer || draggedNodeIndex < 0 || draggedNodeIndex >= (int)eqBands.size())
        return;

    const float padX = 36.0f;
    const float padY = 16.0f;
    auto plotArea = getLocalBounds().toFloat().reduced(padX, padY);

    float newGainDb = yToGain((float)e.y - plotArea.getY(), plotArea.getHeight());
    newGainDb = juce::jlimit(-12.0f, 12.0f, newGainDb);

    // Constrain per band specs:
    // Band 0: Body (0 to +3 dB)
    // Band 1: De-box (0 to -3 dB)
    // Band 2: Growl (0 to +3 dB)
    // Band 3: Bite (0 to +3 dB)
    if (draggedNodeIndex == 0)      newGainDb = juce::jlimit(0.0f, 3.0f, newGainDb);
    else if (draggedNodeIndex == 1) newGainDb = juce::jlimit(-3.0f, 0.0f, newGainDb);
    else if (draggedNodeIndex == 2) newGainDb = juce::jlimit(0.0f, 3.0f, newGainDb);
    else if (draggedNodeIndex == 3) newGainDb = juce::jlimit(0.0f, 3.0f, newGainDb);

    eqBands[(size_t)draggedNodeIndex].gainDb = newGainDb;

    if (onEQNodeDragged)
        onEQNodeDragged(draggedNodeIndex, newGainDb);

    repaint();
}

void VisualizerComponent::mouseUp(const juce::MouseEvent&)
{
    if (draggedNodeIndex >= 0 && draggedNodeIndex < (int)eqBands.size())
    {
        eqBands[(size_t)draggedNodeIndex].isDragging = false;
        draggedNodeIndex = -1;
        repaint();
    }
}

} // namespace GuitarFixUI
