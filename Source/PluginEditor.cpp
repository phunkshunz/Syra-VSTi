#include "PluginEditor.h"
#include "Sprak.h"

using namespace SyraColours;

static constexpr int kW = 1100, kH = 676;   // kompakt: VÄVEN är en flik i sekvenserarkortet

static juce::String u8 (const char* s) { return sprak::trU (s); }

juce::Font syraFont (float size, bool bold, float kerning)
{
    juce::Font f { juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain) };
    return kerning != 0.f ? f.withExtraKerningFactor (kerning) : f;
}

juce::Font syraMono (float size)
{
    return juce::Font { juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold) };
}

// pH-papper: rött (surt) -> syragrönt (neutralt) -> lila (basiskt)
juce::Colour SyraColours::forPH (float ph)
{
    struct Stop { float ph; juce::uint32 c; };
    static const Stop stops[] = { { 0.f, 0xffe8312a }, { 2.5f, 0xffff7417 }, { 4.5f, 0xffffd21c },
                                  { 7.f, 0xffc6f23a }, { 9.5f, 0xff2fd6b5 }, { 11.5f, 0xff3d8bff }, { 14.f, 0xff9b5cff } };
    ph = juce::jlimit (0.f, 14.f, ph);
    for (int i = 0; i < 6; ++i)
        if (ph <= stops[i + 1].ph)
        {
            const float t = (ph - stops[i].ph) / (stops[i + 1].ph - stops[i].ph);
            return juce::Colour (stops[i].c).interpolatedWith (juce::Colour (stops[i + 1].c), t);
        }
    return juce::Colour (stops[6].c);
}

//==============================================================================
SyraLookAndFeel::SyraLookAndFeel()
{
    setColour (juce::Label::textColourId, grey);
    setColour (juce::ComboBox::backgroundColourId, well);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, edgeHi);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, grey);
    setColour (juce::TooltipWindow::backgroundColourId, panel);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, edgeHi);
}

void SyraLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& s)
{
    const float alpha = s.isEnabled() ? 1.f : 0.35f;
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.f);
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float r = size * 0.42f;
    const float stroke = juce::jmax (3.f, size * 0.065f);
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff2c2f35));
    g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, r, r, 0.f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (accent.withAlpha (0.22f * alpha));
        g.strokePath (val, juce::PathStrokeType (stroke * 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent.withAlpha (alpha));
        g.strokePath (val, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float ir = size * 0.30f;
    g.setColour (juce::Colour (0xff25282d));
    g.fillEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2);
    g.setColour (edgeHi);
    g.drawEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2, 1.5f);
    const auto tip = c.getPointOnCircumference (ir * 0.78f, angle);
    g.setColour (white.withAlpha (alpha));
    g.drawLine ({ c, tip }, juce::jmax (2.f, size * 0.04f));
}

void SyraLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (well);
    g.fillRoundedRectangle (r, 6.f);
    g.setColour (edgeHi);
    g.drawRoundedRectangle (r, 6.f, 1.f);
    juce::Path a;
    const float ax = (float) w - 14.f, ay = (float) h * 0.5f;
    a.addTriangle (ax - 4, ay - 2.5f, ax + 4, ay - 2.5f, ax, ay + 3);
    g.setColour (accent);
    g.fillPath (a);
}

void SyraLookAndFeel::drawBubble (juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&, const juce::Rectangle<float>& body)
{
    g.setColour (panel);
    g.fillRoundedRectangle (body, 4.f);
    g.setColour (accent);
    g.drawRoundedRectangle (body, 4.f, 1.f);
}

//==============================================================================
void PanelButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto acc = accent != nullptr ? *accent : acid;
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (style == Solid)
    {
        g.setColour (down ? acc.darker (0.2f) : (over ? acc.brighter (0.15f) : acc));
        g.fillRoundedRectangle (r, 8.f);
        g.setColour (panel);
        g.setFont (syraFont (18.f, true, 0.2f));
    }
    else if (style == Outline)
    {
        g.setColour (acc.withAlpha (down ? 0.25f : (over ? 0.12f : 0.f)));
        g.fillRoundedRectangle (r, 8.f);
        g.setColour (acc);
        g.drawRoundedRectangle (r, 8.f, 1.2f);
        g.setFont (syraFont (15.f, true, 0.2f));
    }
    else
    {
        g.setColour (down ? acc.withAlpha (0.25f) : (over ? acc.withAlpha (0.10f) : well));
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (over ? acc : edgeHi);
        g.drawRoundedRectangle (r, 5.f, 1.f);
        g.setColour (over ? acc : SyraColours::text);
        g.setFont (syraFont (12.f, true, 0.08f));
    }
    g.drawText (sprak::tr (getButtonText()), r, juce::Justification::centred);
}

void DiceButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto acc = accent != nullptr ? *accent : acid;
    const auto r = getLocalBounds().toFloat().reduced (1.5f);
    g.setColour (down ? acc.withAlpha (0.3f) : (over ? acc.withAlpha (0.14f) : juce::Colours::transparentBlack));
    g.fillRoundedRectangle (r, 4.f);
    g.setColour (over ? acc : grey);
    g.drawRoundedRectangle (r, 4.f, 1.2f);
    const float d = r.getWidth() * 0.13f;
    for (auto p : { juce::Point<float> (0.3f, 0.3f), juce::Point<float> (0.5f, 0.5f), juce::Point<float> (0.7f, 0.7f),
                    juce::Point<float> (0.7f, 0.3f), juce::Point<float> (0.3f, 0.7f) })
        g.fillEllipse (r.getX() + p.x * r.getWidth() - d * 0.5f, r.getY() + p.y * r.getHeight() - d * 0.5f, d, d);
}

void Chip::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto acc = accent != nullptr ? *accent : acid;
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    g.setColour (on ? acc : (over ? acc.withAlpha (0.1f) : well));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (on ? acc : (over ? acc : edgeHi));
    g.drawRoundedRectangle (r, 5.f, 1.f);
    g.setColour (on ? panel : SyraColours::text);
    g.setFont (syraFont (12.f, true, 0.1f));
    g.drawText (sprak::tr (getButtonText()), r, juce::Justification::centred);
}

//==============================================================================
static const char* kFilterNames[] = { "DIOD", "ETSA", "FRÄTA", "KORROSION", "RÖTA", "LUT", "OXID",
                                      "FRÄTA 2", "KAVITATION", "SYRADIMMA", "JÄSNING" };
static constexpr int kNumFilters = 11, kRow1 = 7;   // rad 1: de sju gamla, rad 2: SYRA 2:s fyra nya
static const char* kFilterTips[] = {
    "303-kärnan. Diodstege, gummiaktig resonans.",
    "Vass 24 dB-stege. Etsar fram övertonerna.",
    "Diodstege som äts upp: resonansen viks till nya övertoner.",
    "Kamfilter i återkopplingen. Metalliskt, rostigt.",
    "Sample-and-hold och bitröta före filtret. Lo-fi.",
    "Två formanter som pratar med envelopet.",
    "Skrikande 12 dB med olinjär resonans.",
    "Syran äter inne i slingan: utgången viks och går tillbaka in i stegen. Skriker, viks och föder nya toner.",
    "Bubblor som imploderar i resonansen. Filtret modulerar sig självt och knallar till när det svänger hårt.",
    "En stege inlindad i en dimma av allpassfilter. Resonansen smetas ut och glider med envelopet.",
    "Tonen börjar ren och jäser när den klingar av: frekvensen gungar och en andra, sur topp växer fram.",
};

FilterSelector::FilterSelector (juce::RangedAudioParameter& p, juce::Colour* acc)
    : attachment (p, [this] (float v) { selected = juce::roundToInt (v); repaint(); }), accent (acc)
{
    attachment.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

int FilterSelector::indexAt (juce::Point<int> p) const
{
    const bool row2 = p.y >= getHeight() / 2;
    const int cols = row2 ? kNumFilters - kRow1 : kRow1;
    const int c = juce::jlimit (0, cols - 1, (int) (p.x * cols / juce::jmax (1, getWidth())));
    return row2 ? kRow1 + c : c;
}

void FilterSelector::paint (juce::Graphics& g)
{
    const float rh = (float) getHeight() / 2.f;
    for (int i = 0; i < kNumFilters; ++i)
    {
        const bool row2 = i >= kRow1;
        const int cols = row2 ? kNumFilters - kRow1 : kRow1;
        const float w = (float) getWidth() / (float) cols;
        const int c = row2 ? i - kRow1 : i;
        auto r = juce::Rectangle<float> (c * w, row2 ? rh : 0.f, w, rh).reduced (2.f, 2.f);
        const bool on = i == selected;
        g.setColour (on ? *accent : (i == hover ? accent->withAlpha (0.12f) : well));
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (on || i == hover ? *accent : edgeHi);
        g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
        g.setColour (on ? panel : text);
        g.setFont (syraFont (i == 3 ? 10.f : 11.f, true, 0.04f));
        g.drawText (juce::String::fromUTF8 (kFilterNames[i]), r, juce::Justification::centred);
    }
}

void FilterSelector::mouseDown (const juce::MouseEvent& e) { attachment.setValueAsCompleteGesture ((float) indexAt (e.getPosition())); }

void FilterSelector::mouseMove (const juce::MouseEvent& e)
{
    const int h = indexAt (e.getPosition());
    if (h != hover) { hover = h; setTooltip (u8 (kFilterTips[h])); repaint(); }
}

//==============================================================================
void ScopeView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (well);
    g.fillRoundedRectangle (b, 8.f);

    // rutnät
    g.setColour (juce::Colour (0xff1a1c20));
    for (int i = 1; i < 8; ++i) g.drawVerticalLine ((int) (b.getWidth() * i / 8.f), 4.f, b.getHeight() - 4.f);
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (b.getHeight() * i / 4.f), 4.f, b.getWidth() - 4.f);

    // ta en ögonblicksbild ur ringbufferten
    const int N = SyraProcessor::kScopeSize;
    snap.resize ((size_t) N);
    const int w = proc.scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < N; ++i) snap[(size_t) i] = proc.scope[(size_t) ((w + i) & (N - 1))];

    // trigga på stigande nollgenomgång så vågen står still
    const int show = 900;
    int start = N - show - 1;
    for (int i = N - show - 2; i > N / 4; --i)
        if (snap[(size_t) i] <= 0.f && snap[(size_t) i + 1] > 0.f) { start = i; break; }

    float peak = 0.02f;
    for (int i = 0; i < show; ++i) peak = juce::jmax (peak, std::abs (snap[(size_t) (start + i)]));
    const float gain = 0.42f / juce::jmax (0.15f, peak);

    juce::Path path;
    const float mid = b.getCentreY();
    for (int i = 0; i < show; ++i)
    {
        const float xx = b.getX() + 6.f + (b.getWidth() - 12.f) * i / (float) (show - 1);
        const float yy = mid - snap[(size_t) (start + i)] * gain * b.getHeight();
        if (i == 0) path.startNewSubPath (xx, yy); else path.lineTo (xx, yy);
    }
    g.setColour (accent.withAlpha (0.18f));
    g.strokePath (path, juce::PathStrokeType (7.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent.withAlpha (0.45f));
    g.strokePath (path, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent.brighter (0.4f));
    g.strokePath (path, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setFont (syraMono (12.f));
    g.setColour (grey);
    g.drawText (filterName, b.reduced (12.f, 8.f), juce::Justification::topLeft);
    g.setColour (accent);
    g.drawText (phText, b.reduced (12.f, 8.f), juce::Justification::topRight);
}

void PhStrip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto bar = b.withHeight (10.f).withY (2.f);
    for (int i = 0; i < 15; ++i)
    {
        const float w = bar.getWidth() / 15.f;
        g.setColour (SyraColours::forPH ((float) i));
        g.fillRect (bar.getX() + i * w, bar.getY(), w + 0.5f, bar.getHeight());
    }
    const float x = bar.getX() + bar.getWidth() * (ph / 14.f);
    juce::Path tri;
    tri.addTriangle (x - 5.f, bar.getBottom() + 8.f, x + 5.f, bar.getBottom() + 8.f, x, bar.getBottom() + 1.f);
    g.setColour (white);
    g.fillPath (tri);
    g.setFont (syraFont (10.f, true, 0.05f));
    g.setColour (dim);
    g.drawText (u8 ("SURT"), b.withTrimmedTop (14.f), juce::Justification::topLeft);
    g.drawText ("7", b.withTrimmedTop (14.f), juce::Justification::centredTop);
    g.drawText (u8 ("BASISKT"), b.withTrimmedTop (14.f), juce::Justification::topRight);
}

