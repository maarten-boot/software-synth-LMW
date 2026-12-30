// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.22 F (Phase 118, user 2026-12-30): the Presets and LAYER choices as a pane that stays open until an item
// is picked, Esc or a click outside — in place of a drop-down menu whose submenus close when the mouse strays.
// Groups on the left (a click shows their items; hovering changes nothing), the chosen group's items on the right,
// buttons above and below. Colours from the look and feel's popup-menu colours (themes, contrast: S6.2, S6.42).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace lmw::choice
{

struct Item
{
    int id = 0;  // what pick() gets; 0 with header
    juce::String text;
    bool ticked = false;
    bool header = false;  // a line with a title ("World") that cannot be picked
};

struct Group
{
    juce::String title;
    std::vector<Item> items;
};

struct Model
{
    juce::String title;
    std::vector<Item> top, bottom;  // buttons above and below the lists
    std::vector<Group> groups;
};

class Pane : public juce::Component
{
public:
    // `remembered`: the group shown first, updated as the user chooses (kept by the caller between openings).
    // `pick` runs once after the pane has closed: the id, or 0 when nothing was picked.
    Pane(Model m, int& remembered, std::function<void(int)> pick)
        : model(std::move(m)), group(remembered), onPick(std::move(pick))
    {
        setOpaque(true);
        title.setText(model.title, juce::dontSendNotification);
        title.setFont(title.getFont().boldened());
        addAndMakeVisible(title);
        for (auto* list : {&buttonsTop, &buttonsBottom})
        {
            const auto& row = list == &buttonsTop ? model.top : model.bottom;
            for (const auto& it : row)
            {
                auto b = std::make_unique<juce::TextButton>(it.text);
                b->setToggleState(it.ticked, juce::dontSendNotification);
                b->onClick = [this, id = it.id]
                {
                    choose(id);
                };
                addAndMakeVisible(*b);
                list->push_back(std::move(b));
            }
        }
        groups.model.rows = [this]
        {
            return static_cast<int>(model.groups.size());
        };
        groups.model.text = [this](int r)
        {
            return model.groups[static_cast<std::size_t>(r)].title;
        };
        groups.model.isHeader = [](int)
        {
            return false;
        };
        groups.model.clicked = [this](int r)
        {
            showGroup(r, false);
        };
        groups.model.selected = [this](int r)
        {
            showGroup(r, false);
        };
        groups.model.enter = [this](int)
        {
            items.grabKeyboardFocus();
        };
        items.model.rows = [this]
        {
            return static_cast<int>(current().size());
        };
        items.model.text = [this](int r)
        {
            return current()[static_cast<std::size_t>(r)].text;
        };
        items.model.isHeader = [this](int r)
        {
            return current()[static_cast<std::size_t>(r)].header;
        };
        items.model.clicked = [this](int r)
        {
            pickRow(r);
        };
        items.model.selected = [](int)
        {
        };
        items.model.enter = [this](int r)
        {
            pickRow(r);
        };
        groups.onKey = [this](const juce::KeyPress& k)
        {
            if (k.isKeyCode(juce::KeyPress::rightKey))
            {
                items.grabKeyboardFocus();
                if (items.getSelectedRow() < 0)
                {
                    items.selectRow(firstItemRow());
                }
                return true;
            }
            return jump(groups, k);
        };
        items.onKey = [this](const juce::KeyPress& k)
        {
            if (k.isKeyCode(juce::KeyPress::leftKey))
            {
                groups.grabKeyboardFocus();
                return true;
            }
            return jump(items, k);
        };
        for (auto* l : {&groups, &items})
        {
            l->setModel(&l->model);
            l->setWantsKeyboardFocus(true);
            addAndMakeVisible(*l);
        }
        group = juce::jlimit(0, juce::jmax(0, static_cast<int>(model.groups.size()) - 1), group);
        groups.selectRow(group);
    }

    ~Pane() override
    {
        juce::MessageManager::callAsync(
            [f = std::move(onPick), id = picked]
            {
                f(id);
            });
    }

    // Opens the pane next to `target`, on the desktop (also in a plugin window).
    static void show(Model m, juce::LookAndFeel& lf, int& remembered, juce::Component& target,
                     std::function<void(int)> pick)
    {
        auto pane = std::make_unique<Pane>(std::move(m), remembered, std::move(pick));
        pane->setLookAndFeel(&lf);
        pane->fit(target);
        auto* p = pane.get();
        juce::CallOutBox::launchAsynchronously(std::move(pane), target.getScreenBounds(), nullptr);
        p->groups.grabKeyboardFocus();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
        g.setColour(findColour(juce::PopupMenu::textColourId).withAlpha(0.5f));
        g.drawVerticalLine(items.getX() - 3, static_cast<float>(items.getY()), static_cast<float>(items.getBottom()));
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(6);
        title.setBounds(r.removeFromTop(rowHeight()));
        const auto buttonRow = [&](std::vector<std::unique_ptr<juce::TextButton>>& list, juce::Rectangle<int> row)
        {
            for (auto& b : list)
            {
                const int w = juce::jmin(row.getWidth(), b->getBestWidthForHeight(row.getHeight()) + 16);
                b->setBounds(row.removeFromLeft(w));
                row.removeFromLeft(6);
            }
        };
        if (!buttonsTop.empty())
        {
            buttonRow(buttonsTop, r.removeFromTop(rowHeight() + 4));
            r.removeFromTop(6);
        }
        if (!buttonsBottom.empty())
        {
            buttonRow(buttonsBottom, r.removeFromBottom(rowHeight() + 4));
            r.removeFromBottom(6);
        }
        groups.setBounds(r.removeFromLeft(groupWidth));
        r.removeFromLeft(6);
        items.setBounds(r);
        groups.setRowHeight(rowHeight());
        items.setRowHeight(rowHeight());
    }

    int shownGroup() const noexcept
    {
        return group;
    }

private:
    struct RowModel : juce::ListBoxModel
    {
        std::function<int()> rows;
        std::function<juce::String(int)> text;
        std::function<bool(int)> isHeader;
        std::function<void(int)> clicked, selected, enter;
        juce::ListBox* owner = nullptr;

        int getNumRows() override
        {
            return rows();
        }

        void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool isSelected) override
        {
            if (row < 0 || row >= rows() || owner == nullptr)
            {
                return;
            }
            const auto& c = *owner;
            const auto text_ = text(row);
            if (isHeader(row))
            {  // a separator line with its title
                g.setColour(c.findColour(juce::PopupMenu::textColourId));
                g.setFont(juce::FontOptions(static_cast<float>(h) * 0.62f).withStyle("Bold"));
                g.drawText(text_, 6, 0, w - 12, h, juce::Justification::centredLeft);
                g.drawHorizontalLine(h - 2, 4.0f, static_cast<float>(w - 4));
                return;
            }
            if (isSelected)
            {
                g.fillAll(c.findColour(juce::PopupMenu::highlightedBackgroundColourId));
            }
            g.setColour(
                c.findColour(isSelected ? juce::PopupMenu::highlightedTextColourId : juce::PopupMenu::textColourId));
            g.setFont(juce::FontOptions(static_cast<float>(h) * 0.62f));
            g.drawText(text_, 6, 0, w - 12, h, juce::Justification::centredLeft);
        }

        void listBoxItemClicked(int row, const juce::MouseEvent&) override
        {
            if (row >= 0 && row < rows() && !isHeader(row))
            {
                clicked(row);
            }
        }

        void selectedRowsChanged(int row) override
        {
            if (row >= 0 && row < rows())
            {
                selected(row);
            }
        }

        void returnKeyPressed(int row) override
        {
            if (row >= 0 && row < rows() && !isHeader(row))
            {
                enter(row);
            }
        }
    };

    struct List : juce::ListBox
    {
        RowModel model;
        std::function<bool(const juce::KeyPress&)> onKey;

        List()
        {
            model.owner = this;
        }

        bool keyPressed(const juce::KeyPress& k) override
        {
            return (onKey && onKey(k)) || juce::ListBox::keyPressed(k);
        }
    };

    const std::vector<Item>& current() const
    {
        static const std::vector<Item> none;
        return group >= 0 && group < static_cast<int>(model.groups.size())
                   ? model.groups[static_cast<std::size_t>(group)].items
                   : none;
    }

    int firstItemRow() const
    {
        for (std::size_t i = 0; i < current().size(); ++i)
        {
            if (!current()[i].header)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    void showGroup(int r, bool)
    {
        if (r == shown)
        {
            return;
        }
        shown = group = r;
        if (groups.getSelectedRow() != r)
        {
            groups.selectRow(r);
        }
        items.deselectAllRows();
        items.updateContent();
        items.scrollToEnsureRowIsOnscreen(0);
        items.repaint();
    }

    void pickRow(int r)
    {
        if (r >= 0 && r < static_cast<int>(current().size()) && !current()[static_cast<std::size_t>(r)].header)
        {
            choose(current()[static_cast<std::size_t>(r)].id);
        }
    }

    void choose(int id)
    {
        picked = id;
        if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
        {
            box->dismiss();
        }
    }

    // A letter or digit: the next row (after the selected one) whose text starts with it.
    bool jump(List& l, const juce::KeyPress& k)
    {
        const auto c = juce::CharacterFunctions::toLowerCase(k.getTextCharacter());
        if (!juce::CharacterFunctions::isLetterOrDigit(c) || k.getModifiers().isCommandDown())
        {
            return false;
        }
        const int n = l.model.rows();
        for (int s = 1; s <= n; ++s)
        {
            const int r = (juce::jmax(0, l.getSelectedRow()) + s) % n;
            if (!l.model.isHeader(r) && juce::CharacterFunctions::toLowerCase(l.model.text(r)[0]) == c)
            {
                l.selectRow(r);
                return true;
            }
        }
        return true;
    }

    int rowHeight() const
    {
        return juce::roundToInt(getLookAndFeel().getPopupMenuFont().getHeight() * 1.5f);
    }

    void fit(juce::Component& target)
    {
        int widest = 0, most = 0;
        const auto font = getLookAndFeel().getPopupMenuFont();
        const auto width = [&](const juce::String& s)
        {
            return juce::roundToInt(juce::GlyphArrangement::getStringWidth(font, s));
        };
        int groupW = 0;
        for (const auto& g : model.groups)
        {
            groupW = juce::jmax(groupW, width(g.title));
            most = juce::jmax(most, static_cast<int>(g.items.size()));
            for (const auto& it : g.items)
            {
                widest = juce::jmax(widest, width(it.text));
            }
        }
        groupWidth = groupW + 24;
        const auto screen = juce::Desktop::getInstance().getDisplays().getDisplayForRect(target.getScreenBounds());
        const int maxH = screen != nullptr ? juce::roundToInt(screen->userBounds.getHeight() * 0.75) : 700;
        const int rows = juce::jmax(most, static_cast<int>(model.groups.size()));
        const int extra = rowHeight() * (1 + (model.top.empty() ? 0 : 1) + (model.bottom.empty() ? 0 : 1)) + 40;
        int buttonsW = 0;
        for (const auto* items_ : {&model.top, &model.bottom})
        {
            int w = 0;
            for (const auto& it : *items_)
            {
                w += width(it.text) + 30;
            }
            buttonsW = juce::jmax(buttonsW, w);
        }
        const int w = juce::jmax(groupWidth + 6 + widest + 40, buttonsW + 12);
        setSize(w, juce::jmin(maxH, rows * rowHeight() + extra));
    }

    Model model;
    int& group;
    int shown = -1;
    int picked = 0;
    int groupWidth = 160;
    std::function<void(int)> onPick;
    juce::Label title;
    std::vector<std::unique_ptr<juce::TextButton>> buttonsTop, buttonsBottom;
    List groups, items;
};

}  // namespace lmw::choice
