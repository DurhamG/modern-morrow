# Quest completion on the Stats screen

The Character tab of the Stats screen has a Quests tile beside the level. It shows the percentage of the game's quests
the player has finished, with a bar. The tile leaves out the number of quests, so it doesn't tell the player how many
the game has. Selecting the tile shows the count, such as "66 / 442", and lists each questline's count in the details
panel, such as "House Redoran 6 / 38", with a questline the player has finished in the colour of something new.

## The next quest

Pointing at a questline's row, or tapping it, highlights the row and shows its next quest below the rows, in place of
the note on how the percentage counts. With a gamepad, moving right from the Quests tile, or pressing A on it, moves
into the rows. Up and down move through them, and left goes back to the tiles. A d-pad hint at the right of the
breakdown's title says so, as the bottom of the panel has no room for it. It is someone who would give one of the questline's quests that the player
hasn't started, if the player talked to them now: the quest's name, "Talk to" the person, and where they are. The check
is the one a new quest's marker uses, so it allows for the player's rank and the topics they know, but it looks
anywhere rather than only nearby. Of several, the nearest to the player shows, measured across the ground outdoors.
Without one, it says that no one would give one now, or that the player has started all the questline's quests. It is
`MWGui::QuestMarkers::findQuestGiver`, and it is found once each time the screen opens.

Some next quests are surprising, as the content allows them. For example, a few quests begin when the player meets
someone partway through, such as the Flame Atronach's riddle in Mount Kand starting the Temple's pilgrimage there.

## What counts

- **Quests.** Every journal quest with an entry that finishes it. That leaves out notes, such as a faction's rules or a
  book, which the journal shows but which have nothing to finish. A mod's quests count too, with nothing to set up.
- **One quest per name.** Quests with the same name count once, and are finished when any of them is, as the journal
  shows them as one. Some quests have a step with its own ID, such as `BM_Airship` and `BM_Airship_a`.
- **Progress.** From the journal: a quest is started when it has a stage, and finished when the journal says so.
- **Rounding.** The percentage rounds down, so it is only 100 when every quest is finished.

## Choices

Some questlines exclude each other, so no playthrough could finish them all. Of each such choice, one branch counts:

- the branch with the most quests the player started,
- or, before the player starts any, the one with the most quests, so the percentage is of a full playthrough.

A quest the player started always counts, even in a branch that doesn't. For example, some Great House quests are open
to everyone.

The choices so far:

- **The Great Houses.** A player can join only one of Hlaalu, Redoran and Telvanni. The Hortator quests of the main
  quest are open to all, and stay in the main quest.
- **The vampire clans.** A vampire belongs to one of Aundae, Berne and Quarra, and each clan's leader only gives quests
  to the clan's own vampires. The other vampire quests are open to all, such as Dust of the Vampire from the Mages
  Guild, so they always count. Vampire quests count like any faction's, though becoming a vampire is optional, since a
  completionist would do them.

## Data

`files/data/questcompletion.yaml` lists the questlines of the breakdown, in order, and the choices. Both match quests
by the start of their IDs, ignoring case, rather than by their journal titles, so they work in every language. A quest
no questline matches, such as a mod's, is listed last, as other quests. The rules are in
`MWGui::QuestCompletion::compute`, which has Google Tests, and the `stats-quests` scenario checks the tile, the
breakdown and the Great House choice.

## Left for later

- **Raven Rock.** In Bloodmoon, the player sides with either Falco Galenus or Carnius Magius, and a few of the East
  Empire Company's quests depend on which. The quests are started by scripts, so which belong to which side needs
  working out from the scripts.
- **The Fighters Guild and Thieves Guild finales.** Each guild's last quests have the player kill the other's leader,
  so a player in both can't finish both.
- **Quests that can no longer be done**, such as when the person who gives a quest has died, still count.
- **The classic Stats window**, without controller menus, doesn't show the completion yet.
