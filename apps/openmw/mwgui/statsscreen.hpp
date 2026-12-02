#ifndef MWGUI_STATSSCREEN_H
#define MWGUI_STATSSCREEN_H

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <MyGUI_Types.h>

#include <components/esm/refid.hpp>

#include "controllerscreen.hpp"

namespace MWGui
{
    /// The stats menu in controller menus mode. The Character tab lays out the character's race, class, level,
    /// health and attributes as tiles. The Skills and Factions tabs list the rest. Selecting anything shows its
    /// details beside it, so the player never needs a tooltip. The screen also shows how the next level up will
    /// go, which the normal menu only shows in a tooltip. See ui-rework/design/stats.md.
    class StatsScreen : public ControllerScreen
    {
    public:
        StatsScreen();

        void onOpen() override;
        void onFrame(float duration) override;
        void clear() override;

    protected:
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
        bool onControllerThumbstickEvent(const SDL_ControllerAxisEvent& arg) override;

    private:
        enum class Tab
        {
            Character,
            Skills,
            Factions,
        };
        static constexpr int sTabCount = 3;

        // Something the player can select on the Character tab, or in a list.
        struct Info
        {
            enum class Kind
            {
                Race,
                Class,
                BirthSign,
                Level,
                Health,
                Magicka,
                Fatigue,
                Attribute,
                Skill,
                Reputation,
                Bounty,
                Faction,
                Quests,
            };
            Kind mKind = Kind::Level;
            // The attribute, skill or faction
            ESM::RefId mId;
        };

        // A line in a list: a group header, or an index into the list's entries.
        struct Row
        {
            std::string mHeader;
            int mEntry = -1;
        };

        Tab mTab = Tab::Character;
        // The selected tile on the Character tab.
        int mTileFocus = 0;
        ControllerList mSkillList;
        ControllerList mFactionList;

        // The Character tab's tiles, where the last redraw put them, for moving between them with the d-pad.
        std::vector<std::pair<Info, MyGUI::IntCoord>> mTiles;

        // The questline in the quest completion's breakdown that the pointer or the d-pad is on, which shows someone
        // who would give one of its quests now.
        std::optional<std::size_t> mPointedQuestLine;
        // Whether the d-pad moves through the breakdown's questlines rather than the tiles. The player moves right from
        // the Quests tile into them, or presses A on it, and moves left to go back.
        bool mQuestLinesFocused = false;
        // How many questlines the breakdown showed when it was last drawn.
        std::size_t mQuestLineCount = 0;
        // Someone who would give a questline's quest now, by the questline's key, found once each time the screen
        // opens, since looking takes a moment.
        struct NextQuest
        {
            std::string mQuest;
            std::string mPerson;
            std::string mPlace;
        };
        std::map<std::string, std::optional<NextQuest>> mNextQuests;
        const std::optional<NextQuest>& nextQuest(const std::string& line, const std::vector<std::string>& notStarted);

        // A summary of what the screen last showed, to tell when it needs to redraw.
        std::string mShownState;
        float mRefreshTimer = 0.f;
        HeldDirection mHeldDirection;

        std::string currentState() const;
        void redraw() override;

        void drawCharacter(int width);
        void drawTile(int x, int y, int w, int h, const Info& info, bool focused);
        void drawBar(int x, int y, int w, int h, float fraction, const MyGUI::Colour& colour);

        // The list the Skills or Factions tab shows.
        ControllerList& currentList();
        std::vector<Info> listEntries() const;
        std::vector<Row> buildRows(const std::vector<Info>& entries) const;
        static std::vector<int> groupStarts(const std::vector<Row>& rows);
        void drawList(int x, int y, int w, int h);
        void drawEntry(int x, int y, int w, int h, const Info& info, bool focused);

        void drawDetails(int x, int y, int w, int h, const Info& info);
        int drawParagraph(int x, int y, int w, const std::string& text, int fontHeight, const MyGUI::Colour& colour);
        int drawValueRow(int x, int y, int w, const std::string& label, const std::string& value,
            const MyGUI::Colour& colour);

        // Selects a tile that the mouse points at or clicks, when the Character tab still shows.
        void focusTileWithPointer(int tile);
        void move(int dx, int dy);
        void moveOnTiles(int dx, int dy);
        void focusQuestLines(bool focused);
        void changeTab(int delta);
        void nextGroup();
    };
}

#endif
