#include "VisualizerComponent.h"
#include "TomImageData.h"
#include <cmath>

namespace DrumFixUI
{

VisualizerComponent::VisualizerComponent()
    : waveBuffer(bufferSize, 0.0f)
{
    compGrHistory.fill(0.0f);
    compInPeakHistory.fill(-60.0f);
    compOutPeakHistory.fill(-60.0f);
    compRawInWaveform.fill(0.0f);
    compRawOutWaveform.fill(0.0f);
    compDisplayInWaveform.fill(0.0f);
    compDisplayOutWaveform.fill(0.0f);

    limitGrHistory.fill(0.0f);
    limitDeltaHistory.fill(0.0f);
    limitInPeakHistory.fill(-60.0f);
    limitOutPeakHistory.fill(-60.0f);
    limitRawInWaveform.fill(0.0f);
    limitRawOutWaveform.fill(0.0f);
    limitDisplayInWaveform.fill(0.0f);
    limitDisplayOutWaveform.fill(0.0f);

    gateEnvHistory.fill(0.001f);
    gateRawWaveform.fill(0.0f);
    gateDisplayWaveform.fill(0.0f);

    tomsRawWaveform.fill(0.0f);
    tomsDisplayWaveform.fill(0.0f);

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
        // Waveform positive zero-crossing trigger for stable display (from KickFixer Kick SAT)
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
    else if (mode == VisualizerMode::Compressor)
    {
        // Waveform positive zero-crossing trigger for live AC drum punch oscillation (from KickFixer Kick COMP)
        int trigIdx = 0;
        for (int i = 0; i < 60; ++i)
        {
            if (compRawInWaveform[(size_t)i] <= 0.0f && compRawInWaveform[(size_t)(i + 1)] > 0.0f)
            {
                trigIdx = i;
                break;
            }
        }

        const int usableWave = compWaveformSize - 60;
        for (int i = 0; i < usableWave; ++i)
        {
            float targetIn  = compRawInWaveform[(size_t)(trigIdx + i)];
            float targetOut = compRawOutWaveform[(size_t)(trigIdx + i)];
            compDisplayInWaveform[(size_t)i]  = compDisplayInWaveform[(size_t)i]  * 0.60f + targetIn  * 0.40f;
            compDisplayOutWaveform[(size_t)i] = compDisplayOutWaveform[(size_t)i] * 0.60f + targetOut * 0.40f;
        }
    }
    else if (mode == VisualizerMode::Limiter)
    {
        // Waveform positive zero-crossing trigger for live drum oscillation (from SnareFix Snare LIMIT)
        int trigIdx = 0;
        for (int i = 0; i < 60; ++i)
        {
            if (limitRawInWaveform[(size_t)i] <= 0.0f && limitRawInWaveform[(size_t)(i + 1)] > 0.0f)
            {
                trigIdx = i;
                break;
            }
        }

        const int usableWave = limitWaveformSize - 60;
        for (int i = 0; i < usableWave; ++i)
        {
            float targetIn  = limitRawInWaveform[(size_t)(trigIdx + i)];
            float targetOut = limitRawOutWaveform[(size_t)(trigIdx + i)];
            limitDisplayInWaveform[(size_t)i]  = limitDisplayInWaveform[(size_t)i]  * 0.60f + targetIn  * 0.40f;
            limitDisplayOutWaveform[(size_t)i] = limitDisplayOutWaveform[(size_t)i] * 0.60f + targetOut * 0.40f;
        }
    }
    else if (mode == VisualizerMode::Gate)
    {
        // Waveform positive zero-crossing trigger for live gated drum waveform (from SnareFix Snare GATE)
        int trigIdx = 0;
        for (int i = 0; i < 60; ++i)
        {
            if (gateRawWaveform[(size_t)i] <= 0.0f && gateRawWaveform[(size_t)(i + 1)] > 0.0f)
            {
                trigIdx = i;
                break;
            }
        }

        const int usableWave = gateWaveformSize - 60;
        for (int i = 0; i < usableWave; ++i)
        {
            float target = gateRawWaveform[(size_t)(trigIdx + i)];
            gateDisplayWaveform[(size_t)i] = gateDisplayWaveform[(size_t)i] * 0.60f + target * 0.40f;
        }
    }
    else if (mode == VisualizerMode::TomsStart || mode == VisualizerMode::OverheadsStart)
    {
        // Waveform positive zero-crossing trigger for live toms start audio wave (from TomFIX toms start RACK TOM)
        int trigIdx = 0;
        for (int i = 0; i < 60; ++i)
        {
            if (tomsRawWaveform[(size_t)i] <= 0.0f && tomsRawWaveform[(size_t)(i + 1)] > 0.0f)
            {
                trigIdx = i;
                break;
            }
        }

        const int usableWave = tomsWaveformSize - 60;
        for (int i = 0; i < usableWave; ++i)
        {
            float target = tomsRawWaveform[(size_t)(trigIdx + i)];
            tomsDisplayWaveform[(size_t)i] = tomsDisplayWaveform[(size_t)i] * 0.60f + target * 0.40f;
        }
    }

    repaint();
}

void VisualizerComponent::pushSample(float sample)
{
    if (waveBuffer.empty()) return;
    waveBuffer[(size_t)writeIndex] = sample;
    writeIndex = (writeIndex + 1) % bufferSize;
}

void VisualizerComponent::pushGateSamples(const float* inSamples, int numSamples, float gateEnvelope, float /*grDb*/)
{
    if (inSamples && numSamples > 0)
    {
        int count = std::min(numSamples, gateWaveformSize);
        for (int i = 0; i < count; ++i)
            gateRawWaveform[(size_t)i] = inSamples[i];
    }

    // Record gate envelope for rolling curve
    gateEnvHistory[(size_t)gateHistoryWritePos] = std::clamp(gateEnvelope, 0.0001f, 1.0f);
    gateHistoryWritePos = (gateHistoryWritePos + 1) % gateHistorySize;
}

void VisualizerComponent::pushTomsSamples(const float* outSamples, int numSamples)
{
    if (outSamples && numSamples > 0)
    {
        int count = std::min(numSamples, tomsWaveformSize);
        for (int i = 0; i < count; ++i)
            tomsRawWaveform[(size_t)i] = outSamples[i];
    }
}

void VisualizerComponent::pushOverheadsSamples(const float* outSamples, int numSamples)
{
    pushTomsSamples(outSamples, numSamples);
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

void VisualizerComponent::pushCompressorSamples(const float* inSamples, const float* outSamples, int numSamples, float grDb)
{
    // Compute instantaneous frame peak for scrolling waveform envelope
    float inMax = 0.0001f;
    float outMax = 0.0001f;

    if (inSamples && numSamples > 0)
    {
        int count = std::min(numSamples, compWaveformSize);
        for (int i = 0; i < count; ++i)
        {
            compRawInWaveform[(size_t)i] = inSamples[i];
            compRawOutWaveform[(size_t)i] = outSamples ? outSamples[i] : inSamples[i];
            inMax = std::max(inMax, std::abs(compRawInWaveform[(size_t)i]));
            outMax = std::max(outMax, std::abs(compRawOutWaveform[(size_t)i]));
        }
    }

    // Smooth envelope with musical peak decay (from KickFixer Kick COMP)
    compPeakHoldIn = std::max(inMax, compPeakHoldIn * 0.88f);
    compPeakHoldOut = std::max(outMax, compPeakHoldOut * 0.88f);

    float inDb = juce::Decibels::gainToDecibels(compPeakHoldIn, -60.0f);
    float outDb = juce::Decibels::gainToDecibels(compPeakHoldOut, -60.0f);

    compInPeakHistory[(size_t)compHistoryWritePos] = inDb;
    compOutPeakHistory[(size_t)compHistoryWritePos] = outDb;
    compGrHistory[(size_t)compHistoryWritePos] = grDb;
    compHistoryWritePos = (compHistoryWritePos + 1) % compHistorySize;
}

void VisualizerComponent::pushLimiterSamples(const float* inSamples, const float* outSamples, int numSamples, float grDb, float deltaDb)
{
    float inMax = 0.0001f;
    float outMax = 0.0001f;

    if (inSamples && numSamples > 0)
    {
        int count = std::min(numSamples, limitWaveformSize);
        for (int i = 0; i < count; ++i)
        {
            limitRawInWaveform[(size_t)i] = inSamples[i];
            limitRawOutWaveform[(size_t)i] = outSamples ? outSamples[i] : inSamples[i];
            inMax = std::max(inMax, std::abs(limitRawInWaveform[(size_t)i]));
            outMax = std::max(outMax, std::abs(limitRawOutWaveform[(size_t)i]));
        }
    }

    // Smooth envelope with musical peak decay (from SnareFix Snare LIMIT)
    limitPeakHoldIn = std::max(inMax, limitPeakHoldIn * 0.88f);
    limitPeakHoldOut = std::max(outMax, limitPeakHoldOut * 0.88f);

    float inDb = juce::Decibels::gainToDecibels(limitPeakHoldIn, -60.0f);
    float outDb = juce::Decibels::gainToDecibels(limitPeakHoldOut, -60.0f);

    limitInPeakHistory[(size_t)limitHistoryWritePos] = inDb;
    limitOutPeakHistory[(size_t)limitHistoryWritePos] = outDb;
    limitGrHistory[(size_t)limitHistoryWritePos] = grDb;
    limitDeltaHistory[(size_t)limitHistoryWritePos] = deltaDb;
    limitHistoryWritePos = (limitHistoryWritePos + 1) % limitHistorySize;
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
        if (std::abs(eqBands[(size_t)bandIndex].gainDb - gainDb) > 0.05f)
        {
            eqBands[(size_t)bandIndex].gainDb = gainDb;
            repaint();
        }
    }
}

void VisualizerComponent::updateEQBandFreq(int bandIndex, float freqHz)
{
    if (bandIndex >= 0 && bandIndex < (int)eqBands.size())
    {
        if (std::abs(eqBands[(size_t)bandIndex].freqHz - freqHz) > 0.5f)
        {
            eqBands[(size_t)bandIndex].freqHz = freqHz;
            repaint();
        }
    }
}

float VisualizerComponent::freqToX(float freqHz, float width) const
{
    const float minF = 20.0f;
    const float maxF = 20000.0f;
    float norm = (std::log10(std::max(minF, std::min(maxF, freqHz))) - std::log10(minF))
                 / (std::log10(maxF) - std::log10(minF));
    return norm * width;
}

float VisualizerComponent::gainToY(float gainDb, float height) const
{
    // Range from -12dB (bottom) to +12dB (top)
    const float maxDb = 12.0f;
    const float minDb = -12.0f;
    float norm = (gainDb - minDb) / (maxDb - minDb);
    return height - norm * height;
}

float VisualizerComponent::yToGain(float y, float height) const
{
    const float maxDb = 12.0f;
    const float minDb = -12.0f;
    float norm = 1.0f - (y / std::max(1.0f, height));
    return minDb + norm * (maxDb - minDb);
}

void VisualizerComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Recessed rack screen background
    juce::ColourGradient bgGrad(Colors::displayBg, bounds.getCentreX(), bounds.getY(),
                                juce::Colour(0xff080e13), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bgGrad);
    g.fillRoundedRectangle(bounds, 10.0f);

