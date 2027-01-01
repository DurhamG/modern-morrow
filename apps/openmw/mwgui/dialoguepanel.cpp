#include "dialoguepanel.hpp"

#include <algorithm>
#include <cmath>
#include <array>
#include <limits>
#include <utility>

#include <MyGUI_Gui.h>
#include <MyGUI_ILayer.h>
#include <MyGUI_ISubWidgetText.h>
#include <MyGUI_LayerManager.h>

#include <components/esm3/loadgmst.hpp>
#include <components/misc/strings/lower.hpp>
#include <components/translation/translation.hpp>
#include <components/widgets/box.hpp>

#include "../mwbase/dialoguemanager.hpp"
#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/windowmanager.hpp"

#include "../mwworld/class.hpp"
#include "../mwworld/esmstore.hpp"

#include "dialogue.hpp"
#include "dialoguelinks.hpp"

namespace MWGui
{
    namespace
    {
        using namespace ControllerUi;

        // The panel's place on the canvas, which is 720 units tall, like the other controller screens.
        constexpr int sPanelTop = 404;
        constexpr int sPanelBottom = 696;
        constexpr int sPanelMargin = 48;
        constexpr int sPanelPadding = 20;
        constexpr int sTextSize = 20;
        constexpr int sRowHeight = 28;
        constexpr int sServiceRowHeight = 52;
        constexpr int sHistoryTop = sPanelTop + 56;
        constexpr int sHintsHeight = 44;

        // The sizes the replies to choose from can be drawn at.
        constexpr std::array<ReplyFit::TextSize, 2> sReplySizes = { { { sFontNormal, 24 }, { sFontSmall, 20 } } };

        // How far the conversation scrolls per second with the right stick pushed all the way, in canvas units.
        constexpr float sHistoryScrollSpeed = 600.f;

        const MyGUI::Colour sPanelBackColour = MyGUI::Colour::parse("#0d0b08");
        const MyGUI::Colour sDispositionColour = MyGUI::Colour::parse("#3a5aa8");

        const std::string sKeywordColourTag = "#7fb3ff";
        const std::string sTextColourTag = "#caa560";

        struct Columns
        {
            int mTextX;
            int mTextW;
            int mOptionsX;
            int mOptionsW;
        };

        Columns columns(int width)
        {
            const int split = static_cast<int>(width * 0.62f);
            const int textX = sPanelMargin + sPanelPadding;
            return { textX, split - 24 - textX, split, width - sPanelMargin - sPanelPadding - split };
        }

        const std::string& gameSetting(std::string_view id)
        {
            return MWBase::Environment::get().getESMStore()->get<ESM::GameSetting>().find(id)->mValue.getString();
        }

        // A short line about what each service does, by the service's name.
        std::string serviceDetail(const std::string& service)
        {
            static const std::array<std::pair<std::string_view, std::string_view>, 9> details = { {
                { "sPersuasion", "Persuasion" },
                { "sBarter", "Barter" },
                { "sSpells", "Spells" },
                { "sTravel", "Travel" },
                { "sSpellmakingMenuTitle", "Spellmaking" },
                { "sEnchanting", "Enchanting" },
                { "sServiceTrainingTitle", "Training" },
                { "sRepair", "Repair" },
                { "sCompanionShare", "CompanionShare" },
            } };
            for (const auto& [setting, key] : details)
                if (gameSetting(setting) == service)
                    return "#{Interface:DialogueService" + std::string(key) + "}";
            return {};
        }

        // A text box that wraps its text to its width, and grows to fit it.
        Gui::EditBox* addWrappedText(MyGUI::Widget* parent, int x, int y, int w, const std::string& caption,
            int fontHeight, const MyGUI::Colour& colour)
        {
            auto* box = parent->createWidget<Gui::EditBox>(
                "NormalText", MyGUI::IntCoord(x, y, w, fontHeight), MyGUI::Align::Default);
            box->setEditStatic(true);
            box->setEditMultiLine(true);
            box->setEditWordWrap(true);
            box->setNeedMouseFocus(false);
            box->setNeedKeyFocus(false);
            box->setMaxTextLength(caption.size() + 1);
            box->setFontHeight(fontHeight);
            box->setTextColour(colour);
            box->setTextShadow(true);
            box->setTextShadowColour(MyGUI::Colour::Black);
            box->setCaption(MyGUI::UString(caption));
            box->setSize(w, box->getTextSize().height);
            return box;
        }

