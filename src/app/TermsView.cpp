// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.10 (Phase 27b): the Terms window. See TermsView.h.
#include "TermsView.h"
#include "ThemeInk.h"
#include "TermsText.h"  // generated from docs/Terms.md
#include <functional>

namespace
{
constexpr int pad = 12, gap = 6, buttonH = 26;
constexpr lmw::app::ThemeInk ink = lmw::app::kFg, paper = lmw::app::kBg;  // Spec S6.29: the theme's text and page
constexpr lmw::app::ThemeInk quiet = lmw::app::kQuiet;                    // topic after a Find hit: at least 7:1

juce::String utf8(const std::string& s)
{
    return juce::String::fromUTF8(s.c_str());
}

// A button with a visible keyboard focus (a thick black ring); a See also button also tells the list when it
// gets the focus (Tab), so the list scrolls to it.
class FocusButton : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    std::function<void(juce::Component&)> onFocus;

    void focusGained(FocusChangeType) override
    {
        repaint();
        if (onFocus)
        {
            onFocus(*this);
        }
    }

    void focusLost(FocusChangeType) override
    {
        repaint();
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        if (!hasKeyboardFocus(false))
        {
            return;
        }
        g.setColour(ink);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.5f), 6.0f, 3.0f);
    }
};

using SeeAlsoButton = FocusButton;
}  // namespace

// Spec S7.17: a term as plain text (name, text, Where, See also), for Copy term / Copy all shown.
juce::String TermsView::plainText(const lmw::terms::Term& t)
{
    std::string out = t.name + "\n" + t.text + "\n";
    if (!t.where.empty())
    {
        out += "Where: " + t.where + "\n";
    }
    for (std::size_t i = 0; i < t.seeAlso.size(); ++i)
    {
        out += (i == 0 ? "See also: " : ", ") + t.seeAlso[i];
    }
    if (!t.seeAlso.empty())
    {
        out += "\n";
    }
    return utf8(out);
}

namespace
{
// Spec S7.17 (A): a term's text in a read-only editor, so it can be selected (drag, double-click a word, Ctrl+A)
// and copied (Ctrl+C); right-click adds Copy term and Copy all shown. Paragraphs and "- " items (B) as in Terms.md.
class TermText final : public juce::TextEditor
{
public:
    std::function<void()> copyTerm, copyAll;
    std::function<void(juce::Component&)> onFocus;

    TermText()
    {
        setMultiLine(true, true);
        setReadOnly(true);
        setCaretVisible(false);
        setScrollbarsShown(false);
        setPopupMenuEnabled(true);
        setEscapeAndReturnKeysConsumed(false);  // Escape closes the window
        setIndents(0, 0);
        setBorder({});
        setColour(backgroundColourId, juce::Colours::transparentBlack);
        setColour(outlineColourId, juce::Colours::transparentBlack);
        setColour(focusedOutlineColourId, ink);  // keyboard focus shows (Tab reaches the text)
        setMouseCursor(juce::MouseCursor::IBeamCursor);
    }

    void add(const juce::String& s, juce::FontOptions f, juce::Colour c)
    {
        setFont(f);
        setColour(textColourId, c);
        insertTextAtCaret(s);
    }

    void addPopupMenuItems(juce::PopupMenu& m, const juce::MouseEvent* e) override
    {
        m.addItem(copyTermId, "Copy term", true);
        m.addItem(copyAllId, "Copy all shown", true);
        m.addSeparator();
        juce::TextEditor::addPopupMenuItems(m, e);
    }

    void performPopupMenuAction(int id) override
    {
        if (id == copyTermId && copyTerm)
        {
            copyTerm();
        }
        else if (id == copyAllId && copyAll)
        {
            copyAll();
        }
        else
        {
            juce::TextEditor::performPopupMenuAction(id);
        }
    }

