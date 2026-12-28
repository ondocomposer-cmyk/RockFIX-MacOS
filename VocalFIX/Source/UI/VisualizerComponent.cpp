#include "VisualizerComponent.h"
#include <cmath>

namespace VocalFixUI
{

VisualizerComponent::VisualizerComponent()
{
    rawWaveform.resize(scopeSize, 0.0f);
    displayWaveform.resize(scopeSize, 0.0f);

    dynInPeakHistory.resize(dynHistorySize, -60.0f);
    dynOutPeakHistory.resize(dynHistorySize, -60.0f);
    dynGrHistory.resize(dynHistorySize, 0.0f);

    // Default 6 vocal EQ bands
    eqBands = {
        { 180.0f,   0.0f, Colors::accentAmber,  "180Hz" },
        { 2000.0f,  0.0f, Colors::accentOrange, "2kHz" },
        { 4500.0f,  0.0f, Colors::accentGreen,  "4.5kHz" },
        { 7500.0f,  0.0f, Colors::accentCyan,   "7.5kHz" },
        { 12000.0f, 0.0f, Colors::neonCyan,     "12kHz" },
        { 8200.0f,  0.0f, Colors::accentRed,    "DE-ESS" }
    };

    startTimerHz(30);
}

VisualizerComponent::~VisualizerComponent()
{
    stopTimer();
}

void VisualizerComponent::setMode(VisualizerMode newMode)
{
    currentMode = newMode;
    repaint();
}

void VisualizerComponent::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    repaint();
}

void VisualizerComponent::pushSample(float sample)
{
    if (rawWaveform.empty()) return;
    rawWaveform[(size_t)writeIndex] = sample;
    writeIndex = (writeIndex + 1) % scopeSize;
}