        // How many characters text shows, which is where MyGUI's text cursor counts in.
        std::size_t characterCount(const std::string& text)
        {
            return MyGUI::UString(text).asUTF32().size();
        }

        void clearChildren(MyGUI::Widget* widget)
        {
            while (widget->getChildCount() > 0)
                MyGUI::Gui::getInstance().destroyWidget(widget->getChildAt(0));
        }
    }

    DialoguePanel::DialoguePanel(DialogueWindow& window)
        : mWindow(window)
    {
    }

    DialoguePanel::~DialoguePanel()
    {
        if (mRoot != nullptr)
            MyGUI::Gui::getInstance().destroyWidget(mRoot);
    }

    void DialoguePanel::show()
    {
        if (mRoot == nullptr)
        {
            MyGUI::ILayer* layer = MyGUI::LayerManager::getInstance().getByName("ControllerMenus", false);
            if (layer == nullptr)
                return;
            mRoot = MyGUI::Gui::getInstance().createWidget<MyGUI::Widget>(
                "", MyGUI::IntCoord(MyGUI::IntPoint(), layer->getSize()), MyGUI::Align::Default, "ControllerMenus");
            mRoot->setNeedMouseFocus(false);
        }
        mRoot->setSize(mRoot->getLayer()->getSize());
        mRoot->setVisible(true);
        mList.resetHeld();
        update();
    }

    void DialoguePanel::hide(bool conversationEnded)
    {
        if (mRoot != nullptr)
            mRoot->setVisible(false);
        // Opening a service, such as barter, hides the panel until the player comes back to the conversation.
        if (!conversationEnded)
            return;
        mShownEntries = 0;
        mTab = Tab::Topics;
        mList.reset();
        mFocusedLabel.clear();
        mFocusOnTop = true;
    }

    bool DialoguePanel::inChoice() const
    {
        return !mWindow.mChoices.empty();
    }

    void DialoguePanel::update()
    {
        if (mRoot == nullptr || !mRoot->getVisible())
            return;
        clearChildren(mRoot);
        mLinks.clear();
        const int width = mRoot->getWidth();
        addRect(mRoot, sPanelMargin, sPanelTop, width - 2 * sPanelMargin, sPanelBottom - sPanelTop, sPanelBackColour);
        addRect(mRoot, sPanelMargin, sPanelTop, width - 2 * sPanelMargin, 1, sAccentColour, 0.6f);
        const Columns cols = columns(width);
        // A faint line between the conversation and the options.
        addRect(mRoot, cols.mOptionsX - 24, sPanelTop + 12, 1, sPanelBottom - sPanelTop - 24, sAccentColour, 0.15f);

        mConversation = mRoot->createWidget<MyGUI::Widget>(
            "", MyGUI::IntCoord(0, 0, width, sPanelBottom), MyGUI::Align::Default);
        mConversation->setNeedMouseFocus(false);
        mOptions = mRoot->createWidget<MyGUI::Widget>(
            "", MyGUI::IntCoord(0, 0, width, sPanelBottom), MyGUI::Align::Default);
        mOptions->setNeedMouseFocus(false);
        mHints = mRoot->createWidget<MyGUI::Widget>(
            "", MyGUI::IntCoord(0, 0, width, sPanelBottom), MyGUI::Align::Default);
        mHints->setNeedMouseFocus(false);

        // A new answer starts the options again from the top, where the topics it mentions are.
        const std::size_t entries = mWindow.mHistoryContents.size();
        if (entries != mShownEntries && mTab == Tab::Topics)
        {
            mList.reset();
            mFocusOnTop = true;
        }
        drawConversation();
        drawOptions();
    }

    // ---------------------------------------------------------------------------------------------------------------
    // The conversation

