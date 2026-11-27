#include "PluginEditor.h"
#include <cmath>

void PrioraLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, const float rotaryStartAngle,
                                         const float rotaryEndAngle, juce::Slider&)
{
    const float radius = static_cast<float>(juce::jmin(width / 2, height / 2)) - 8.0f;
    const float centreX = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float centreY = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float rx = centreX - radius;
    const float ry = centreY - radius;
    const float rw = radius * 2.0f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    const auto accent = perdezhMode ? juce::Colour(0xffff2233) : juce::Colour(0xff00e5ff);

    // внешнее кольцо фона
    juce::Path bgArc;
    bgArc.addCentredArc(centreX, centreY, radius + 3.0f, radius + 3.0f, 0.0f,
                        rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xff262934));
    g.strokePath(bgArc, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // светящаяся дуга значения
    juce::Path valArc;
    valArc.addCentredArc(centreX, centreY, radius + 3.0f, radius + 3.0f, 0.0f,
                         rotaryStartAngle, angle, true);
    g.setColour(accent.withAlpha(0.28f));
    g.strokePath(valArc, juce::PathStrokeType(9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(accent);
    g.strokePath(valArc, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // корпус крутилки
    juce::ColourGradient knobGrad(juce::Colour(0xff2b2f3c), centreX, ry,
                                  juce::Colour(0xff111319), centreX, ry + rw, false);
    g.setGradientFill(knobGrad);
    g.fillEllipse(rx, ry, rw, rw);

    g.setColour(juce::Colour(0xff42475a));
    g.drawEllipse(rx, ry, rw, rw, 1.5f);

    // указатель
    juce::Path pointer;
    const float pointerLength = radius * 0.62f;
    const float pointerThickness = 3.2f;
    pointer.addRoundedRectangle(-pointerThickness * 0.5f, -radius + 5.0f, pointerThickness, pointerLength, 1.5f);
    pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centreX, centreY));
    g.setColour(accent);
    g.fillPath(pointer);
}

PrioraBassAudioProcessorEditor::PrioraBassAudioProcessorEditor(PrioraBassAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(780, 440);
    setLookAndFeel(&prioraLnf);

    setupKnob(bassSlider, bassLabel, "BASS BOOST");
    setupKnob(subSlider, subLabel, "SUB DEPTH");
    setupKnob(reverbSlider, reverbLabel, "SLOWED REVERB");
    setupKnob(darkSlider, darkLabel, "DARK / MUFFLE");
    setupKnob(outSlider, outLabel, "OUT dB");

    perdezhButton.setClickingTogglesState(true);
    perdezhButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1d1f28));
    perdezhButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffcc1122));
    perdezhButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffd0d4e4));
    perdezhButton.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible(perdezhButton);

    bassAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "bass", bassSlider);
    subAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "sub", subSlider);
    reverbAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "reverb", reverbSlider);
    darkAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "dark", darkSlider);
    outAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "output", outSlider);
    perdezhAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, "perdezh", perdezhButton);

    startTimerHz(60);
}

PrioraBassAudioProcessorEditor::~PrioraBassAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void PrioraBassAudioProcessorEditor::setupKnob(juce::Slider& slider, juce::Label& label, const juce::String& name)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
    slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffe4e8f5));
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(slider);

    label.setText(name, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, juce::Colour(0xff9aa3b8));
    addAndMakeVisible(label);
}

void PrioraBassAudioProcessorEditor::timerCallback()
{
    const float target = audioProcessor.getBassLevel();
    smoothedBass = smoothedBass * 0.72f + target * 0.28f;
    prioraLnf.perdezhMode = perdezhButton.getToggleState();
    repaint();
}