//==============================================================================
static juce::String noteName (int midi)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    midi = juce::jlimit (0, 127, midi);
    return juce::String (n[midi % 12]) + juce::String (midi / 12 - 1);
}

static constexpr float kLabelW = 44.f, kLedH = 8.f, kGap = 5.f;

float StepGrid::rowH (int row) const
{
    switch (row) { case NoteRow: return 42.f; case OctRow: return 20.f; case LockRow: return 16.f; default: return 19.f; }
}

float StepGrid::rowTop (int row) const
{
    float y = kLedH + kGap;
    for (int r = 0; r < row; ++r) y += rowH (r) + kGap;
    return y;
}

juce::Rectangle<float> StepGrid::cell (int step, int row) const
{
    const float w = ((float) getWidth() - kLabelW) / 16.f;
    return { kLabelW + step * w + 2.f, rowTop (row), w - 4.f, rowH (row) };
}

bool StepGrid::hit (juce::Point<int> p, int& step, int& row) const
{
    if (p.x < kLabelW) return false;
    const float w = ((float) getWidth() - kLabelW) / 16.f;
    step = juce::jlimit (0, 15, (int) ((p.x - kLabelW) / w));
    for (int r = 0; r < NumRows; ++r)
        if (p.y >= rowTop (r) && p.y < rowTop (r) + rowH (r)) { row = r; return true; }
    return false;
}

void StepGrid::paint (juce::Graphics& g)
{
    const int root = proc.rootKey.load() + juce::roundToInt (proc.apvts.getRawParameterValue (ParamIDs::transp)->load());
    const char* rowNames[] = { "TON", "OKT", "PÅ", "ACC", "SLD", "LÅS" };
    g.setFont (syraFont (11.f, true, 0.08f));
    for (int r = 0; r < NumRows; ++r)
    {
        g.setColour (dim);
        g.drawText (u8 (rowNames[r]), juce::Rectangle<float> (0.f, rowTop (r), kLabelW - 6.f, rowH (r)), juce::Justification::centredRight);
    }

    for (int i = 0; i < 16; ++i)
    {
        const auto& st = pat.s[(size_t) i];
        const bool inLen = i < pat.length;
        const float a = inLen ? 1.f : 0.3f;
        const auto col = cell (i, NoteRow);

        // takt-LED
        auto led = juce::Rectangle<float> (col.getX(), 0.f, col.getWidth(), kLedH - 2.f);
        g.setColour (i == playing ? accent : (i % 4 == 0 ? edgeHi : edge).withAlpha (a));
        g.fillRoundedRectangle (led, 2.f);

        // TON: stapel som visar tonhöjden
        g.setColour (well.withAlpha (a));
        g.fillRoundedRectangle (col, 4.f);
        if (st.on)
        {
            const float frac = (st.note + 1) / 13.f;
            auto bar = col.withTrimmedTop (col.getHeight() * (1.f - frac));
            g.setColour ((st.acc ? accent : accent.withAlpha (0.55f)).withMultipliedAlpha (a));
            g.fillRoundedRectangle (bar.reduced (3.f, 2.f), 3.f);
        }
        g.setColour ((i == playing ? accent : edge).withAlpha (a));
        g.drawRoundedRectangle (col, 4.f, i == playing ? 1.5f : 1.f);
        g.setColour ((st.on ? white : dim).withAlpha (a));
        g.setFont (syraMono (10.5f));
        g.drawText (st.on ? noteName (root + st.note + 12 * st.oct) : juce::String ("-"), col.withHeight (16.f).withY (col.getY() + 2.f), juce::Justification::centred);

        // OKT
        auto oc = cell (i, OctRow);
        g.setColour ((st.oct != 0 ? accent.withAlpha (0.18f) : well).withMultipliedAlpha (a));
        g.fillRoundedRectangle (oc, 4.f);
        g.setColour (edge.withAlpha (a));
        g.drawRoundedRectangle (oc, 4.f, 1.f);
        g.setColour ((st.oct != 0 ? accent : dim).withAlpha (a));
        g.setFont (syraFont (12.f, true));
        g.drawText (st.oct > 0 ? "+1" : (st.oct < 0 ? "-1" : "0"), oc, juce::Justification::centred);

        // LÅS: ett litet hänglås. Låsta steg rörs inte av slump, MUTERA, KNUFF eller VÄVENs mutation.
        {
            auto lc = cell (i, LockRow);
            g.setColour ((st.lock ? accent.withAlpha (0.22f) : well).withMultipliedAlpha (a));
            g.fillRoundedRectangle (lc, 3.f);
            g.setColour ((st.lock ? accent : edge).withAlpha (a));
            g.drawRoundedRectangle (lc, 3.f, 1.f);
            if (st.lock)
            {
                auto b = lc.withSizeKeepingCentre (9.f, 7.f).translated (0.f, 2.f);
                g.fillRoundedRectangle (b, 1.5f);
                juce::Path shackle;
                shackle.addCentredArc (b.getCentreX(), b.getY(), 3.f, 3.2f, 0.f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
                g.strokePath (shackle, juce::PathStrokeType (1.4f));
            }
        }

        // PÅ / ACC / SLD
        const bool fl[] = { st.on, st.acc, st.slide };
        for (int f = 0; f < 3; ++f)
        {
            auto fr = cell (i, OnRow + f);
            g.setColour ((fl[f] ? accent : well).withMultipliedAlpha (fl[f] ? a * (f == 0 ? 0.55f : 1.f) : a));
            g.fillRoundedRectangle (fr, 4.f);
            g.setColour (edge.withAlpha (a));
            g.drawRoundedRectangle (fr, 4.f, 1.f);
        }
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    int step, row;
    paintRow = -1;
    if (! hit (e.getPosition(), step, row)) return;
    auto& st = pat.s[(size_t) step];
    switch (row)
    {
        case NoteRow:
            dragStep = step; dragStartNote = st.note; dragStartY = e.y;
            if (! st.on) { st.on = true; commit(); }
            break;
        case OctRow:
            st.oct = st.oct == 0 ? 1 : (st.oct == 1 ? -1 : 0);
            commit();
            break;
        default:
        {
            bool& f = row == OnRow ? st.on : (row == AccRow ? st.acc : (row == SlideRow ? st.slide : st.lock));
            f = ! f;
            paintRow = row; paintValue = f;
            commit();
        }
    }
    repaint();
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStep >= 0)
    {
        const int n = juce::jlimit (0, 12, dragStartNote + (dragStartY - e.y) / 7);
        if (n != pat.s[(size_t) dragStep].note) { pat.s[(size_t) dragStep].note = n; commit(); repaint(); }
        return;
    }
    int step, row;
    if (paintRow >= 0 && hit (e.getPosition(), step, row) && row == paintRow)
    {
        auto& st = pat.s[(size_t) step];
        bool& f = row == OnRow ? st.on : (row == AccRow ? st.acc : (row == SlideRow ? st.slide : st.lock));
        if (f != paintValue) { f = paintValue; commit(); repaint(); }
    }
}

void StepGrid::mouseUp (const juce::MouseEvent&) { dragStep = -1; paintRow = -1; }

void StepGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int step, row;
    if (! hit (e.getPosition(), step, row) || row != NoteRow) return;
    auto& st = pat.s[(size_t) step];
    st.note = juce::jlimit (0, 12, st.note + (w.deltaY > 0 ? 1 : -1));
    st.on = true;
    commit();
    repaint();
}

