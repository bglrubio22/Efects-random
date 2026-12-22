#include "JeyBLookAndFeel.h"
#include <cmath>
#include <algorithm>

#if HAS_EMBEDDED_MONTSERRAT
 #include "BinaryData.h"
#endif

namespace jeyb
{
JeyBLookAndFeel::JeyBLookAndFeel()
{
#if HAS_EMBEDDED_MONTSERRAT
    semiBoldTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::MontserratSemiBold_ttf,
        BinaryData::MontserratSemiBold_ttfSize);
    extraBoldItalicTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::MontserratExtraBoldItalic_ttf,
        BinaryData::MontserratExtraBoldItalic_ttfSize);
#endif

    // Strictly purple and white across all JUCE default colour IDs
    setColour(juce::PopupMenu::backgroundColourId, Palette::white);
    setColour(juce::PopupMenu::textColourId, Palette::darkPurple);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::mainPurple);
    setColour(juce::PopupMenu::highlightedTextColourId, Palette::white);

    setColour(juce::ComboBox::backgroundColourId, Palette::white);
    setColour(juce::ComboBox::textColourId, Palette::darkPurple);
    setColour(juce::ComboBox::outlineColourId, Palette::cardBorder());
    setColour(juce::ComboBox::arrowColourId, Palette::mainPurple);

    setColour(juce::BubbleComponent::backgroundColourId, Palette::nightPurple);
    setColour(juce::BubbleComponent::outlineColourId, Palette::neonPurple);

    setColour(juce::TooltipWindow::backgroundColourId, Palette::nightPurple);
    setColour(juce::TooltipWindow::textColourId, Palette::white);
    setColour(juce::TooltipWindow::outlineColourId, Palette::neonPurple);

    setColour(juce::Label::textColourId, Palette::darkPurple);
    setColour(juce::Label::textWhenEditingColourId, Palette::darkPurple);
    setColour(juce::Label::backgroundWhenEditingColourId, Palette::white);
    setColour(juce::Label::outlineWhenEditingColourId, Palette::mainPurple);

    setColour(juce::TextEditor::backgroundColourId, Palette::white);
    setColour(juce::TextEditor::textColourId, Palette::darkPurple);
    setColour(juce::TextEditor::highlightColourId, Palette::mainPurple.withAlpha(0.25f));
    setColour(juce::TextEditor::highlightedTextColourId, Palette::darkPurple);
    setColour(juce::TextEditor::outlineColourId, Palette::mainPurple);
    setColour(juce::TextEditor::focusedOutlineColourId, Palette::neonPurple);
    setColour(juce::CaretComponent::caretColourId, Palette::mainPurple);
}

juce::Font JeyBLookAndFeel::makeFont(float height, bool extraBoldItalic, float tracking) const
{
    juce::FontOptions opts;
    if (extraBoldItalic && extraBoldItalicTypeface != nullptr)
    {
        opts = juce::FontOptions(extraBoldItalicTypeface).withHeight(height);
    }
    else if (semiBoldTypeface != nullptr)
    {
        opts = juce::FontOptions(semiBoldTypeface).withHeight(height);
    }
    else
    {
        opts = juce::FontOptions(juce::Font::getDefaultSansSerifFontName(), height,
                                 extraBoldItalic ? (juce::Font::bold | juce::Font::italic) : juce::Font::bold);
    }

    juce::Font f(opts);
    if (std::abs(tracking) > 0.0f)
        f.setExtraKerningFactor(tracking);
    return f;
}

void JeyBLookAndFeel::drawCard(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    juce::Path cardPath;
    cardPath.addRoundedRectangle(bounds, Palette::cardCornerRadius);

    juce::DropShadow shadow(Palette::cardShadow(), 14, { 0, 5 });
    shadow.drawForPath(g, cardPath);

    g.setColour(Palette::cardFill());
    g.fillPath(cardPath);

    g.setColour(Palette::cardBorder());
    g.strokePath(cardPath, juce::PathStrokeType(1.35f));
}

void JeyBLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                       int x, int y, int width, int height,
                                       float sliderPosProportional,
                                       float rotaryStartAngle,
                                       float rotaryEndAngle,
                                       juce::Slider& slider)
{
    const bool enabled = slider.isEnabled();
    const float alpha = enabled ? 1.0f : Palette::disabledAlphaVal;

    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
    const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();

    const float arcRadius = radius - 3.0f;
    const float bodyRadius = arcRadius - 5.5f;

    // 270 deg track arc
    juce::Path trackArc;
    trackArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                           rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(Palette::darkPurple.withAlpha(0.14f * alpha));
    g.strokePath(trackArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active value arc (bipolar starts from centre)
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    const bool isBipolar = static_cast<bool>(slider.getProperties().getWithDefault("bipolar", false));
    const float midAngle = (rotaryStartAngle + rotaryEndAngle) * 0.5f;

    const float arcStart = isBipolar ? std::min(midAngle, angle) : rotaryStartAngle;
    const float arcEnd   = isBipolar ? std::max(midAngle, angle) : angle;

    if (std::abs(arcEnd - arcStart) > 0.01f)
    {
        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             arcStart, arcEnd, true);
        g.setColour(Palette::mainPurple.withAlpha(alpha));
        g.strokePath(valArc, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Purple drop shadow under knob body
    juce::Path bodyPath;
    bodyPath.addEllipse(centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);
    if (enabled)
    {
        juce::DropShadow ds(Palette::darkPurple.withAlpha(0.28f), 7, { 0, 3 });
        ds.drawForPath(g, bodyPath);
    }

    // darkPurple radial gradient body
    juce::ColourGradient grad(Palette::mainPurple.interpolatedWith(Palette::darkPurple, 0.55f).withAlpha(alpha),
                              centre.x - bodyRadius * 0.3f, centre.y - bodyRadius * 0.35f,
                              Palette::darkPurple.withAlpha(alpha),
                              centre.x + bodyRadius * 0.65f, centre.y + bodyRadius * 0.75f,
                              true);
    g.setGradientFill(grad);
    g.fillPath(bodyPath);

    g.setColour(Palette::white.withAlpha(0.25f * alpha));
    g.strokePath(bodyPath, juce::PathStrokeType(1.0f));

    // White indicator dot
    const float dotOrbit = bodyRadius * 0.62f;
    const float dotRadius = 2.4f;
    const float dotX = centre.x + std::sin(angle) * dotOrbit;
    const float dotY = centre.y - std::cos(angle) * dotOrbit;

    g.setColour(Palette::white.withAlpha(alpha));
    g.fillEllipse(dotX - dotRadius, dotY - dotRadius, dotRadius * 2.0f, dotRadius * 2.0f);
}

void JeyBLookAndFeel::drawBubble(juce::Graphics& g,
                                 juce::BubbleComponent&,
                                 const juce::Point<float>&,
                                 const juce::Rectangle<float>& body)
{
    g.setColour(Palette::nightPurple);
    g.fillRoundedRectangle(body, 7.0f);
    g.setColour(Palette::neonPurple);
    g.drawRoundedRectangle(body, 7.0f, 1.2f);
}

juce::Font JeyBLookAndFeel::getSliderPopupFont(juce::Slider&)
{
    return makeFont(12.0f, false, 0.04f);
}

int JeyBLookAndFeel::getSliderPopupPlacement(juce::Slider&)
{
    return juce::BubbleComponent::above;
}

void JeyBLookAndFeel::drawToggleButton(juce::Graphics& g,
                                       juce::ToggleButton& button,
                                       bool,
                                       bool)
{
    const bool on = button.getToggleState();
    const float alpha = button.isEnabled() ? 1.0f : Palette::disabledAlphaVal;
    const auto bounds = button.getLocalBounds().toFloat().reduced(1.5f);
    const float h = bounds.getHeight();
    const float corner = h * 0.5f;

    if (on)
    {
        g.setColour(Palette::mainPurple.withAlpha(alpha));
        g.fillRoundedRectangle(bounds, corner);
    }
    else
    {
        g.setColour(Palette::white.withAlpha(0.95f * alpha));
        g.fillRoundedRectangle(bounds, corner);
        g.setColour(Palette::mainPurple.withAlpha(0.35f * alpha));
        g.drawRoundedRectangle(bounds, corner, 1.2f);
    }

    const float knobDiam = h - 6.0f;
    const float knobX = on ? (bounds.getRight() - knobDiam - 3.0f) : (bounds.getX() + 3.0f);
    const float knobY = bounds.getY() + 3.0f;

    g.setColour((on ? Palette::white : Palette::mainPurple).withAlpha(alpha));
    g.fillEllipse(knobX, knobY, knobDiam, knobDiam);
}

void JeyBLookAndFeel::drawComboBox(juce::Graphics& g,
                                   int width, int height,
                                   bool,
                                   int, int, int, int,
                                   juce::ComboBox& box)
{
    const float alpha = box.isEnabled() ? 1.0f : Palette::disabledAlphaVal;
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(1.0f);
    const float corner = bounds.getHeight() * 0.5f;

    g.setColour(Palette::white.withAlpha(0.92f * alpha));
    g.fillRoundedRectangle(bounds, corner);

    g.setColour(Palette::mainPurple.withAlpha(0.28f * alpha));
    g.drawRoundedRectangle(bounds, corner, 1.2f);

    const float cx = bounds.getRight() - 13.0f;
    const float cy = bounds.getCentreY();
    juce::Path chevron;
    chevron.startNewSubPath(cx - 4.0f, cy - 2.0f);
    chevron.lineTo(cx, cy + 2.5f);
    chevron.lineTo(cx + 4.0f, cy - 2.0f);

    g.setColour(Palette::mainPurple.withAlpha(alpha));
    g.strokePath(chevron, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void JeyBLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(10, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont(getComboBoxFont(box));
    label.setJustificationType(juce::Justification::centredLeft);
    label.setColour(juce::Label::textColourId,
                    Palette::darkPurple.withAlpha(box.isEnabled() ? 1.0f : Palette::disabledAlphaVal));
}

juce::Font JeyBLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return makeFont(11.5f, false, 0.08f);
}

void JeyBLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(Palette::white);
    g.fillRoundedRectangle(r, 10.0f);
    g.setColour(Palette::mainPurple.withAlpha(0.45f));
    g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.2f);
}

void JeyBLookAndFeel::drawPopupMenuItem(juce::Graphics& g,
                                        const juce::Rectangle<int>& area,
                                        bool isSeparator,
                                        bool isActive,
                                        bool isHighlighted,
                                        bool isTicked,
                                        bool,
                                        const juce::String& text,
                                        const juce::String&,
                                        const juce::Drawable*,
                                        const juce::Colour*)
{
    if (isSeparator)
    {
        g.setColour(Palette::mainPurple.withAlpha(0.20f));
        g.fillRect(area.reduced(10, 0).withHeight(1).withY(area.getCentreY()));
        return;
    }

    const auto r = area.reduced(4, 2).toFloat();
    if (isHighlighted && isActive)
    {
        g.setColour(Palette::mainPurple);
        g.fillRoundedRectangle(r, 6.0f);
    }

    const float alpha = isActive ? 1.0f : Palette::disabledAlphaVal;
    g.setColour((isHighlighted && isActive ? Palette::white : Palette::darkPurple).withAlpha(alpha));
    g.setFont(getPopupMenuFont());

    auto textArea = area.reduced(12, 0);
    if (isTicked)
    {
        g.fillEllipse(static_cast<float>(textArea.getX()),
                      static_cast<float>(textArea.getCentreY()) - 2.5f, 5.0f, 5.0f);
    }

    g.drawText(text, textArea.withTrimmedLeft(10), juce::Justification::centredLeft, true);
}

juce::Font JeyBLookAndFeel::getPopupMenuFont()
{
    return makeFont(12.0f, false, 0.06f);
}

void JeyBLookAndFeel::drawLabel(juce::Graphics& g, juce::Label& label)
{
    g.fillAll(label.findColour(juce::Label::backgroundColourId));

    if (!label.isBeingEdited())
    {
        const float alpha = label.isEnabled() ? 1.0f : Palette::disabledAlphaVal;
        const juce::Font font(getLabelFont(label));
        g.setColour(label.findColour(juce::Label::textColourId).withMultipliedAlpha(alpha));
        g.setFont(font);

        const auto textArea = getLabelBorderSize(label).subtractedFrom(label.getLocalBounds());
        g.drawFittedText(label.getText(), textArea, label.getJustificationType(),
                         juce::jmax(1, static_cast<int>(static_cast<float>(textArea.getHeight()) / font.getHeight())),
                         label.getMinimumHorizontalScale());
    }
}
void JeyBLookAndFeel::drawCornerResizer(juce::Graphics& g, int w, int h,
                                        bool isMouseOver, bool isMouseDragging)
{
    const float size = static_cast<float>(std::min(w, h));
    const float alpha = (isMouseOver || isMouseDragging) ? 0.9f : 0.45f;
    g.setColour(Palette::mainPurple.withAlpha(alpha));

    for (float i = 0.3f; i < 1.0f; i += 0.3f)
    {
        g.drawLine(static_cast<float>(w) - size * i, static_cast<float>(h),
                   static_cast<float>(w), static_cast<float>(h) - size * i, 1.4f);
    }
}
} // namespace jeyb
