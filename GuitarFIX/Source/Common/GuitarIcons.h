#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace GuitarFixUI
{

/**
 * GuitarIcons: Vector Guitar Instrument Pictograms for GuitarFIX ecosystem.
 * Renders crisp, scalable, studio-grade icons representing each guitar element.
 */
class GuitarIcons
{
public:
    // 1. BASS (Electric bass guitar: long neck, 4 tuning pegs, split pickup, bridge)
    static void drawBassIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col)
    {
        g.setColour(col);
        float cx = r.getCentreX();
        float cy = r.getCentreY();
        float w = r.getWidth() * 0.85f;
        float h = r.getHeight() * 0.85f;

        // Bass guitar body (offset contoured lower bout)
        juce::Path body;
        float bx = cx - w * 0.28f;
        float by = cy + h * 0.05f;
        float bw = w * 0.58f;
        float bh = h * 0.44f;
        body.addRoundedRectangle(bx - bw * 0.5f, by - bh * 0.5f, bw, bh, 5.0f);
        g.strokePath(body, juce::PathStrokeType(1.6f));

        // Long Neck extending upper-right
        float neckW = 3.5f;
        float neckLen = h * 0.52f;
        float neckX = cx + 2.0f;
        float neckY = cy - 2.0f;
        g.drawLine(neckX, neckY, neckX + neckLen * 0.707f, neckY - neckLen * 0.707f, neckW);

        // Headstock with 4 tuning pegs (2 on top, 2 on bottom)
        float hx = neckX + neckLen * 0.707f;
        float hy = neckY - neckLen * 0.707f;
        g.fillEllipse(hx - 2.0f, hy - 4.0f, 6.0f, 6.0f);
        g.fillEllipse(hx + 3.0f, hy - 1.0f, 4.0f, 4.0f);
        g.fillEllipse(hx - 4.0f, hy - 6.0f, 3.5f, 3.5f);
        g.fillEllipse(hx + 1.0f, hy - 8.0f, 3.5f, 3.5f);

        // Split P-Bass Pickup Coils on Body
        g.fillRoundedRectangle(bx - 6.0f, by - 4.0f, 6.0f, 3.5f, 1.0f);
        g.fillRoundedRectangle(bx - 2.0f, by,        6.0f, 3.5f, 1.0f);

        // Bass Bridge
        g.fillRect(bx - 8.0f, by + 6.0f, 10.0f, 2.5f);
    }

    // 2. AC GTR (Acoustic Dreadnought guitar with center soundhole & rosette)
    static void drawAcGtrIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col)
    {
        g.setColour(col);
        float cx = r.getCentreX();
        float cy = r.getCentreY();
        float w = r.getWidth() * 0.82f;
        float h = r.getHeight() * 0.85f;

        // Acoustic guitar body hourglass silhouette
        juce::Path body;
        float topBoutW = w * 0.50f;
        float waistW   = w * 0.38f;
        float botBoutW = w * 0.62f;
        float bodyTop  = cy - h * 0.15f;
        float bodyBot  = cy + h * 0.44f;
        float waistY   = cy + h * 0.10f;

        body.startNewSubPath(cx - topBoutW * 0.5f, bodyTop);
        body.quadraticTo(cx - topBoutW * 0.6f, (bodyTop + waistY) * 0.5f, cx - waistW * 0.5f, waistY);
        body.quadraticTo(cx - botBoutW * 0.65f, (waistY + bodyBot) * 0.5f, cx - botBoutW * 0.5f, bodyBot);
        body.quadraticTo(cx, bodyBot + 3.0f, cx + botBoutW * 0.5f, bodyBot);
        body.quadraticTo(cx + botBoutW * 0.65f, (waistY + bodyBot) * 0.5f, cx + waistW * 0.5f, waistY);
        body.quadraticTo(cx + topBoutW * 0.6f, (bodyTop + waistY) * 0.5f, cx + topBoutW * 0.5f, bodyTop);
        body.closeSubPath();
        g.strokePath(body, juce::PathStrokeType(1.6f));

        // Soundhole & Rosette
        float holeY = cy + h * 0.06f;
        g.drawEllipse(cx - 4.5f, holeY - 4.5f, 9.0f, 9.0f, 1.2f);
        g.drawEllipse(cx - 6.5f, holeY - 6.5f, 13.0f, 13.0f, 0.8f);

        // Acoustic Bridge
        g.fillRoundedRectangle(cx - 7.0f, cy + h * 0.28f, 14.0f, 3.0f, 1.0f);

        // Neck extending upwards
        g.drawLine(cx, bodyTop, cx, cy - h * 0.42f, 3.0f);
        // Headstock
        g.fillRoundedRectangle(cx - 3.5f, cy - h * 0.48f, 7.0f, 6.0f, 1.5f);
    }

    // 3. RHY DIST (Electric rhythm solid-body guitar with dual humbuckers)
    static void drawRhyDistIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col)
    {
        g.setColour(col);
        float cx = r.getCentreX();
        float cy = r.getCentreY();
        float w = r.getWidth() * 0.85f;
        float h = r.getHeight() * 0.85f;

        // Double cutaway electric body
        juce::Path body;
        float bx = cx - w * 0.10f;
        float by = cy + h * 0.12f;
        float bw = w * 0.55f;
        float bh = h * 0.42f;

        body.addRoundedRectangle(bx - bw * 0.5f, by - bh * 0.5f, bw, bh, 6.0f);
        g.strokePath(body, juce::PathStrokeType(1.6f));

        // Cutaway horns
        g.drawLine(bx - bw * 0.4f, by - bh * 0.5f, bx - bw * 0.48f, by - bh * 0.72f, 2.0f);
        g.drawLine(bx + bw * 0.3f, by - bh * 0.5f, bx + bw * 0.38f, by - bh * 0.65f, 2.0f);

        // Dual Humbucker pickups
        g.drawRoundedRectangle(bx - 6.5f, by - 8.0f, 13.0f, 4.5f, 1.0f, 1.2f);
        g.drawRoundedRectangle(bx - 6.5f, by - 1.0f, 13.0f, 4.5f, 1.0f, 1.2f);

        // Tune-o-matic bridge & stopbar
        g.fillRect(bx - 7.0f, by + 6.0f, 14.0f, 2.0f);
        g.fillRect(bx - 5.5f, by + 10.0f, 11.0f, 2.0f);

        // Neck
        g.drawLine(bx, by - bh * 0.5f, cx + w * 0.35f, cy - h * 0.42f, 3.2f);
    }

    // 4. LEAD DIST (Sharp aggressive shred guitar with lightning transient)
    static void drawLeadDistIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col)
    {
        g.setColour(col);
        float cx = r.getCentreX();
        float cy = r.getCentreY();
        float w = r.getWidth() * 0.85f;
        float h = r.getHeight() * 0.85f;

        // Aggressive pointed body shape (Flying V / Explorer / RG hybrid)
        juce::Path body;
        body.startNewSubPath(cx - w * 0.38f, cy + h * 0.40f);
        body.lineTo(cx - w * 0.15f, cy + h * 0.05f);
        body.lineTo(cx + w * 0.05f, cy + h * 0.38f);
        body.lineTo(cx + w * 0.30f, cy + h * 0.08f);
        body.lineTo(cx + w * 0.12f, cy - h * 0.12f);
        body.lineTo(cx - w * 0.18f, cy - h * 0.10f);
        body.closeSubPath();
        g.strokePath(body, juce::PathStrokeType(1.6f));

        // High fretboard neck pointing top-right
        g.drawLine(cx + w * 0.05f, cy - h * 0.05f, cx + w * 0.38f, cy - h * 0.44f, 3.0f);

        // Lightning bolt icon across face (high lead energy)
        juce::Path bolt;
        bolt.startNewSubPath(cx - w * 0.12f, cy - h * 0.02f);
        bolt.lineTo(cx - w * 0.04f, cy + h * 0.10f);
        bolt.lineTo(cx - w * 0.10f, cy + h * 0.12f);
        bolt.lineTo(cx - w * 0.02f, cy + h * 0.26f);
        g.strokePath(bolt, juce::PathStrokeType(1.8f));
    }

    // 5. AC BUS (Acoustic Group Bus: dual acoustic silhouettes + stereo acoustic field)
    static void drawAcBusIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col)
    {
        g.setColour(col);
        float cx = r.getCentreX();
        float cy = r.getCentreY();
        float w = r.getWidth() * 0.85f;
        float h = r.getHeight() * 0.80f;

        // Left acoustic body
        juce::Rectangle<float> ac1(cx - w * 0.46f, cy - h * 0.35f, w * 0.36f, h * 0.70f);
        g.drawRoundedRectangle(ac1, 3.5f, 1.4f);
        g.drawEllipse(ac1.getCentreX() - 3.0f, ac1.getCentreY() - 3.0f, 6.0f, 6.0f, 1.0f);

        // Right acoustic body
        juce::Rectangle<float> ac2(cx + w * 0.10f, cy - h * 0.35f, w * 0.36f, h * 0.70f);
        g.drawRoundedRectangle(ac2, 3.5f, 1.4f);
        g.drawEllipse(ac2.getCentreX() - 3.0f, ac2.getCentreY() - 3.0f, 6.0f, 6.0f, 1.0f);

        // Center stereo acoustic resonance bridge waves
        g.drawEllipse(cx - 3.0f, cy - 3.0f, 6.0f, 6.0f, 1.2f);
        g.drawLine(ac1.getRight() + 1.0f, cy, ac2.getX() - 1.0f, cy, 1.4f);
    }

    // 6. DIST BUS (High-Gain Distortion Master Bus: Amp Head + 4x12 Speaker Cabinet)
    static void drawDistBusIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col)
    {
        g.setColour(col);
        float cx = r.getCentreX();
        float cy = r.getCentreY();
        float w = r.getWidth() * 0.85f;
        float h = r.getHeight() * 0.85f;

        // Upper Amp Head Unit
        float headW = w * 0.82f;
        float headH = h * 0.32f;
        float headX = cx - headW * 0.5f;
        float headY = cy - h * 0.44f;
        juce::Rectangle<float> ampHead(headX, headY, headW, headH);
        g.drawRoundedRectangle(ampHead, 2.5f, 1.4f);

        // Amp Head Controls (row of 4 small knobs + power switch)
        float knobStep = headW / 6.0f;
        for (int i = 1; i <= 4; ++i)
        {
            float kx = headX + (float)i * knobStep;
            g.fillEllipse(kx - 1.8f, headY + headH * 0.5f - 1.8f, 3.6f, 3.6f);
        }
        g.fillRect(headX + 5.0f * knobStep - 2.0f, headY + headH * 0.5f - 2.0f, 4.0f, 4.0f);

        // Lower 4x12 Speaker Cabinet
        float cabW = w * 0.88f;
        float cabH = h * 0.54f;
        float cabX = cx - cabW * 0.5f;
        float cabY = headY + headH + 2.0f;
        juce::Rectangle<float> cab(cabX, cabY, cabW, cabH);
        g.drawRoundedRectangle(cab, 3.0f, 1.6f);

        // 4 Speaker Cones inside Cabinet
        float spkR = std::min(cabW, cabH) * 0.18f;
        float spkX1 = cabX + cabW * 0.30f;
        float spkX2 = cabX + cabW * 0.70f;
        float spkY1 = cabY + cabH * 0.30f;
        float spkY2 = cabY + cabH * 0.70f;

        g.drawEllipse(spkX1 - spkR, spkY1 - spkR, spkR * 2.0f, spkR * 2.0f, 1.1f);
        g.drawEllipse(spkX2 - spkR, spkY1 - spkR, spkR * 2.0f, spkR * 2.0f, 1.1f);
        g.drawEllipse(spkX1 - spkR, spkY2 - spkR, spkR * 2.0f, spkR * 2.0f, 1.1f);
        g.drawEllipse(spkX2 - spkR, spkY2 - spkR, spkR * 2.0f, spkR * 2.0f, 1.1f);
    }
};

} // namespace GuitarFixUI
