#include "VisualizerComponent.h"
#include <cmath>

namespace OthersFixUI
{

VisualizerComponent::VisualizerComponent()
{
    rawWaveform.resize(scopeSize, 0.0f);
    displayWaveform.resize(scopeSize, 0.0f);

    dynInPeakHistory.resize(dynHistorySize, -60.0f);
    dynOutPeakHistory.resize(dynHistorySize, -60.0f);
    dynGrHistory.resize(dynHistorySize, 0.0f);

    // 5 EQ bands for OthersFIX
    eqBands = {
        { 100.0f,   0.0f, Colors::accentOrange, "100Hz" },
        { 400.0f,  -2.5f, Colors::accentAmber,  "400Hz" },
        { 1200.0f,  0.0f, Colors::accentGreen,  "1.2kHz" },
        { 4000.0f,  0.0f, Colors::accentCyan,   "4kHz" },
        { 15000.0f, 0.0f, Colors::accentPurple, "15kHz" }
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

void VisualizerComponent::setTelemetry(float compGR, bool vocalDuck, bool snareDuck)
{
    tCompGR = compGR;
    tVocalDuck = vocalDuck;
    tSnareDuck = snareDuck;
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
    const float minDb = -24.0f;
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
    const float minDb = -24.0f;
    const float maxDb = 18.0f;
    float norm = 1.0f - std::clamp(y / height, 0.0f, 1.0f);
    return minDb + norm * (maxDb - minDb);
}

void VisualizerComponent::timerCallback()
{
    // Stabilized waveform trigger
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

    // Compression history
    float inPeak = 0.0001f;
    for (int i = 0; i < usableWave; ++i)
        inPeak = std::max(inPeak, std::abs(displayWaveform[(size_t)i]));

    dynPeakHoldIn = std::max(inPeak, dynPeakHoldIn * 0.88f);
    float outPeak = inPeak * std::pow(10.0f, -tCompGR * 0.05f);
    dynPeakHoldOut = std::max(outPeak, dynPeakHoldOut * 0.88f);

    float inDb = juce::Decibels::gainToDecibels(dynPeakHoldIn, -60.0f);
    float outDb = juce::Decibels::gainToDecibels(dynPeakHoldOut, -60.0f);

    dynInPeakHistory[(size_t)dynHistoryWritePos] = inDb;
    dynOutPeakHistory[(size_t)dynHistoryWritePos] = outDb;
    dynGrHistory[(size_t)dynHistoryWritePos] = tCompGR;
    dynHistoryWritePos = (dynHistoryWritePos + 1) % dynHistorySize;

    repaint();
}

void VisualizerComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark Display Background
    g.setColour(Colors::displayBg);
    g.fillRoundedRectangle(bounds, 8.0f);

    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, 1.0f);

    const float padX = 36.0f;
    const float padY = 16.0f;
    auto plotArea = bounds.reduced(padX, padY);

    if (currentMode == VisualizerMode::Equalizer)
    {
        // Frequency Grid Lines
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

        // Draw EQ curve (Mathematical Transfer Functions matching DrumFIX)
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
                if (b == 0) // Band 0: Low Cut HPF (80..160 Hz, 18 dB/oct)
                {
                    if (f < band.freqHz)
                    {
                        float octBelow = std::log2(band.freqHz / std::max(10.0f, f));
                        totalGainDb -= octBelow * 18.0f;
                    }
                }
                else if (b == 1) // Band 1: De-Mud Bell at 400 Hz (Q=1.4)
                {
                    float octDiff = std::abs(std::log2(f / std::max(1.0f, band.freqHz)));
                    float weight = 1.0f / (1.0f + 2.1f * octDiff * octDiff);
                    totalGainDb += band.gainDb * weight;
                }
                else if (b == 2) // Band 2: Vocal Duck at 1.2 kHz (Q=2.0)
                {
                    if (tVocalDuck)
                    {
                        float octDiff = std::abs(std::log2(f / 1200.0f));
                        float weight = 1.0f / (1.0f + 4.0f * octDiff * octDiff);
                        totalGainDb += -2.5f * weight;
                    }
                }
                else if (b == 3) // Band 3: Snare Duck at 4.0 kHz (Q=2.5)
                {
                    if (tSnareDuck)
                    {
                        float octDiff = std::abs(std::log2(f / 4000.0f));
                        float weight = 1.0f / (1.0f + 6.25f * octDiff * octDiff);
                        totalGainDb += -3.0f * weight;
                    }
                }
                else if (b == 4) // Band 4: High Cut LPF (18 dB/oct)
                {
                    if (f > band.freqHz)
                    {
                        float octAbove = std::log2(f / band.freqHz);
                        totalGainDb -= octAbove * 18.0f;
                    }
                }
            }

            float clampedGain = std::clamp(totalGainDb, -24.0f, 18.0f);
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

        juce::ColourGradient fillGrad(Colors::neonCyan.withAlpha(0.20f), plotArea.getCentreX(), plotArea.getY(),
                                     Colors::neonCyan.withAlpha(0.02f), plotArea.getCentreX(), plotArea.getBottom(), false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillPath);

        g.setColour(Colors::neonCyan);
        g.strokePath(curvePath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved));