//==============================================================================
SyraPanel::SyraPanel (SyraProcessor& p) : proc (p), scopeView (p), grid (p)
{
    setLookAndFeel (&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);

    // MAKRON
    kSyrahalt = &addKnob (ParamIDs::syrahalt, "SYRAHALT");
    kSquelch  = &addKnob (ParamIDs::squelch, "SQUELCH");
    kDubb     = &addKnob (ParamIDs::dubb, "DUBB");
    kBrann    = &addKnob (ParamIDs::brann, "BRÄNN");
    kSyrahalt->slider.getProperties().set ("bipolar", true);
    kSyrahalt->slider.setTooltip (u8 ("pH-ratten. Lågt pH = surt: mer resonans, accent, wow och dist. Högt pH = basiskt: rundare, mer sub, delay och rum."));
    kSquelch->slider.setTooltip (u8 ("Öppnar filtret och skruvar upp envelope, resonans och wow samtidigt."));
    kDubb->slider.setTooltip (u8 ("Dubdelay, rum och sub på en gång."));
    kBrann->slider.setTooltip (u8 ("Pedaldist, filterdrive och bredare dubbla röster."));
    kAnalog = &addKnob (ParamIDs::analog, "ANALOG");
    kAnalog->slider.setTooltip (u8 ("Varje SYRA är en egen maskin: små avvikelser i filter och decay, och tonhöjden driver lite. "
                                    "Noll = exakt som en mjukvara. Högt = en gammal maskin som värmts upp."));
    kAlder = &addKnob (ParamIDs::alder, "ÅLDER");
    kAlder->slider.setTooltip (u8 ("Åldrade delar: VCA:n läcker mellan tonerna, accenten laddar trögare, resonansen orkar inte hela vägen, "
                                   "toner och filter landar lite fel och det brummar och susar. Noll = nyköpt. Högt = hittad i en källare."));
    kvalBox.addItemList ({ "NORMAL 4x", juce::String::fromUTF8 ("HÖG 8x") }, 1);
    kvalAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::kvalitet, kvalBox);
    kvalBox.setTooltip (u8 ("KVALITET: HÖG räknar ljudet i 8x takt. Renare diskant, drive och skrik, men dubbel CPU."));
    addAndMakeVisible (kvalBox);

    // OSCILLATOR
    kVag    = &addKnob (ParamIDs::vag, "VÅG");
    kStam   = &addKnob (ParamIDs::stam, "STÄM");
    kSub    = &addKnob (ParamIDs::sub, "SUB");
    kDetune = &addKnob (ParamIDs::detune, "DETUNE");
    kBredd  = &addKnob (ParamIDs::bredd, "BREDD");
    kStam->slider.getProperties().set ("bipolar", true);
    kVag->slider.setTooltip (u8 ("Sågtand till fyrkant, med allt däremellan."));
    kSub->slider.setTooltip (u8 ("Ren sinus en eller två oktaver ner. Följer slide."));
    kDetune->slider.setTooltip (u8 ("Hur mycket de dubbla rösterna drar isär (0–25 cent)."));
    kBredd->slider.setTooltip (u8 ("Stereobredd för de dubbla rösterna."));

    // FILTER
    kCutoff = &addKnob (ParamIDs::cutoff, "CUTOFF");
    kReso   = &addKnob (ParamIDs::reso, "RESO");
    kEnv    = &addKnob (ParamIDs::envmod, "ENV");
    kDecay  = &addKnob (ParamIDs::decay, "DECAY");
    kDriv   = &addKnob (ParamIDs::driv, "DRIV");
    kDriv->slider.setTooltip (u8 ("Hur hårt signalen trycks in i filtret."));

    // ACCENT
    kAccent = &addKnob (ParamIDs::accent, "ACCENT");
    kWow    = &addKnob (ParamIDs::wow, "WOW");
    kSlide  = &addKnob (ParamIDs::slide, "SLIDE");
    kWow->slider.setTooltip (u8 ("Accenter i rad laddar upp filtret mer och mer, som på originalet."));
    kSlide->slider.setTooltip (u8 ("Hur lång tid glidet mellan två toner tar."));

    // EFFEKTER
    kDist       = &addKnob (ParamIDs::dist, "PEDAL");
    kDistGrad   = &addKnob (ParamIDs::distgrad, "GRAD");
    kDistTon    = &addKnob (ParamIDs::distton, "TON");
    kDelay      = &addKnob (ParamIDs::delay, "DELAY");
    kDelayFb    = &addKnob (ParamIDs::delayfb, "ÅTERK");
    kDelayTon   = &addKnob (ParamIDs::delayton, "TON");
    kRum        = &addKnob (ParamIDs::rum, "RUM");
    kRumStorlek = &addKnob (ParamIDs::rumstorlek, "STORLEK");
    kNiva       = &addKnob (ParamIDs::niva, "NIVÅ");
    kDist->slider.setTooltip (u8 ("Pedaldist: gitarrpedal med asymmetrisk diodklipp. Torrt/blött."));
    kDelay->slider.setTooltip (u8 ("Dubdelay: ping-pong med tejpmättnad. Torrt/blött."));
    kRum->slider.setTooltip (u8 ("Litet betongrum. Torrt/blött."));

    // SEKVENSERARE
    kLangd  = &addKnob (ParamIDs::seqlangd, "LÄNGD");
    kSwing  = &addKnob (ParamIDs::swing, "SWING");
    kGate   = &addKnob (ParamIDs::gate, "GATE");
    kTransp = &addKnob (ParamIDs::transp, "TRANSP");
    kTransp->slider.getProperties().set ("bipolar", true);
    kTransp->slider.setTooltip (u8 ("Flyttar hela mönstret. MIDI-tangenter transponerar också när sekvenseraren är på."));

    filterSel = std::make_unique<FilterSelector> (*proc.apvts.getParameter (ParamIDs::filtertyp), &accent);
    addAndMakeVisible (*filterSel);

    for (auto* c : { &dubbelChip, &seqChip }) { c->accent = &accent; addAndMakeVisible (*c); }
    dubbelChip.setTooltip (u8 ("Två röster med egna filter, isärdragna i stereo."));
    seqChip.setTooltip (u8 ("På: den inbyggda sekvenseraren spelar i takt med värden, MIDI-tangenter transponerar. Av: spela SYRA med MIDI."));
    dubbelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::dubbel, dubbelChip);
    seqAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::seqpa, seqChip);

    subOktBox.addItemList ({ "-1 OKT", "-2 OKT" }, 1);
    delayTidBox.addItemList ({ "1/16", "1/8", "3/16", "1/4", "3/8", "1/2" }, 1);
    for (auto* b : { &subOktBox, &delayTidBox }) addAndMakeVisible (*b);
    subOktAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::subokt, subOktBox);
    delayTidAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::delaytid, delayTidBox);
    delayTidBox.setTooltip (u8 ("Delaytid i takt."));

    // PRESETS
    addAndMakeVisible (presetBox);
    presetBox.setTextWhenNothingSelected (u8 ("PRESETS"));
    buildPresetMenu();
    presetBox.onChange = [this] { loadPresetId (presetBox.getSelectedId()); };
    for (auto* b : { &prevButton, &nextButton, &sparaButton, &laddaButton, &muteraButton, &rensaButton, &vansterButton, &hogerButton })
    {
        b->accent = &accent;
        addAndMakeVisible (*b);
    }
    prevButton.onClick  = [this] { stepPreset (-1); };
    nextButton.onClick  = [this] { stepPreset (1); };
    sparaButton.onClick = [this] { savePreset(); };
    laddaButton.onClick = [this] { loadPresetFile(); };
    sparaButton.setTooltip (u8 ("Spara ljud och mönster som en egen preset."));
    laddaButton.setTooltip (u8 ("Ladda en sparad preset från fil."));

    // STIL styr KAST och tärningarna
    for (size_t i = 0; i < syra::bankNames().size(); ++i)
        stilBox.addItem (u8 (syra::bankNames()[i].c_str()), (int) i + 1);
    stilBox.setSelectedId (proc.currentBank.load() + 1, juce::dontSendNotification);
    stilBox.onChange = [this] { proc.currentBank.store (juce::jmax (0, stilBox.getSelectedId() - 1)); };
    stilBox.setTooltip (u8 ("Vilken stil KAST och tärningarna håller sig inom."));
    addAndMakeVisible (stilBox);

    kastButton.accent = &accent;  knuffButton.accent = &accent;
    kastButton.onClick  = [this] { kast(); };
    knuffButton.onClick = [this] { knuff(); };
    kastButton.setTooltip (u8 ("Helt nytt ljud och mönster, alltid inom vald stil."));
    knuffButton.setTooltip (u8 ("Puttar alla rattar lite och ändrar några steg i mönstret."));
    addAndMakeVisible (kastButton);
    addAndMakeVisible (knuffButton);

    int section = 0;
    for (auto* d : { &diceOsc, &diceFilter, &diceAccent, &diceFx, &diceMakro, &diceSeq })
    {
        d->accent = &accent;
        const int s = section++;
        d->onClick = [this, s] { rollSection (s); };
        addAndMakeVisible (*d);
    }

    muteraButton.onClick = [this]
    {
        auto pat = proc.getPattern();
        std::mt19937 r ((unsigned) rng.nextInt());
        syra::mutatePattern (pat, syra::bankStyle (proc.currentBank.load()), r, 3);
        proc.setPattern (pat);
    };
    rensaButton.onClick = [this]
    {
        auto pat = proc.getPattern();
        for (auto& s : pat.s) if (! s.lock) s = syra::Step();   // låsta steg står kvar
        proc.setPattern (pat);
    };
    vansterButton.onClick = [this] { auto pat = proc.getPattern(); syra::shiftPattern (pat, -1); proc.setPattern (pat); };
    hogerButton.onClick   = [this] { auto pat = proc.getPattern(); syra::shiftPattern (pat, 1); proc.setPattern (pat); };
    muteraButton.setTooltip (u8 ("Ändrar tre steg. Samma linje, ny twist."));
    rensaButton.setTooltip (u8 ("Alla steg på grundtonen, utan accent och slide."));
    vansterButton.setTooltip (u8 ("Flytta mönstret ett steg åt vänster."));
    hogerButton.setTooltip (u8 ("Flytta mönstret ett steg åt höger."));

    // VÄVEN
    kFlata    = &addKnob (ParamIDs::flata, "FLÄTA");
    kSmitta   = &addKnob (ParamIDs::smitta, "SMITTA");
    kUpplos   = &addKnob (ParamIDs::upplos, "UPPLÖSNING");
    kMutation = &addKnob (ParamIDs::mutation, "MUTATION");
    kMinne    = &addKnob (ParamIDs::minne, "MINNE");
    kFlata->slider.setTooltip (u8 ("Slingorna byter steg med varandra: SÅR spelar ibland BETSELs toner, BETSEL LAKEs, LAKE SÅRs. Samma takt byter alltid samma steg."));
    kSmitta->slider.setTooltip (u8 ("En moduls volym öppnar nästa moduls filter. SÅR smittar BETSEL, BETSEL smittar LAKE, LAKE smittar SÅR."));
    kUpplos->slider.setTooltip (u8 ("Modulerna tonar in och ut i en långsam cirkel, och den som tonar ut lånar allt fler steg av den som tar över. Slingorna försvinner i varandra."));
    kMutation->slider.setTooltip (u8 ("Slingorna skriver om sig själva lite varje takt. Samma ställe i låten låter alltid likadant."));
    kMinne->slider.setTooltip (u8 ("Hur starkt slingorna dras tillbaka mot originalet. Högt = de hittar hem. Lågt = de vandrar iväg."));
    upplosTaktBox.addItemList ({ "4 T", "8 T", "16 T", "32 T" }, 1);
    upplosTaktAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::upplostakt, upplosTaktBox);
    upplosTaktBox.setTooltip (u8 ("Hur lång ett varv i UPPLÖSNINGEN är, i takter."));
    addAndMakeVisible (upplosTaktBox);
    const char* modNames[3] = { "", "BETSEL", "LAKE" };
    for (int m = 1; m < 3; ++m)
    {
        modChip[(size_t) m] = std::make_unique<Chip> (modNames[m]);
        modChipAtt[(size_t) m] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::modPa[m], *modChip[(size_t) m]);
        modChip[(size_t) m]->setTooltip (m == 1 ? u8 ("BETSEL: en andra 303 med en egen slinga som svarar på SÅR.")
                                                : u8 ("LAKE: en tredje 303 med en glesare slinga som ligger och gnager under."));
        addAndMakeVisible (*modChip[(size_t) m]);
        modFilterBox[(size_t) m].addItemList ({ "DIOD", "ETSA", u8 ("FRÄTA"), "KORROSION", u8 ("RÖTA"), "LUT", "OXID", u8 ("FRÄTA 2"), "KAVITATION", "SYRADIMMA", u8 ("JÄSNING") }, 1);
        modFilterAtt[(size_t) m] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::modFilter[m], modFilterBox[(size_t) m]);
        addAndMakeVisible (modFilterBox[(size_t) m]);
        modOktBox[(size_t) m].addItemList ({ "-1 OKT", "0 OKT", "+1 OKT" }, 1);
        modOktAtt[(size_t) m] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::modOkt[m], modOktBox[(size_t) m]);
        addAndMakeVisible (modOktBox[(size_t) m]);
        kModNiva[(size_t) m] = &addKnob (ParamIDs::modNiva[m], "NIVÅ");
        kModLjus[(size_t) m] = &addKnob (ParamIDs::modLjus[m], "LJUS");
        kModPan[(size_t) m]  = &addKnob (ParamIDs::modPan[m], "PAN");
        kModLjus[(size_t) m]->slider.getProperties().set ("bipolar", true);
        kModPan[(size_t) m]->slider.getProperties().set ("bipolar", true);
        kModLjus[(size_t) m]->slider.setTooltip (u8 ("Modulens filter, ljusare eller mörkare än huvudrösten."));
    }
    tarnaButton.onClick = [this] { proc.regenModules ((juce::uint32) rng.nextInt()); };
    tarnaButton.setTooltip (u8 ("Nya slingor åt BETSEL och LAKE, släkt med mönstret du har."));
    addAndMakeVisible (tarnaButton);
    weaveView = std::make_unique<WeaveView> (proc);
    weaveView->setTooltip (u8 ("De tre slingorna som spelas just nu. Starkare färg = högre volym."));
    addAndMakeVisible (*weaveView);
    fliksSeq.accent = flikVav.accent = tarnaButton.accent = &accent;
    fliksSeq.onClick = [this] { visaFlik (0); };
    flikVav.onClick  = [this] { visaFlik (1); };
    flikDjavul.onClick = [this] { visaFlik (2); };
    flikDjavul.accent = &accent;
    flikDjavul.setTooltip (u8 ("Visa DJÄVUL och GRUND: Devil Fish-moddarna och ett eget sub-baslager."));
    addAndMakeVisible (flikDjavul);

    // ---- SYRA 2: DJÄVUL
    kDfFm   = &addKnob (ParamIDs::dffm, "FILTER-FM");
    kDfSvep = &addKnob (ParamIDs::dfsvep, "ACC-SVEP");
    kDfMuff = &addKnob (ParamIDs::dfmuff, "MUFFLER");
    kDfVca  = &addKnob (ParamIDs::dfvca, "VCA-DECAY");
    kDfFm->slider.setTooltip (u8 ("Ljudet modulerar sitt eget filter i ljudtakt. Från lite skit i kanten till ett skrikande, metalliskt filter."));
    kDfSvep->slider.setTooltip (u8 ("Hur fort accenterna laddar upp filtret. Mitten = 303. Höger = snabbare, tuggigare wow."));
    kDfMuff->slider.setTooltip (u8 ("Mjuk klippning efter förstärkaren, som Devil Fish. Fetare och rundare, utan att bli distat."));
    kDfVca->slider.setTooltip (u8 ("Hur länge tonen klingar. Höger = 303 (lång). Vänster = korta, plockiga toner."));
    // ---- SYRA 2: GRUND
    kGrund      = &addKnob (ParamIDs::grund, "GRUND");
    kGrundTon   = &addKnob (ParamIDs::grundton, "FORM");
    kGrundLang  = &addKnob (ParamIDs::grundlang, "LÄNGD");
    kGrundKnapp = &addKnob (ParamIDs::grundknapp, "KNÄPP");
    kGrundDriv  = &addKnob (ParamIDs::grunddriv, "VÄRME");
    kGrund->slider.setTooltip (u8 ("Ett eget sub-baslager under syran. Rent och mono, läggs efter disten så botten aldrig blir grumlig."));
    kGrundTon->slider.setTooltip (u8 ("Vänster = sinus, mitten = triangel, höger = rund fyrkant."));
    kGrundLang->slider.setTooltip (u8 ("Höger = ligger så länge tonen spelar. Vänster = kort, plockig bas."));
    kGrundKnapp->slider.setTooltip (u8 ("Knäppen i början av varje ton: ett snabbt tonhöjdsfall och ett litet klick, så basen hörs i små högtalare."));
    kGrundDriv->slider.setTooltip (u8 ("Värme: lite övertoner så att basen syns i mixen."));
    grundOktBox.addItemList ({ "0 OKT", "-1 OKT", "-2 OKT" }, 1);
    grundOktAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::grundokt, grundOktBox);
    grundOktBox.setTooltip (u8 ("Hur långt under syran GRUND ligger."));
    addAndMakeVisible (grundOktBox);
    diceDjavul.accent = &accent;
    diceDjavul.onClick = [this] { rollSection (6); };
    addAndMakeVisible (diceDjavul);
    // ---- SYRA 2: MIDI
    midiChip.accent = &accent;
    midiAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::midiut, midiChip);
    midiChip.setTooltip (u8 ("Sekvenserarens toner skickas ut som MIDI, så SYRA kan spela andra maskiner. SÅR på kanal 1, BETSEL 2, LAKE 3."));
    addAndMakeVisible (midiChip);
    draMidi.accent = &accent;
    draMidi.makeFile = [this] { return proc.exportPatternMidi(); };
    draMidi.setTooltip (u8 ("Dra den här knappen till ett spår i Bitwig: mönstret följer med som en MIDI-fil (fyra varv)."));
    addAndMakeVisible (draMidi);
    fliksSeq.setTooltip (u8 ("Visa sekvenseraren."));
    flikVav.setTooltip (u8 ("Visa VÄVEN: tre slingor som flätas och löses upp i varandra."));
    addAndMakeVisible (fliksSeq);
    addAndMakeVisible (flikVav);

    addAndMakeVisible (scopeView);
    addAndMakeVisible (phStrip);

    // ================= SYRA 3: SEKV+, MOTOR, MOD, FX =================
    for (auto* b : { &flikSeq2, &flikMotor, &flikMod, &flikFx }) { b->accent = &accent; addAndMakeVisible (*b); }
    flikSeq2.onClick  = [this] { visaFlik (3); };
    flikMotor.onClick = [this] { visaFlik (4); };
    flikMod.onClick   = [this] { visaFlik (5); };
    flikFx.onClick    = [this] { visaFlik (6); };
    flikSeq2.setTooltip (u8 ("Mer sekvenserare: steglängd, riktning, arp, varianter A-H, polymeter och värden per steg."));
    flikMotor.setTooltip (u8 ("MOTOR: ÄKTA 303-krets, gamla SYRA 2 eller DJÄVUL. Kalibrering, vibrato och trasig."));
    flikMod.setTooltip (u8 ("Tre modulatorer, SVEP som bygger upp filtret över flera takter, och PUMP i takt."));
    flikFx.setTooltip (u8 ("12 distmodeller, KOMP och fem effektplatser i valfri ordning."));

    // SEKV+
    choiceBox (stegBox, ParamIDs::seqtakt, "Steglängd: åttondelar, trioler, sextondelar eller 32-delar.");
    choiceBox (riktnBox, ParamIDs::seqriktn, "Spelriktning. SPEGEL vänder tonerna runt grundtonen.");
    choiceBox (arpBox, ParamIDs::arp, "ARP: tangenterna du håller spelas i mönstrets rytm.");
    choiceBox (variantBox, ParamIDs::variant, "Variant A-H. C0-G0 på klaviaturen byter också.");
    kArpOkt   = &addKnob (ParamIDs::arpokt, "ARP OKT");
    kKedja    = &addKnob (ParamIDs::kedja, "KEDJA");
    kAccLen   = &addKnob (ParamIDs::acclangd, "ACC LÄNGD");
    kSlideLen = &addKnob (ParamIDs::slidelangd, "SLIDE LÄNGD");
    kChans    = &addKnob (ParamIDs::chans, "CHANS");
    kKedja->slider.setTooltip (u8 ("KEDJA: spela varianterna efter varandra, från den valda."));
    kAccLen->slider.setTooltip (u8 ("POLYMETER: accenterna går i egen längd (0 = som mönstret)."));
    kSlideLen->slider.setTooltip (u8 ("POLYMETER: slidesen går i egen längd (0 = som mönstret)."));
    for (auto* b : { &flyttaUpp, &flyttaNer, &speglaButton }) { b->accent = &accent; addAndMakeVisible (*b); }
    flyttaUpp.onClick = [this] { auto p = proc.getPattern(); syra::transposePattern (p, 1); proc.setPattern (p); };
    flyttaNer.onClick = [this] { auto p = proc.getPattern(); syra::transposePattern (p, -1); proc.setPattern (p); };
    speglaButton.onClick = [this] { auto p = proc.getPattern(); syra::invertPattern (p); proc.setPattern (p); };
    flyttaUpp.setTooltip (u8 ("Flytta alla toner en halvton upp (låsta steg står kvar)."));
    flyttaNer.setTooltip (u8 ("Flytta alla toner en halvton ner (låsta steg står kvar)."));
    laneBox.addItemList ({ "SANNOLIKHET", "RATCHET", "DRA", u8 ("CUTOFF-LÅS") }, 1);
    laneBox.setSelectedId (1, juce::dontSendNotification);
    laneBox.onChange = [this] { lane->lane = laneBox.getSelectedId() - 1; lane->repaint(); };
    addAndMakeVisible (laneBox);
    lane = std::make_unique<StepLane> (proc);
    lane->setTooltip (u8 ("Dra i staplarna. Dubbelklick återställer steget."));
    addAndMakeVisible (*lane);
    lane->refresh();

    // MOTOR
    choiceBox (motorBox, ParamIDs::motor, "ÄKTA: ny 303-krets. SYRA 2: gamla motorn. DJÄVUL: större omfång, kan självsvänga.");
    kVibHast = &addKnob (ParamIDs::vibhast, "VIB HAST");
    kVibDjup = &addKnob (ParamIDs::vibdjup, "VIB DJUP");
    kTrasig  = &addKnob (ParamIDs::trasig, "TRASIG");
    kTrasig->slider.setTooltip (u8 ("TRASIG: accenter och slides som ibland slår fel, som en sliten maskin."));
    {
        const char* ids[9]   = { ParamIDs::kvcf, ParamIDs::kres, ParamIDs::kacc, ParamIDs::kenv, ParamIDs::kdecay, ParamIDs::kslide, ParamIDs::kpw, ParamIDs::ksaw, ParamIDs::kbleed };
        const char* names[9] = { "VCF", "RESO", "ACC SVEP", "ENV", "DECAY", "SLIDE", "PULS", "SÅGKRÖK", "LÄCKA" };
        for (int i = 0; i < 9; ++i)
        {
            kKal[(size_t) i] = &addKnob (ids[i], names[i]);
            kKal[(size_t) i]->slider.setTooltip (u8 ("KALIBRERING: trimmar inne i maskinen. Mitten = fabriksinställd."));
        }
    }

    // MOD
    for (int m = 0; m < 3; ++m)
    {
        choiceBox (lfoFormBox[(size_t) m], ParamIDs::lfoForm[m], "Modulatorns form.");
        choiceBox (lfoTaktBox[(size_t) m], ParamIDs::lfoTakt[m], "Takt (synkad med låten) eller FRI.");
        choiceBox (lfoMalBox[(size_t) m], ParamIDs::lfoMal[m], "Vad modulatorn styr.");
        kLfoMangd[(size_t) m] = &addKnob (ParamIDs::lfoMangd[m], "MÄNGD");
        kLfoHz[(size_t) m]    = &addKnob (ParamIDs::lfoHz[m], "HZ");
    }
    kSvep    = &addKnob (ParamIDs::svep, "SVEP");
    kPump    = &addKnob (ParamIDs::pump, "PUMP");
    kPumpRel = &addKnob (ParamIDs::pumprel, "RELEASE");
    kSvep->slider.setTooltip (u8 ("SVEP: öppnar filtret steg för steg över 8, 16 eller 32 takter, som ett klassiskt acid-bygge."));
    kPump->slider.setTooltip (u8 ("PUMP: duckar hela maskinen på varje slag, som sidechain från en kick."));
    choiceBox (svepLangdBox, ParamIDs::sveplangd, "Hur många takter svepet tar.");
    choiceBox (svepFormBox, ParamIDs::svepform, "UPP, UPP/NER eller TRAPPA (ett steg per takt).");
    choiceBox (pumpTaktBox, ParamIDs::pumptakt, "Hur ofta det pumpar.");

    // FX
    choiceBox (distTypBox, ParamIDs::disttyp, "Distmodell. Nivån är utjämnad mellan modellerna.");
    choiceBox (kompPosBox, ParamIDs::komppos, "KOMP före eller efter disten.");
    kKomp = &addKnob (ParamIDs::komp, "KOMP");
    for (int i = 0; i < 5; ++i) choiceBox (fxBox[(size_t) i], ParamIDs::fxPlats[i], "Effektplats: ordningen uppifrån och ner.");
    kChor = { &addKnob (ParamIDs::chorhast, "CH HAST"), &addKnob (ParamIDs::chordjup, "CH DJUP"), &addKnob (ParamIDs::chormix, "CHORUS") };
    kFlan = { &addKnob (ParamIDs::flanhast, "FL HAST"), &addKnob (ParamIDs::flandjup, "FL DJUP"), &addKnob (ParamIDs::flanfb, "FL ÅTER"), &addKnob (ParamIDs::flanmix, "FLANGER") };
    kFas  = { &addKnob (ParamIDs::fashast, "FAS HAST"), &addKnob (ParamIDs::fasdjup, "FAS DJUP"), &addKnob (ParamIDs::fasfb, "FAS ÅTER"), &addKnob (ParamIDs::fasmix, "FAS") };
    kEq   = { &addKnob (ParamIDs::eqlag, "EQ LÅG"), &addKnob (ParamIDs::eqmitt, "EQ MITT"), &addKnob (ParamIDs::eqhog, "EQ HÖG") };
    kLimit = &addKnob (ParamIDs::limit, "LIMIT");

    addAndMakeVisible (grid);
    grid.refresh();
    visaFlik (0);

    updateAccent();
    startTimerHz (30);
}