    std::vector<std::string> DialoguePanel::mentionedTopics() const
    {
        // The topics the answers mention, newest answer first, as lower case topic IDs.
        MWBase::WindowManager& windowManager = *MWBase::Environment::get().getWindowManager();
        const Translation::Storage& translationStorage = windowManager.getTranslationDataStorage();
        std::vector<std::string> mentioned;
        for (auto it = mWindow.mHistoryContents.rbegin(); it != mWindow.mHistoryContents.rend(); ++it)
        {
            if (dynamic_cast<const Response*>(it->get()) == nullptr)
                continue;
            for (const auto& match : mWindow.mKeywordSearch.parseHyperText((*it)->mText, translationStorage))
                if (std::find(mentioned.begin(), mentioned.end(), match.mTopicId) == mentioned.end())
                    mentioned.push_back(match.mTopicId);
        }
        return mentioned;
    }

    void DialoguePanel::drawConversation()
    {
        const Columns cols = columns(mRoot->getWidth());
        const MWWorld::Ptr& actor = mWindow.mPtr;

        // The NPC's name and disposition.
        const std::string name = actor.isEmpty() ? std::string() : escaped(actor.getClass().getName(actor));
        MyGUI::TextBox* title
            = addText(mConversation, cols.mTextX, sPanelTop + 10, cols.mTextW, 34, name, sFontTitle, sBrightColour);
        const int nameW = title->getTextSize().width;
        mShownDisposition = -1;
        if (!actor.isEmpty() && actor.getClass().isNpc())
        {
            mShownDisposition = MWBase::Environment::get().getMechanicsManager()->getDerivedDisposition(actor);
            const int dx = cols.mTextX + nameW + 20;
            MyGUI::TextBox* label = addText(mConversation, dx, sPanelTop + 14, 240, 30,
                "#{Interface:DialogueDisposition}  " + std::to_string(mShownDisposition), sFontSmall, sDimColour);
            const int barX = dx + label->getTextSize().width + 12;
            addRect(mConversation, barX, sPanelTop + 26, 80, 6, MyGUI::Colour::Black, 0.8f);
            addRect(mConversation, barX, sPanelTop + 26, std::clamp(mShownDisposition, 0, 100) * 80 / 100, 6,
                sDispositionColour);
        }

        // A hint for the right stick, shown when earlier answers are above.
        mEarlierHint = mConversation->createWidget<MyGUI::Widget>(
            "", MyGUI::IntCoord(cols.mTextX + cols.mTextW - 120, sPanelTop + 12, 120, 30), MyGUI::Align::Default);
        mEarlierHint->setNeedMouseFocus(false);
        addGlyph(mEarlierHint, 0, 4, 22, SDL_CONTROLLER_BUTTON_RIGHTSTICK);
        addText(mEarlierHint, 28, 0, 92, 30, "#{Interface:DialogueEarlier}", sFontSmall, sDimColour);
        addRect(mConversation, cols.mTextX, sHistoryTop - 8, cols.mTextW, 1, sAccentColour, 0.2f);

        // Every answer, one after the other, in a column the right stick scrolls.
        const int viewH = sPanelBottom - sHintsHeight - sHistoryTop;
        MyGUI::Widget* clip = mConversation->createWidget<MyGUI::Widget>(
            "", MyGUI::IntCoord(cols.mTextX, sHistoryTop, cols.mTextW, viewH), MyGUI::Align::Default);
        clip->setNeedMouseFocus(false);
        // The wheel scrolls the conversation, rather than moving through the topics. A click or a tap on a topic's blue
        // text asks about it.
        addWheelTarget(
            mConversation, cols.mTextX, sHistoryTop, cols.mTextW, viewH,
            [this](int steps) {
                mHistoryScroll -= steps * sWheelScrollStep;
                placeHistory();
            },
            [this](MyGUI::IntPoint point) { historyClicked(point); });
        mHistory = clip->createWidget<MyGUI::Widget>(
            "", MyGUI::IntCoord(0, 0, cols.mTextW, viewH), MyGUI::Align::Default);
        mHistory->setNeedMouseFocus(false);

        MWBase::WindowManager& windowManager = *MWBase::Environment::get().getWindowManager();
        const Translation::Storage& translationStorage = windowManager.getTranslationDataStorage();
        int y = 0;
        mLatestTop = 0;
        for (const auto& entry : mWindow.mHistoryContents)
        {
            const auto* response = dynamic_cast<const Response*>(entry.get());
            if (response == nullptr)
            {
                // Messages, such as a journal update.
                y += addWrappedText(mHistory, 0, y, cols.mTextW, escaped(entry->mText), sFontNormal, sDimColour)
                         ->getHeight()
                    + 10;
                continue;
            }
            mLatestTop = y;
            if (!response->mTitle.empty())
            {
                addText(mHistory, 0, y, cols.mTextW, 28, escaped(response->mTitle), sTextSize, sBrightColour);
                y += 30;
            }
            // The topics an answer mentions are blue, as in the normal dialogue window. Where each one is, in the
            // characters the answer shows, is kept for clicks and taps on it.
            std::string text;
            std::size_t shownLength = 0;
            std::vector<AnswerLink> links;
            const std::string& raw = response->mText;
            auto pos = raw.cbegin();
            for (const auto& match : mWindow.mKeywordSearch.parseHyperText(raw, translationStorage))
            {
                const std::string before(pos, match.mBeg);
                text += escaped(before);
                shownLength += characterCount(before);
                const std::string topicName(match.getDisplayName());
                if (mWindow.mTopicLinks.contains(match.mTopicId))
                {
                    text += sKeywordColourTag + escaped(topicName) + sTextColourTag;
                    links.push_back(
                        AnswerLink{ nullptr, shownLength, shownLength + characterCount(topicName), match.mTopicId });
                }
                else
                    text += escaped(topicName);
                shownLength += characterCount(topicName);
                pos = match.mEnd;
            }
            text += escaped(std::string(pos, raw.cend()));
            Gui::EditBox* answer = addWrappedText(mHistory, 0, y, cols.mTextW, text, sTextSize, sTextColour);
            for (AnswerLink& link : links)
            {
                link.mText = answer;
                mLinks.push_back(std::move(link));
            }
            y += answer->getHeight() + 14;
        }
        mHistoryHeight = y;
        mHistory->setSize(cols.mTextW, std::max(y, viewH));

        // A new answer scrolls the conversation so it starts at the top.
        if (mWindow.mHistoryContents.size() != mShownEntries)
        {
            mHistoryScroll = static_cast<float>(mLatestTop);
            mShownEntries = mWindow.mHistoryContents.size();
        }
        placeHistory();
    }