        // Interactive Node Handles
        for (const auto& band : eqBands)
        {
            float nx = plotArea.getX() + freqToX(band.freqHz, plotArea.getWidth());
            float ny = plotArea.getY() + gainToY(band.gainDb, plotArea.getHeight());

            g.setColour(band.nodeColor.withAlpha(0.40f));
            g.fillEllipse(nx - 10.0f, ny - 10.0f, 20.0f, 20.0f);

            g.setColour(band.nodeColor);
            g.fillEllipse(nx - 5.5f, ny - 5.5f, 11.0f, 11.0f);

            g.setColour(juce::Colours::white);
            g.fillEllipse(nx - 2.0f, ny - 2.0f, 4.0f, 4.0f);
        }
    }
    else if (currentMode == VisualizerMode::Comp)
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

        // Sidechain Ducking Active Badge
        if (tVocalDuck || tSnareDuck)
        {
            juce::String duckText = tVocalDuck ? (currentLanguage == 0 ? OTHERSFIX_STR("ВОКАЛ ДАКИНГ АКТИВЕН") : "VOCAL DUCKING ACTIVE")
                                               : (currentLanguage == 0 ? OTHERSFIX_STR("СНЕЙР ДАКИНГ АКТИВЕН") : "SNARE DUCKING ACTIVE");
            int badgeW = 160;
            int badgeH = 18;
            float badgeX = right - badgeW - 8.0f;
            float badgeY = top + 8.0f;
            g.setColour(juce::Colour(0xd0101317));
            g.fillRoundedRectangle(badgeX, badgeY, (float)badgeW, (float)badgeH, 4.0f);
            g.setColour(Colors::neonCyan.withAlpha(0.7f));
            g.drawRoundedRectangle(badgeX, badgeY, (float)badgeW, (float)badgeH, 4.0f, 1.0f);
            g.setFont(getUnifiedFont(10.5f, true));
            g.setColour(Colors::neonCyan);
            g.drawText(duckText, (int)badgeX, (int)badgeY, badgeW, badgeH, juce::Justification::centred);
        }
    }
    else // Style Mode: Stage panorama arc with instrument placement in mix
    {
        const float midX = plotArea.getCentreX();
        const float top = plotArea.getY();
        const float bottom = plotArea.getBottom();
        const float graphW = plotArea.getWidth();
        const float graphH = plotArea.getHeight();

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
        g.drawText(currentLanguage == 0 ? OTHERSFIX_STR("ЦЕНТР") : "CENTER", (int)midX - 35, (int)stageY + 16, 70, 14, juce::Justification::centred);
        g.drawText("100% R", (int)stageRight + 2, (int)stageY + 4, 46, 14, juce::Justification::centredLeft);

        // Niche positions: Bed 65% L/R
        float nicheLeftX = midX - 0.65f * (stageSpan * 0.5f);
        float nicheRightX = midX + 0.65f * (stageSpan * 0.5f);

        // Glowing brackets
        g.setColour(Colors::neonCyan.withAlpha(0.15f));
        g.fillRoundedRectangle(nicheLeftX - 12.0f, stageY - 12.0f, (nicheRightX - nicheLeftX) + 24.0f, 26.0f, 5.0f);
        g.setColour(Colors::neonCyan.withAlpha(0.60f));
        g.drawRoundedRectangle(nicheLeftX - 12.0f, stageY - 12.0f, (nicheRightX - nicheLeftX) + 24.0f, 26.0f, 5.0f, 1.2f);

        // Active node beacon
        g.setColour(Colors::accentAmber.withAlpha(0.40f));
        g.fillEllipse(nicheLeftX - 10.0f, stageY - 10.0f, 20.0f, 20.0f);
        g.setColour(Colors::accentAmber);
        g.fillEllipse(nicheLeftX - 5.0f, stageY - 5.0f, 10.0f, 10.0f);

        g.setColour(Colors::accentAmber.withAlpha(0.40f));
        g.fillEllipse(nicheRightX - 10.0f, stageY - 10.0f, 20.0f, 20.0f);
        g.setColour(Colors::accentAmber);
        g.fillEllipse(nicheRightX - 5.0f, stageY - 5.0f, 10.0f, 10.0f);

        // Live Audio Waveform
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
        if (e.position.getDistanceFrom({ nx, ny }) <= 16.0f)
        {
            draggingBandIndex = i;
            break;
        }
    }
}

void VisualizerComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (currentMode != VisualizerMode::Equalizer || draggingBandIndex < 0) return;

    auto plotArea = getLocalBounds().toFloat().reduced(36.0f, 16.0f);
    float newGain = yToGain(e.position.y - plotArea.getY(), plotArea.getHeight());
    float newFreq = xToFreq(e.position.x - plotArea.getX(), plotArea.getWidth());

    if (draggingBandIndex == 0) // Low Cut HPF
    {
        newFreq = std::clamp(newFreq, 80.0f, 160.0f);
        eqBands[(size_t)draggingBandIndex].freqHz = newFreq;
        eqBands[(size_t)draggingBandIndex].gainDb = 0.0f;
    }
    else if (draggingBandIndex == 1) // De-Mud Bell
    {
        newGain = std::clamp(newGain, -24.0f, 0.0f);
        eqBands[(size_t)draggingBandIndex].gainDb = newGain;
    }
    else if (draggingBandIndex == 4) // High Cut LPF
    {
        newFreq = std::clamp(newFreq, 10500.0f, 16000.0f);
        eqBands[(size_t)draggingBandIndex].freqHz = newFreq;
        eqBands[(size_t)draggingBandIndex].gainDb = 0.0f;
    }

    if (onEQNodeDragged)
        onEQNodeDragged(draggingBandIndex, newGain, newFreq);

    repaint();
}

void VisualizerComponent::mouseUp(const juce::MouseEvent&)
{
    draggingBandIndex = -1;
}

} // namespace OthersFixUI
