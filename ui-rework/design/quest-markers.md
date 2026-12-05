# Quest markers (experiment)

GitHub issue 2 asks for map markers for every kind of quest. This is an experiment on the `quest-markers` branch, to find out whether markers can be right often enough to be worth having. It starts with the markers players know from Skyrim. A more Morrowind-like version can come later, once there's something to play with.

This page is the plan. The numbers in it come from a throwaway analysis of Morrowind.esm, Tribunal.esm and Bloodmoon.esm.

**Status.** A prototype is built, as section 5's list describes up to the compass. Since the first version it also:
- reads the if blocks around each Journal command in a script;
- finds items on whoever carries them;
- marks the nearest faction member of the right rank for a line with no speaker, and a cell by the door into it;
- treats a way that needs a quest's speaker or a companion dead as a failure, marked only when there's no other
  way;
- marks an item that a line takes from the player;
- sets aside, while playing, a way that needs an item that doesn't exist yet;
- checks a line's conditions on global variables, other quests' stages and the speaker's local variables while
  playing.

These are left for later:
- conditions implied by dialogue order;
- door tooltips, a colour for each quest, and an objective line;

Rule C, the lowest and the highest next stage, is the default. Section 8 has how it was chosen.

## 1. Where a quest goes next

Morrowind's journal keeps one number for each quest, its stage, such as 10 for "Eydis Fire-Eye told me to talk to Drarayne Thelas". Nothing in a save says where the player should go next. That has to be worked out from the game's content, which is possible because something in the content always moves a quest from one stage to the next.

### What moves a quest on

- **A line of dialogue.** Its result script runs `Journal FG_RatHunt 50`. The line has a speaker, and conditions that say when it can be said, such as the quest's stage, a dead actor, or an item the player carries.
- **An object's script.** A script on an object runs `Journal ...` when something happens to the object, such as the actor dying, the player activating it or picking it up, or the player coming near it.
- **A global script.** It runs `Journal ...` from no object in particular, usually after checking named objects, such as whether an actor is dead.

### How often this finds a target

The analysis looked at every quest stage that isn't finished and isn't the quest's last: 2,208 stages in 755 quests. For each one it took the ways forward that the stage allows, and kept the ones that lead to the next-lowest stage. Then it asked what kind of target they give:

| Target | Stages | Share |
|---|---|---|
| Talk to a person placed in the world | 1,548 | 70.1% |
| An object whose script moves the quest on when it dies | 198 | 9.0% |
| Kill a placed actor (a dialogue line needs them dead) | 123 | 5.6% |
| Activate, approach or pick up a placed object | 116 | 5.3% |
| Fetch an item placed in three places or fewer | 40 | 1.8% |
| A global script that names placed objects | 29 | 1.3% |
| Only an area: a faction, a class, or a cell | 78 | 3.5% |
| A global script with no object, or an unplaced object | 35 | 1.6% |
| Nothing found | 37 | 1.7% |
| Fetch a common item | 3 | 0.1% |

So about 93% of stages give a concrete object to mark, and about 3.5% give an area. Most of the stages with nothing are notes, test entries, or quests that end on an unmarked stage.

### Choosing among the ways forward

A stage usually has several ways forward, and some are failures, such as "the quest giver died". The first rule tried:

1. Keep the dialogue lines whose conditions on this quest allow the current stage, and every script that sets a higher stage.
2. Keep the ones that lead to the lowest higher stage.
3. Turn each into what the player has to do:
   - **Kill.** The line needs an actor dead, and that actor doesn't speak in this quest. An actor who does speak in it, such as the quest giver, is a failure branch.
   - **Fetch.** The line needs an item, the item is placed three times or fewer, and the player doesn't have it.
   - **Talk.** Otherwise, the line's speaker.
   - **Go to an object.** For a script, the object it's on.

Checked by hand, this gets these quests right at every stage:
- "Fighters Guild: Exterminator": talk to Drarayne Thelas, kill the rats in her house, then report back.
- "Antabolis Informant": talk to Hasphat Antabolis, take the puzzle box from Arkngthand, then return.
- A Morag Tong writ: the target in Shara.