void PrioraBassAudioProcessorEditor::drawLoweredPriora(juce::Graphics& g, juce::Rectangle<float> area, float bass, bool perdezh)
{
    const float cx = area.getCentreX();
    const float groundY = area.getBottom() - 28.0f;

    // тряска подвески от баса
    const float shakeY = -bass * (perdezh ? 9.0f : 4.0f);
    const float shakeX = perdezh ? (std::sin(static_cast<float>(juce::Time::getMillisecondCounter()) * 0.08f) * bass * 5.0f) : 0.0f;

    const auto glowColour = perdezh ? juce::Colour(0xffff1a2b) : juce::Colour(0xff00d8ff);

    // звуковые волны за приорой
    for (int r = 1; r <= 3; ++r)
    {
        float rad = 70.0f + r * 32.0f + bass * 38.0f;
        g.setColour(glowColour.withAlpha(juce::jlimit(0.0f, 0.45f, (0.28f - r * 0.06f) * (0.3f + bass))));
        g.drawEllipse(cx - rad, groundY - 82.0f - rad * 0.52f, rad * 2.0f, rad * 1.05f, 2.0f + bass * 2.5f);
    }

    // асфальт и неон под днищем
    g.setColour(juce::Colour(0xff14161e));
    g.fillRect(area.getX(), groundY, area.getWidth(), 28.0f);
    g.setColour(glowColour.withAlpha(0.35f + bass * 0.45f));
    g.fillEllipse(cx - 135.0f, groundY - 5.0f, 270.0f, 14.0f);

    // колеса утопленные в арках (посадка на пузе)
    g.setColour(juce::Colour(0xff07080a));
    g.fillRoundedRectangle(cx - 122.0f + shakeX * 0.2f, groundY - 38.0f, 38.0f, 40.0f, 6.0f);
    g.fillRoundedRectangle(cx + 84.0f + shakeX * 0.2f, groundY - 38.0f, 38.0f, 40.0f, 6.0f);

    // тень под бампером (клиренс буквально 3 пикселя)
    g.setColour(juce::Colours::black.withAlpha(0.85f));
    g.fillRoundedRectangle(cx - 128.0f, groundY - 6.0f, 256.0f, 10.0f, 4.0f);

    g.saveState();
    g.addTransform(juce::AffineTransform::translation(shakeX, shakeY));

    // крыша и стойки
    juce::Path roof;
    roof.startNewSubPath(cx - 88.0f, groundY - 88.0f);
    roof.lineTo(cx - 66.0f, groundY - 134.0f);
    roof.quadraticTo(cx, groundY - 142.0f, cx + 66.0f, groundY - 134.0f);
    roof.lineTo(cx + 88.0f, groundY - 88.0f);
    roof.closeSubPath();

    juce::ColourGradient bodyGrad(juce::Colour(0xff232732), cx, groundY - 140.0f,
                                  juce::Colour(0xff0d0f14), cx, groundY - 8.0f, false);
    g.setGradientFill(bodyGrad);
    g.fillPath(roof);
    g.setColour(juce::Colour(0xff4a5166));
    g.strokePath(roof, juce::PathStrokeType(1.6f));

    // лобовое стекло (бункер тонировка 5%)
    juce::Path windshield;
    windshield.startNewSubPath(cx - 78.0f, groundY - 90.0f);
    windshield.lineTo(cx - 58.0f, groundY - 128.0f);
    windshield.quadraticTo(cx, groundY - 134.0f, cx + 58.0f, groundY - 128.0f);
    windshield.lineTo(cx + 78.0f, groundY - 90.0f);
    windshield.closeSubPath();
    g.setColour(juce::Colour(0xff050608));
    g.fillPath(windshield);

    // блик на тонировке
    juce::Path glare;
    glare.startNewSubPath(cx - 45.0f, groundY - 126.0f);
    glare.lineTo(cx - 18.0f, groundY - 128.0f);
    glare.lineTo(cx - 42.0f, groundY - 91.0f);
    glare.lineTo(cx - 62.0f, groundY - 91.0f);
    glare.closeSubPath();
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.fillPath(glare);

    // зеркала
    g.setColour(juce::Colour(0xff191c24));
    g.fillRoundedRectangle(cx - 110.0f, groundY - 94.0f, 24.0f, 12.0f, 4.0f);
    g.fillRoundedRectangle(cx + 86.0f, groundY - 94.0f, 24.0f, 12.0f, 4.0f);

    // капот и передняя часть кузова приоры
    juce::Path body;
    body.startNewSubPath(cx - 122.0f, groundY - 56.0f);
    body.lineTo(cx - 102.0f, groundY - 88.0f);
    body.lineTo(cx + 102.0f, groundY - 88.0f);
    body.lineTo(cx + 122.0f, groundY - 56.0f);
    body.lineTo(cx + 128.0f, groundY - 14.0f);
    body.quadraticTo(cx + 128.0f, groundY - 6.0f, cx + 112.0f, groundY - 6.0f);
    body.lineTo(cx - 112.0f, groundY - 6.0f);
    body.quadraticTo(cx - 128.0f, groundY - 6.0f, cx - 128.0f, groundY - 14.0f);
    body.closeSubPath();

    g.setGradientFill(bodyGrad);
    g.fillPath(body);
    g.setColour(juce::Colour(0xff4c5368));
    g.strokePath(body, juce::PathStrokeType(1.8f));

    // ребра жесткости капота
    g.setColour(juce::Colours::white.withAlpha(0.09f));
    g.drawLine(cx - 64.0f, groundY - 87.0f, cx - 50.0f, groundY - 58.0f, 1.4f);
    g.drawLine(cx + 64.0f, groundY - 87.0f, cx + 50.0f, groundY - 58.0f, 1.4f);

    // решетка радиатора приоры (черная сетка)
    juce::Path grille;
    grille.startNewSubPath(cx - 44.0f, groundY - 58.0f);
    grille.lineTo(cx + 44.0f, groundY - 58.0f);
    grille.lineTo(cx + 36.0f, groundY - 38.0f);
    grille.lineTo(cx - 36.0f, groundY - 38.0f);
    grille.closeSubPath();
    g.setColour(juce::Colour(0xff08090c));
    g.fillPath(grille);
    g.setColour(juce::Colour(0xff353b4a));
    g.strokePath(grille, juce::PathStrokeType(1.4f));

    // значок ладьи по центру (стилизованный овал)
    g.setColour(juce::Colour(0xffb5bfd6));
    g.drawEllipse(cx - 11.0f, groundY - 52.0f, 22.0f, 10.0f, 1.4f);

    // фары (злой прищур приоры) + ксенон / красный в пердеже
    const auto lightCol = perdezh ? juce::Colour(0xffff2b3a) : juce::Colour(0xffd8f6ff);
    auto drawHeadlight = [&](bool left)
    {
        float s = left ? -1.0f : 1.0f;
        juce::Path hl;
        hl.startNewSubPath(cx + s * 49.0f, groundY - 41.0f);
        hl.lineTo(cx + s * 108.0f, groundY - 56.0f);
        hl.lineTo(cx + s * 116.0f, groundY - 42.0f);
        hl.lineTo(cx + s * 56.0f, groundY - 34.0f);
        hl.closeSubPath();

        // ореол света
        g.setColour(lightCol.withAlpha(0.28f + bass * 0.45f));
        g.fillEllipse(cx + s * 82.0f - 36.0f, groundY - 46.0f - 20.0f, 72.0f, 40.0f);

        g.setColour(lightCol);
        g.fillPath(hl);
    };
    drawHeadlight(true);
    drawHeadlight(false);

    // нижняя губа бампера и ПТФ (противотуманки)
    g.setColour(juce::Colour(0xff07080a));
    g.fillRoundedRectangle(cx - 72.0f, groundY - 26.0f, 144.0f, 16.0f, 4.0f);

    const auto fogCol = perdezh ? juce::Colour(0xffff3b1f) : juce::Colour(0xffe8fbff);
    g.setColour(fogCol.withAlpha(0.35f + bass * 0.35f));
    g.fillEllipse(cx - 114.0f, groundY - 27.0f, 28.0f, 16.0f);
    g.fillEllipse(cx + 86.0f, groundY - 27.0f, 28.0f, 16.0f);
    g.setColour(fogCol);
    g.fillRoundedRectangle(cx - 106.0f, groundY - 22.0f, 14.0f, 7.0f, 3.0f);
    g.fillRoundedRectangle(cx + 92.0f, groundY - 22.0f, 14.0f, 7.0f, 3.0f);

    // госномер РФ
    g.setColour(juce::Colour(0xfff0f2f7));
    g.fillRoundedRectangle(cx - 38.0f, groundY - 29.0f, 76.0f, 16.0f, 2.0f);
    g.setColour(juce::Colours::black);
    g.drawRoundedRectangle(cx - 38.0f, groundY - 29.0f, 76.0f, 16.0f, 2.0f, 1.0f);
    g.setFont(11.0f);
    g.drawText("B 777 OP 163", static_cast<int>(cx - 38.0f), static_cast<int>(groundY - 29.0f),
               76, 16, juce::Justification::centred);

    g.restoreState();
}