void VisualizerComponent::pushAudioBuffer(const float* samples, int numSamples)
{
    if (!samples || numSamples <= 0) return;
    int count = std::min(numSamples, scopeSize);
    for (int i = 0; i < count; ++i)
    {
        rawWaveform[(size_t)writeIndex] = samples[i];
        writeIndex = (writeIndex + 1) % scopeSize;
    }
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

void VisualizerComponent::setDynamicsTelemetry(float comp1GR, float comp2GR, float deEsserGR, float gritDrive)
{
    tComp1GR = comp1GR;
    tComp2GR = comp2GR;
    tDeEssGR = deEsserGR;
    tGritDrive = gritDrive;
}

void VisualizerComponent::setVocalMode(int mode)
{
    currentVocalMode = mode;
    repaint();
}

float VisualizerComponent::freqToX(float freqHz, float width) const noexcept
{
    const float minF = 20.0f;
    const float maxF = 20000.0f;
    float norm = std::log10(std::clamp(freqHz, minF, maxF) / minF) / std::log10(maxF / minF);
    return norm * width;
}

float VisualizerComponent::gainToY(float gainDb, float height) const noexcept
{
    const float minDb = -18.0f;
    const float maxDb = 18.0f;
    float norm = (std::clamp(gainDb, minDb, maxDb) - minDb) / (maxDb - minDb);
    return height * (1.0f - norm);
}

float VisualizerComponent::xToFreq(float x, float width) const noexcept
{
    const float minF = 20.0f;
    const float maxF = 20000.0f;
    float norm = std::clamp(x / width, 0.0f, 1.0f);
    return minF * std::pow(maxF / minF, norm);
}

float VisualizerComponent::yToGain(float y, float height) const noexcept
{
    const float minDb = -18.0f;
    const float maxDb = 18.0f;
    float norm = 1.0f - std::clamp(y / height, 0.0f, 1.0f);
    return minDb + norm * (maxDb - minDb);
}

void VisualizerComponent::timerCallback()
{
    animPhase += 0.05f;
    if (animPhase > 6.2831853f)
        animPhase -= 6.2831853f;

    if (currentMode == VisualizerMode::Saturation)
    {
        // Positive zero-crossing trigger for live AC waveform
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
    else
    {
        // 1. Zero-crossing trigger for stabilized oscilloscope display
        int trigIdx = 0;
        for (int i = 0; i < 40; ++i)
        {
            int idx = (writeIndex + i) % scopeSize;
            int next = (writeIndex + i + 1) % scopeSize;
            if (rawWaveform[(size_t)idx] <= 0.0f && rawWaveform[(size_t)next] > 0.0f)
            {
                trigIdx = idx;
                break;
            }
        }

        const int usableWave = scopeSize - 40;
        for (int i = 0; i < usableWave; ++i)
        {
            float target = rawWaveform[(size_t)((trigIdx + i) % scopeSize)];
            displayWaveform[(size_t)i] = displayWaveform[(size_t)i] * 0.60f + target * 0.40f;
        }

        // 2. Rolling compression history
        float totalGR = tComp1GR + tComp2GR + tDeEssGR;
        float inPeak = 0.0001f;
        for (int i = 0; i < usableWave; ++i)
            inPeak = std::max(inPeak, std::abs(displayWaveform[(size_t)i]));

        dynPeakHoldIn = std::max(inPeak, dynPeakHoldIn * 0.88f);
        float outPeak = inPeak * std::pow(10.0f, -totalGR * 0.05f);
        dynPeakHoldOut = std::max(outPeak, dynPeakHoldOut * 0.88f);

        float inDb = juce::Decibels::gainToDecibels(dynPeakHoldIn, -60.0f);
        float outDb = juce::Decibels::gainToDecibels(dynPeakHoldOut, -60.0f);

        dynInPeakHistory[(size_t)dynHistoryWritePos] = inDb;
        dynOutPeakHistory[(size_t)dynHistoryWritePos] = outDb;
        dynGrHistory[(size_t)dynHistoryWritePos] = totalGR;
        dynHistoryWritePos = (dynHistoryWritePos + 1) % dynHistorySize;
    }

    repaint();
}

void VisualizerComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark Display Background matching DrumFIX
    g.setColour(Colors::displayBg);
    g.fillRoundedRectangle(bounds, 8.0f);

    // Frame border
    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, 1.0f);

    const float padX = 36.0f;
    const float padY = 16.0f;
    auto plotArea = bounds.reduced(padX, padY);

    if (currentMode == VisualizerMode::Equalizer)
    {
        // 1. Equalizer Frequency Grid Lines
        const float freqs[] = { 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 5000.0f, 10000.0f };
        g.setFont(getUnifiedFont(10.0f, true));

        for (float f : freqs)
        {
            float fx = plotArea.getX() + freqToX(f, plotArea.getWidth());
            g.setColour(Colors::displayGrid);
            g.drawVerticalLine((int)fx, plotArea.getY(), plotArea.getBottom());

            if (f == 100.0f || f == 1000.0f || f == 10000.0f)
            {
                g.setColour(juce::Colour(0xff4a7280));
                juce::String fStr = (f >= 1000.0f) ? juce::String((int)(f / 1000.0f)) + "k" : juce::String((int)f);
                g.drawText(fStr, (int)fx - 15, (int)plotArea.getBottom() + 1, 30, 12, juce::Justification::centred);
            }
        }

        // dB Grid Lines
        const float dbs[] = { 12.0f, 6.0f, 0.0f, -6.0f, -12.0f };
        for (float db : dbs)
        {
            float gy = plotArea.getY() + gainToY(db, plotArea.getHeight());
            bool isZero = (std::abs(db) < 0.1f);
            g.setColour(isZero ? juce::Colour(0xff224050) : Colors::displayGrid);
            g.drawHorizontalLine((int)gy, plotArea.getX(), plotArea.getRight());

            g.setFont(getUnifiedFont(9.5f, true));
            g.setColour(isZero ? Colors::neonCyan : juce::Colour(0xff4a7280));
            juce::String dbStr = (db > 0.0f ? "+" : "") + juce::String((int)db) + " dB";
            g.drawText(dbStr, 2, (int)gy - 6, (int)padX - 4, 12, juce::Justification::right);
            g.drawText(dbStr, (int)plotArea.getRight() + 4, (int)gy - 6, (int)padX, 12, juce::Justification::left);
        }

        // 2. Draw Smooth EQ Curve (Mathematical Transfer Functions matching DrumFIX)
        const float hpfFreq = (currentVocalMode == 0) ? 110.0f : ((currentVocalMode == 1) ? 85.0f : 145.0f);
        const float highCutFreq = (currentVocalMode == 2) ? 13000.0f : 16000.0f;

        juce::Path curvePath;
        juce::Path fillPath;
        const int numPts = 160;

        for (int i = 0; i <= numPts; ++i)
        {
            float normX = (float)i / (float)numPts;
            float x = plotArea.getX() + normX * plotArea.getWidth();
            float f = xToFreq(normX * plotArea.getWidth(), plotArea.getWidth());
            float totalGainDb = 0.0f;

            for (size_t b = 0; b < eqBands.size(); ++b)
            {
                const auto& band = eqBands[b];
                if (b == 0) // Band 0: Mud / 180 Hz Low-Shelf (-5..0 dB)
                {
                    if (f <= band.freqHz)
                    {
                        totalGainDb += band.gainDb;
                    }
                    else
                    {
                        float octDiff = std::log2(f / std::max(1.0f, band.freqHz));
                        float weight = 1.0f / (1.0f + 3.0f * octDiff * octDiff);
                        totalGainDb += band.gainDb * weight;
                    }
                }
                else if (b == 1) // Band 1: Forward / 2 kHz (Bell Q=1.2)
                {
                    float octDiff = std::abs(std::log2(f / std::max(1.0f, band.freqHz)));
                    float weight = 1.0f / (1.0f + 1.8f * octDiff * octDiff);
                    totalGainDb += band.gainDb * weight;
                }
                else if (b == 2) // Band 2: Clarity / 4.5 kHz (Bell Q=1.8)
                {
                    float octDiff = std::abs(std::log2(f / std::max(1.0f, band.freqHz)));
                    float weight = 1.0f / (1.0f + 3.2f * octDiff * octDiff);
                    totalGainDb += band.gainDb * weight;
                }
                else if (b == 3) // Band 3: Bright / Sand (6.0 kHz High-Shelf, node shown at 7.5 kHz)
                {
                    const float shelfCorner = 6000.0f;
                    if (f >= shelfCorner)
                    {
                        totalGainDb += band.gainDb;
                    }
                    else
                    {
                        float octDiff = std::log2(shelfCorner / std::max(1.0f, f));
                        float weight = 1.0f / (1.0f + 2.5f * octDiff * octDiff);
                        totalGainDb += band.gainDb * weight;
                    }
                }
                else if (b == 4) // Band 4: Air (12.0 kHz High-Shelf across all modes, 0..+6 dB)
                {
                    if (f >= band.freqHz)
                    {
                        totalGainDb += band.gainDb;
                    }
                    else
                    {
                        float octDiff = std::log2(band.freqHz / std::max(1.0f, f));
                        float weight = 1.0f / (1.0f + 2.5f * octDiff * octDiff);
                        totalGainDb += band.gainDb * weight;
                    }
                }
                else if (b == 5) // Band 5: De-Esser (Split-Band Dynamic Bell Dip 6.5-11 kHz @ 8.2 kHz)
                {
                    float octDiff = std::abs(std::log2(f / std::max(1.0f, band.freqHz)));
                    float weight = 1.0f / (1.0f + 3.8f * octDiff * octDiff);
                    totalGainDb += band.gainDb * weight;
                }
            }

            // Low Cut / HPF 18 dB/oct steep slope below hpfFreq
            if (f < hpfFreq)
            {
                float octBelow = std::log2(hpfFreq / f);
                totalGainDb -= octBelow * 18.0f;
            }

            // High Cut 18 dB/oct steep slope above highCutFreq
            if (f > highCutFreq)
            {
                float octAbove = std::log2(f / highCutFreq);
                totalGainDb -= octAbove * 18.0f;
            }

            float clampedGain = std::clamp(totalGainDb, -18.0f, 18.0f);
            float y = plotArea.getY() + gainToY(clampedGain, plotArea.getHeight());

            if (i == 0)
            {
                curvePath.startNewSubPath(x, y);
                fillPath.startNewSubPath(x, plotArea.getY() + gainToY(0.0f, plotArea.getHeight()));
                fillPath.lineTo(x, y);
            }
            else
            {
                curvePath.lineTo(x, y);
                fillPath.lineTo(x, y);
            }
        }

        fillPath.lineTo(plotArea.getRight(), plotArea.getY() + gainToY(0.0f, plotArea.getHeight()));
        fillPath.closeSubPath();

        // Gradient Fill
        juce::ColourGradient fillGrad(Colors::neonCyan.withAlpha(0.20f), plotArea.getCentreX(), plotArea.getY(),
                                     Colors::neonCyan.withAlpha(0.02f), plotArea.getCentreX(), plotArea.getBottom(), false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillPath);

        // Glowing EQ Stroke
        g.setColour(Colors::neonCyan);
        g.strokePath(curvePath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved));

        // 3. Interactive Node Handles with Halo (5 Parametric & De-Esser Bands)
        for (const auto& band : eqBands)
        {
            float nx = plotArea.getX() + freqToX(band.freqHz, plotArea.getWidth());
            float ny = plotArea.getY() + gainToY(band.gainDb, plotArea.getHeight());

            // Halo glow
            g.setColour(band.nodeColor.withAlpha(0.40f));
            g.fillEllipse(nx - 10.0f, ny - 10.0f, 20.0f, 20.0f);

            // Core
            g.setColour(band.nodeColor);
            g.fillEllipse(nx - 5.5f, ny - 5.5f, 11.0f, 11.0f);

            // Center white dot
            g.setColour(juce::Colours::white);
            g.fillEllipse(nx - 2.0f, ny - 2.0f, 4.0f, 4.0f);
        }
    }
    else if (currentMode == VisualizerMode::Saturation)
    {
        // Saturation Dual Waveform Display (from DrumFIX Kick SAT)
        const float left = plotArea.getX();
        const float right = plotArea.getRight();
        const float top = plotArea.getY();
        const float bottom = plotArea.getBottom();
        const float height = plotArea.getHeight();
        const float centreY = top + height * 0.5f;

        // dB Grid Lines
        const float dbLevels[] = { 0.0f, -3.0f, -6.0f, -9.0f, -12.0f, -15.0f, -18.0f };
        g.setFont(getUnifiedFont(10.0f, true));

        for (float db : dbLevels)
        {
            float norm = (db - (-18.0f)) / 18.0f;
            float ly = bottom - norm * height;

            g.setColour(juce::Colour(0xff152531));
            g.drawLine(left, ly, right, ly, 1.0f);

            g.setColour(juce::Colour(0xff4a7280));
            g.drawText(juce::String((int)db) + " dB", 2, (int)ly - 6, (int)padX - 4, 12, juce::Justification::right);
            g.drawText(juce::String((int)db) + " dB", (int)right + 4, (int)ly - 6, (int)padX, 12, juce::Justification::left);
        }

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

        // Saturation amplitude expansion: visually gains prominent amplitude as Drive increases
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
    else if (currentMode == VisualizerMode::Dynamics)
    {
        // Dynamics dB levels
        const float dbLevels[] = { 0.0f, -3.0f, -6.0f, -9.0f, -12.0f, -15.0f, -18.0f };
        g.setFont(getUnifiedFont(10.0f, true));

        for (float db : dbLevels)
        {
            float norm = (db - (-18.0f)) / 18.0f;
            float ly = plotArea.getBottom() - norm * plotArea.getHeight();

            g.setColour(juce::Colour(0xff152531));
            g.drawLine(plotArea.getX(), ly, plotArea.getRight(), ly, 1.0f);

            g.setColour(juce::Colour(0xff4a7280));
            g.drawText(juce::String((int)db) + " dB", 2, (int)ly - 6, (int)padX - 4, 12, juce::Justification::right);
            g.drawText(juce::String((int)db) + " dB", (int)plotArea.getRight() + 4, (int)ly - 6, (int)padX, 12, juce::Justification::left);
        }

        // Rolling Compression History (matching DrumFIX)
        const float left = plotArea.getX();
        const float right = plotArea.getRight();
        const float top = plotArea.getY();
        const float bottom = plotArea.getBottom();
        const float graphW = plotArea.getWidth();
        const float graphH = plotArea.getHeight();

        juce::Path inPeakPath;
        juce::Path outPeakPath;
        juce::Path outFillPath;

        for (int i = 0; i < dynHistorySize; ++i)
        {
            int idx = (dynHistoryWritePos + i) % dynHistorySize;
            float inDb = dynInPeakHistory[(size_t)idx];
            float outDb = dynOutPeakHistory[(size_t)idx];

            float normIn = juce::jlimit(0.0f, 1.0f, (inDb + 18.0f) / 18.0f);
            float normOut = juce::jlimit(0.0f, 1.0f, (outDb + 18.0f) / 18.0f);

            float x = left + ((float)i / (float)(dynHistorySize - 1)) * graphW;
            float yIn = juce::jlimit(top, bottom, bottom - normIn * graphH);
            float yOut = juce::jlimit(top, bottom, bottom - normOut * graphH);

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

        // Fill compressed waveform in glowing Crimson
        juce::ColourGradient outGrad(juce::Colour(0x55ff2a4d), left, top,
                                    juce::Colour(0x06ff2a4d), left, bottom, false);
        g.setGradientFill(outGrad);
        g.fillPath(outFillPath);

        g.setColour(juce::Colour(0xffff4757));
        g.strokePath(outPeakPath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved));

        g.setColour(juce::Colour(0x88ff7799));
        g.strokePath(inPeakPath, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved));

        // Rolling GR curve in Amber dipping from top
        juce::Path grPath;
        juce::Path grFill;

        for (int i = 0; i < dynHistorySize; ++i)
        {
            int idx = (dynHistoryWritePos + i) % dynHistorySize;
            float grVal = dynGrHistory[(size_t)idx];
            float norm = juce::jlimit(0.0f, 1.0f, grVal / 18.0f);
            float x = left + ((float)i / (float)(dynHistorySize - 1)) * graphW;
            float y = juce::jlimit(top, bottom, top + norm * graphH);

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

        juce::ColourGradient grGrad(juce::Colour(0x50ffaa00), left, top,
                                    juce::Colour(0x06ff5500), left, bottom, false);
        g.setGradientFill(grGrad);
        g.fillPath(grFill);

        g.setColour(juce::Colour(0xffffaa00));
        g.strokePath(grPath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved));

        // Oscilloscope trace overlay
        const int usableWave = scopeSize - 40;
        float waveCenterY = top + graphH * 0.50f;
        float maxAmp = graphH * 0.38f;

        juce::Path oscPath;
        for (int i = 0; i < usableWave; ++i)
        {
            float x = left + ((float)i / (float)(usableWave - 1)) * graphW;
            float y = juce::jlimit(top + 2.0f, bottom - 2.0f, waveCenterY - displayWaveform[(size_t)i] * maxAmp);
            if (i == 0) oscPath.startNewSubPath(x, y);
            else oscPath.lineTo(x, y);
        }
        g.setColour(juce::Colour(0xffe8fff5).withAlpha(0.65f));
        g.strokePath(oscPath, juce::PathStrokeType(1.3f, juce::PathStrokeType::curved));
    }
    else // Start or Space Mode: Stage panorama guide + Live Oscilloscope
    {
        const float midX = plotArea.getCentreX();
        const float top = plotArea.getY();
        const float bottom = plotArea.getBottom();
        const float graphW = plotArea.getWidth();
        const float graphH = plotArea.getHeight();

        // Stage Panorama Arc (Center lead vs wide backing)
        float stageSpan = std::min(graphW * 0.68f, 620.0f);
        float stageLeft = midX - stageSpan * 0.5f;
        float stageRight = midX + stageSpan * 0.5f;
        float stageY = bottom - 32.0f;

        g.setColour(juce::Colour(0x2400e5ff));
        g.drawEllipse(stageLeft, top + 15.0f, stageSpan, graphH * 1.48f, 1.2f);

        g.setColour(juce::Colour(0x28223244));
        g.drawLine(midX, top + 10.0f, midX, bottom - 6.0f, 1.0f);

        g.setFont(getUnifiedFont(10.0f, true));
        g.setColour(Colors::textMuted.withAlpha(0.6f));
        g.drawText("100% L", (int)stageLeft - 48, (int)stageY + 4, 46, 14, juce::Justification::centredRight);
        g.drawText(currentLanguage == 0 ? VOCALFIX_STR("ЦЕНТР") : "CENTER", (int)midX - 35, (int)stageY + 16, 70, 14, juce::Justification::centred);
        g.drawText("100% R", (int)stageRight + 2, (int)stageY + 4, 46, 14, juce::Justification::centredLeft);

        // Center Vocal Focus Halo
        g.setColour(Colors::neonCyan.withAlpha(0.35f));
        g.fillEllipse(midX - 12.0f, stageY - 11.0f, 24.0f, 24.0f);
        g.setColour(Colors::neonCyan);
        g.fillEllipse(midX - 6.0f, stageY - 5.0f, 12.0f, 12.0f);
        g.setColour(juce::Colours::white);
        g.fillEllipse(midX - 2.5f, stageY - 1.5f, 5.0f, 5.0f);

        // Live Audio Waveform with Neon Cyan Glow
        const int usableWave = scopeSize - 40;
        float waveCenterY = top + graphH * 0.44f;
        float maxAmp = graphH * 0.38f;

        juce::Path outPath;
        for (int i = 0; i < usableWave; ++i)
        {
            float x = plotArea.getX() + ((float)i / (float)(usableWave - 1)) * graphW;
            float y = juce::jlimit(top + 2.0f, bottom - 2.0f, waveCenterY - displayWaveform[(size_t)i] * maxAmp);
            if (i == 0) outPath.startNewSubPath(x, y);
            else outPath.lineTo(x, y);
        }

        g.setColour(juce::Colour(0xff00d4ff).withAlpha(0.35f));
        g.strokePath(outPath, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0xffe8fff5).withAlpha(0.85f));
        g.strokePath(outPath, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void VisualizerComponent::resized()
{
}

void VisualizerComponent::mouseDown(const juce::MouseEvent& e)
{
    if (currentMode != VisualizerMode::Equalizer) return;

    auto plotArea = getLocalBounds().toFloat().reduced(36.0f, 16.0f);
    for (int i = 0; i < (int)eqBands.size(); ++i)
    {
        float nx = plotArea.getX() + freqToX(eqBands[(size_t)i].freqHz, plotArea.getWidth());
        float ny = plotArea.getY() + gainToY(eqBands[(size_t)i].gainDb, plotArea.getHeight());
        if (e.position.getDistanceFrom({ nx, ny }) <= 18.0f)
        {
            draggingBandIndex = i;
            break;
        }
    }
}

void VisualizerComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (currentMode != VisualizerMode::Equalizer || draggingBandIndex < 0 || draggingBandIndex >= (int)eqBands.size()) return;

    auto plotArea = getLocalBounds().toFloat().reduced(36.0f, 16.0f);
    float newGain = yToGain(e.position.y - plotArea.getY(), plotArea.getHeight());
    float newFreq = xToFreq(e.position.x - plotArea.getX(), plotArea.getWidth());

    if (draggingBandIndex == 0) // Mud (-5 to 0 dB)
        newGain = std::clamp(newGain, -5.0f, 0.0f);
    else if (draggingBandIndex == 3) // Bright / Sand shelf (0 to +4.5 dB)
        newGain = std::clamp(newGain, 0.0f, 4.5f);
    else if (draggingBandIndex == 4) // Air 12 kHz (0 to +6.0 dB)
        newGain = std::clamp(newGain, 0.0f, 6.0f);
    else if (draggingBandIndex == 5) // De-Esser (-9 to 0 dB)
        newGain = std::clamp(newGain, -9.0f, 0.0f);
    else // Forward, Clarity (0 to +4 dB)
        newGain = std::clamp(newGain, 0.0f, 4.0f);

    eqBands[(size_t)draggingBandIndex].gainDb = newGain;

    if (onEQNodeDragged)
        onEQNodeDragged(draggingBandIndex, newGain, newFreq);

    repaint();
}

void VisualizerComponent::mouseUp(const juce::MouseEvent&)
{
    draggingBandIndex = -1;
}

} // namespace VocalFixUI