It isn't always what Skyrim would show. In "Report to Caius Cosades", the lowest stage is a hint: Elone in Seyda Neen gives directions, then a patron of the South Wall cornerclub, then Bacola Closcius, then Caius himself. Skyrim would point straight at Caius. Candidate rules:

- **A.** The lowest next stage only. This follows the journal's hints, one person at a time.
- **B.** Every way forward. Elone, Bacola and Caius would be marked together.
- **C.** The way forward that reaches furthest, with the lowest as a smaller "lead" marker.

The first step of the work is to label about 60 stages by hand with what a player would expect, from main quest, guild, Great House, side and expansion quests, then measure each rule against them.

### Checks while playing

The content says what could move a quest on. The game state then rules some of it out:

- A target actor who is already dead is no longer a target, unless the task is to kill them.
- A fetch is done once the player carries the item, and the marker moves on to the person to give it to.
- A script on a dead actor or a removed object can't run any more, so it isn't a way forward.
- A faction or class speaker becomes the quest giver when they match, and otherwise the nearest placed member.
- A cell becomes an area on the map.

### Where things are

`ESMStore::getRefCells` already lists the cells that place each object. The marker starts at the object's placed position. 105 of the 613 people that quests send the player to (17%) can be moved by a script or a conversation, such as a follower or someone who travels. So when the game has a live or saved copy of the object, its real position wins.

### Mods

The analysis runs on whatever content files are loaded, when the game starts, so quests from mods work to the extent they're built the same way. Quests written in OpenMW Lua don't use the journal's content this way and aren't covered. The result is kept for the content list, so later starts don't redo it.

## 2. Getting there: doors

486 of the 612 placed quest speakers (79%) are indoors, so pointing at the right door matters more than pointing at the target. The content has 3,619 doors that lead elsewhere, between 2,887 cells. That's small enough to search in well under a millisecond.

- The route goes from the player's cell to the target's cell through the fewest doors. All exterior cells count as one connected place.
- Outdoors, a marker for an indoor target goes on the door the route uses. Indoors, it goes on the door out.
- On the world map, an indoor target shows at the exterior door of its route.
- On the world map, a quest marker is as large as on the Local tab, and grows with the screen's height, so it is easy to see and to tap on a phone.
- Some places can't be reached by a door, such as Mournhold, which Asciene Rane in Ebonheart's Grand Council Chambers teleports the player to. A target there gets its map marker but no door. Solstheim is part of the same exterior, so it's reachable, though the route ignores boats. Travel services can come later.

## 3. What the player sees

The first version copies Skyrim, since that's what people asking for markers expect.

- **Tracking.** Each quest can be tracked or not. A brand new quest is tracked automatically when it starts, as in Skyrim, and a setting can turn that off. A quest that moves on keeps whatever the player chose. A new journal ID that shares its name with a quest already in the journal, such as the next step of a main quest chapter, follows that quest's tracking. The journal shows the quests that share a name as one, which is finished when any of them is, so the markers count them all as finished then too, and stop tracking them. The rule is `MWGui::QuestTracking::FinishedNames`. Corprus Cure needs it: Uupse Fyr's request for a drum shares its name and never finishes, so without the rule it stayed tracked after the cure, with no way to stop tracking it. Notes, such as a faction's rules, are never tracked automatically. A quest with no journal entries is never tracked, because the journal doesn't show it, so the player couldn't see what its markers are for or stop tracking it. A script can move a quest to a stage that has no entry, such as the rock in the Maar Gan shrine, which starts the Temple's pilgrimage before Tuls Valen gives it. Such a quest counts as brand new when it gets its first entry. The tracked quests are saved with the game, in `ESM::UiState`. On the controller journal, a button tracks or stops tracking the highlighted quest, and another shows its target on the map. Tracking is separate from pinning, which only orders the list.
- **Compass.** A strip at the top of the HUD with north, east, south and west, and a marker for each tracked target. The marker points at the target, or at the first door on the route to it. Several targets give several markers.
- **Maps.** A quest marker on the local map, both 2D and 3D, and on the world map. The mouse over a marker, a tap on it, or the 3D map's crosshair names its quest. Where several quests have a marker in the same place, such as a door that several quests' ways lead through, the label lists each quest once, one per line. A marker for someone who would start a quest has no quest yet, so it says what to do, such as "Talk to Fargoth". The rule is `MWGui::QuestMarkerLabels::labels`. An area target is a circle rather than a marker.
- **All quests on the map.** The map can show every quest's markers, as if every quest were tracked, to check for nearby quest steps without changing what's tracked. The compass and the HUD's map keep showing the tracked quests only. It leaves out finished quests, notes, quests without journal entries, and quests the player archived, unless they're tracked. The rule is `MWGui::QuestTracking::showsWithAllQuests`. Without controller menus, a button beside the World button switches it. With them, the Back button does, as it tracks a quest in the journal, and a hint above the others says so. A click or a tap on the hint switches it too. The switch stays as the player left it until the game quits. The markers work out every quest's markers only while the map shows in a menu with the switch on, since that takes longer than the tracked quests'.
- **Settings.** Quest markers on or off, and the compass on or off.