void PrioraBassAudioProcessorEditor::paint(juce::Graphics& g)
{
    const bool perdezh = perdezhButton.getToggleState();

    juce::ColourGradient bg(perdezh ? juce::Colour(0xff24090d) : juce::Colour(0xff10131b),
                            0.0f, 0.0f,
                            juce::Colour(0xff07080c),
                            0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(bg);
    g.fillAll();

    // заголовок сверху
    g.setColour(perdezh ? juce::Colour(0xffff3040) : juce::Colour(0xff00e5ff));
    g.setFont(24.0f);
    g.drawText(perdezh ? "PRIORA BASS // PERDEZH ACTIVE" : "PRIORA BASS // PATSAN EDITION",
               0, 14, getWidth(), 32, juce::Justification::centred);

    // центральная зона для приоры
    auto carArea = juce::Rectangle<float>(200.0f, 65.0f, 380.0f, 285.0f);
    drawLoweredPriora(g, carArea, smoothedBass, perdezh);
}

void PrioraBassAudioProcessorEditor::resized()
{
    const int knobW = 120;
    const int knobH = 120;
    const int labelH = 20;

    // левый бок от приоры
    bassLabel.setBounds(42, 68, knobW, labelH);
    bassSlider.setBounds(42, 88, knobW, knobH);

    subLabel.setBounds(42, 232, knobW, labelH);
    subSlider.setBounds(42, 252, knobW, knobH);

    // правый бок от приоры
    reverbLabel.setBounds(getWidth() - 42 - knobW, 68, knobW, labelH);
    reverbSlider.setBounds(getWidth() - 42 - knobW, 88, knobW, knobH);

    darkLabel.setBounds(getWidth() - 42 - knobW, 232, knobW, labelH);
    darkSlider.setBounds(getWidth() - 42 - knobW, 252, knobW, knobH);

    // снизу по центру кнопка пердежа и громкость
    perdezhButton.setBounds(235, 368, 200, 46);
    outLabel.setBounds(465, 344, 80, 16);
    outSlider.setBounds(465, 358, 80, 74);
}