SyraPanel::~SyraPanel()
{
    stopTimer();
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

Knob& SyraPanel::addKnob (const char* paramId, const char* text)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k->slider.setPopupDisplayEnabled (true, true, this, 900);
    k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    k->slider.setColour (juce::Slider::textBoxTextColourId, white);
    addAndMakeVisible (k->slider);
    k->label.setText (u8 (text), juce::dontSendNotification);   // u8: texterna är UTF-8 (förut blev Å Ä Ö trasiga)
    k->label.setFont (syraFont (11.f, true, 0.1f));
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setColour (juce::Label::textColourId, grey);
    k->label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k->label);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k->slider);
    knobs.push_back (std::move (k));
    return *knobs.back();
}

void SyraPanel::placeKnob (Knob& k, juce::Rectangle<int> area)
{
    auto lab = area.removeFromBottom (15);
    k.label.setBounds (lab.expanded (8, 0));
    const int s = juce::jmin (area.getWidth(), area.getHeight());
    k.slider.setBounds (area.withSizeKeepingCentre (s, s));
}

//==============================================================================
void SyraPanel::card (juce::Graphics& g, juce::Rectangle<int> r, const char* title, const char* sub)
{
    const auto f = r.toFloat();
    g.setColour (SyraColours::card);
    g.fillRoundedRectangle (f, 10.f);
    g.setColour (edge);
    g.drawRoundedRectangle (f.reduced (0.5f), 10.f, 1.f);
    g.setColour (accent);
    g.fillRoundedRectangle (f.getX() + 14.f, f.getY() + 13.f, 3.f, 12.f, 1.5f);
    g.setFont (syraFont (13.f, true, 0.18f));
    g.setColour (white);
    g.drawText (u8 (title), r.getX() + 24, r.getY() + 9, 220, 20, juce::Justification::centredLeft);
    if (sub != nullptr && *sub != 0)
    {
        g.setFont (syraFont (11.f, false));
        g.setColour (dim);
        const int tw = juce::roundToInt (juce::GlyphArrangement::getStringWidth (syraFont (13.f, true, 0.18f), u8 (title))) + 34;
        g.drawText (u8 (sub), r.getX() + tw, r.getY() + 9, r.getWidth() - tw - 40, 20, juce::Justification::centredLeft);
    }
}