A more Morrowind-like version could come later, once this one has been played. For example, it could mark only places the journal's text names, give rough areas instead of exact points, or drop the compass.

## 4. Saves

The tracked quests are saved in Modern Morrow's `UIST` record, as an optional list. The record is read field by field, so the list needs no new save format version. A save without the list, from before it was saved, tracks the quest with the newest journal entry when it loads. `apps/components_tests/esm3/testsaveload.cpp` has the round-trip tests.

## 5. Order of work

1. The analysis in C++, as plain functions over the content's records, with Google Tests on small made-up quests. A harness command lists every stage's targets so they can be reviewed in bulk. Then the hand-labelled stages, and a choice of rule.
2. Finding where targets are while playing, and the door routes, with tests.
3. Tracking: the journal buttons, the automatic tracking, and saving.
4. Map markers.
5. The compass.
6. A scenario that follows a quest through several stages and checks the markers.

## 6. Risks

- **Wrong markers are worse than none.** A marker on the wrong person sends the player across the island. Targets the rules aren't sure of could show as areas, or not at all.
- **Spoilers.** A marker can give away where something is before the journal says so, such as a hidden kill target. Skyrim does the same, but a Morrowind-like version may want to wait until the journal names the place.
- **Time.** The Python analysis takes about a second for the three official files, and the C++ version should be much faster. It can run on a background thread at load.

## 7. Comparison with existing mods

Several mods already mark quests. They were researched separately, and their reports were only read after the design above was written, so that it wasn't shaped by them. No code was read closely or copied. The research read mod pages and individual source files on GitHub, and downloaded nothing.

### The mods

- **Quest Guider**, by Diject, for MWSE, and **Quest Guider Lite**, its OpenMW version. This is the main one, at 210 endorsements for the OpenMW version. A separate .NET program, Quest Data Builder, reads the player's content files and writes the quest data. The mod then shows markers and has its own journal window. The MWSE version runs the program from the game, which freezes it for 15 to 45 seconds. On OpenMW, the player runs it by hand.
- **Quest Markers Plus.** A fork of an older Quest Guider Lite that adds a Skyrim-style compass. Players report markers that need a reload to appear, and finished quests that stay tracked.
- **Comprehensive Objective Mod.** It has a hand-written objective for each stage of 3,161 quests, written from UESP's walkthroughs and apparently mostly by an AI agent. It checks that data against what the content files say moves each quest on. It's a week old.
- **OpenMW Quest Markers**, by mildbyte. Hand-written objectives for part of the main quest only, with routing that includes travel services.
- Journal mods that name people and places without marking them, such as Questman, Quest Log Menu and Smart Journal.

### Where they agree with this design

Quest Guider works out objectives the same way this design does, which suggests the approach is the natural one:
- It finds every `Journal` command in dialogue result scripts and in scripts.
- It turns the conditions around each command into requirements, such as talk to someone, have an item, or kill someone.
- It marks the objects those requirements name, at their placed positions, or at their live positions when they're loaded.
- For an indoor target, it searches through doors to the exterior entrance.
- It hides markers for items the player already has and actors already killed.

### Where they go further