    void focusGained(FocusChangeType t) override
    {
        juce::TextEditor::focusGained(t);
        if (onFocus)
        {
            onFocus(*this);
        }
    }

private:
    static constexpr int copyTermId = 0x5170, copyAllId = 0x5171;
};

// Display form of the text: "- " items with a bullet.
juce::String display(const std::string& text)
{
    std::string out;
    std::size_t at = 0;
    while (at <= text.size())
    {
        const auto nl = text.find('\n', at);
        auto line = text.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
        if (line.rfind("- ", 0) == 0)
        {
            line = "  \u2022 " + line.substr(2);
        }
        out += line;
        if (nl == std::string::npos)
        {
            break;
        }
        out += '\n';
        at = nl + 1;
    }
    return utf8(out);
}
}  // namespace

// One term: name (bold; "> " when marked; its topic after it in Find), text, Where line, See also buttons.
class TermsView::Card final : public juce::Component
{
public:
    Card(const lmw::terms::Term& t, bool withTopic, bool isMarked, TermsView& owner) : term(t)
    {
        body.add((isMarked ? "> " : "") + utf8(t.name), juce::FontOptions(18.0f, juce::Font::bold), ink);
        if (withTopic)
        {
            body.add("   " + utf8(t.topic), juce::FontOptions(15.0f, juce::Font::italic), quiet);
        }
        body.add("\n" + display(t.text), juce::FontOptions(16.0f), ink);
        if (!t.where.empty())
        {
            body.add("\nWhere: ", juce::FontOptions(16.0f, juce::Font::bold), ink);
            body.add(utf8(t.where), juce::FontOptions(16.0f), ink);
        }
        body.moveCaretToTop(false);
        body.setTitle(utf8(t.name));
        body.setDescription(utf8(t.text + (t.where.empty() ? "" : " Where: " + t.where)));
        body.copyTerm = [&t]
        {
            juce::SystemClipboard::copyTextToClipboard(plainText(t));
        };
        body.copyAll = [&owner]
        {
            owner.copyAllShown();
        };
        body.onFocus = [&owner](juce::Component& c)
        {
            owner.ensureVisible(c);
        };
        addAndMakeVisible(body);
        setTitle(utf8(t.name));
        if (!t.seeAlso.empty())
        {
            seeLabel.setText("See also:", juce::dontSendNotification);
            seeLabel.setFont(juce::FontOptions(15.0f, juce::Font::bold));
            seeLabel.setColour(juce::Label::textColourId, ink);
            addAndMakeVisible(seeLabel);
        }
        for (const auto& name : t.seeAlso)
        {
            auto b = std::make_unique<SeeAlsoButton>(utf8(name));
            b->setTooltip("Show the term " + utf8(name));
            b->onClick = [&owner, name]
            {
                owner.jumpTo(name);
            };
            b->onFocus = [&owner](juce::Component& c)
            {
                owner.ensureVisible(c);
            };
            addAndMakeVisible(*b);
            buttons.push_back(std::move(b));
        }
    }

    // Lays out for `width`; returns the height.
    int layout(int width)
    {
        const int inner = std::max(100, width - 2 * pad);
        body.setBounds(pad, pad, inner, 1);  // the text's own height (not the box's)
        const int textH = body.getTextHeight() + 4;
        body.setBounds(pad, pad, inner, textH);
        int x = pad, y = pad + textH + gap;
        if (!buttons.empty())
        {
            const int lw = 76;
            seeLabel.setBounds(x, y, lw, buttonH);
            x += lw;
            for (auto& b : buttons)
            {
                const int bw = b->getBestWidthForHeight(buttonH) + 8;
                if (x + bw > pad + inner && x > pad + lw)
                {
                    x = pad + lw;
                    y += buttonH + 4;
                }
                b->setBounds(x, y, bw, buttonH);
                x += bw + 6;
            }
            y += buttonH;
        }
        return y + pad;
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(lmw::app::kQuiet.withAlpha(0.35f));  // a faint rule (decoration; S6.29: either theme)
        g.drawHorizontalLine(getHeight() - 1, static_cast<float>(pad), static_cast<float>(getWidth() - pad));
    }

    const lmw::terms::Term& term;

    juce::Component* firstButton()
    {
        return buttons.empty() ? nullptr : buttons.front().get();
    }