void SyraPanel::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    // varningsrand överst i pH-färgen: specialutgåvans kännetecken
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (0, 0, getWidth(), 5);
        g.setColour (accent);
        g.fillRect (0, 0, getWidth(), 5);
        g.setColour (well);
        for (int x = -10; x < getWidth() + 10; x += 18)
        {
            juce::Path st;
            st.addQuadrilateral ((float) x, 5.f, (float) x + 9.f, 5.f, (float) x + 14.f, 0.f, (float) x + 5.f, 0.f);
            g.fillPath (st);
        }
    }

    // logga
    g.setColour (accent);
    g.setFont (syraFont (36.f, true, 0.12f));
    g.drawText ("SYRA", 24, 10, 120, 40, juce::Justification::centredLeft);
    g.setFont (syraFont (10.5f, true, 0.22f));
    g.setColour (grey);
    g.drawText (u8 ("MASKINHALLEN · ACIDMASKIN"), 26, 46, 320, 14, juce::Justification::centredLeft);

    // SPECIALUTGÅVA-skylt
    {
        const auto badge = juce::Rectangle<float> (204.f, 18.f, 128.f, 22.f);
        g.setColour (accent.withAlpha (0.12f));
        g.fillRoundedRectangle (badge, 4.f);
        g.setColour (accent);
        g.drawRoundedRectangle (badge.reduced (0.5f), 4.f, 1.f);
        g.setFont (syraFont (10.5f, true, 0.2f));
        g.drawText (u8 ("SPECIALUTGÅVA"), badge, juce::Justification::centred);
    }
    g.setFont (syraFont (11.f, true, 0.15f));
    g.setColour (dim);
    g.drawText (u8 ("STIL"), 866, 16, 42, 28, juce::Justification::centredRight);

    card (g, { 14, 60, 400, 190 }, "SKOP", "vågen efter allt");
    card (g, { 422, 60, 664, 190 }, "MAKRON", "en ratt, många saker");
    card (g, { 14, 258, 232, 196 }, "OSCILLATOR", "");
    card (g, { 254, 258, 392, 196 }, "FILTER", "elva sorters syra");
    card (g, { 654, 258, 168, 196 }, "ACCENT", "");
    card (g, { 830, 258, 256, 196 }, "EFFEKTER", "");
    if (visaVav)
    {
        card (g, { 14, 462, 1072, 204 }, "VÄVEN", "tre slingor som flätas och löses upp i varandra");
        g.setFont (syraFont (9.5f, true, 0.15f));
        g.setColour (dim);
        g.drawText (u8 ("SÅR = HUVUDRÖSTEN"), 708, 642, 300, 14, juce::Justification::centredLeft);
    }
    else if (flik == 2)
    {
        card (g, { 14, 462, 1072, 204 }, "DJÄVUL · GRUND", "Devil Fish-moddarna och ett eget sub-lager");
        g.setFont (syraFont (9.5f, true, 0.15f));
        g.setColour (dim);
        g.drawText (u8 ("DJÄVUL"), 26, 500, 300, 14, juce::Justification::centredLeft);
        g.drawText (u8 ("GRUND"), 362, 500, 300, 14, juce::Justification::centredLeft);
        g.drawText (u8 ("OKTAV"), 744, 532, 86, 14, juce::Justification::centredLeft);
        g.setColour (edge);
        g.drawVerticalLine (344, 504.f, 650.f);
        g.drawVerticalLine (850, 504.f, 650.f);
        g.setColour (grey);
        g.setFont (syraFont (11.f, false));
        g.drawFittedText (u8 ("Alla rattar i vila = exakt den gamla SYRA.\n\nGRUND läggs efter disten, så botten blir ren även när syran skriker. Prova FILTER-FM med KAVITATION eller FRÄTA 2."),
                          juce::Rectangle<int> (866, 504, 206, 150), juce::Justification::topLeft, 8);
    }
    else if (flik == 3)
    {
        card (g, { 14, 462, 1072, 204 }, "SEKV+", "polymeter, arp, varianter, värden per steg");
        g.setFont (syraFont (9.5f, true, 0.15f));
        g.setColour (dim);
        g.drawText (u8 ("PER STEG"), 554, 505, 200, 14, juce::Justification::centredLeft);
    }
    else if (flik == 4)
    {
        card (g, { 14, 462, 1072, 204 }, "MOTOR", "äkta 303-krets · kalibrering");
        g.setFont (syraFont (9.5f, true, 0.15f));
        g.setColour (dim);
        g.drawText (u8 ("KALIBRERING · TRIMMAR INNE I MASKINEN"), 252, 500, 500, 14, juce::Justification::centredLeft);
        g.setColour (edge);
        g.drawVerticalLine (236, 504.f, 650.f);
    }
    else if (flik == 5)
    {
        card (g, { 14, 462, 1072, 204 }, "MOD", "tre modulatorer · svep · pump");
        g.setFont (syraFont (9.5f, true, 0.15f));
        g.setColour (dim);
        g.drawText (u8 ("FORM · TAKT · MÅL"), 26, 500, 300, 12, juce::Justification::centredLeft);
        g.setColour (edge);
        g.drawVerticalLine (472, 504.f, 650.f);
        g.drawVerticalLine (602, 504.f, 650.f);
    }
    else if (flik == 6)
    {
        card (g, { 14, 462, 1072, 204 }, "FX", "12 distmodeller · komp · fem platser");
        g.setFont (syraFont (9.5f, true, 0.15f));
        g.setColour (dim);
        g.drawText (u8 ("ORDNING"), 206, 486, 100, 12, juce::Justification::centredLeft);
        g.setColour (edge);
        g.drawVerticalLine (196, 504.f, 650.f);
        g.drawVerticalLine (312, 504.f, 650.f);
    }
    else card (g, { 14, 462, 1072, 204 }, "SEKVENSERARE", "16 steg · följer värdens takt");

    // effektgruppernas namn
    g.setFont (syraFont (9.5f, true, 0.15f));
    g.setColour (dim);
    g.drawText (u8 ("PEDALDIST"), 840, 284, 200, 12, juce::Justification::centredLeft);
    g.drawText (u8 ("DUBDELAY"), 840, 340, 200, 12, juce::Justification::centredLeft);
    g.drawText (u8 ("RUM · UT"), 840, 396, 200, 12, juce::Justification::centredLeft);
}