    void DialoguePanel::placeHistory()
    {
        if (mHistory == nullptr)
            return;
        const int viewH = mHistory->getParent()->getHeight();
        const float maxScroll = static_cast<float>(std::max(mLatestTop, mHistoryHeight - viewH));
        mHistoryScroll = std::clamp(mHistoryScroll, 0.f, std::max(0.f, maxScroll));
        mHistory->setPosition(0, -static_cast<int>(mHistoryScroll));
        if (mEarlierHint != nullptr)
            mEarlierHint->setVisible(mHistoryScroll > 1.f);
    }

    void DialoguePanel::historyClicked(MyGUI::IntPoint point)
    {
        // While the NPC waits for a reply, or after they ended the conversation, the topics can't be asked.
        if (inChoice() || mWindow.mGoodbye)
            return;
        for (const AnswerLink& link : mLinks)
        {
            if (!link.mText->getAbsoluteCoord().inside(point))
                continue;
            const MyGUI::Widget* client = link.mText->getClientWidget();
            const MyGUI::ISubWidgetText* text
                = client != nullptr ? client->getSubWidgetText() : link.mText->getSubWidgetText();
            if (text == nullptr)
                return;
            std::vector<MyGUI::IntCoord> cursors;
            for (std::size_t i = link.mBegin; i <= link.mEnd; ++i)
                cursors.push_back(text->getCursorCoord(i));
            for (const MyGUI::IntCoord& box : dialogueLinkBoxes(cursors))
            {
                if (!box.inside(point))
                    continue;
                const auto found = mWindow.mTopicLinks.find(link.mTopicId);
                if (found != mWindow.mTopicLinks.end())
                    found->second->activated();
                return;
            }
        }
    }