    juce::TextEditor& textBox()
    {
        return body;
    }

private:
    TermText body;
    juce::Label seeLabel;
    std::vector<std::unique_ptr<SeeAlsoButton>> buttons;
};

// The list: topic headings (list mode only) and the cards.
class TermsView::Content final : public juce::Component
{
public:
    std::vector<std::unique_ptr<juce::Label>> topics;
    std::vector<std::unique_ptr<Card>> cards;
    std::vector<juce::Component*> order;  // topics and cards, top to bottom

    void layout(int width)
    {
        int y = 0;
        for (auto* c : order)
        {
            if (auto* card = dynamic_cast<Card*>(c))
            {
                const int h = card->layout(width);
                card->setBounds(0, y, width, h);
                y += h;
            }
            else
            {
                c->setBounds(pad, y + 8, width - 2 * pad, 30);
                y += 40;
            }
        }
        setSize(width, std::max(y, 1));
    }

    Card* cardOf(const std::string& name)
    {
        for (auto& c : cards)
        {
            if (c->term.name == name)
            {
                return c.get();
            }
        }
        return nullptr;
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(paper);
    }
};

TermsView::TermsView() : content(std::make_unique<Content>())
{
    std::string md;
    for (const char* part : lmw::terms::textParts)
    {
        md += part;
    }
    terms = lmw::terms::parse(md);

    findLabel.setColour(juce::Label::textColourId, ink);
    findLabel.setFont(juce::FontOptions(16.0f));
    addAndMakeVisible(findLabel);
    find.setTitle("Find a term");
    find.setTextToShowWhenEmpty("a word, for example cutoff", lmw::app::kQuiet);  // at least 7:1 (S6.29)
    find.setFont(juce::FontOptions(16.0f));
    find.setColour(juce::TextEditor::backgroundColourId, paper);
    find.setColour(juce::TextEditor::textColourId, ink);
    find.setColour(juce::TextEditor::outlineColourId, ink);
    find.setColour(juce::TextEditor::focusedOutlineColourId, ink);
    find.setEscapeAndReturnKeysConsumed(false);  // Escape closes the window
    find.onTextChange = [this]
    {
        mark.clear();
        rebuild();
        viewport.setViewPosition(0, 0);
    };
    addAndMakeVisible(find);
    for (auto* l : {&count, &none})
    {
        l->setColour(juce::Label::textColourId, ink);
        l->setFont(juce::FontOptions(16.0f));
    }
    addAndMakeVisible(count);
    allButton = std::make_unique<FocusButton>("Show all");
    allButton->setTooltip("Empty Find and show every term by topic");
    allButton->onClick = [this]
    {
        showAll();
    };
    addAndMakeVisible(*allButton);
    viewport.setViewedComponent(content.get(), false);
    viewport.setScrollBarsShown(true, false);
    viewport.setWantsKeyboardFocus(false);
    addAndMakeVisible(viewport);
    addChildComponent(none);  // over the (empty) list
    setTitle("Terms");
    setSize(760, 640);
    rebuild();
}

TermsView::~TermsView() = default;

void TermsView::paint(juce::Graphics& g)
{
    g.fillAll(paper);
    g.setColour(ink);
    g.drawHorizontalLine(viewport.getY() - 1, 0.0f, static_cast<float>(getWidth()));
}

void TermsView::resized()
{
    auto r = getLocalBounds().reduced(pad);
    auto top = r.removeFromTop(30);
    findLabel.setBounds(top.removeFromLeft(48));
    allButton->setBounds(top.removeFromRight(96));
    top.removeFromRight(gap);
    count.setBounds(top.removeFromRight(130));
    top.removeFromRight(gap);
    find.setBounds(top);
    r.removeFromTop(gap);
    none.setBounds(r.removeFromTop(0).withHeight(30).translated(0, 8));
    viewport.setBounds(getLocalBounds().withTrimmedTop(pad + 30 + gap));
    layoutContent();
}

void TermsView::layoutContent()
{
    content->layout(viewport.getMaximumVisibleWidth());
}

