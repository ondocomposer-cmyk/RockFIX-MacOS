#include "VisualizerComponent.h"
#include <cmath>

namespace MasterFixUI
{

VisualizerComponent::VisualizerComponent()
{
    waveBuffer.resize(bufferSize, 0.0f);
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
    repaint();
}

void VisualizerComponent::pushSample(float sample)
{
    if (waveBuffer.empty()) return;
    waveBuffer[(size_t)writeIndex] = sample;
    writeIndex = (writeIndex + 1) % bufferSize;
}

void VisualizerComponent::pushBuffer(const float* samples, int numSamples)
{
    if (samples == nullptr || numSamples <= 0 || waveBuffer.empty()) return;
    int step = std::max(1, numSamples / 32);
    for (int i = 0; i < numSamples; i += step)
    {
        waveBuffer[(size_t)writeIndex] = samples[i];
        writeIndex = (writeIndex + 1) % bufferSize;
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

float VisualizerComponent::freqToX(float freqHz, float width) const
{
    float logMin = std::log10(20.0f);
    float logMax = std::log10(20000.0f);
    float norm = (std::log10(std::clamp(freqHz, 20.0f, 20000.0f)) - logMin) / (logMax - logMin);
    return norm * width;
}

float VisualizerComponent::gainToY(float gainDb, float height) const
{
    float norm = (std::clamp(gainDb, -12.0f, 12.0f) - (-12.0f)) / 24.0f;
    return height - norm * height;
}

float VisualizerComponent::yToGain(float y, float height) const
{
    float norm = 1.0f - std::clamp(y / height, 0.0f, 1.0f);
    return -12.0f + norm * 24.0f;
}

void VisualizerComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Recessed rack screen background
    juce::ColourGradient bgGrad(juce::Colour(0xff0c1015), bounds.getCentreX(), bounds.getY(),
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

        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::plain));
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

            // Frequency at this point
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
                        totalGain -= octBelow * 18.0f; // 18dB/oct steep rolloff
                    }
                }
                else if (band.label.containsIgnoreCase("LPF") || band.label.containsIgnoreCase("HIGH CUT"))
                {
                    if (f > band.freqHz)
                    {
                        float octAbove = std::log2(f / band.freqHz);
                        totalGain -= octAbove * 12.0f; // 12dB/oct rolloff
                    }
                }
                else if (band.freqHz >= 9000.0f || band.label.containsIgnoreCase("Air"))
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
                    float qFactor = (band.freqHz >= 250.0f && band.freqHz <= 400.0f) ? 3.0f : 1.4f;
                    float weight = 1.0f / (1.0f + qFactor * octDiff * octDiff);
                    totalGain += band.gainDb * weight;
                }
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
        juce::ColourGradient fillGrad(Colors::neonCyan.withAlpha(0.28f), plotArea.getCentreX(), plotArea.getY(),
                                     juce::Colour(0x0600a0b8), plotArea.getCentreX(), bottomY, false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillPath);

        // Glowing EQ Stroke halo & core line
        g.setColour(Colors::neonCyan.withAlpha(0.35f));
        g.strokePath(curvePath, juce::PathStrokeType(5.0f));

        g.setColour(Colors::cyanBright);
        g.strokePath(curvePath, juce::PathStrokeType(2.5f));

        // Draw Interactive Node Handles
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
    }
    else
    {
        // Waveform / Limiter / Compressor Grid
        const float dbLevels[] = { 0.0f, -3.0f, -6.0f, -9.0f, -12.0f, -15.0f, -18.0f };
        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::plain));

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

        // Draw Waveform Envelope
        juce::Path wavePath;
        juce::Path fillPath;
        const int n = (int)waveBuffer.size();
        float bottomY = plotArea.getBottom();
        bool started = false;

        for (int i = 0; i < n; ++i)
        {
            int idx = (writeIndex + i) % n;
            float sampleVal = std::abs(waveBuffer[(size_t)idx]);
            float px = plotArea.getX() + ((float)i / (float)n) * plotArea.getWidth();
            float py = plotArea.getBottom() - juce::jlimit(0.0f, 1.0f, sampleVal) * plotArea.getHeight();

            if (!started)
            {
                wavePath.startNewSubPath(px, py);
                fillPath.startNewSubPath(px, bottomY);
                fillPath.lineTo(px, py);
                started = true;
            }
            else
            {
                wavePath.lineTo(px, py);
                fillPath.lineTo(px, py);
            }
        }
        fillPath.lineTo(plotArea.getRight(), bottomY);
        fillPath.closeSubPath();

        // Shaded waveform glow
        juce::ColourGradient fillGrad(Colors::neonCyan.withAlpha(0.22f), plotArea.getCentreX(), plotArea.getY(),
                                     juce::Colour(0x0600a0b8), plotArea.getCentreX(), bottomY, false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillPath);

        g.setColour(Colors::neonCyan.withAlpha(0.35f));
        g.strokePath(wavePath, juce::PathStrokeType(4.0f));

        g.setColour(Colors::cyanBright);
        g.strokePath(wavePath, juce::PathStrokeType(1.8f));
    }
}

void VisualizerComponent::resized()
{
}

void VisualizerComponent::mouseDown(const juce::MouseEvent& e)
{
    if (mode != VisualizerMode::Equalizer) return;

    auto bounds = getLocalBounds().toFloat().reduced(36.0f, 16.0f);
    float mx = (float)e.x;
    float my = (float)e.y;

    activeDraggingBand = -1;
    float closestDist = 22.0f;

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

    auto bounds = getLocalBounds().toFloat().reduced(36.0f, 16.0f);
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

} // namespace MasterFixUI