    // Frame border
    g.setColour(juce::Colour(0xff1a2633));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.5f);

    const float padX = 36.0f;
    const float padY = 16.0f;
    auto plotArea = bounds.reduced(padX, padY);

    if (mode == VisualizerMode::Equalizer)
    {
        // EQ Frequency Grid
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

            // Calculate frequency at this point
            float logMin = std::log10(20.0f);
            float logMax = std::log10(20000.0f);
            float f = std::pow(10.0f, logMin + normX * (logMax - logMin));

            // Sum band contributions
            float totalGain = 0.0f;
            for (const auto& band : eqBands)
            {
                if (band.label.containsIgnoreCase("HPF") || band.label.containsIgnoreCase("LOW CUT"))
                {
                    if (f < band.freqHz)
                    {
                        float octBelow = std::log2(band.freqHz / std::max(10.0f, f));
                        totalGain -= octBelow * 24.0f; // 24dB/oct steep rolloff
                    }
                }
                else if (band.freqHz >= 11000.0f || band.label.containsIgnoreCase("Air"))
                {
                    // High Shelf
                    if (f >= band.freqHz)
                    {
                        totalGain += band.gainDb;
                    }
                    else
                    {
                        float octDiff = std::log2(band.freqHz / std::max(1.0f, f));
                        float weight = 1.0f / (1.0f + 2.5f * octDiff * octDiff);
                        totalGain += band.gainDb * weight;
                    }
                }
                else
                {
                    // Peaking / Bell filter
                    float octDiff = std::abs(std::log2(f / std::max(1.0f, band.freqHz)));
                    float qFactor = (band.freqHz >= 3500.0f && band.freqHz <= 4500.0f) ? 4.0f : 1.4f;
                    float weight = 1.0f / (1.0f + qFactor * octDiff * octDiff);
                    totalGain += band.gainDb * weight;
                }
            }

            if (snareNotchActive)
            {
                float octDiff = std::abs(std::log2(f / 220.0f));
                float qFactor = 5.0f;
                float weight = 1.0f / (1.0f + qFactor * octDiff * octDiff);
                totalGain += -10.0f * weight;
            }

            if (snareBleedDuckingDb < -0.2f)
            {
                float octDiff = std::abs(std::log2(f / 3800.0f));
                float qFactor = 3.5f;
                float weight = 1.0f / (1.0f + qFactor * octDiff * octDiff);
                totalGain += snareBleedDuckingDb * weight;
            }

            // Ultrasonic Low-pass roll-off: 17 kHz if high/air bands exist, 8.5 kHz for low/kick
            float lpfCutoff = 8500.0f;
            for (const auto& band : eqBands)
            {
                if (band.freqHz > 7000.0f)
                {
                    lpfCutoff = 17000.0f;
                    break;
                }
            }

            if (f > lpfCutoff)
            {
                float octAbove = std::log2(f / lpfCutoff);
                totalGain -= octAbove * 24.0f; // 24dB/oct steep rolloff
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

        // Draw Interactive Node Handles (matching mockup halo + core + white center)
        for (const auto& band : eqBands)
        {
            if (band.nodeColor.isTransparent())
                continue;

            float nx = plotArea.getX() + freqToX(band.freqHz, plotArea.getWidth());
            float ny = plotArea.getY() + gainToY(band.gainDb, plotArea.getHeight());

            // Outer glow ring
            g.setColour(band.nodeColor.withAlpha(0.40f));
            g.fillEllipse(nx - 9.0f, ny - 9.0f, 18.0f, 18.0f);

            // Inner core
            g.setColour(band.nodeColor);
            g.fillEllipse(nx - 5.0f, ny - 5.0f, 10.0f, 10.0f);

            // Center bright dot
            g.setColour(juce::Colours::white);
            g.fillEllipse(nx - 2.0f, ny - 2.0f, 4.0f, 4.0f);
        }

        if (snareBleedDuckingDb < -0.3f)
        {
            float nx = plotArea.getX() + freqToX(3800.0f, plotArea.getWidth());
            float ny = plotArea.getY() + gainToY(snareBleedDuckingDb, plotArea.getHeight());
            g.setColour(Colors::neonCyan.withAlpha(0.35f));
            g.fillEllipse(nx - 8.0f, ny - 8.0f, 16.0f, 16.0f);
            g.setColour(Colors::accentAmber);
            g.fillEllipse(nx - 4.0f, ny - 4.0f, 8.0f, 8.0f);
            g.setFont(getUnifiedFont(10.0f, true));
            g.setColour(Colors::accentAmber);
            g.drawText(juce::String(snareBleedDuckingDb, 1) + " dB", (int)nx - 30, (int)ny - 18, 60, 14, juce::Justification::centred);
        }
    }
    else
    {
        // Waveform / Limiter / Gate / Compressor Grid
        const float dbLevels[] = { 0.0f, -3.0f, -6.0f, -9.0f, -12.0f, -15.0f, -18.0f };
        g.setFont(getUnifiedFont(11.0f, false));

        for (float db : dbLevels)
        {
            float norm = (db - (-18.0f)) / 18.0f;
            float ly = plotArea.getBottom() - norm * plotArea.getHeight();

            g.setColour(juce::Colour(0xff152531));
            g.drawLine(plotArea.getX(), ly, plotArea.getRight(), ly, 1.0f);

            g.setColour(juce::Colour(0xff4a7280));
            g.drawText(juce::String((int)db) + " dB", 2, (int)ly - 6, (int)padX - 6, 12, juce::Justification::right);
            g.drawText(juce::String((int)db) + " dB", (int)plotArea.getRight() + 4, (int)ly - 6, (int)padX, 12, juce::Justification::left);
        }

        if (mode == VisualizerMode::Saturation)
        {
            float left = plotArea.getX();
            float right = plotArea.getRight();
            float top = plotArea.getY();
            float bottom = plotArea.getBottom();
            float height = plotArea.getHeight();
            float centreY = top + height * 0.5f;

            // Horizontal center zero line (from KickFixer Kick SAT)
            g.setColour(juce::Colour(0xff1a2130));
            g.drawHorizontalLine((int)centreY, left, right);

            // Dynamic Tape & Sub Heat Aura behind waveform (from KickFixer Kick SAT)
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
            float satDriveNorm = juce::jlimit(0.0f, 1.0f, tapeDrive);
            float satSubNorm   = juce::jlimit(0.0f, 1.0f, subEnergy);
            float satAmpScale  = 1.0f + satDriveNorm * 0.85f + satSubNorm * 0.45f;

            juce::Path inPath;
            juce::Path outPath;

            for (int i = 0; i < usableWave; ++i)
            {
                float normX = (float)i / (float)(usableWave - 1);
                float px = left + normX * (right - left);
                float pyIn  = juce::jlimit(top + 2.0f, bottom - 2.0f, centreY - displayInWaveform[(size_t)i]  * maxAmpY);
                float pyOut = juce::jlimit(top + 2.0f, bottom - 2.0f, centreY - (displayOutWaveform[(size_t)i] * satAmpScale) * maxAmpY);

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
                    float pyOut = juce::jlimit(top + 2.0f, bottom - 2.0f, centreY - (displayOutWaveform[(size_t)i] * satAmpScale) * maxAmpY);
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
        else if (mode == VisualizerMode::Compressor)
        {
            const float left = plotArea.getX();
            const float right = plotArea.getRight();
            const float top = plotArea.getY();
            const float bottom = plotArea.getBottom();
            const float graphWidth = plotArea.getWidth();
            const float graphHeight = plotArea.getHeight();

            if (graphWidth > 0 && graphHeight > 0)
            {
                // 1. Rolling Audio Waveforms (Input ghost vs Output compressed punch - from KickFixer Kick COMP)
                juce::Path inPeakPath;
                juce::Path outPeakPath;
                juce::Path outFillPath;

                for (int i = 0; i < compHistorySize; ++i)
                {
                    int idx = (compHistoryWritePos + i) % compHistorySize;
                    float inDb = compInPeakHistory[(size_t)idx];
                    float outDb = compOutPeakHistory[(size_t)idx];

                    // Map -18 dB (bottom) to 0 dB (top) strictly matching DrumFIX dB grid
                    float normIn = juce::jlimit(0.0f, 1.0f, (inDb + 18.0f) / 18.0f);
                    float normOut = juce::jlimit(0.0f, 1.0f, (outDb + 18.0f) / 18.0f);

                    float x = left + ((float)i / (float)(compHistorySize - 1)) * graphWidth;
                    float yIn = juce::jlimit(top, bottom, bottom - normIn * graphHeight);
                    float yOut = juce::jlimit(top, bottom, bottom - normOut * graphHeight);

                    if (i == 0)
                    {
                        inPeakPath.startNewSubPath(x, yIn);
                        outPeakPath.startNewSubPath(x, yOut);
                        outFillPath.startNewSubPath(x, bottom);
                        outFillPath.lineTo(x, yOut);
                    }
                    else
                    {
                        inPeakPath.lineTo(x, yIn);
                        outPeakPath.lineTo(x, yOut);
                        outFillPath.lineTo(x, yOut);
                    }
                }
                outFillPath.lineTo(right, bottom);
                outFillPath.closeSubPath();

                // Fill compressed waveform in glowing Crimson (from KickFixer Kick COMP)
                juce::ColourGradient outGrad(juce::Colour(0x55ff2a4d), left, top,
                                            juce::Colour(0x06ff2a4d), left, bottom, false);
                g.setGradientFill(outGrad);
                g.fillPath(outFillPath);

                // Compressed contour stroke in bright neon crimson (from KickFixer Kick COMP)
                g.setColour(juce::Colour(0xffff4757));
                g.strokePath(outPeakPath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved));

                // Input contour stroke in ghost coral (uncompressed peaks - from KickFixer Kick COMP)
                g.setColour(juce::Colour(0x88ff7799));
                g.strokePath(inPeakPath, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved));

                // 2. Rolling Gain Reduction Envelope Curve (Amber/Orange dipping from 0 dB - from KickFixer Kick COMP)
                juce::Path grPath;
                juce::Path grFill;

                for (int i = 0; i < compHistorySize; ++i)
                {
                    int idx = (compHistoryWritePos + i) % compHistorySize;
                    float grVal = compGrHistory[(size_t)idx]; // 0.0 to 18.0+ dB
                    float norm = juce::jlimit(0.0f, 1.0f, grVal / 18.0f); // 0 at 0dB (top), 1 at -18dB (bottom)
                    float x = left + ((float)i / (float)(compHistorySize - 1)) * graphWidth;
                    float y = juce::jlimit(top, bottom, top + norm * graphHeight);

                    if (i == 0)
                    {
                        grPath.startNewSubPath(x, y);
                        grFill.startNewSubPath(x, top);
                        grFill.lineTo(x, y);
                    }
                    else
                    {
                        grPath.lineTo(x, y);
                        grFill.lineTo(x, y);
                    }
                }
                grFill.lineTo(right, top);
                grFill.closeSubPath();

                // Filled gain reduction in transparent amber (from KickFixer Kick COMP)
                juce::ColourGradient grGrad(juce::Colour(0x50ffaa00), left, top,
                                            juce::Colour(0x06ff5500), left, bottom, false);
                g.setGradientFill(grGrad);
                g.fillPath(grFill);

                g.setColour(juce::Colour(0xffffaa00));
                g.strokePath(grPath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved));

                // 3. Live Drum Transient Oscillation (Oscilloscope Overlay - from KickFixer Kick COMP)
                const int usableWave = compWaveformSize - 60;
                float waveSumSq = 0.0f;
                for (int i = 0; i < usableWave; ++i)
                    waveSumSq += compDisplayOutWaveform[(size_t)i] * compDisplayOutWaveform[(size_t)i];
                float waveRms = std::sqrt(waveSumSq / (float)usableWave);

                if (waveRms > 0.0006f)
                {
                    float waveCenterY = top + graphHeight * 0.52f;
                    float maxAmp = graphHeight * 0.40f;

                    juce::Path oscPath;
                    for (int i = 0; i < usableWave; ++i)
                    {
                        float x = left + ((float)i / (float)(usableWave - 1)) * graphWidth;
                        float y = juce::jlimit(top + 2.0f, bottom - 2.0f, waveCenterY - compDisplayOutWaveform[(size_t)i] * maxAmp);

                        if (i == 0) oscPath.startNewSubPath(x, y);
                        else oscPath.lineTo(x, y);
                    }

                    float coreAlpha = juce::jlimit(0.20f, 0.65f, waveRms * 2.5f);
                    g.setColour(juce::Colour(0xffffe8d6).withAlpha(coreAlpha));
                    g.strokePath(oscPath, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved));
                }
            }
        }
        else if (mode == VisualizerMode::Limiter)
        {
            const float left = plotArea.getX();
            const float right = plotArea.getRight();
            const float top = plotArea.getY();
            const float bottom = plotArea.getBottom();
            const float graphWidth = plotArea.getWidth();
            const float graphHeight = plotArea.getHeight();

            if (graphWidth > 0 && graphHeight > 0)
            {
                // 1. Rolling Audio Waveforms (Input ghost vs Output limited punch - from SnareFix Snare LIMIT)
                juce::Path inPeakPath;
                juce::Path outPeakPath;
                juce::Path outFillPath;

                for (int i = 0; i < limitHistorySize; ++i)
                {
                    int idx = (limitHistoryWritePos + i) % limitHistorySize;
                    float inDb = limitInPeakHistory[(size_t)idx];
                    float outDb = limitOutPeakHistory[(size_t)idx];

                    // Map -18 dB (bottom) to 0 dB (top) strictly matching DrumFIX dB grid
                    float normIn = juce::jlimit(0.0f, 1.0f, (inDb + 18.0f) / 18.0f);
                    float normOut = juce::jlimit(0.0f, 1.0f, (outDb + 18.0f) / 18.0f);

                    float x = left + ((float)i / (float)(limitHistorySize - 1)) * graphWidth;
                    float yIn = juce::jlimit(top, bottom, bottom - normIn * graphHeight);
                    float yOut = juce::jlimit(top, bottom, bottom - normOut * graphHeight);

                    if (i == 0)
                    {
                        inPeakPath.startNewSubPath(x, yIn);
                        outPeakPath.startNewSubPath(x, yOut);
                        outFillPath.startNewSubPath(x, bottom);
                        outFillPath.lineTo(x, yOut);
                    }
                    else
                    {
                        inPeakPath.lineTo(x, yIn);
                        outPeakPath.lineTo(x, yOut);
                        outFillPath.lineTo(x, yOut);
                    }
                }
                outFillPath.lineTo(right, bottom);
                outFillPath.closeSubPath();

                // Filled limited waveform in glowing Neon Mint (from SnareFix Snare LIMIT)
                juce::ColourGradient outGrad(juce::Colour(0x5500f5a0), left, top,
                                            juce::Colour(0x0600f5a0), left, bottom, false);
                g.setGradientFill(outGrad);
                g.fillPath(outFillPath);

                // Limited contour stroke in solid Neon Mint (from SnareFix Snare LIMIT)
                g.setColour(juce::Colour(0xff00f5a0));
                g.strokePath(outPeakPath, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved));

                // Input contour stroke in ghost translucent mint (from SnareFix Snare LIMIT)
                g.setColour(juce::Colour(0x6600f5a0));
                g.strokePath(inPeakPath, juce::PathStrokeType(1.0f, juce::PathStrokeType::curved));

                // 2. Rolling Gain Reduction / Leveling Delta Curve (from SnareFix Snare LIMIT)
                juce::Path grPath;
                juce::Path grFill;
                float maxGrInHistory = 0.0f;

                for (int i = 0; i < limitHistorySize; ++i)
                {
                    int idx = (limitHistoryWritePos + i) % limitHistorySize;
                    float grVal = limitGrHistory[(size_t)idx]; // 0.0 to 18.0+ dB
                    maxGrInHistory = std::max(maxGrInHistory, grVal);
                    float norm = juce::jlimit(0.0f, 1.0f, grVal / 18.0f); // 0 at 0dB (top), 1 at -18dB (bottom)
                    float x = left + ((float)i / (float)(limitHistorySize - 1)) * graphWidth;
                    float y = juce::jlimit(top, bottom, top + norm * graphHeight);

                    if (i == 0)
                    {
                        grPath.startNewSubPath(x, y);
                        grFill.startNewSubPath(x, top);
                        grFill.lineTo(x, y);
                    }
                    else
                    {
                        grPath.lineTo(x, y);
                        grFill.lineTo(x, y);
                    }
                }
                grFill.lineTo(right, top);
                grFill.closeSubPath();

                if (maxGrInHistory > 0.05f)
                {
                    // Transparent crimson/orange gain reduction fill
                    juce::ColourGradient grGrad(juce::Colour(0x55ff3344), left, top,
                                                juce::Colour(0x06ff9900), left, bottom, false);
                    g.setGradientFill(grGrad);
                    g.fillPath(grFill);

                    g.setColour(juce::Colour(0xffff3344));
                    g.strokePath(grPath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved));
                }

                // Leveling Delta Curve (from SnareFix Snare LIMIT deltaPath)
                bool hasDelta = false;
                for (int i = 0; i < limitHistorySize; ++i)
                {
                    if (std::abs(limitDeltaHistory[(size_t)i]) > 0.05f)
                    {
                        hasDelta = true;
                        break;
                    }
                }
                if (hasDelta)
                {
                    juce::Path deltaPath;
                    float yZero = top + 0.5f * graphHeight;
                    for (int i = 0; i < limitHistorySize; ++i)
                    {
                        int idx = (limitHistoryWritePos + i) % limitHistorySize;
                        float deltaVal = std::clamp(limitDeltaHistory[(size_t)idx], -9.0f, +6.0f);
                        float yDelta = juce::jlimit(top, bottom, yZero - (deltaVal / 18.0f) * graphHeight);
                        float x = left + ((float)i / (float)(limitHistorySize - 1)) * graphWidth;

                        if (i == 0) deltaPath.startNewSubPath(x, yDelta);
                        else deltaPath.lineTo(x, yDelta);
                    }
                    g.setColour(juce::Colour(0xff00e5ff).withAlpha(0.7f));
                    g.strokePath(deltaPath, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved));
                }

                // 3. Live Drum Transient Oscillation (Oscilloscope Overlay - from SnareFix Snare LIMIT)
                const int usableWave = limitWaveformSize - 60;
                float waveSumSq = 0.0f;
                for (int i = 0; i < usableWave; ++i)
                    waveSumSq += limitDisplayOutWaveform[(size_t)i] * limitDisplayOutWaveform[(size_t)i];
                float waveRms = std::sqrt(waveSumSq / (float)usableWave);

                if (waveRms > 0.0006f)
                {
                    float waveCenterY = top + graphHeight * 0.52f;
                    float maxAmp = graphHeight * 0.40f;

                    juce::Path oscPath;
                    for (int i = 0; i < usableWave; ++i)
                    {
                        float x = left + ((float)i / (float)(usableWave - 1)) * graphWidth;
                        float y = juce::jlimit(top + 2.0f, bottom - 2.0f, waveCenterY - limitDisplayOutWaveform[(size_t)i] * maxAmp);

                        if (i == 0) oscPath.startNewSubPath(x, y);
                        else oscPath.lineTo(x, y);
                    }

                    float coreAlpha = juce::jlimit(0.20f, 0.70f, waveRms * 2.5f);
                    g.setColour(juce::Colour(0xffe8fff5).withAlpha(coreAlpha));
                    g.strokePath(oscPath, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved));
                }
            }
        }
        else if (mode == VisualizerMode::Gate)
        {
            const float left = plotArea.getX();
            const float right = plotArea.getRight();
            const float top = plotArea.getY();
            const float bottom = plotArea.getBottom();
            const float graphWidth = plotArea.getWidth();
            const float graphHeight = plotArea.getHeight();

            if (graphWidth > 0 && graphHeight > 0)
            {
                // 1. Live Gated Audio Waveform (from SnareFix Snare GATE)
                const int usableWave = gateWaveformSize - 60;
                float waveSumSq = 0.0f;
                for (int i = 0; i < usableWave; ++i)
                    waveSumSq += gateDisplayWaveform[(size_t)i] * gateDisplayWaveform[(size_t)i];
                float waveRms = std::sqrt(waveSumSq / (float)usableWave);
                const float waveCenterY = top + graphHeight * 0.50f;
                const float maxAmp = graphHeight * 0.40f;

                if (waveRms > 0.0008f)
                {
                    juce::Path wavePath;
                    for (int i = 0; i < usableWave; ++i)
                    {
                        float x = left + ((float)i / (float)(usableWave - 1)) * graphWidth;
                        float y = juce::jlimit(top + 2.0f, bottom - 2.0f, waveCenterY - gateDisplayWaveform[(size_t)i] * maxAmp);

                        if (i == 0) wavePath.startNewSubPath(x, y);
                        else wavePath.lineTo(x, y);
                    }

                    // Outer neon cyan glow (3.5px curved, rounded)
                    float glowAlpha = juce::jlimit(0.18f, 0.45f, waveRms * 2.5f);
                    g.setColour(juce::Colour(0xff00d4ff).withAlpha(glowAlpha));
                    g.strokePath(wavePath, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

                    // Inner mint / white core (1.3px curved, rounded)
                    float coreAlpha = juce::jlimit(0.45f, 0.95f, waveRms * 3.5f);
                    g.setColour(juce::Colour(0xffe8fff5).withAlpha(coreAlpha));
                    g.strokePath(wavePath, juce::PathStrokeType(1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }

                // 2. Rolling Gate Envelope & Gain Reduction Curve (from SnareFix Snare GATE)
                juce::Path envPath;
                juce::Path envFill;

                for (int i = 0; i < gateHistorySize; ++i)
                {
                    int idx = (gateHistoryWritePos + i) % gateHistorySize;
                    float envVal = gateEnvHistory[(size_t)idx]; // 0.001 to 1.0 (gain reduction factor)
                    float grDb = juce::Decibels::gainToDecibels(std::max(0.001f, envVal), -60.0f);
                    float norm = juce::jlimit(0.0f, 1.0f, (-grDb) / 18.0f); // 0 at 0dB (top), 1 at -18dB (bottom)
                    float x = left + ((float)i / (float)(gateHistorySize - 1)) * graphWidth;
                    float y = juce::jlimit(top, bottom, top + norm * graphHeight);

                    if (i == 0)
                    {
                        envPath.startNewSubPath(x, y);
                        envFill.startNewSubPath(x, top);
                        envFill.lineTo(x, y);
                    }
                    else
                    {
                        envPath.lineTo(x, y);
                        envFill.lineTo(x, y);
                    }
                }
                envFill.lineTo(right, top);
                envFill.closeSubPath();

                // Filled gain reduction in transparent amber/orange
                juce::ColourGradient grGrad(juce::Colour(0x35ffaa00), left, top,
                                            juce::Colour(0x06ff3300), left, bottom, false);
                g.setGradientFill(grGrad);
                g.fillPath(envFill);

                // Glowing amber contour
                g.setColour(juce::Colour(0xffffaa00));
                g.strokePath(envPath, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved));

                // 3. User Controlled Gate Threshold Line (Trigger Level)
                float normThresh = juce::jlimit(0.0f, 1.0f, (thresholdDb - (-60.0f)) / 60.0f);
                float threshOffset = 4.0f + normThresh * (maxAmp - 4.0f);
                float threshY = waveCenterY - threshOffset;
                float threshNegY = waveCenterY + threshOffset;

                // Glowing orange dashed trigger lines
                const float dashLengths[] = { 6.0f, 4.0f };
                g.setColour(Colors::accentOrange.withAlpha(0.85f));
                g.drawDashedLine(juce::Line<float>(left, threshY, right, threshY), dashLengths, 2, 1.5f);
                g.setColour(Colors::accentOrange.withAlpha(0.35f));
                g.drawDashedLine(juce::Line<float>(left, threshNegY, right, threshNegY), dashLengths, 2, 1.0f);

                // Threshold dB Badge
                g.setFont(getUnifiedFont(10.5f, true));
                juce::String tagText = (currentLanguage == 0 ? DRUMFIX_STR("ПОРОГ: ") : "THRESHOLD: ")
                                     + juce::String(thresholdDb, 1) + " dB";
                int tagW = 120;
                int tagH = 16;
                int tagX = (int)right - tagW - 6;
                int tagY = (int)threshY - tagH - 2;
                if (tagY < (int)top + 2) tagY = (int)threshY + 3;

                g.setColour(juce::Colour(0xd0101317));
                g.fillRoundedRectangle((float)tagX, (float)tagY, (float)tagW, (float)tagH, 3.0f);
                g.setColour(Colors::accentOrange.withAlpha(0.6f));
                g.drawRoundedRectangle((float)tagX, (float)tagY, (float)tagW, (float)tagH, 3.0f, 1.0f);
                g.setColour(Colors::accentOrange);
                g.drawText(tagText, tagX, tagY, tagW, tagH, juce::Justification::centred);
            }
        }
        else if (mode == VisualizerMode::TomsStart || mode == VisualizerMode::OverheadsStart)
        {
            const float left = plotArea.getX();
            const float right = plotArea.getRight();
            const float top = plotArea.getY();
            const float bottom = plotArea.getBottom();
            const float graphWidth = plotArea.getWidth();
            const float graphHeight = plotArea.getHeight();
            const float midX = plotArea.getCentreX();

            if (graphWidth > 0 && graphHeight > 0)
            {
                // 1. Stage Panorama Arc & Center Guide (Audience Perspective)
                float stageSpan = std::min(graphWidth * 0.68f, 620.0f);
                float stageLeft = midX - stageSpan * 0.5f;
                float stageRight = midX + stageSpan * 0.5f;
                float stageY = bottom - 38.0f;

                // Subtle curved stage arc
                g.setColour(juce::Colour(0x2400e5ff));
                g.drawEllipse(stageLeft, top + 15.0f, stageSpan, graphHeight * 1.48f, 1.2f);

                // Center vertical line
                g.setColour(juce::Colour(0x28223244));
                g.drawLine(midX, top + 10.0f, midX, bottom - 6.0f, 1.0f);

                // Stage L / C / R boundary markers
                g.setFont(getUnifiedFont(10.0f, true));
                g.setColour(Colors::textMuted.withAlpha(0.6f));
                g.drawText("100% L", (int)stageLeft - 48, (int)stageY + 4, 46, 14, juce::Justification::centredRight);
                g.drawText(currentLanguage == 0 ? DRUMFIX_STR("ЦЕНТР") : "CENTER", (int)midX - 35, (int)stageY + 16, 70, 14, juce::Justification::centred);
                g.drawText("100% R", (int)stageRight + 2, (int)stageY + 4, 46, 14, juce::Justification::centredLeft);

                // 2. Instrument Nodes along the Stage Arc
                struct StageInstrument {
                    juce::String nameRu;
                    juce::String nameEn;
                    float panPos; // -1.0 to +1.0
                    int index;
                    juce::Colour color;
                };

                const StageInstrument tomsInstruments[] = {
                    { DRUMFIX_STR("ФЛОР 2"), "FLOOR 2", -0.60f, 4, juce::Colour(0xff00e5ff) },
                    { DRUMFIX_STR("ФЛОР 1"), "FLOOR 1", -0.25f, 3, juce::Colour(0xff06d6a0) },
                    { DRUMFIX_STR("МАЛЫЙ 2"), "RACK 2",  +0.15f, 2, juce::Colour(0xffff9900) },
                    { DRUMFIX_STR("МАЛЫЙ 1"), "RACK 1",  +0.45f, 1, juce::Colour(0xff00d4ff) }
                };

                const StageInstrument cymbalInstruments[] = {
                    { DRUMFIX_STR("КРЭШ Л"), "CRASH L", -0.65f, 1, juce::Colour(0xff00d4ff) },
                    { DRUMFIX_STR("ЧАЙНА/СПЛЭШ"), "CHINA/SPLASH", -0.35f, 4, juce::Colour(0xffa855f7) },
                    { DRUMFIX_STR("РАЙД"), "RIDE", +0.40f, 3, juce::Colour(0xff34d399) },
                    { DRUMFIX_STR("КРЭШ П"), "CRASH R", +0.65f, 2, juce::Colour(0xffff9900) }
                };

                const bool isOverheads = (mode == VisualizerMode::OverheadsStart);
                const int activeMode = isOverheads ? overheadsModeIndex : tomsModeIndex;
                const StageInstrument* stageItems = isOverheads ? cymbalInstruments : tomsInstruments;
                const int numItems = 4;

                // If activeMode == 0: Stereo Track (all elements on shared stereo track)
                if (activeMode == 0)
                {
                    float leftNodeX = midX + (isOverheads ? -0.65f : -0.60f) * (stageSpan * 0.5f);
                    float rightNodeX = midX + (isOverheads ? +0.65f : +0.45f) * (stageSpan * 0.5f);

                    juce::Colour stereoCol = juce::Colour(0xffffaa00);
                    // Glowing stereo bracket encompassing the entire stage span
                    g.setColour(stereoCol.withAlpha(0.14f));
                    g.fillRoundedRectangle(leftNodeX - 12.0f, stageY - 12.0f, (rightNodeX - leftNodeX) + 24.0f, 26.0f, 5.0f);
                    g.setColour(stereoCol.withAlpha(0.60f));
                    g.drawRoundedRectangle(leftNodeX - 12.0f, stageY - 12.0f, (rightNodeX - leftNodeX) + 24.0f, 26.0f, 5.0f, 1.2f);

                    // Center stereo beacon
                    g.setColour(stereoCol.withAlpha(0.45f));
                    g.fillEllipse(midX - 12.0f, stageY - 11.0f, 24.0f, 24.0f);
                    g.setColour(stereoCol);
                    g.fillEllipse(midX - 6.0f, stageY - 5.0f, 12.0f, 12.0f);
                    g.setColour(juce::Colours::white);
                    g.fillEllipse(midX - 2.5f, stageY - 1.5f, 5.0f, 5.0f);
                }

                // Draw individual nodes along the stage arc
                for (int i = 0; i < numItems; ++i)
                {
                    const auto& item = stageItems[i];
                    float nx = midX + item.panPos * (stageSpan * 0.5f);
                    float ny = stageY + 1.0f;
                    bool isActive = (activeMode == item.index) || (activeMode == 0);

                    float r = (activeMode == item.index) ? 11.0f : 7.0f;
                    auto nodeRect = juce::Rectangle<float>(nx - r, ny - r, r * 2.0f, r * 2.0f);

                    if (activeMode == item.index)
                    {
                        // Pulsing glowing target halo
                        g.setColour(item.color.withAlpha(0.40f));
                        g.fillEllipse(nodeRect.expanded(6.0f));
                        g.setColour(item.color);
                        g.fillEllipse(nodeRect);
                        g.setColour(juce::Colours::white);
                        g.drawEllipse(nodeRect, 1.8f);
                        g.fillEllipse(nx - 2.5f, ny - 2.5f, 5.0f, 5.0f);
                    }
                    else if (activeMode == 0) // Stereo track: all elements active
                    {
                        g.setColour(item.color.withAlpha(0.85f));
                        g.fillEllipse(nodeRect);
                        g.setColour(juce::Colours::white.withAlpha(0.85f));
                        g.drawEllipse(nodeRect, 1.0f);
                    }
                    else
                    {
                        g.setColour(juce::Colour(0xff121820));
                        g.fillEllipse(nodeRect);
                        g.setColour(juce::Colour(0xff2a3646));
                        g.drawEllipse(nodeRect, 1.0f);
                    }

                    // Label under node
                    g.setFont(getUnifiedFont(isActive ? 10.0f : 9.0f, true));
                    g.setColour(isActive ? (activeMode == 0 ? Colors::mintWhite : item.color) : Colors::textMuted.withAlpha(0.5f));
                    g.drawText(currentLanguage == 0 ? item.nameRu : item.nameEn,
                               (int)(nx - 40.0f), (int)(ny + r + 2.0f), 80, 13, juce::Justification::centred);
                }

                // 3. Authentic Waveform Overlay
                const int usableWave = tomsWaveformSize - 60;
                float waveSumSq = 0.0f;
                for (int i = 0; i < usableWave; ++i)
                    waveSumSq += tomsDisplayWaveform[(size_t)i] * tomsDisplayWaveform[(size_t)i];
                float waveRms = std::sqrt(waveSumSq / (float)usableWave);

                if (waveRms > 0.0006f)
                {
                    float waveCenterY = top + graphHeight * 0.44f;
                    float maxAmp = graphHeight * 0.38f;

                    juce::Path outPath;
                    for (int i = 0; i < usableWave; ++i)
                    {
                        float x = left + ((float)i / (float)(usableWave - 1)) * graphWidth;
                        float y = juce::jlimit(top + 2.0f, bottom - 2.0f, waveCenterY - tomsDisplayWaveform[(size_t)i] * maxAmp);
                        if (i == 0) outPath.startNewSubPath(x, y);
                        else outPath.lineTo(x, y);
                    }

                    // Outer Neon Cyan Glow (3.5px curved, rounded)
                    float glowAlpha = juce::jlimit(0.20f, 0.50f, waveRms * 2.5f);
                    g.setColour(juce::Colour(0xff00d4ff).withAlpha(glowAlpha));
                    g.strokePath(outPath, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

                    // Inner Bright Cyan Core (1.5px curved, rounded)
                    float coreAlpha = juce::jlimit(0.50f, 0.95f, waveRms * 3.5f);
                    g.setColour(juce::Colour(0xff00e5ff).withAlpha(coreAlpha));
                    g.strokePath(outPath, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
            }
        }
        else
        {
            // Draw Waveform Envelope
            juce::Path wavePath;
            const int n = (int)waveBuffer.size();
            for (int i = 0; i < n; ++i)
            {
                int idx = (writeIndex + i) % n;
                float sampleVal = std::abs(waveBuffer[(size_t)idx]);
                float px = plotArea.getX() + ((float)i / (float)n) * plotArea.getWidth();
                float py = plotArea.getBottom() - juce::jlimit(0.0f, 1.0f, sampleVal) * plotArea.getHeight();

                if (i == 0)
                    wavePath.startNewSubPath(px, py);
                else
                    wavePath.lineTo(px, py);
            }

            // Soft waveform gradient
            g.setColour(Colors::cyanBright.withAlpha(0.75f));
            g.strokePath(wavePath, juce::PathStrokeType(1.8f));

            // Threshold / Ceiling Line
            float threshNorm = (thresholdDb - (-18.0f)) / 18.0f;
            float ty = plotArea.getBottom() - juce::jlimit(0.0f, 1.0f, threshNorm) * plotArea.getHeight();

            juce::Colour threshCol = (mode == VisualizerMode::Gate) ? Colors::accentOrange : Colors::neonCyan;
            g.setColour(threshCol.withAlpha(0.4f));
            g.fillRect(plotArea.getX(), ty - 1.0f, plotArea.getWidth(), 3.0f);
            g.setColour(threshCol);
            g.drawLine(plotArea.getX(), ty, plotArea.getRight(), ty, 1.5f);
        }
    }

    // Snare Bleed Tamer Dynamic Ducking Telemetry Badge
    if (snareBleedDuckingDb < -0.3f)
    {
        juce::String badgeText = (currentLanguage == 1)
            ? ("DE-BLEED: " + juce::String(snareBleedDuckingDb, 1) + " dB")
            : (juce::String(juce::CharPointer_UTF8("\xd0\x94\xd0\x95-\xd0\x91\xd0\x9b\xd0\x98\xd0\x94: ")) + juce::String(snareBleedDuckingDb, 1) + " " + juce::String(juce::CharPointer_UTF8("\xd0\xb4\xd0\x91")));

        auto badgeArea = bounds.reduced(10.0f, 8.0f).removeFromTop(20.0f).removeFromRight(135.0f);
        g.setColour(juce::Colour(0xee0e141c));
        g.fillRoundedRectangle(badgeArea, 4.0f);
        g.setColour(Colors::neonCyan.withAlpha(0.7f));
        g.drawRoundedRectangle(badgeArea, 4.0f, 1.2f);
        g.setFont(getUnifiedFont(11.0f, true));
        g.setColour(Colors::accentAmber);
        g.drawText(badgeText, badgeArea, juce::Justification::centred, false);
    }
}

void VisualizerComponent::resized()
{
}

void VisualizerComponent::mouseDown(const juce::MouseEvent& e)
{
    if (mode != VisualizerMode::Equalizer) return;

    auto bounds = getLocalBounds().toFloat().reduced(24.0f, 12.0f);
    float mx = (float)e.x;
    float my = (float)e.y;

    activeDraggingBand = -1;
    float closestDist = 20.0f; // 20px hit test radius

    for (int i = 0; i < (int)eqBands.size(); ++i)
    {
        if (eqBands[(size_t)i].nodeColor.isTransparent())
            continue;

        float nx = bounds.getX() + freqToX(eqBands[(size_t)i].freqHz, bounds.getWidth());
        float ny = bounds.getY() + gainToY(eqBands[(size_t)i].gainDb, bounds.getHeight());
        float dist = std::hypot(mx - nx, my - ny);
        if (dist < closestDist)
        {
            closestDist = dist;
            activeDraggingBand = i;
        }
    }
}

void VisualizerComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (mode != VisualizerMode::Equalizer || activeDraggingBand < 0) return;

    auto bounds = getLocalBounds().toFloat().reduced(24.0f, 12.0f);
    float newGain = yToGain((float)e.y - bounds.getY(), bounds.getHeight());
    newGain = juce::jlimit(-12.0f, 12.0f, newGain);

    eqBands[(size_t)activeDraggingBand].gainDb = newGain;
    repaint();

    if (onEQNodeDragged)
        onEQNodeDragged(activeDraggingBand, newGain);
}

void VisualizerComponent::mouseUp(const juce::MouseEvent&)
{
    activeDraggingBand = -1;
}

} // namespace DrumFixUI