void SyraPanel::resized()
{
    // toppraden
    prevButton.setBounds (346, 16, 26, 28);
    presetBox.setBounds (376, 16, 214, 28);
    nextButton.setBounds (594, 16, 26, 28);
    sparaButton.setBounds (626, 16, 60, 28);
    laddaButton.setBounds (690, 16, 60, 28);
    kvalBox.setBounds (756, 16, 108, 28);
    stilBox.setBounds (912, 16, 174, 28);

    // skop
    scopeView.setBounds (24, 90, 380, 150);

    // makron: SYRAHALT stor, tre makron, ANALOG, och ROLL / NUDGE
    placeKnob (*kSyrahalt, { 434, 84, 140, 128 });
    phStrip.setBounds (440, 212, 128, 30);
    placeKnob (*kSquelch, { 584, 104, 72, 92 });
    placeKnob (*kDubb,    { 656, 104, 72, 92 });
    placeKnob (*kBrann,   { 728, 104, 72, 92 });
    placeKnob (*kAnalog,  { 806, 104, 72, 92 });
    placeKnob (*kAlder,   { 878, 104, 72, 92 });
    kastButton.setBounds (960, 100, 114, 52);
    knuffButton.setBounds (960, 160, 114, 36);
    diceMakro.setBounds (1056, 66, 22, 22);

    // oscillator
    placeKnob (*kVag,    { 20, 284, 72, 78 });
    placeKnob (*kStam,   { 92, 284, 72, 78 });
    placeKnob (*kSub,    { 164, 284, 72, 78 });
    placeKnob (*kDetune, { 20, 368, 72, 78 });
    placeKnob (*kBredd,  { 92, 368, 72, 78 });
    subOktBox.setBounds (166, 378, 72, 24);
    dubbelChip.setBounds (166, 408, 72, 26);
    diceOsc.setBounds (216, 264, 22, 22);

    // filter
    filterSel->setBounds (264, 284, 372, 54);
    for (int i = 0; i < 5; ++i)
        placeKnob (*std::array<Knob*, 5> { kCutoff, kReso, kEnv, kDecay, kDriv }[(size_t) i], { 264 + i * 74, 344, 74, 90 });
    diceFilter.setBounds (616, 264, 22, 22);

    // accent
    placeKnob (*kAccent, { 660, 284, 78, 80 });
    placeKnob (*kWow,    { 738, 284, 78, 80 });
    placeKnob (*kSlide,  { 700, 368, 78, 80 });
    diceAccent.setBounds (792, 264, 22, 22);

    // effekter: tre rader små rattar
    const int fx = 840, fw = 58;
    placeKnob (*kDist,     { fx,          296, fw, 44 });
    placeKnob (*kDistGrad, { fx + fw,     296, fw, 44 });
    placeKnob (*kDistTon,  { fx + fw * 2, 296, fw, 44 });
    placeKnob (*kDelay,    { fx,          352, fw, 44 });
    placeKnob (*kDelayFb,  { fx + fw,     352, fw, 44 });
    placeKnob (*kDelayTon, { fx + fw * 2, 352, fw, 44 });
    delayTidBox.setBounds (fx + fw * 3 + 2, 362, 58, 24);
    placeKnob (*kRum,        { fx,          408, fw, 44 });
    placeKnob (*kRumStorlek, { fx + fw,     408, fw, 44 });
    placeKnob (*kNiva,       { fx + fw * 3, 408, fw, 44 });
    diceFx.setBounds (1056, 264, 22, 22);

    // sekvenserare: rattar och knappar till vänster, rutnätet till höger
    seqChip.setBounds (24, 494, 64, 24);
    placeKnob (*kLangd,  { 24,  520, 58, 62 });
    placeKnob (*kSwing,  { 82,  520, 58, 62 });
    placeKnob (*kGate,   { 140, 520, 58, 62 });
    placeKnob (*kTransp, { 198, 520, 58, 62 });
    vansterButton.setBounds (24, 594, 36, 26);
    hogerButton.setBounds (64, 594, 36, 26);
    muteraButton.setBounds (104, 594, 78, 26);
    rensaButton.setBounds (186, 594, 70, 26);
    midiChip.setBounds (24, 626, 92, 26);
    draMidi.setBounds (120, 626, 136, 26);
    diceSeq.setBounds (1056, 468, 22, 22);
    grid.setBounds (270, 488, 806, 176);

    // flikarna
    {   // sju flikar på rad
        PanelButton* tabs[7] = { &fliksSeq, &flikSeq2, &flikVav, &flikDjavul, &flikMotor, &flikMod, &flikFx };
        for (int i = 0; i < 7; ++i) tabs[i]->setBounds (628 + i * 60, 468, 57, 22);
    }

    // SEKV+
    stegBox.setBounds (24, 500, 76, 24);
    riktnBox.setBounds (104, 500, 92, 24);
    arpBox.setBounds (200, 500, 110, 24);
    variantBox.setBounds (314, 500, 66, 24);
    {
        Knob* ks[5] = { kArpOkt, kKedja, kAccLen, kSlideLen, kChans };
        for (int i = 0; i < 5; ++i) placeKnob (*ks[i], { 22 + i * 72, 530, 72, 70 });
    }
    flyttaUpp.setBounds (24, 610, 64, 26);
    flyttaNer.setBounds (92, 610, 64, 26);
    speglaButton.setBounds (160, 610, 84, 26);
    laneBox.setBounds (398, 500, 150, 24);
    lane->setBounds (398, 530, 678, 130);

    // MOTOR
    motorBox.setBounds (24, 500, 120, 26);
    placeKnob (*kVibHast, { 22, 536, 66, 74 });
    placeKnob (*kVibDjup, { 88, 536, 66, 74 });
    placeKnob (*kTrasig,  { 154, 536, 66, 74 });
    for (int i = 0; i < 9; ++i) placeKnob (*kKal[(size_t) i], { 250 + i * 80, 520, 80, 86 });

    // MOD
    for (int m = 0; m < 3; ++m)
    {
        const int y = 498 + m * 54;
        lfoFormBox[(size_t) m].setBounds (24, y + 12, 104, 24);
        lfoTaktBox[(size_t) m].setBounds (132, y + 12, 96, 24);
        lfoMalBox[(size_t) m].setBounds (232, y + 12, 104, 24);
        placeKnob (*kLfoMangd[(size_t) m], { 340, y, 58, 52 });
        placeKnob (*kLfoHz[(size_t) m],    { 398, y, 58, 52 });
    }
    placeKnob (*kSvep, { 490, 498, 76, 84 });
    svepLangdBox.setBounds (486, 592, 96, 24);
    svepFormBox.setBounds (486, 622, 96, 24);
    placeKnob (*kPump,    { 620, 498, 76, 84 });
    placeKnob (*kPumpRel, { 696, 498, 76, 84 });
    pumpTaktBox.setBounds (620, 592, 96, 24);

    // FX
    distTypBox.setBounds (24, 500, 120, 24);
    placeKnob (*kKomp, { 22, 530, 66, 74 });
    kompPosBox.setBounds (90, 552, 100, 24);
    for (int i = 0; i < 5; ++i) fxBox[(size_t) i].setBounds (204, 500 + i * 31, 100, 24);
    {
        Knob* row1[8] = { kChor[0], kChor[1], kChor[2], kFlan[0], kFlan[1], kFlan[2], kFlan[3], kLimit };
        Knob* row2[7] = { kFas[0], kFas[1], kFas[2], kFas[3], kEq[0], kEq[1], kEq[2] };
        for (int i = 0; i < 8; ++i) placeKnob (*row1[i], { 320 + i * 68, 496, 68, 76 });
        for (int i = 0; i < 7; ++i) placeKnob (*row2[i], { 320 + i * 68, 580, 68, 76 });
    }

    // DJÄVUL och GRUND (samma kort)
    for (int i = 0; i < 4; ++i)
        placeKnob (*std::array<Knob*, 4> { kDfFm, kDfSvep, kDfMuff, kDfVca }[(size_t) i], { 24 + i * 76, 520, 76, 84 });
    for (int i = 0; i < 5; ++i)
        placeKnob (*std::array<Knob*, 5> { kGrund, kGrundTon, kGrundLang, kGrundKnapp, kGrundDriv }[(size_t) i], { 360 + i * 76, 520, 76, 84 });
    grundOktBox.setBounds (744, 548, 86, 26);
    diceDjavul.setBounds (1056, 468, 22, 22);

    // VÄVEN (samma kort som sekvenseraren)
    placeKnob (*kFlata,    { 22,  498, 66, 74 });
    placeKnob (*kSmitta,   { 88,  498, 66, 74 });
    placeKnob (*kUpplos,   { 154, 498, 78, 74 });
    placeKnob (*kMutation, { 232, 498, 70, 74 });
    placeKnob (*kMinne,    { 302, 498, 62, 74 });
    upplosTaktBox.setBounds (154, 584, 78, 24);
    tarnaButton.setBounds (240, 584, 120, 24);
    weaveView->setBounds (374, 496, 324, 160);
    for (int m = 1; m < 3; ++m)
    {
        const int y = 498 + (m - 1) * 70;
        modChip[(size_t) m]->setBounds (708, y + 18, 74, 26);
        modFilterBox[(size_t) m].setBounds (786, y + 6, 104, 24);
        modOktBox[(size_t) m].setBounds (786, y + 34, 104, 24);
        placeKnob (*kModNiva[(size_t) m], { 894, y, 60, 62 });
        placeKnob (*kModLjus[(size_t) m], { 954, y, 60, 62 });
        placeKnob (*kModPan[(size_t) m],  { 1014, y, 60, 62 });
    }
}