These are worth adopting, in rough order of value:

1. **Conditions inside scripts.** Quest Guider parses the `if` blocks around a `Journal` command, so a script's `Journal` gives "kill this" or "have this item" rather than only "go to the object the script is on". It also follows a variable back to where it's set, so a condition on a flag becomes whatever sets the flag. Modern Morrow has the engine's own mwscript compiler, which can do this more reliably than their hand-written parser.
2. **Conditions implied by dialogue order.** The game says the first line in a topic whose conditions all pass. So if a higher line is the same but also needs an item, this line only says when the player doesn't have it. Quest Guider adds that reversed condition. It also follows dialogue choices back to the line that offered them.
3. **Items carried, not only placed.** An item in a container or an actor's inventory, including through leveled lists with their chances, is a target too. The analysis above only counted items lying in the world.
4. **`PositionCell` in scripts** as extra places where a moved actor may be. This is cheap, and it helps the 17% of quest speakers that can move.
5. **Disabled objects.** An actor or door that's placed but disabled until the quest enables it is no target yet. Comprehensive Objective Mod also drops route doors that aren't open yet, and says so.
6. **Several journal IDs as one quest.** The main quest is split into many IDs, such as `A1_1_FindSpymaster` and `A1_2_AntabolisInformant`. The controller journal already groups quests by name, so tracking can follow that.

### Where this design is ahead

- **No separate program.** Every mod that finds objectives does the work outside the game, because Lua can't read every cell quickly, and reading cells bloated saves before OpenMW 0.52. In the engine, the analysis can run at load in C++ against the records already in memory. It would cover every content file without the player doing anything, and could rerun whenever the content changes.
- **The real maps.** OpenMW gives Lua no way to add markers to its own maps, so Quest Guider Lite needs a separate rewritten map, Advanced World Map. Modern Morrow can draw on its own local, 3D and world maps.
- **Live positions** from the engine for any object, instead of attaching a script to each tracked object as it loads.
- **Measuring the rule.** Quest Guider's author says it marks what *may* be needed and doesn't know the order, so "it's not like the markers in Oblivion or Skyrim". Players see several candidates at once. Comprehensive Objective Mod gave up on working it out and wrote every stage by hand. Labelling stages and measuring the rules, as planned in section 1, is the step neither took. It decides whether Skyrim-style single markers are possible, or whether the honest answer is several markers.

### What the player sees in them

Ideas to take into the Skyrim version:

- **Above and below.** An arrow on the marker when the target is above or below the player, as Quest Guider and Comprehensive Objective Mod do.
- **Pinned to the edge.** A marker off the edge of the compass or map stays at the edge, pointing the way.
- **A line of objective text.** Quest Guider writes each requirement as a sentence, such as "Talk to Caius Cosades" or "Kill Tirer Belvayn". Skyrim shows objective text too. The compass or journal could show the tracked quest's objective as one line.
- **Doors that say what's behind them.** A door's tooltip names the quest targets behind it.
- **A colour for each quest** when several are tracked.
- **Rough areas.** Quest Guider's optional mode draws a translucent circle offset at random instead of an exact pin. That fits the area targets here, and the more Morrowind-like version later.
- **Spoilers.** mildbyte's mod deliberately doesn't point at a place until the player has solved the riddle that names it, as in "Path of the Incarnate". A Morrowind-like version could hold back markers in the same way.

Their known failures are also worth guarding against:
- Finished quests that stay tracked.
- Markers that only appear after a reload.
- Markers on items that were already picked up.
- Markers on common items, which every mod caps at 6 to 25 placements.

### Changes to the plan

- Step 1 of the work adds conditions inside scripts, conditions implied by dialogue order, dialogue choices, and items carried by actors and containers. It does this using the engine's own script compiler.
- Step 2 adds `PositionCell` destinations, disabled objects and doors, and a cap on how many places one target can mark.
- Step 4 adds the edge pinning, the above and below arrows, and a colour for each quest. Step 5 adds the objective text line.
- The hand-labelled stages stay the deciding test. If no rule reaches Skyrim-like accuracy, the fallback is Quest Guider's honest approach: several markers, labelled as possible next steps.

