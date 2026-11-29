# New quest markers

Finding quests is one of the harder parts of Morrowind for a new player. Most quests start when the player happens to
talk to the right person about the right topic, and nothing in the game says who that is. With the "new quest
markers" setting on, the maps and the compass mark the people nearby who would start a quest if the player talked to
them now, and the people the player can join a faction through.

The setting is off by default, like the tracked quests' markers in [quest-markers.md](quest-markers.md), and is
labelled experimental.

## 1. Who starts a quest

The content says how each quest starts, in the same way it says how a quest moves on. A quest the player hasn't started
is at stage 0, and a line of dialogue whose result runs `Journal` or `SetJournalIndex` for the quest, and whose
conditions allow the quest at stage 0, starts it. `MWGui::QuestStarts` collects these lines when it is first needed,
from the same reading of the content that the tracked quests' markers use.

A count over Morrowind, Tribunal and Bloodmoon found 707 quests that a line of dialogue starts:

- 662 start with a line from one person, named by the line. 239 of these lines are greetings, so the quest starts as
  soon as the player talks to them.
- 31 start with a line that any member of a faction can say, mostly the Morag Tong's writs. The marker goes on the
  members.
- 14 start with a line for anyone of a class, race or cell, such as any slave in the Caldera mine. These are left out,
  since there is nobody in particular to mark.

Quests that a script starts, such as by reading a note or walking into a place, have nobody to talk to and aren't
marked.

Some "quests" are only notes in the journal, with nothing to do: the rules of a guild, a book someone hands over, or
a reward. A start is left out when the quest's journal has no entry after the stage the line sets. That leaves out 175
quests, such as the rules of the Blades that Elone tells the player. It also leaves out lines that set a quest straight
to its last stage, like the lines that finish it, which aren't starts either.

A line that runs `PCJoinFaction` makes the player a member of a faction. So does `PCRaiseRank` for a player who isn't a
member yet, which is how the Fighters Guild takes new members. Joining a guild or a Great House isn't a quest in the
journal, but it is how most faction quests become available, so the people who make the player a member are marked
too, the same way.

An answer to a question in a conversation can start a quest, such as "Yes, I'll help". The game only gives the answer
after the line that asks the question, so the person is marked when they would ask it.

## 2. Whether they'd start it now

A line's conditions can be about almost anything: the player's faction and rank, other quests' stages, global
variables, items, the speaker's own variables. Rather than work these out separately, the markers ask the game's own
dialogue filter whether the person would say the line now. The line must be the first one of its topic that the filter
picks for that person, since an earlier line can take its place, such as "I have nothing for you".

- **Disposition.** Some lines need the person to like the player enough. The filter is asked to leave disposition
  out, so the person is marked even when the player needs to raise it first.
- **Topics.** A line in a topic the player doesn't know yet can't be heard. The person is marked when the player knows
  the topic, or when the person would bring it up themselves: their greeting, or their answer to a topic the player
  knows, names the topic or adds it.
- **Tracked quests come first.** Someone who is also a tracked quest's target shows the tracked marker only.

A quest's marker stays until the quest starts, or until the filter stops picking the line, such as when the player
leaves the faction that the line needs. Talking to the person without taking up the quest doesn't remove it.

## 3. Nearby

A quest giver is marked within one cell, 8192 units or about 115 m, of the player. From the middle of Balmora that
covers most of the town, and all of a smaller town such as Caldera or Seyda Neen.

Most quest givers are indoors. The distance is measured between outdoor places: for someone indoors, the door
outside that leads to them, and for the player indoors, the door outside of the place they are in. The marker then
goes where a tracked quest's marker would: on the person in the player's place, or on the first door on the way to
them. Places with no way outdoors, such as Mournhold, count people within two doors of the player's place.

The people are looked for again every two seconds, and at once when the player goes through a door or a quest moves
on. Each look takes about 2 ms. The 845 people who say a starting line are listed once, with roughly where
they are outdoors, so most are ruled out without finding them in the world. Listing them, and the lines, takes about
100 ms the first time the markers are needed.

## 4. What the player sees

A new quest marker is a pale diamond with an exclamation mark, unlike the gold triangle of a tracked quest. It shows on
the local map, the HUD's minimap, the world map and the compass. On the compass it is three quarters the size of a
tracked quest's marker, and drawn under it. A tracked quest's marker past the compass's ends stays at the nearer end, so
the player can always find their way, but a new quest isn't somewhere the player is going, so its marker only shows
while it is in front of them.

The main quest isn't treated differently. Its next step is almost always given by the person the current step sends
the player to, whose tracked quest's marker comes first.

The markers don't name the quest, so they spoil nothing but the fact that someone has a quest.

## 5. Checking it

The harness's `quest-givers` command lists the people near the player who say a line that starts a quest, and whether
it marks them, or why not: the quest has started, the person wouldn't say the line now, or the player doesn't know the
topic and the person wouldn't bring it up. From the middle of Balmora, a new character is marked to the people they can
join the Fighters, Mages and Thieves Guilds through, four people with a "little secret", and Hecerinde. Caius
Cosades's orders, the Blades trainers and the quests in topics the player hasn't heard of yet aren't marked, as they
shouldn't be.

## 6. Order of work

1. Collect the lines that start quests or join factions, and the lines that bring up their topics, with Google Tests
   for the rules.
2. Ask the dialogue filter for the first line a person would say, leaving out disposition.
3. Work out the new quest markers near the player, as a new kind of marker beside the tracked quests' ones.
4. Draw them on the maps and the compass.
5. Add the setting, with rows on the Prefs tab and the new-game Gameplay Options screen.
6. Add a harness command that lists every start, and a scenario that checks the markers in Balmora.