    // ---------------------------------------------------------------------------------------------------------------
    // The options

    std::vector<DialoguePanel::Row> DialoguePanel::buildRows() const
    {
        std::vector<Row> rows;
        if (inChoice())
        {
            for (const auto& [text, id] : mWindow.mChoices)
            {
                Row row;
                row.mLabel = text;
                row.mChoice = id;
                rows.push_back(std::move(row));
            }
            return rows;
        }
        if (mWindow.mGoodbye)
        {
            Row row;
            row.mLabel = gameSetting("sGoodbye");
            rows.push_back(std::move(row));
            return rows;
        }
        if (mTab == Tab::Services)
        {
            for (const std::string& service : mWindow.getServiceNames())
            {
                Row row;
                row.mLabel = service;
                row.mDetail = serviceDetail(service);
                rows.push_back(std::move(row));
            }
            return rows;
        }

        // New topics come first: the ones just mentioned, then the ones this NPC has their own answer to, then the
        // rest. Topics with nothing new to hear come last, as Asked.
        MWBase::DialogueManager* dialogueManager = MWBase::Environment::get().getDialogueManager();
        const std::vector<std::string> mentioned = mentionedTopics();
        std::vector<Row> fresh;
        std::vector<Row> asked;
        std::vector<std::pair<int, Row>> ranked;
        for (const std::string& keyword : mWindow.mKeywords)
        {
            const int flags = dialogueManager->getTopicFlag(ESM::RefId::stringRefId(keyword));
            Row row;
            row.mLabel = keyword;
            if (flags & MWBase::DialogueManager::TopicType::Exhausted)
            {
                row.mAsked = true;
                asked.push_back(std::move(row));
                continue;
            }
            const auto found = std::find(mentioned.begin(), mentioned.end(), Misc::StringUtils::lowerCase(keyword));
            int rank = static_cast<int>(mentioned.size()) + 2;
            if (found != mentioned.end())
            {
                row.mMentioned = true;
                rank = static_cast<int>(found - mentioned.begin());
            }
            else if (flags & MWBase::DialogueManager::TopicType::Specific)
                rank = static_cast<int>(mentioned.size()) + 1;
            ranked.emplace_back(rank, std::move(row));
        }
        std::stable_sort(
            ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        if (!ranked.empty())
        {
            rows.push_back(Row{ .mHeader = "#{Interface:DialogueNewTopics}" });
            for (auto& [rank, row] : ranked)
                rows.push_back(std::move(row));
        }
        if (!asked.empty())
        {
            rows.push_back(Row{ .mHeader = "#{Interface:DialogueAskedTopics}" });
            for (Row& row : asked)
                rows.push_back(std::move(row));
        }
        return rows;
    }

    ReplyFit::TextSize DialoguePanel::wrapReplies(int width, int listHeight)
    {
        const auto wrap = [&](const Row& row, const ReplyFit::TextSize& size) {
            return wrapText(mOptions, row.mLabel, width, size.mFontHeight, std::numeric_limits<std::size_t>::max());
        };
        const ReplyFit::TextSize size
            = ReplyFit::chooseSize(sReplySizes, listHeight, [&](const ReplyFit::TextSize& candidate) {
                  std::size_t longest = 0;
                  for (const Row& row : mRows)
                      if (row.mChoice >= 0)
                          longest = std::max(longest, wrap(row, candidate).size());
                  return static_cast<int>(longest);
              });

        std::vector<Row> rows;
        for (const Row& row : mRows)
        {
            if (row.mChoice < 0)
            {
                rows.push_back(row);
                continue;
            }
            const std::vector<std::string> lines = wrap(row, size);
            auto line = lines.begin();
            for (const int count :
                ReplyFit::pages(static_cast<int>(lines.size()), ReplyFit::maxLines(listHeight, size)))
            {
                Row& page = rows.emplace_back(row);
                page.mLines.assign(line, line + count);
                line += count;
                page.mContinues = line != lines.end();
            }
        }
        mRows = std::move(rows);
        return size;
    }

    const DialoguePanel::Row* DialoguePanel::optionRow(int option) const
    {
        int index = 0;
        for (const Row& row : mRows)
            if (row.mHeader.empty() && index++ == option)
                return &row;
        return nullptr;
    }

    void DialoguePanel::drawOptions()
    {
        clearChildren(mOptions);
        clearChildren(mHints);
        const Columns cols = columns(mRoot->getWidth());
        const int x = cols.mOptionsX;
        const int w = cols.mOptionsW;
        int y = sPanelTop + 12;

        if (inChoice())
        {
            addText(mOptions, x, y, w, 28, "#{Interface:DialogueChooseReply}", sFontNormal, sBrightColour);
            addRect(mOptions, x, y + 32, w, 1, sAccentColour, 0.2f);
            y += 44;
        }
        else if (!mWindow.mGoodbye)
        {
            // The Topics and Services tabs, switched with the shoulder buttons. Clicking a glyph presses its button,
            // and clicking the other tab switches to it.
            addGlyph(mOptions, x, y + 5, 22, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
            addPointerTarget(
                mOptions, x - 4, y, 30, 32, nullptr, [] { pressButton(SDL_CONTROLLER_BUTTON_LEFTSHOULDER); });
            int tx = x + 32;
            for (Tab tab : { Tab::Topics, Tab::Services })
            {
                const bool selected = tab == mTab;
                MyGUI::TextBox* label = addText(mOptions, tx, y, 200, 32,
                    tab == Tab::Topics ? "#{Interface:DialogueTabTopics}" : "#{Interface:DialogueTabServices}",
                    sFontNormal, selected ? sBrightColour : sDimColour);
                const int tabW = label->getTextSize().width + 24;
                label->setCoord(tx, y, tabW, 32);
                label->setTextAlign(MyGUI::Align::Center);
                if (selected)
                    addRect(mOptions, tx + 8, y + 30, tabW - 16, 2, sAccentColour);
                else
                    addPointerTarget(
                        mOptions, tx, y, tabW, 32, nullptr, [] { pressButton(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER); });
                tx += tabW + 4;
            }
            addGlyph(mOptions, tx + 2, y + 5, 22, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
            addPointerTarget(
                mOptions, tx - 2, y, 30, 32, nullptr, [] { pressButton(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER); });
            y += 44;
        }

        const int listBottom = sPanelBottom - 8;
        const int listHeight = listBottom - y;
        mRows = buildRows();
        const ReplyFit::TextSize replySize = wrapReplies(w - 16, listHeight);
        const std::vector<Row>& rows = mRows;

        mOptionCount = 0;
        for (const Row& row : rows)
            mOptionCount += row.mHeader.empty() ? 1 : 0;

        // Keep the focus on the same option when the list changes around it.
        const Row* focusedRow = optionRow(mList.getFocus());
        if (mFocusOnTop)
        {
            mList.setFocus(0);
            mFocusedLabel.clear();
        }
        else if (!mFocusedLabel.empty() && (focusedRow == nullptr || focusedRow->mLabel != mFocusedLabel))
        {
            for (int i = 0, index = 0; i < static_cast<int>(rows.size()); ++i)
            {
                if (!rows[i].mHeader.empty())
                    continue;
                if (rows[i].mLabel == mFocusedLabel)
                    mList.setFocus(index);
                ++index;
            }
        }

        // The rows, scrolled so the focused one is in view.
        const auto rowHeight = [&](std::size_t i) {
            const Row& row = rows[i];
            if (!row.mHeader.empty())
                return sRowHeight;
            if (row.mChoice >= 0)
                return ReplyFit::rowHeight(static_cast<int>(rows[i].mLines.size()), replySize);
            return row.mDetail.empty() ? sRowHeight : sServiceRowHeight;
        };
        std::vector<ControllerList::Row> listRows;
        for (std::size_t i = 0; i < rows.size(); ++i)
            listRows.push_back({ rowHeight(i), rows[i].mHeader.empty() });
        const auto drawRow = [&](std::size_t i, int rowY, bool focused) {
            const Row& row = rows[i];
            const int h = listRows[i].mHeight;
            if (!row.mHeader.empty())
            {
                addText(mOptions, x, rowY + 2, w, 22, row.mHeader, sFontSmall, sDimColour);
                addRect(mOptions, x, rowY + 23, w, 1, sAccentColour, 0.2f);
                return;
            }
            if (focused)
            {
                if (!mFocusOnTop)
                    mFocusedLabel = row.mLabel;
                addRect(mOptions, x - 8, rowY, w + 8, h - 2, sAccentColour, 0.16f);
                addRect(mOptions, x - 8, rowY, 3, h - 2, sAccentColour);
            }
            MyGUI::Colour colour = row.mAsked ? sDimColour : (row.mMentioned ? sNewColour : sBrightColour);
            if (focused)
                colour = sActiveColour;
            if (row.mChoice >= 0)
            {
                int lineY = rowY + ReplyFit::sRowPadding / 2;
                for (const std::string& line : row.mLines)
                {
                    addFittedText(
                        mOptions, x + 4, lineY, w - 8, replySize.mLineHeight, line, replySize.mFontHeight, colour);
                    lineY += replySize.mLineHeight;
                }
            }
            else if (!row.mDetail.empty())
            {
                addText(mOptions, x + 4, rowY + 2, w - 8, 26, escaped(row.mLabel), sFontNormal, colour);
                addText(mOptions, x + 4, rowY + 24, w - 8, 22, row.mDetail, sFontSmall, sDimColour);
            }
            else
                addText(mOptions, x + 4, rowY, w - 8, h - 2, escaped(row.mLabel), sFontNormal, colour);
        };
        // Pointing at an option focuses it, and clicking it chooses it, as A does. The list's area starts left of the
        // options, where the focus highlight does.
        mList.draw(
            mOptions, x - 8, y, w + 8, listHeight, listRows, drawRow, [this] { focusMoved(); },
            [] { pressButton(SDL_CONTROLLER_BUTTON_A); });

        // What the buttons do now.
        std::vector<std::pair<SDL_GameControllerButton, std::string>> hints;
        if (inChoice())
        {
            hints.emplace_back(SDL_CONTROLLER_BUTTON_A, "#{Interface:DialogueReply}");
            if (const Row* row = optionRow(mList.getFocus()); row != nullptr && row->mContinues)
                hints.emplace_back(SDL_CONTROLLER_BUTTON_DPAD_DOWN, "#{Interface:DialogueReadOn}");
        }
        else if (!mWindow.mGoodbye)
        {
            if (mOptionCount > 0)
                hints.emplace_back(SDL_CONTROLLER_BUTTON_A,
                    mTab == Tab::Topics ? "#{Interface:DialogueAsk}" : "#{Interface:DialogueOpen}");
            int groups = 0;
            for (const Row& row : rows)
                groups += row.mHeader.empty() ? 0 : 1;
            if (groups > 1)
                hints.emplace_back(SDL_CONTROLLER_BUTTON_Y, "#{Interface:MagicNextGroup}");
        }
        drawHints(hints);
    }

    void DialoguePanel::drawHints(const std::vector<std::pair<SDL_GameControllerButton, std::string>>& hints)
    {
        int x = columns(mRoot->getWidth()).mTextX;
        const int y = sPanelBottom - 36;
        for (const auto& [button, label] : hints)
        {
            addGlyph(mHints, x, y + 1, 24, button);
            MyGUI::TextBox* text = addText(mHints, x + 32, y - 3, 220, 30, label, sFontNormal, sBrightColour);
            // Clicking a hint presses its button.
            const SDL_GameControllerButton pressed = button;
            addPointerTarget(mHints, x, y - 3, 32 + text->getTextSize().width, 30, nullptr, [this, pressed] {
                // The d-pad is read in onFrame rather than as presses, so its hint moves the focus itself.
                if (pressed == SDL_CONTROLLER_BUTTON_DPAD_DOWN)
                {
                    mList.setFocus(mList.getFocus() + 1);
                    focusMoved();
                }
                else
                    pressButton(pressed);
            });
            x += 32 + text->getTextSize().width + 26;
        }
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Input

    void DialoguePanel::onFrame(float duration)
    {
        if (mRoot == nullptr || !mRoot->getVisible())
            return;

        // The disposition changes after persuasion, and the dialogue window doesn't redraw for it.
        const MWWorld::Ptr& actor = mWindow.mPtr;
        if (!actor.isEmpty() && actor.getClass().isNpc()
            && MWBase::Environment::get().getMechanicsManager()->getDerivedDisposition(actor) != mShownDisposition)
            update();

        MWBase::WindowManager* winMgr = MWBase::Environment::get().getWindowManager();
        if (winMgr->getActiveControllerWindow() != &mWindow)
        {
            mList.resetHeld();
            return;
        }
        if (mList.updateHeld(duration, mOptionCount))
            focusMoved();

        // The right stick scrolls the conversation. Squaring the deflection gives finer control near the centre.
        const float stick = MWBase::Environment::get().getInputManager()->getControllerAxisValue(
            SDL_CONTROLLER_AXIS_RIGHTY);
        const float magnitude = std::abs(stick);
        if (magnitude >= sStickDeadzone)
        {
            const float scaled = (magnitude - sStickDeadzone) / (1.f - sStickDeadzone);
            mHistoryScroll += std::copysign(scaled * scaled, stick) * sHistoryScrollSpeed * duration;
            placeHistory();
        }
    }

    bool DialoguePanel::onControllerButtonEvent(const SDL_ControllerButtonEvent& arg)
    {
        MWBase::WindowManager* winMgr = MWBase::Environment::get().getWindowManager();
        switch (arg.button)
        {
            case SDL_CONTROLLER_BUTTON_A:
                activate();
                break;
            case SDL_CONTROLLER_BUTTON_B:
                // A choice has to be answered before the conversation can end.
                if (!inChoice())
                    mWindow.onGoodbyeActivated();
                break;
            case SDL_CONTROLLER_BUTTON_Y:
                nextGroup();
                break;
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                // There are only two tabs, so either button switches to the other.
                if (!inChoice() && !mWindow.mGoodbye)
                {
                    mTab = mTab == Tab::Topics ? Tab::Services : Tab::Topics;
                    mList.reset();
                    mFocusedLabel.clear();
                    winMgr->playSound(ESM::RefId::stringRefId("Menu Click"));
                    drawOptions();
                }
                break;
            default:
                // The d-pad is read every frame in onFrame, so it can repeat while held.
                break;
        }
        return true;
    }

    void DialoguePanel::focusMoved()
    {
        // The focus now stays where the player put it, rather than on the top option or a remembered one.
        mFocusedLabel.clear();
        mFocusOnTop = false;
        drawOptions();
    }

    void DialoguePanel::nextGroup()
    {
        // Moves the selection to the first option of the next group, with its header at the top of the list.
        const std::vector<Row> rows = buildRows();
        std::vector<std::pair<int, int>> groupStarts;
        for (int i = 0, index = 0; i < static_cast<int>(rows.size()); ++i)
        {
            if (!rows[i].mHeader.empty())
            {
                groupStarts.emplace_back(index, i);
                continue;
            }
            ++index;
        }
        if (groupStarts.size() < 2)
            return;
        auto next = std::find_if(
            groupStarts.begin(), groupStarts.end(), [&](const auto& start) { return start.first > mList.getFocus(); });
        if (next == groupStarts.end())
            next = groupStarts.begin();
        mList.setFocus(next->first);
        mList.setScroll(next->second);
        mFocusedLabel.clear();
        mFocusOnTop = false;
        MWBase::Environment::get().getWindowManager()->playSound(ESM::RefId::stringRefId("Menu Click"));
        drawOptions();
    }

    void DialoguePanel::activate()
    {
        const Row* row = optionRow(mList.getFocus());
        if (row == nullptr)
            return;
        // The window redraws the panel, which replaces the rows.
        const Row chosen = *row;
        MWBase::Environment::get().getWindowManager()->playSound(ESM::RefId::stringRefId("Menu Click"));
        if (chosen.mChoice >= 0)
            mWindow.onChoiceActivated(chosen.mChoice);
        else if (mWindow.mGoodbye)
            mWindow.onGoodbyeActivated();
        else
            mWindow.onSelectListItem(chosen.mLabel);
    }
}