## 8. Measured against Comprehensive Objective Mod

Comprehensive Objective Mod has a hand-written objective for every stage of the official quests, apparently written by
an AI from UESP's walkthroughs. Its five vanilla files were downloaded at commit 8ec80bb, with the project owner's
permission. They were read only as data, to measure the markers, and nothing from them is in this repository, since
the repository has no licence.

A harness command, `quest-targets`, lists what the markers' analysis gives at every stage. A script compared it with
their first required step at 2,071 stages of the base game and the two expansions. "Agrees" means their step is among
the markers the game would show.

| Rule | Agrees, first version | After the first audit | After the second audit | Markers when there are any |
|---|---|---|---|---|
| A: the lowest next stage | 60% | 61% | 64% | 1.1 |
| C: the lowest and the highest | 69% | 70% | 75% | 2.0 |
| B: every way forward | 75% | 75% | 80% | 3.4 |

Agreement isn't correctness, so 50 random stages where rule C disagreed with them were judged by hand from the game's
own data:
- Theirs was right in 33.
- Ours was right in 12. Seven of those were mistakes in their data, mostly stage ranges that point at a step the
  journal says is done.
- Both were reasonable in 3, and 2 were unclear.

19 of their 33 wins had causes the content can fix, and most of those are fixed now. Re-judging the 50 with the
current analysis, ours is right in about 26 and theirs alone in about 19. As a rough estimate over all stages, their
data is right about 90% of the time, and ours went from about 78% to about 87%.

Most of the gain doesn't show in the table above, because it comes from checks only the running game can make, such
as global variables and which faction member is nearest. The stages neither side can fix from the content are about
9% of the total. At those, nothing in the content moves the quest on, the task isn't in any condition, or only the
journal's text says where to go.

### The second audit

After fixes for "Escort Itermerel", a second audit judged 50 new random stages where rule C disagreed with them, and
20 where it agreed. Ours was right, or as good as theirs, in only 24 of the 50. Two of the 20 agreements were also
wrong, since both marked killing an escorted companion. So the first audit's estimate of 87% was too high, and the
real figure was nearer 78%.

These causes were found and fixed:
- **Answers in a conversation**, at 7 of the 50. They only counted when there was no other way, which hid the person
  a quest was going to whenever only answers moved it on, such as Caius Cosades. They now count like any other line.
  This alone raised rule C's agreement from 70.6% to 73.9%.
- **An escorted companion's death**, at 5, including the 2 agreements. A way that needs a companion dead is now a
  failure. A companion is an actor that a line or a script tells to follow or escort the player. Failures, which
  also cover a quest's speaker dying, are now marked only when every way forward is one. Before, a speaker's death
  was never marked, which hid the report after killing Hanarai Assutlanipal, who attacks the player.
- **Items a line takes from the player**, at 3. A line can run `Player->RemoveItem` without a condition that the
  player has the item, such as Therana taking Auriel's Bow. 203 lines that move a quest on do this.
- **A script's test that something isn't so**, at 3, such as `GetPCCell "Bal Isra" == 0`, which waits for the player
  to be away from the stronghold. It had been read as a place to go.
- **An item that doesn't exist yet**, at 1, such as the reforged blade in "The Blade of Nerevar". While playing, a
  way that needs an item the player doesn't carry, and that nothing in the world has, is set aside like a failure.

After the fixes, ours is right or as good in about 35 of the 50, partly right in 5, and theirs alone in 10. 19 of the
20 agreements are right. Weighting the two samples by how many stages each stands for, ours is right at about 88% of
stages. With 70 stages judged, that could be several points either way.

What's left, by what the content would need:
- The next step is in another quest's journal, such as "Trade Mission to the Zainab" waiting on a helper quest that
  the wise woman's line starts. 16 quests have helper quests like this.
- Stages that can come in any order, such as returning the stolen goods in Ald'ruhn, where each stage's lines need
  the earlier ones done.
- An answer that only comes up once the player has done something no condition names, such as having the slave's
  testimony in "Imperial Cult: Donation from Cunius Pelelius".
- Only the journal's text says where to go, or nothing in the content moves the quest on at all.