void TermsView::updateCount()
{
    const auto total = static_cast<int>(terms.size());
    count.setText(juce::String(findMode ? static_cast<int>(shown.size()) : total) + " of " + juce::String(total) +
                      " terms",
                  juce::dontSendNotification);
    none.setVisible(findMode && shown.empty());
    if (none.isVisible())
    {
        none.setText("No term has \"" + find.getText().trim() + "\"", juce::dontSendNotification);
    }
}

void TermsView::rebuild()
{
    const auto want = find.getText().toStdString();
    findMode = !juce::String(want).trim().isEmpty();
    shown.clear();
    if (findMode)
    {
        shown = lmw::terms::find(terms, want);
    }
    else
    {
        for (const auto& t : terms)
        {
            shown.push_back(&t);
        }
    }

    content->order.clear();
    content->cards.clear();
    content->topics.clear();
    std::string topic;
    for (const auto* t : shown)
    {
        if (!findMode && t->topic != topic)
        {
            topic = t->topic;
            auto l = std::make_unique<juce::Label>(juce::String(), utf8(topic));
            l->setFont(juce::FontOptions(22.0f, juce::Font::bold));
            l->setColour(juce::Label::textColourId, ink);
            content->addAndMakeVisible(*l);
            content->order.push_back(l.get());
            content->topics.push_back(std::move(l));
        }
        auto c = std::make_unique<Card>(*t, findMode, !mark.empty() && t->name == mark, *this);
        content->addAndMakeVisible(*c);
        content->order.push_back(c.get());
        content->cards.push_back(std::move(c));
    }
    updateCount();
    layoutContent();
}

bool TermsView::jumpTo(const std::string& name)
{
    if (lmw::terms::byName(terms, name) == nullptr)
    {
        return false;
    }
    // Called from a See also button that rebuild() deletes: do the work after the click has returned.
    juce::Component::SafePointer<TermsView> safe(this);
    juce::MessageManager::callAsync(
        [safe, name]
        {
            if (safe == nullptr)
            {
                return;
            }
            safe->mark = name;
            safe->find.setText({}, false);
            safe->rebuild();
            auto* c = safe->content->cardOf(name);
            if (c != nullptr)
            {
                safe->viewport.setViewPosition(0, c->getY());
            }
            // Keyboard: on to the jumped-to term's first See also button (Tab goes on through its others).
            if (auto* b = c != nullptr ? c->firstButton() : nullptr)
            {
                b->grabKeyboardFocus();
            }
            else
            {
                safe->find.grabKeyboardFocus();
            }
        });
    return true;
}

void TermsView::showAll()
{
    mark.clear();
    find.setText({}, false);
    rebuild();
    viewport.setViewPosition(0, 0);
}

void TermsView::setFind(const juce::String& text)
{
    find.setText(text, true);  // onTextChange rebuilds
}

void TermsView::ensureVisible(juce::Component& c)
{
    const auto area = content->getLocalArea(&c, c.getLocalBounds());
    const auto view = viewport.getViewArea();
    if (area.getY() < view.getY())
    {
        viewport.setViewPosition(0, area.getY() - pad);
    }
    else if (area.getBottom() > view.getBottom())
    {
        viewport.setViewPosition(0, area.getBottom() - view.getHeight() + pad);
    }
}

void TermsView::lookAndFeelChanged()
{
    find.setTextToShowWhenEmpty("a word, for example cutoff", lmw::app::kQuiet);
    const auto at = viewport.getViewPosition();  // the text keeps its colours per run: build it in the new theme
    rebuild();
    viewport.setViewPosition(at);
}

void TermsView::copyAllShown()
{
    juce::String all;
    for (const auto* t : shown)
    {
        all += (all.isEmpty() ? "" : "\n") + plainText(*t);
    }
    juce::SystemClipboard::copyTextToClipboard(all);
}

juce::TextEditor* TermsView::textOf(const std::string& name)
{
    auto* c = content->cardOf(name);
    return c != nullptr ? &c->textBox() : nullptr;
}