//==============================================================================
void WeaveView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (SyraColours::well);
    g.fillRoundedRectangle (b, 6.f);
    const juce::Colour cols[3] = { accent, juce::Colour (0xffff7a2a), juce::Colour (0xff35d0c8) };
    const char* names[3] = { "SÅR", "BETSEL", "LAKE" };
    const float rowH = (b.getHeight() - 8.f) / 3.f;
    const float x0 = 52.f, cw = (b.getWidth() - x0 - 6.f) / 16.f;
    for (int m = 0; m < 3; ++m)
    {
        const auto pat = proc.liveModPattern (m);
        const float lvl = proc.modLevel[(size_t) m].load();
        const int step = proc.modStep[(size_t) m].load();
        const float y = 4.f + rowH * (float) m;
        g.setFont (syraFont (9.5f, true, 0.12f));
        g.setColour (cols[m].withAlpha (0.35f + 0.65f * juce::jlimit (0.f, 1.f, lvl)));
        g.drawText (juce::String::fromUTF8 (names[m]), 6, (int) y, 46, (int) rowH, juce::Justification::centredLeft);
        for (int k = 0; k < 16; ++k)
        {
            const auto r = juce::Rectangle<float> (x0 + cw * (float) k + 1.f, y + 3.f, cw - 2.f, rowH - 6.f);
            const auto& s = pat.s[(size_t) k];
            if (s.on && lvl > 0.001f)
            {
                const float hgt = 0.35f + 0.65f * (float) (s.note + 12 * (s.oct + 1)) / 36.f;
                auto cell = r.withTrimmedTop (r.getHeight() * (1.f - hgt));
                g.setColour (cols[m].withAlpha ((s.acc ? 0.95f : 0.55f) * (0.2f + 0.8f * lvl)));
                g.fillRoundedRectangle (cell, 2.f);
                if (s.slide) { g.setColour (cols[m].withAlpha (0.6f * lvl)); g.fillRect (cell.getRight(), cell.getY(), 2.f, 2.f); }
            }
            else
            {
                g.setColour (SyraColours::edge);
                g.fillRoundedRectangle (r.withTrimmedTop (r.getHeight() - 3.f), 1.f);
            }
            if (k == step)
            {
                g.setColour (SyraColours::white.withAlpha (0.8f));
                g.drawRoundedRectangle (r, 2.f, 1.f);
            }
        }
    }
}

//==============================================================================
float SyraPanel::plain (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

void SyraPanel::setPlain (const char* id, float value)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

void SyraPanel::rnd (const char* id, float lo, float hi) { setPlain (id, lo + rng.nextFloat() * (hi - lo)); }

void SyraPanel::rollSection (int section)
{
    switch (section)
    {
        case 0: // oscillator
            setPlain (ParamIDs::vag, rng.nextFloat() < 0.6f ? (rng.nextBool() ? 0.f : 1.f) : rng.nextFloat());
            rnd (ParamIDs::sub, 0.f, 0.5f);
            setPlain (ParamIDs::subokt, rng.nextFloat() < 0.75f ? 0.f : 1.f);
            setPlain (ParamIDs::dubbel, rng.nextFloat() < 0.4f ? 1.f : 0.f);
            rnd (ParamIDs::detune, 0.15f, 0.7f);
            rnd (ParamIDs::bredd, 0.5f, 1.f);
            break;
        case 1: // filter
            setPlain (ParamIDs::filtertyp, (float) rng.nextInt (kNumFilters));
            rnd (ParamIDs::cutoff, 0.25f, 0.6f);
            rnd (ParamIDs::reso, 0.5f, 0.92f);
            rnd (ParamIDs::envmod, 0.3f, 0.85f);
            rnd (ParamIDs::decay, 0.1f, 0.6f);
            rnd (ParamIDs::driv, 0.f, 0.7f);
            break;
        case 2: // accent
            rnd (ParamIDs::accent, 0.4f, 1.f);
            rnd (ParamIDs::wow, 0.f, 1.f);
            rnd (ParamIDs::slide, 0.15f, 0.7f);
            break;
        case 3: // effekter
            setPlain (ParamIDs::dist, rng.nextBool() ? 0.f : rng.nextFloat() * 0.6f);
            rnd (ParamIDs::distgrad, 0.2f, 0.9f);
            rnd (ParamIDs::distton, 0.2f, 0.8f);
            setPlain (ParamIDs::delay, rng.nextBool() ? 0.f : rng.nextFloat() * 0.45f);
            setPlain (ParamIDs::delaytid, (float) rng.nextInt (6));
            rnd (ParamIDs::delayfb, 0.2f, 0.7f);
            rnd (ParamIDs::delayton, 0.2f, 0.7f);
            rnd (ParamIDs::rum, 0.f, 0.35f);
            rnd (ParamIDs::rumstorlek, 0.1f, 0.8f);
            break;
        case 4: // makron
            rnd (ParamIDs::syrahalt, 1.f, 13.f);
            rnd (ParamIDs::squelch, 0.f, 0.5f);
            rnd (ParamIDs::dubb, 0.f, 0.5f);
            rnd (ParamIDs::brann, 0.f, 0.5f);
            break;
        case 6: // DJÄVUL och GRUND
            setPlain (ParamIDs::dffm, rng.nextFloat() < 0.5f ? 0.f : rng.nextFloat() * 0.6f);
            rnd (ParamIDs::dfsvep, 0.3f, 0.9f);
            setPlain (ParamIDs::dfmuff, rng.nextFloat() < 0.4f ? 0.f : rng.nextFloat() * 0.8f);
            setPlain (ParamIDs::dfvca, rng.nextFloat() < 0.5f ? 1.f : 0.25f + rng.nextFloat() * 0.6f);
            setPlain (ParamIDs::grund, rng.nextFloat() < 0.35f ? 0.f : 0.25f + rng.nextFloat() * 0.5f);
            rnd (ParamIDs::grundton, 0.f, 0.7f);
            setPlain (ParamIDs::grundlang, rng.nextBool() ? 1.f : 0.2f + rng.nextFloat() * 0.6f);
            rnd (ParamIDs::grundknapp, 0.1f, 0.6f);
            rnd (ParamIDs::grunddriv, 0.f, 0.5f);
            setPlain (ParamIDs::grundokt, rng.nextFloat() < 0.75f ? 1.f : 2.f);
            break;
        default: // mönster
        {
            auto pat = proc.getPattern();
            std::mt19937 r ((unsigned) rng.nextInt());
            auto style = syra::bankStyle (proc.currentBank.load());
            style.length = pat.length;
            syra::randomizePattern (pat, style, r);
            proc.setPattern (pat);
        }
    }
}

void SyraPanel::kast()
{
    const int bank = juce::jmax (0, stilBox.getSelectedId() - 1);
    auto s = syra::bankBase (bank, rng.nextInt (10));
    std::mt19937 r ((unsigned) rng.nextInt());
    std::uniform_real_distribution<float> j (-1.f, 1.f);
    auto jit = [&] (float& x, float amt) { x = syra::clampf (x + j (r) * amt, 0.f, 1.f); };
    jit (s.p.cutoff, 0.12f);  jit (s.p.resonance, 0.10f); jit (s.p.envMod, 0.15f);
    jit (s.p.decay, 0.12f);   jit (s.p.accent, 0.12f);    jit (s.p.wow, 0.25f);
    jit (s.p.slideTime, 0.15f); jit (s.p.filterDrive, 0.15f);
    s.p.syrahaltPH = syra::clampf (s.p.syrahaltPH + j (r) * 1.8f, 0.f, 14.f);
    s.squelch = std::max (0.f, j (r) * 0.3f);
    s.dubb    = std::max (0.f, j (r) * 0.3f);
    s.brann   = std::max (0.f, j (r) * 0.3f);
    syra::randomizePattern (s.pat, syra::bankStyle (bank), r);
    proc.loadSound (s);
    proc.currentName = "KAST";
    presetBox.setText ("KAST · " + u8 (syra::bankNames()[(size_t) bank].c_str()), juce::dontSendNotification);
}

void SyraPanel::knuff()
{
    for (auto* id : { ParamIDs::cutoff, ParamIDs::reso, ParamIDs::envmod, ParamIDs::decay, ParamIDs::accent,
                      ParamIDs::wow, ParamIDs::driv, ParamIDs::slide, ParamIDs::squelch })
        setPlain (id, juce::jlimit (0.f, 1.f, plain (id) + (rng.nextFloat() - 0.5f) * 0.12f));
    setPlain (ParamIDs::syrahalt, juce::jlimit (0.f, 14.f, plain (ParamIDs::syrahalt) + (rng.nextFloat() - 0.5f) * 1.2f));
    auto pat = proc.getPattern();
    std::mt19937 r ((unsigned) rng.nextInt());
    syra::mutatePattern (pat, syra::bankStyle (proc.currentBank.load()), r, 2);
    proc.setPattern (pat);
}

//==============================================================================
void SyraPanel::buildPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto* root = presetBox.getRootMenu();
    const auto& ps = syra::factoryPresets();
    const auto& banks = syra::bankNames();
    for (size_t b = 0; b < banks.size(); ++b)
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < ps.size(); ++i)
            if (ps[i].bank == (int) b)
                sub.addItem ((int) i + 1, juce::String::fromUTF8 (ps[i].name.c_str()));
        root->addSubMenu (u8 (banks[b].c_str()), sub);
    }
    userFiles = SyraProcessor::userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.syra");
    userFiles.sort();
    root->addSeparator();
    juce::PopupMenu mina;
    for (int i = 0; i < userFiles.size(); ++i)
        mina.addItem (1001 + i, userFiles[i].getFileNameWithoutExtension());
    if (userFiles.isEmpty())
        mina.addItem (999, u8 ("(inga sparade än)"), false);
    root->addSubMenu (u8 ("MINA PRESETS"), mina);

    const int prog = proc.currentProgram;
    if (proc.currentName == juce::String::fromUTF8 (ps[(size_t) juce::jlimit (0, (int) ps.size() - 1, prog)].name.c_str()))
        presetBox.setSelectedId (prog + 1, juce::dontSendNotification);
    else
        presetBox.setText (proc.currentName, juce::dontSendNotification);
}

void SyraPanel::loadPresetId (int id)
{
    if (id >= 1 && id <= (int) syra::factoryPresets().size())
    {
        proc.setCurrentProgram (id - 1);
        stilBox.setSelectedId (proc.currentBank.load() + 1, juce::dontSendNotification);
    }
    else if (id > 1000 && id - 1001 < userFiles.size())
    {
        if (proc.loadUserPreset (userFiles[id - 1001]))
            presetBox.setText (proc.currentName, juce::dontSendNotification);
    }
}

void SyraPanel::stepPreset (int dir)
{
    const int n = (int) syra::factoryPresets().size();
    const int next = (proc.currentProgram + dir + n) % n;
    presetBox.setSelectedId (next + 1, juce::sendNotificationSync);
}

void SyraPanel::savePreset()
{
    auto folder = SyraProcessor::userPresetFolder();
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (u8 ("Spara preset"), folder.getChildFile (proc.currentName + ".syra"), "*.syra");
    juce::Component::SafePointer<SyraPanel> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [self] (const juce::FileChooser& fc)
                          {
                              if (self == nullptr) return;
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (self->proc.saveUserPreset (f.withFileExtension (".syra")))
                                  self->buildPresetMenu();
                          });
}

void SyraPanel::loadPresetFile()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Ladda preset"), SyraProcessor::userPresetFolder(), "*.syra");
    juce::Component::SafePointer<SyraPanel> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self] (const juce::FileChooser& fc)
                          {
                              if (self == nullptr) return;
                              auto f = fc.getResult();
                              if (f.existsAsFile() && self->proc.loadUserPreset (f))
                                  self->presetBox.setText (self->proc.currentName, juce::dontSendNotification);
                          });
}

