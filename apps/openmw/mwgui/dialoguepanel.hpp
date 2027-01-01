#ifndef MWGUI_DIALOGUEPANEL_H
#define MWGUI_DIALOGUEPANEL_H

#include <cstddef>
#include <string>
#include <vector>

#include <SDL_events.h>

#include "controllerscreen.hpp"
#include "replyfit.hpp"

namespace Gui
{
    class EditBox;
}

namespace MyGUI
{
    class Widget;
}

namespace MWGui
{
    class DialogueWindow;

    /// The dialogue window's look in controller menus mode: an opaque panel along the bottom of the screen, with the
    /// NPC in view above it. The latest answer is on the left, and earlier ones are reached with the right stick.
    /// The options are on the right, in Topics and Services tabs. When an answer offers choices, the choices replace
    /// the options. The dialogue window still runs the conversation, and the panel reads it from there. See
    /// ui-rework/design/dialogue.md.
    class DialoguePanel
    {
    public:
        explicit DialoguePanel(DialogueWindow& window);
        ~DialoguePanel();

        void show();
        /// Hides the panel. When the conversation ended, it also forgets the tab and selection.
        void hide(bool conversationEnded);

        /// Draws the panel again, after the conversation changed. A new answer scrolls the conversation to it.
        void update();

        void onFrame(float duration);
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg);

    private:
        enum class Tab
        {
            Topics,
            Services,
        };

        // A line in the options list: a group header, or an option.
        struct Row
        {
            std::string mHeader;
            std::string mLabel;
            std::string mDetail;
            bool mMentioned = false;
            bool mAsked = false;
            // The choice's ID, for choices
            int mChoice = -1;
            // The lines a choice's reply wraps onto. A reply too long for the list is split into several rows, each
            // with the same label and choice, and all but the last of them continue on the next.
            std::vector<std::string> mLines;
            bool mContinues = false;
        };

        // A topic's blue text in an answer, counted in the characters the answer shows, without its colour tags.
        struct AnswerLink
        {
            Gui::EditBox* mText = nullptr;
            std::size_t mBegin = 0;
            std::size_t mEnd = 0;
            std::string mTopicId;
        };

        DialogueWindow& mWindow;
        MyGUI::Widget* mRoot = nullptr;
        MyGUI::Widget* mConversation = nullptr;
        MyGUI::Widget* mOptions = nullptr;
        MyGUI::Widget* mHistory = nullptr;
        MyGUI::Widget* mHints = nullptr;
        MyGUI::Widget* mEarlierHint = nullptr;

        Tab mTab = Tab::Topics;
        ControllerList mList;
        // How many options the list had when it was last drawn, for moving through them with the d-pad.
        int mOptionCount = 0;
        std::string mFocusedLabel;
        // After a new answer, the focus stays on the top option, even as the topics update after it.
        bool mFocusOnTop = true;

        // How far the conversation is scrolled up from its start, and where the latest answer begins.
        float mHistoryScroll = 0.f;
        int mHistoryHeight = 0;
        int mLatestTop = 0;
        std::size_t mShownEntries = 0;
        int mShownDisposition = -1;
        std::vector<AnswerLink> mLinks;

        // The options list's rows as last drawn.
        std::vector<Row> mRows;

        std::vector<Row> buildRows() const;
        // Wraps the replies in mRows to a width, splits those taller than the list into pages, and returns the size
        // to draw them at.
        ReplyFit::TextSize wrapReplies(int width, int listHeight);
        // The row of an option, counting options only, or null when there is no such option.
        const Row* optionRow(int option) const;
        std::vector<std::string> mentionedTopics() const;
        bool inChoice() const;

        void drawConversation();
        void drawOptions();
        void drawHints(const std::vector<std::pair<SDL_GameControllerButton, std::string>>& hints);
        void placeHistory();
        // Asks about the topic whose blue text a click or a tap was on, if any.
        void historyClicked(MyGUI::IntPoint point);

        // Draws the options again after the d-pad or the mouse moved the focus.
        void focusMoved();
        void nextGroup();
        void activate();
    };
}

#endif