//==============================================================================
//==============================================================================
// SYRA 3: hjälp för valrutor och flikarnas innehåll
juce::ComboBox& SyraPanel::choiceBox (juce::ComboBox& b, const char* paramId, const char* tip)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        for (int i = 0; i < c->choices.size(); ++i) b.addItem (sprak::tr (c->choices[i]), i + 1);
    b.setTooltip (u8 (tip));
    addAndMakeVisible (b);
    comboAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, paramId, b));
    return b;
}

std::vector<juce::Component*> SyraPanel::tabComps (int tab)
{
    std::vector<juce::Component*> v;
    auto knob = [&v] (Knob* k) { if (k != nullptr) { v.push_back (&k->slider); v.push_back (&k->label); } };
    switch (tab)
    {
        case 3:
            for (auto* c : std::initializer_list<juce::Component*> { &stegBox, &riktnBox, &arpBox, &variantBox, &laneBox, &flyttaUpp, &flyttaNer, &speglaButton, lane.get() }) v.push_back (c);
            for (auto* k : { kArpOkt, kKedja, kAccLen, kSlideLen, kChans }) knob (k);
            break;
        case 4:
            v.push_back (&motorBox);
            for (auto* k : { kVibHast, kVibDjup, kTrasig }) knob (k);
            for (auto* k : kKal) knob (k);
            break;
        case 5:
            for (int m = 0; m < 3; ++m) { v.push_back (&lfoFormBox[(size_t) m]); v.push_back (&lfoTaktBox[(size_t) m]); v.push_back (&lfoMalBox[(size_t) m]);
                                          knob (kLfoMangd[(size_t) m]); knob (kLfoHz[(size_t) m]); }
            for (auto* c : std::initializer_list<juce::Component*> { &svepLangdBox, &svepFormBox, &pumpTaktBox }) v.push_back (c);
            for (auto* k : { kSvep, kPump, kPumpRel }) knob (k);
            break;
        case 6:
            v.push_back (&distTypBox); v.push_back (&kompPosBox);
            for (auto& b : fxBox) v.push_back (&b);
            knob (kKomp); knob (kLimit);
            for (auto* k : kChor) knob (k);
            for (auto* k : kFlan) knob (k);
            for (auto* k : kFas) knob (k);
            for (auto* k : kEq) knob (k);
            break;
        default: break;
    }
    v.erase (std::remove (v.begin(), v.end(), nullptr), v.end());
    return v;
}

//==============================================================================
float StepLane::valueOf (const syra::Step& st) const
{
    switch (lane)
    {
        case 1:  return float (st.ratch - 1) / 3.f;
        case 2:  return float (st.nudge) / 75.f;
        case 3:  return st.cut < 0 ? -1.f : float (st.cut) / 100.f;
        default: return float (st.prob) / 100.f;
    }
}

void StepLane::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (SyraColours::well);
    g.fillRoundedRectangle (b, 6.f);
    const float cw = (b.getWidth() - 8.f) / 16.f, h = b.getHeight() - 22.f;
    const char* txt[4] = { "%", "x", "%", "%" };
    for (int k = 0; k < 16; ++k)
    {
        const auto& st = pat.s[(size_t) k];
        const float v = valueOf (st);
        const auto cell = juce::Rectangle<float> (4.f + cw * (float) k + 2.f, 4.f, cw - 4.f, h);
        g.setColour (juce::Colours::white.withAlpha (k == playing ? 0.10f : 0.04f));
        g.fillRoundedRectangle (cell, 3.f);
        if (v >= 0.f)
        {
            const bool active = k < pat.length && st.on;
            g.setColour (accent.withAlpha (active ? 0.85f : 0.3f));
            g.fillRoundedRectangle (cell.withTrimmedTop (cell.getHeight() * (1.f - juce::jmax (0.04f, v))), 3.f);
        }
        juce::String label;
        switch (lane)
        {
            case 1:  label = juce::String (st.ratch) + txt[1]; break;
            case 2:  label = st.nudge > 0 ? juce::String (st.nudge) + txt[2] : "-"; break;
            case 3:  label = st.cut < 0 ? "-" : juce::String (st.cut); break;
            default: label = juce::String (st.prob) + txt[0]; break;
        }
        g.setFont (syraFont (9.5f, true, 0.05f));
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawText (label, (int) cell.getX(), (int) (h + 6.f), (int) cell.getWidth(), 14, juce::Justification::centred);
    }
}

void StepLane::edit (const juce::MouseEvent& e)
{
    const float cw = ((float) getWidth() - 8.f) / 16.f, h = (float) getHeight() - 22.f;
    const int k = juce::jlimit (0, 15, (int) (((float) e.x - 4.f) / cw));
    const float v = juce::jlimit (0.f, 1.f, 1.f - ((float) e.y - 4.f) / h);
    auto& st = pat.s[(size_t) k];
    switch (lane)
    {
        case 1:  st.ratch = 1 + juce::roundToInt (v * 3.f); break;
        case 2:  st.nudge = juce::roundToInt (v * 75.f); break;
        case 3:  st.cut = juce::roundToInt (v * 100.f); break;
        default: st.prob = juce::roundToInt (v * 100.f); break;
    }
    proc.setPattern (pat);
    repaint();
}

void StepLane::mouseDoubleClick (const juce::MouseEvent& e)
{
    const float cw = ((float) getWidth() - 8.f) / 16.f;
    const int k = juce::jlimit (0, 15, (int) (((float) e.x - 4.f) / cw));
    auto& st = pat.s[(size_t) k];
    switch (lane) { case 1: st.ratch = 1; break; case 2: st.nudge = 0; break; case 3: st.cut = -1; break; default: st.prob = 100; break; }
    proc.setPattern (pat);
    repaint();
}

void SyraPanel::visaFlik (int tab)
{
    flik = tab;
    const bool vav = tab == 1;
    visaVav = vav;
    std::vector<juce::Component*> seq { &seqChip, &vansterButton, &hogerButton, &muteraButton, &rensaButton, &diceSeq, &grid };
    for (auto* k : { kLangd, kSwing, kGate, kTransp }) { seq.push_back (&k->slider); seq.push_back (&k->label); }
    std::vector<juce::Component*> vv { &upplosTaktBox, &tarnaButton, weaveView.get() };
    for (auto* k : { kFlata, kSmitta, kUpplos, kMutation, kMinne }) { vv.push_back (&k->slider); vv.push_back (&k->label); }
    for (int m = 1; m < 3; ++m)
    {
        vv.push_back (modChip[(size_t) m].get()); vv.push_back (&modFilterBox[(size_t) m]); vv.push_back (&modOktBox[(size_t) m]);
        for (auto* k : { kModNiva[(size_t) m], kModLjus[(size_t) m], kModPan[(size_t) m] }) { vv.push_back (&k->slider); vv.push_back (&k->label); }
    }
    seq.push_back (&midiChip); seq.push_back (&draMidi);
    std::vector<juce::Component*> dj { &grundOktBox, &diceDjavul };
    for (auto* k : { kDfFm, kDfSvep, kDfMuff, kDfVca, kGrund, kGrundTon, kGrundLang, kGrundKnapp, kGrundDriv }) { dj.push_back (&k->slider); dj.push_back (&k->label); }
    for (auto* c : seq) c->setVisible (tab == 0);
    for (auto* c : vv) c->setVisible (tab == 1);
    for (auto* c : dj) c->setVisible (tab == 2);
    for (int t = 3; t <= 6; ++t)
        for (auto* c : tabComps (t)) c->setVisible (tab == t);
    fliksSeq.setAlpha (tab == 0 ? 1.f : 0.55f);
    flikVav.setAlpha (tab == 1 ? 1.f : 0.55f);
    flikDjavul.setAlpha (tab == 2 ? 1.f : 0.55f);
    flikSeq2.setAlpha (tab == 3 ? 1.f : 0.55f);
    flikMotor.setAlpha (tab == 4 ? 1.f : 0.55f);
    flikMod.setAlpha (tab == 5 ? 1.f : 0.55f);
    flikFx.setAlpha (tab == 6 ? 1.f : 0.55f);
    repaint();
}

void SyraPanel::updateAccent()
{
    const float ph = plain (ParamIDs::syrahalt);
    accent = SyraColours::forPH (ph);
    lnf.accent = accent;
    scopeView.accent = accent;
    grid.accent = accent;
    if (lane != nullptr) lane->accent = accent;
    if (weaveView != nullptr) weaveView->accent = accent;
    phStrip.ph = ph;
    scopeView.phText = "pH " + juce::String (ph, 1);
    lastPh = ph;
    repaint();
}

void SyraPanel::timerCallback()
{
    if (std::abs (plain (ParamIDs::syrahalt) - lastPh) > 0.02f) updateAccent();

    const int f = juce::roundToInt (plain (ParamIDs::filtertyp));
    if (f != lastFilter)
    {
        lastFilter = f;
        scopeView.filterName = juce::String::fromUTF8 (kFilterNames[juce::jlimit (0, kNumFilters - 1, f)]);
    }

    const int pv = proc.patternVersion.load();
    if (pv != lastPatternVersion) { lastPatternVersion = pv; grid.refresh(); if (lane != nullptr) lane->refresh(); }

    const int step = proc.currentStep.load();
    if (step != grid.playing) { grid.playing = step; grid.repaint(); if (lane != nullptr) { lane->playing = step; lane->repaint(); } }

    const bool seqOn = plain (ParamIDs::seqpa) > 0.5f;
    grid.setAlpha (seqOn ? 1.f : 0.45f);

    scopeView.repaint();
}

//==============================================================================
SyraEditor::SyraEditor (SyraProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    sprak::laddaOm();
    byggPanel();
    sprakKnapp.accent = SyraColours::acid;
    sprakKnapp.onClick = [this]
    {
        sprak::sattEngelska (! sprak::engelska());
        juce::Component::SafePointer<SyraEditor> self (this);
        juce::MessageManager::callAsync ([self] { if (self != nullptr) self->byggPanel(); });
    };
    addAndMakeVisible (sprakKnapp);
    addChildComponent (licensRuta);
    setSize (kW, kH);
}

SyraEditor::~SyraEditor() = default;

void SyraEditor::byggPanel()
{
    panel.reset();
    panel = std::make_unique<SyraPanel> (proc);
    sprak::oversattAllt (*panel);
    addAndMakeVisible (*panel);
    sprakKnapp.toFront (false);
    sprakKnapp.repaint();
    licensRuta.texter();
    licensRuta.toFront (false);
    if (getWidth() > 0) resized();
}

void SyraEditor::resized()
{
    if (panel != nullptr) panel->setBounds (getLocalBounds());
    sprakKnapp.setBounds (150, 26, 38, 14);
    licensRuta.setBounds (getLocalBounds());
    licensRuta.toFront (false);
}
