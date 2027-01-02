# Progress log

## 2026-11-02

- Reset the local repository to upstream `master` (commit `16b14001cf`) and created the `ui-rework` branch.
- Regenerated the Visual Studio build folder `MSVC2022_64` and built everything in RelWithDebInfo. All unit tests pass.
- Surveyed the engine for automation hooks, and researched how other projects let an agent drive a game or GUI. The findings are summarized in [harness.md](harness.md).
- Wrote the first versions of [plan.md](plan.md) and [harness.md](harness.md).

- The user approved the harness design. They also asked to run the unit tests at good stopping points rather than on every commit, and to review iteration speed every so often. [plan.md](plan.md) now says so.

- Built the automation harness described in [harness.md](harness.md):
  - `omw.py` launches the game in an isolated profile under `.automation/`. With the startup movies skipped, the game answers about a second after launch.
  - The automation server in `apps/openmw/mwautomation/` accepts commands on a local port. It can take screenshots from the renderer, inject key, text, mouse and virtual gamepad input, run console and Lua commands, and dump the widget tree as text.
  - Nine scenarios cover the main menu, HUD, inventory (default and controller menus mode), dialogue, barter, journal, the in-game menu and race selection. They all pass at all three resolutions, in about 90 seconds in total.
- Lessons learned:
  - `osgViewer::ScreenCaptureHandler::getCaptureOperation()` crashes before the handler's first capture, so the engine passes its capture operation in.
  - SDL drops joystick events while the window is in the background, unless the `SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS` hint is set.
  - The default start cell for a game without character creation is outdoors, and the player was killed there during a test. Scenarios start in a Balmora interior instead.
  - The first version of the client read replies through Python's socket file object. That object can't be read again after a timeout, so every command slower than half a second failed. The client now buffers reply lines itself.
- Timing for one iteration:
  - rebuilding `openmw` after a change in `mwautomation/` or a single UI file takes 10 to 30 seconds,
  - launching the game takes about a second,
  - a scenario takes 2 to 5 seconds per resolution.

- Started phase 2. Wrote [research/gamepad-ui-references.md](research/gamepad-ui-references.md), a reading list of games with well-regarded gamepad UIs, and [screens.md](screens.md), a list of every piece of Morrowind's UI.
- Reworked the HUD with the user, as the first piece:
  - The minimap and the weapon or spell name text are gone.
  - Everything sits in the bottom left corner. The effect icons are in the corner, the energy bars above them, and the weapon, spell and sneak boxes to the right.
  - The HUD is sized relative to the screen height, through a fixed-height `ScalingLayer`, and ignores the GUI scaling factor. The `[HUD] size` setting tunes it.
  - Full bars fade out. The weapon and spell boxes show for five seconds after a change, and while the weapon or a spell is ready. Everything shows during combat.
  - The `hud`, `hud-fades` and `hud-combat` scenarios cover it.
- Working style agreed with the user:
  - After each change, launch the user's test save on their right monitor for them to look at: `omw.py launch -p review --user-settings --resolution 3840x2160 --fullscreen --screen 1 --save "C:/Users/Durham/Documents/My Games/Modern Morrow/saves/Lendias/Test.omwsave"`.
  - The test save stands next to Fargoth in Seyda Neen. To open a conversation with him for review, send `omw.py send -p review console "command=\"fargoth\"->forcegreeting"`. ForceGreeting works on any NPC near enough to be loaded, wherever the player stands.
  - To open a loot window in the test save, kill Fargoth with `omw.py send -p review console "command=\"fargoth\"->sethealth 0"`, then open his body with `omw.py send -p review lua "context=global" "code=local w = require('openmw.world'); for _, a in ipairs(w.activeActors) do if a.recordId == 'fargoth' then a:activateBy(w.players[1]) end end"`. Setting his health isn't a crime, so the guards stay calm. Don't save afterwards.
  - The commit stack should show the final design, not the iteration that led to it. Fix-ups and tweaks get folded into the commit they belong to.
- Lessons learned:
  - When the user is running another game, 32 parallel compiles run out of memory. Add `-- //p:CL_MPCount=8` to the build command.
  - Python's `Path.write_text` writes Windows line endings on Windows. Pass `newline="\n"` when editing source files from Python.
  - The user's 2026 Steam Controller is only a gamepad under Steam Input, because OpenMW's SDL2 doesn't recognize it. Steam Input only works in the program a Steam shortcut starts, so `launch --steam` uses a shortcut to `openmw.exe` itself.
  - After adding a member to a settings category in `components/settings/categories/`, the incremental Visual Studio build didn't recompile the game files that read settings, apparently because the header comes in through the precompiled header. The game then crashed at startup with "bad allocation", while reading other settings. Delete `MSVC2022_64/apps/openmw/openmw-lib.dir/RelWithDebInfo/*.obj` and its `cmake_pch.pch` after changing a settings category, which costs a 4 to 5 minute rebuild.
  - OpenMW reads stick positions only from the first controller connected. If the harness's virtual gamepad is still attached, a real controller plugged in later seems not to work. Send `pad action=disconnect` before handing the game to the user.
- Reviewed OpenMW's gamepad support before reworking the menus. See [research/controller-support.md](research/controller-support.md).
- The user's 2026 Steam Controller only works under Steam Input, so `omw.py launch --steam` starts the game through a Steam shortcut.
- Reworked the map screen with the user, in controller menus mode:
  - The button hint bar along the bottom of every menu is gone. Windows will show their own hints where they need them.
  - The map fills the screen below the tab bar, with no window frame, like the inventory screen.
  - The map has Local and World tabs, switched with L1 and R1 like the other screens' tabs, with the current cell's name beside them. The World button is hidden in this mode.
  - The map shows a "Y Center" hint in its bottom left corner, the same size as the inventory screen's hints.
  - The map has an opaque black background, and the world map scales to fit the window.
  - The right stick pans the local map smoothly.
  - With distant terrain on, the local map shows 7x7 cells, set by the new `[Map] local map cell distance` setting. It no longer needs "allow zooming". Terrain loads far enough to draw the whole map, even past the viewing distance.
  - The `controller-map` scenario covers it.
- Fixed distant scenery that was cut off differently as the camera turned. The far clip plane is flat, so it reaches further at the sides of the view. The user now plays with `[Fog] radial fog` and `sky blending` on, which hide the cut. With sky blending on, the scene is now drawn past the viewing distance, so the fade to sky starts where the fog is fully opaque. Before, mountain tops faded into the sky while their detail still showed.
- Ideas for later: a tilted, Skyrim-style 3D map. The local map is drawn once per cell from straight above, so this needs a live camera instead.

- Designed the inventory screen with the user, recorded in [design/inventory.md](design/inventory.md). Static mock-ups came first, built by `ui-rework/mockups/inventory.py` and shown with the harness's new `layout` command.
- Built the inventory screen for real, working alone:
  - The player's save now keeps a log of the items that recently entered the inventory, and whether each has been seen. That needed a save format bump, to 42.
  - The tab bar above the map, inventory, magic and stats screens moved to a new `ControllerMenus` layer, sized relative to the screen height like the HUD. It now has the mock-up's styling.
  - `InventoryScreen` replaces the inventory window in controller menus mode. It has the Recent, Equipment, Consumables, Notes, Tools and Misc tabs, the equipment areas, ring hand choice, the details panel with comparisons, dropping and sorting.
  - The `inventory-screen` scenario covers it.
- Lessons learned:
  - The console's Lua mode mangles backslashes in code, so Lua sent through the harness builds them with `string.char(92)`.

- First review changes from the user:
  - Each list starts sorted by its main stat, such as armor rating or damage, and the sort button cycles through the list's columns.
  - Armor ratings and damage in the lists are green or red against what the slot holds now.
  - Unseen items past the Recent tab's 40 stay in the log, so they keep their "New" markers.
  - The Notes tab's book preview scrolls with the mouse wheel, which before did nothing there. The wheel on something that doesn't scroll, such as a topic link in the journal's entries, now scrolls the page under it instead of moving the selection.
- The user's test save now carries a wide spread of items for testing: armour and clothing for every area, every weapon kind, potions, ingredients, scrolls, books, tools and misc items. The character's strength was raised to 240 so they can carry it all. The original save is kept next to it as `Test-before-items.omwsave.bak`.
- Built the magic screen, recorded in [design/magic.md](design/magic.md):
  - The player's save now also keeps the spells, powers, magic items and scrolls the player recently readied or cast. It shares save format 42 with the recent items, and older saves load with an empty list.
  - `MagicScreen` replaces the magic menu in controller menus mode. The Active tab shows the effects on the character, the spell ready to cast, and recent spells to switch to. The other tabs list spells by school, powers, magic items and scrolls, with a details panel.
  - The inventory and magic screens share a base class, sizes and drawing code in `controllerscreen.cpp`.
  - The `magic-screen` scenario covers it.
  - Y jumps between the spell schools, and between the Self, Touch and Target groups of items and scrolls.
- Fixed the menus reopening on the inventory tab after the player closed them on the map tab. They now reopen on whichever tab was open.
- The user's test save now also knows 24 spells from every school. The save from before that is kept as `Test-before-spells.omwsave.bak`.
- Built the stats screen, recorded in [design/stats.md](design/stats.md):
  - `StatsScreen` replaces the stats menu in controller menus mode, with Character, Skills and Factions tabs and a details panel.
  - The Character tab shows each attribute's bonus at the next level up, which the normal menu only shows in a tooltip.
  - The `stats-screen` scenario covers it.

- Started on the dialogue window. The `controller-dialogue` scenario talks to Arrille, a trader in Seyda Neen, and picks a topic.

- Designed the dialogue window with the user, recorded in [design/dialogue.md](design/dialogue.md). `ui-rework/mockups/dialogue.py` builds its mock-ups, over the game with the NPC in view. The mock-up generators now share their helpers in `ui-rework/mockups/mockup.py`.

- Built the dialogue panel. In controller menus mode, an opaque panel along the bottom of the screen replaces the dialogue window. It groups topics into New and Asked, puts services in their own tab, and shows only the choices when a reply is needed.

- During controller conversations, the camera turns to frame the NPC's face above the panel, and turns back when the conversation ends.

- The camera framing in conversations only happens in first person. In third person the camera looked steeply down past the player's head.
- Replaced the menu the start button opens during a game, in controller menus mode. It's a panel in the style of the other screens, over a darkened view of the game, with Save, Load, Options and Exit. B returns to the game. The `controller-pause-menu` scenario covers it. The save dialog, the options and the exit confirmation still use the old windows.

- Started on the loot window. The `controller-loot` scenario opens Fargoth's body in Seyda Neen.

- Built the loot panel, recorded in [design/loot.md](design/loot.md). In controller menus mode, an opaque panel on the right side of the screen lists what a container or body holds, with details and comparisons beside the list. A takes, Y takes all, X takes and equips, and the window closes after the last item. The left stick press swaps to the player's own items, to put one in. The item details code the inventory screen used moved into `itemdetails.cpp`, so both screens share it.

- Built the barter panel while the user was away, recorded in [design/barter.md](design/barter.md). It uses the loot panel's look, with Buy and Sell tabs, a deal box, and haggling on the right stick. The loot panel's item groups and summaries moved into `itemdetails.cpp` for it.

- The user reviewed the loot and barter panels and was happy with them.

- Built the journal tab, recorded in [design/journal.md](design/journal.md):
  - Quest entries in the save now keep the actor the player was talking to and the cell the player was in. They share save format 42 with the recent items and spells.
  - For older entries, `questlog.cpp` finds the quest giver from the conversation that sets the quest's earliest stage, and the place from where that person stands.
  - `JournalScreen` is a fifth tab of the menus in controller menus mode, and the journal key opens it. It lists quests in progress, then finished ones, sorted by the last update, by town, or by faction.
  - The `controller-journal` scenario covers it.
- Lessons learned:
  - `ESMStore::getRefCells` says which cells an object is placed in, without loading the cells.
  - The console's Journal command records the player's cell. With `"arrille"->journal ...` it also records Arrille as the one who gave the quest.

- The user reviewed the journal tab and was happy with it.

- Reworked the rest of the screens while the user was away, recorded in [design/other-screens.md](design/other-screens.md). Each keeps its old window hidden as the model, and shows a panel in the controller screens' style:
  - the merchant services: spells, training, travel and repair,
  - message boxes, confirmations and the class questions, in a shared dialog,
  - rest and wait, its progress, and the level up,
  - books and scrolls, as one scrolling page,
  - the save and load lists,
  - the count dialog,
  - companion sharing,
  - the loading and jail progress,
  - character creation: the name, with an on-screen keyboard, the race, the class and birthsign lists, the class result, and the review,
  - the options, as rows built from the settings window's layout.
- Videos can now be skipped with a controller.
- Each piece has a scenario, from `controller-spells` to `controller-options`. Screenshots for the user's review are in `ui-rework/review/`, which git ignores.
- Lessons learned:
  - The window manager only gives the top dialog its frame updates. A dialog owned by another window, such as the save dialog, still gets them while it is on top.
  - The harness can't take pictures while the game loads or plays a video, because both run their own loops.
  - `GoToJail` and `SetPCCrimeLevel` in the console send the player to jail, for testing.
  - Sleeping is illegal in towns, so the rest scenario moves to the wilderness with `coe -3 -8`.

Next: the user reviews the other screens. Still left: quick keys, crafting, and creating a custom class.

- Designed quick keys for controllers with the user, recorded in [design/quick-keys.md](design/quick-keys.md), and built them:
  - `QuickKeysMenu` stays the model. It gained functions to read, assign and clear a slot, and to find the slot that holds an item or a spell.
  - During play, `ActionManager` reads the d-pad every frame. A press of a direction uses slots 1 to 4, and a hold uses slots 5 to 8. `quickkeyslots.hpp` holds the mapping and the hold time.
  - `QuickKeyAssigner` is the left stick's assigning mode, shared by the inventory and magic screens. It also draws the d-pad marker.
  - The HUD shows the used quick key's icon and name for two seconds.
  - `ControllerUi::drawHints` lays out button hints, and wraps them onto a second row when they don't fit.
  - The `controller-quick-keys` scenario covers assigning from both screens, and using a press and a hold in play.
- Lessons learned:
  - The harness's `pad button=dpup hold=40` holds a button for 40 frames, which is long enough to test holds.
  - Python on Windows writes CRLF line endings unless the file is opened with `newline=''`.

Next: the user tries the quick keys. Still left: crafting, and creating a custom class.

- Pushed the quick keys.
- The short messages shown during play, such as a failed spell, were drawn in screen pixels, so they were tiny on a TV. In controller menus mode, `MessageBoxManager` now draws them on the `ControllerNotification` layer, which scales with the screen height, in the panel style. The `controller-messages` scenario shows a failed cast and three stacked messages.
- The user asked for the crafting screens to be designed and built without a review first, one at a time, recorded in [design/crafting.md](design/crafting.md).
  - Alchemy is a full screen. `AlchemyPanel` lists the ingredients with their known effects, groups the ones that share an effect with the potion, and shows the potion on the right. The alchemy window stays hidden and brews.
  - The `controller-alchemy` scenario adds ingredients, brews two potions and renames one.
  - Enchanting is a full screen. `EffectCraftPanel` shows the enchantment on the right and a list to pick from on the left, and edits effects on the left. The enchanting window and its effect dialog stay hidden. The effect dialog hands its buttons to the panel through a handler.
  - Spellmaking uses the same `EffectCraftPanel`, without the item, soul gem and cast type lines. A new spell is named after its first effect. The `controller-spellmaking` scenario makes a fire spell with Estirdalin and buys it.
  - Repairing with your own tools and recharging with a soul gem share `ToolPanel`, a full screen with the items that need it on the left and the tool on the right. The `controller-repair-tools` scenario repairs a sword, switches tools, and recharges an amulet.
  - The `controller-enchanting` scenario enchants a ring with a soul gem. The `controller-enchanting-service` scenario buys an enchantment from Galbedir and adds an effect on an attribute.
- Built the custom class screen in character creation without a review first, as the user asked. `CreateClassPanel` shows the class on the left and the choices for the highlighted line on the right. The `controller-create-class` scenario names a class, picks a specialization and swaps a skill.
- Persuasion now shows in the question dialog, with the person's disposition and the player's gold. The `controller-persuasion` scenario admires Arrille.
- The inventory's Misc tab is split into keys, soul gems and other things, and the Notes tab into skill books, books, and letters and notes. The `controller-inventory-groups` scenario shows both.
- The next and previous spell keys step through the recent spells in controller menus mode, like switching windows on a desktop. Checked by hand with the harness: three readied spells came up in order, and a pause started over.
- Lessons learned:
  - `Alchemy::countPotionsToBrew` returns 0 until the potion has a name, so the panel gives it the window's name before showing the count.
  - Lua's `I.UI.addMode('Alchemy')` opens alchemy without going through the inventory, for testing. `addMode('Enchanting', {target = gem})` opens enchanting with a soul gem, and `{target = npc}` with an enchanter.
  - The enchanting window can open before it is told who enchants, so the panel starts over when it is told.
  - A global Lua script can teach the player a spell with `types.Actor.spells(player):add(id)`, which helps when a spell's ID isn't known.
  - A global Lua script can damage an item with `types.Item.itemData(item).condition`, and drain a magic item with `enchantmentCharge`, for testing repairs and recharges.
- The HUD leaves out effects that last for good: abilities, such as from race and birthsign, and worn gear with a constant enchantment. Diseases, curses and effects that run out still show.
- Set up release builds, recorded in [releasing.md](releasing.md). Controller menus are now on by default, and the fork keeps its settings and saves in its own folders with its own package names. Pushes build and test on Linux and Windows only. A `v*` tag builds a Windows installer and zip, and a Linux AppImage on AlmaLinux 9, into one draft release. None of it has run on GitHub yet, because GitHub turned Actions off on the fork.
- Tested the release builds locally. CPack built the Windows installer and zip with NSIS. The Linux build ran in an AlmaLinux 9 Docker container, and its AppImage starts the game with or without a system OpenAL, because it carries a fallback copy. GCC's warnings in the new screens are fixed. The launcher, wizard, game window and crash dialogs now say Modern Morrow, and bug reports go to the fork's GitHub issues.
- The release builds run on SDL3 through sdl2-compat, so the 2026 Steam Controller works without Steam. The pinned versions are in `CI/sdl2_compat_versions.sh`. A build folder gets them from `CI/fetch_sdl2_compat_windows.sh`, so the review launch no longer needs `--steam`. On a controller, the tutorial now shows Morrowind's Xbox text, because the `Xbox` script function answers 1.
- The name of whatever is under the crosshair is now a larger panel just below the crosshair, on the HUD's scaled layer. It shows the item's icon, its name, OpenMW's details for the object, the item's effects, and "Stealing" or "Better" markers. "Stealing" always shows, as on the loot screen, and the "show owned" setting only decides the red colouring.
- With no options, the AppImage's start script runs the setup wizard when `openmw.cfg` names no game file, then starts the game. So a Steam shortcut needs no launch options. Dolphin refused to start the AppImage on a Steam Deck even when it was executable, so the README now has players start it from Steam.
- `window mode` now defaults to 1, windowed fullscreen, so a first start fills the screen at its own resolution. The 800x600 window looked almost square in the Steam Deck's Game Mode.
- Tried the upstreaming plan for real, on a local branch outside this checkout: `full` in the worktree `D:\Code\openmw-upstreaming`. It is upstream OpenMW plus 177 small engine commits, in 60 planned merge requests, that give Lua what the UI needs. On top of them, the whole Modern Morrow UI is rebuilt as a Lua mod in `modern-morrow/`, without the map, the race preview's 3D head, the settings window, tooltips and keyboard support. Every engine commit builds on its own, and upstream's tests pass. Nothing is pushed. [upstreaming.md](upstreaming.md) now has a section on what the attempt showed, and the full write-up is `upstreaming-notes/summary.md` in that worktree.
- Each release now has `ModernMorrow-AutoUpdate.sh`, a script for a Steam shortcut that downloads the newest AppImage and starts it. GitHub's API lists each release file with its SHA-256 checksum, and the script updates when that checksum differs from its own copy's, so moving a published release's tag reaches it. It starts the copy it has when GitHub can't be reached. Tested in a container against a fake GitHub, and its parsing against GitHub's real release JSON, but not yet on a real release or a Steam Deck.
- In controller menus mode, the game tells SDL not to show an on-screen keyboard. On a Steam Deck, SDL opened Steam's keyboard whenever a text box took focus, such as the save screen's name box, and closed it at once when the focus moved. Afterwards, some controller buttons stopped reaching the game. Controller screens draw their own keyboard where typing is needed. Not yet tried on a Deck.
- Quicksaves and autosaves now keep a history, with the new `[Saves] quicksave history` setting on by default. Each one makes a new save. The newest 10 are kept, and older ones thin out by time played: one every 5 minutes of play for the last hour, every 30 minutes for the last 6 hours, every 2 hours for the last day, and every 4 hours before that. Each stretch of play keeps its oldest save, so a save that is kept once stays kept until a longer stretch takes it in. Saving every 30 seconds for 60 hours of play leaves 50 saves. Time played rather than game days, because resting, waiting and travel make game days jump.
- The game autosaves after 5 minutes of play without a save, set by `[Saves] autosave interval`. Time in menus doesn't count, and the autosave waits until no menu is open and the player isn't in combat. It goes into the same thinned history as the autosaves from resting.
- In controller menus mode, saving shows a small panel in the bottom right corner instead of a box at the bottom middle. After the save, the panel stays for a moment with its bar full, then hides. Before, a save too quick to draw the panel showed "Saving..." as a message in the middle of the screen, which most saves were.
- `[Terrain] distant terrain`, `[Fog] radial fog` and `[Fog] sky blending` are now on by default, so release builds hide the far clip plane the way the review launch did. The review launch no longer sets them.
- The game starts straight into the newest save, without the logos or the main menu, set by `[Saves] load newest save`. With no saves, the main menu shows as usual. The controller pause menu has New Game after Load, since the main menu no longer shows on its own.
- The controller pause menu wraps around, so Up from Save reaches Exit. The harness's virtual pad can't test it, because the menu reads the d-pad from the first controller, which is the user's real one.
- Map pins for controllers. On the local map, X places a red pin, using OpenMW's map notes, so pins are saved with the game. While the crosshair is hidden, the pin goes on the player. The left stick shows and moves the crosshair, which X then pins at, and the view scrolls with it near the edges. On a pin, X removes it, asking first when a mouse gave it a note. Pins in exterior cells also show on the world map, for mouse players too. The harness's virtual left stick works here, unlike its d-pad in the pause menu.
- The d-pad zooms both controller maps: Up zooms in, Down zooms out, with a Zoom hint. It no longer pans, since the right stick does. A zoom keeps the crosshair still when it shows, or the player when in view, or the middle of the view. Mouse-wheel zoom now stops at its limits instead of refusing the last step.
- Turned on by default, after checking the modding-openmw.com settings guide: `best attack`, `show melee info`, `show projectile damage`, `show enchant chance`, `show effect duration`, `swim upward correction`, `prevent merchant equipping`, `[Water] shader`, and `[General] texture mipmap = linear`, which blends between the smaller copies of a texture so no line shows where a distant floor turns blurrier. They keep Morrowind's rules. Left off: water refraction and shadows, which cost the most on a Steam Deck; balance changes such as `rebalance soul gem values`; and settings that need mods. Subtitles stay off.
- In controller menus mode, text uses OpenMW's TrueType copies of Morrowind's fonts, MysticCards and DemonicLetters, even when `openmw.cfg` names Morrowind's bitmap fonts, as the setup wizard writes it. The glyphs are made at the size of the controller screens' large text on the current screen, 22 units of the 720-unit canvas. Before, the bitmap font was stretched about three times on a 4K screen and looked blurry. A TrueType font that a mod names in `openmw.cfg` is still used.
- `ModernMorrow-AutoUpdate.sh` shows a zenity window with a progress bar while it downloads an update, so a Steam start no longer looks stuck. When the first download fails, it shows an error window instead of exiting with nothing on screen. On a system without zenity, or with no display, it downloads as before. Tested in a container with a stand-in zenity, including one that fails to open. Not yet tried on a Deck.
- A 3D view of the local map, for controllers, as a prototype. On the local map, clicking the right stick switches between the flat map and the 3D view. The right stick pans, the d-pad zooms and Y points the view at the player again. A camera of its own draws the game's scene into a texture, tilted 55 degrees, only while the view shows. Near the player, the view shows the loaded cells, NPCs included. Farther out, it shows distant terrain and the merged distant objects, without the view distance setting's limit. Each zoom level has one fixed detail for everything in view, so panning doesn't make objects pop. Not yet done: door markers and pins, interiors without their ceilings, fog of war, and loading ahead while panning.
- The 3D map has fog of war outdoors. The local map already records, for each exterior cell, which parts the player has explored, as a 32 by 32 mask. The map puts the masks of a square of 64 by 64 cells around the view into one texture, from the loaded cells' live masks and the saved masks of cells the player left. After the 3D view draws, a second pass works out each pixel's world position from the depth, and paints unexplored places in the background colour, so nothing of them shows, with a short fade at the edge of what was explored. The square is made again when the view moves 16 cells from its middle. Interiors show no fog in the 3D view yet, and the console's ToggleFogOfWar turns it off, as on the flat map. Closing the map, or leaving the Local tab, now stops the 3D view drawing. Before, it kept drawing behind the game. The map remembers the 3D view, and opening it again points the view at the player with the fog as it is then.
- The 3D map builds new land on a background thread. Panning or zooming used to stall the game while the pieces of land for the new place or zoom were built in the middle of a frame. Now the view keeps drawing the pieces it has while the next ones are built, then switches to them. The pieces reach three times the camera's distance, so a short pan still finds them. Zooming in steps with the harness showed no longer frames than idle frames. The harness can't pan, because the user's real controller owns the sticks.
- The 3D map shows markers. Pins show anywhere in the world outdoors, and in the player's cell indoors. Door markers show for the cells the player has been to, as on the flat map, and hide under the fog of war. Looking up a cell's doors can load the cell, so the view adds the doors of at most two unloaded cells a frame, nearest first. Detected creatures, keys and enchanted items, and the Mark spell's place, show too. A crosshair stays in the middle of the 3D view, and X places a pin there or removes the pin under it, as on the flat map. Door markers now carry the door's height, for the 3D view.
- The 3D map works indoors. A clip plane 200 units above the player's feet cuts away ceilings and upper floors, using the clip position the shaders already write for the water's reflection. Indoors the view looks at the player's height, builds no distant land, and has a zoom of its own, starting at 2000 units. The fog of war covers interiors too: the local map makes the interior's fog image on its turned grid, and the 3D view's fog takes any transform from world positions to the image. Door markers above the cut hide. With the fog on, empty background also takes the fog's colour, which hides water with nothing under it, such as around a cave. Outdoors, the 3D map now starts two zoom steps further out.
- In controller menus mode, the local map is now always the 3D view, without the right stick's switch to it. The flat local map's controller code went with the switch: the left-stick crosshair, the right stick's panning of the flat map and its d-pad zoom. The d-pad still zooms the world map, and mouse players keep the flat local map.
- The controller menus work from the keyboard. While a controller menu shows, ControllerManager::keyToMenuButton turns a key into the button it stands for and sends it through the same path as a real button: arrows for the d-pad, Enter or Space for A, Esc or Backspace for B, X and Y, Q and E for the shoulders, F and R for the sticks' clicks, and Tab and Shift+Tab for the triggers. The screens that read a held d-pad or the right stick each frame see held keys too, with W, A, S and D as the right stick. The held keys come from key events, so the harness's keys work as well as real ones. A screen that takes typing, which is only the name entry screen, says so through WindowBase::takesTypedText, and gets the keys as they are, except Esc. Before, the menus did nothing without a controller, such as when its battery ran out.
- The controller menus work with the mouse. Pointing highlights, a left click chooses, the right button goes back, the wheel moves through lists and scrolls text, and tabs and button hints can be clicked. On the 3D map, dragging pans and a click places or removes a pin. ControllerUi::addPointerTarget makes the clickable areas, and ControllerUi finds the one under the mouse itself, since MyGUI keeps the mouse within modal windows, whose panels the controller menus draw apart from the window. Every scrolling list now uses the shared ControllerList, which owns the focus and the scroll, never scrolls past the end, and takes a scroll position for "next group". See [mouse.md](mouse.md). The harness's injected wheel and text events arrive wrongly under sdl2-compat, so the wheel was checked by reading the code and by logging a wheel event, not by a harness scenario.
- Toggle Sneak is now on by default, so one press of Sneak starts sneaking and the next stops it. It is a setting of the built-in input scripts, kept in the player's script storage, and it now also shows on the Prefs tab of the options, where the controller panel can change it. A check button with the `ScriptCheckButton` setting type reads and writes a boolean in that storage through `MWBase::LuaManager::getPlayerStorageBool` and `setPlayerStorageBool`. The scripts write a setting's default only when the storage has no value, so a player who has already played keeps the stored Off until they change it.
- The 3D map names doors and pins, as the flat map's tooltips do. A label below the marker nearest the crosshair says where a door leads, or what a pin's note says. A door within reach is named before a pin, since most pins have no note. A door's name leaves out everything up to the first comma, which is the town in Morrowind's interior names, so "Balmora, Guild of Mages" reads "Guild of Mages". While the mouse points at the view, the label names the marker under the pointer instead, until the pointer leaves the view or the right stick pans it. Doors under the fog of war aren't named, and pins without a note have no label.
- New setting `[Game] run fatigue`, shown as Run Fatigue on the Prefs tab of the options, with the choices 100%, 50%, 25% and 0%. It multiplies the fatigue the player loses by running on land, which comes from Morrowind's fFatigueRunBase and fFatigueRunMult. 100%, the default, keeps Morrowind's rules. Other actors, swimming and sneaking are unchanged. Walking takes holding a control stick part of the way, so controller players run more than keyboard players do. Tested with the harness: three seconds of running cost about 6 fatigue at 100% and none at 0%.
- Quests can be pinned in the controller journal. X pins the highlighted quest, or unpins it, and pinned quests show in a Pinned group at the top of every tab. The pin is saved with each of the game's quest IDs that share the quest's name, as an optional field of the quest's record from save format version 43. Older saves load with nothing pinned. The harness's virtual d-pad doesn't move the journal's selection while the user's Steam Controller is connected, because held buttons are read from the first controller, so the test used the arrow keys.
- The controller journal links topics, as OpenMW's journal book does. The topics the player has asked about are highlighted in a quest's entries, found with the same keyword search the book uses. A moves the focus into the entries, the d-pad steps between topics, and A opens a topic's page with what each person said about it, newest first. Topic pages link the topics in them too, and B steps back one page at a time. Topics are only reached from quests, with no index of every topic. Directions the player was given, such as the way to Arkngthand, were otherwise out of reach in the controller journal.
- Run Fatigue now scales what running takes from the player after recovery, not the whole running cost. Fatigue comes back all the time it isn't full, about 3 to 4.5 a second, while running costs 5 to 7 a second, so at 50% of the whole cost running drained nothing for nearly every character. Measured over three seconds of running from 100 fatigue: 100% lost 5.6, 50% lost 2.6, and 0% lost none.
- Linux crash reports work without a debugger. A Steam Deck has no gdb or lldb, so a crash log only named the signal. The crash handler now records the crashed thread's return addresses with glibc's backtrace(), and when no debugger can report, the crash log lists each with its file and offset, which the matching release build's debug information turns into function names. The game's raw error output also goes into openmw.log on Linux, so the C library's reason for aborting, such as "free(): double free detected", or the message of an exception that ended the game, is saved. Under Steam, that output went nowhere anyone could see. Both were tested in WSL with a test program built from the real files, since this machine has no Linux build of the game.
- The Linux release now saves its debug information. It builds as RelWithDebInfo rather than Release, the package's programs are still stripped, and the debug information for each program goes into a separate `-symbols.tar.xz` file, stored as an artifact of the workflow run rather than a file of the release. `ui-rework/releasing.md` explains how to name a crash log's frames with it. Only the symbols step was tested locally, in WSL. The full build change waits for the next GitHub run.
- The journal has a Notes tab. Journal IDs with no quest name and no entry that finishes them in the game's data are notes rather than quests, such as each faction's rules, gifts from Caius's Blades contacts, the Threads of the Webspinner returned, and Rerlas Mon's pets. They can never finish, so in the quest list they stayed in progress forever. The quest tabs now leave them out, unless pinned, and the Notes tab lists them newest first. That is 79 of the 82 unnamed IDs. The other 3 can be finished and stay with the quests. Tested in the game with notes added from the console.
- Fixed a crash when opening a book or scroll in controller menus mode. The window manager makes a window visible before it gives the window its new object, and the book and scroll windows drew their reading panel on opening from the book they held before. When that book's cell had been unloaded since, such as after loading a save or travelling, the stored reference pointed at freed memory. Reproduced with the old code by reading a world book, changing cells a few times and quickloading, then reading another: the log showed "Bad LiveCellRef cast to BOOK4 from Static". The windows now forget their book once they are closed rather than hidden under another window, the way OpenMW's container and barter windows forget their object, so the panel has nothing to draw until the window is given its new book.
- Fixed the same crash in the other controller service windows. The companion, enchanting, spellmaking, travel, spell buying, training and merchant repair windows drew their controller panels on opening from the object they held before, and travelling unloads the guide's cell. The dialogue window kept its actor after a guard sent the player to jail. Each now forgets its object once closed rather than hidden, like the book window, and the enchanting and spellmaking panel skips drawing until it has one. Tested by opening a caravaner's travel window, changing cells and quickloading, then opening it again, and by opening travel and persuasion from a conversation and backing out.
- The inventory has a Weight tab, after Misc. It lists every item with its count and the stack's total weight, sorted by the total, heaviest first. One item's weight shows in the details panel. The other tabs only show one item's weight, so a heavy pile of light items was hard to spot. Checked in the game at 1920x1080 and 1280x800, where the seven tabs still fit beside the armour, encumbrance and gold.
- The mouse wheel scrolls the controller lists. Before, it moved the highlight like the d-pad, and the next mouse move pulled the highlight back to the item under the pointer. Now ControllerList takes the wheel over the whole list, scrolls a row per notch, and highlights the item under the pointer. The pointer's position comes from its last move, as pointing uses, and goes through the layer's getPosition, because the UI scale makes the rows' units differ from screen pixels. Lists without a change callback keep the old d-pad behaviour. Tested in the Notes tab by scrolling up two notches and nudging the mouse: the highlight stayed. The harness's wheel only scrolls up, so scrolling down was not tested.
- Saves load in other OpenMW versions again. Modern Morrow had raised the save format to 43, so OpenMW refused its saves, and OpenMW's own next format change would have reused 42 and 43. Saves are now written at OpenMW's format 41, and the controller menus' data (recent items and spells, who gave each quest entry and where, and pinned quests) goes in a record of its own, ESM::UiState ("UIST"), which OpenMW skips with a warning. Journal sources are matched to entries by quest, entry ID and day. Saves at 42 and 43 still load, and must stop loading before Modern Morrow moves to an OpenMW with its own 42. Pinned quests also go to `<saves>/<character folder>.pinned-quests.txt`, which a save without the record reads, as one that OpenMW wrote. The file sits outside the character's folder because the save list reads every file there. Tested by saving, checking the file is format 41 with the record, reloading (pins, recent items and the recorded giver came back), then removing the record from the file as OpenMW would and loading it (the pin came back from the file, and the giver was worked out from the conversations).
- The save and load screens show OpenMW's saves. When an OpenMW install is found, L1 and R1 switch between a Modern Morrow tab and an OpenMW tab, and characters move to L2 and R2. Loading from OpenMW's tab carries the game on in Modern Morrow's character folder of the same name. Saving there writes into OpenMW's folder, and saving over a save there first copies it to `backups/OpenMW/` beside Modern Morrow's saves. The game looks for OpenMW in its usual folder and, on Linux, in its Flatpak's folder, or uses the new `[Saves] openmw saves folder` setting. Windows get L2 and R2 first through the new WindowBase::onControllerTrigger, and otherwise the triggers still switch windows. Tested with the harness against a scratch OpenMW folder: loading a save that upstream OpenMW wrote, refusing a format-42 save there, a new save and an overwrite there with its backup, R2 switching OpenMW characters, and a game from an OpenMW-only character creating its own folder on its first save. Not tried on a Steam Deck. Found along the way, and also there before this change: a failed load at the main menu logs "Error in frame: class does not have services" once. A tab for Morrowind's own `.ess` saves was tried and dropped. OpenMW's importer is a separate program, and the save it writes has no journal entries, only each quest's stage, so players convert those saves with `openmw-essimporter` themselves.
- The controller journal can archive quests and notes. The left stick's click, or F on the keyboard, moves the highlighted one to an Archived group at the bottom of its tab, below Finished, and the hint becomes Unarchive. Archiving unpins, pinning unarchives, and a new journal entry brings a quest back out. Archived quests are saved in the UIST record as QARC, and in `<character folder>.archived-quests.txt` beside the saves, as pins are, so a save from another OpenMW version keeps them. The pins and archive files are now removed when their list is empty. Tested with the harness: archiving a quest, a quicksave with QARC and the file, a quickload that kept it, a console Journal command that finished the quest and moved it to Finished, and archiving the pinned quest, which unpinned it.
- Planned an Android build for gamepad players, in `ui-rework/android.md`. Upstream OpenMW already builds the game as a library for Android, and has the JNI glue and the folder lookup. It has no app, no dependency build, and no way of drawing with OpenGL ES. Three community ports were read: xyzz's original, the cavebros Docker build and Alpha3. All are GPLv3. The plan takes the cavebros dependency recipes and gl4es patches, which translate OpenMW's desktop OpenGL to OpenGL ES, and adds a minimal SDL app with no touch controls or launcher. The work will happen on the Mac, which has the Android tools.
- The setup wizard no longer writes archives that don't exist into `openmw.cfg`. A player reported that the game wouldn't start because `PC_Data.bsa`, a Tamriel_Data archive, was missing, after they had removed every mod and reinstalled Morrowind and OpenMW. Steam Cloud keeps a copy of Morrowind's `Morrowind.ini`, so a fresh install brings back a modded ini. The ini importer skipped that ini's missing plugins, but copied every archive in its `[Archives]` section without checking for the file, and the engine refuses to start when an archive is missing. The importer now skips archives that aren't in any data folder, and warns about each, as it does for plugins. It matches names regardless of case, as the engine does, so the Steam Deck doesn't lose archives over capitalization. Upstream OpenMW has the same bug. Tested with the importer on a test ini listing Tamriel Rebuilt's files: the missing archives were left out, an archive in another data folder with different capitalization was kept, a data folder that doesn't exist was skipped without an error, and Steam's own `Morrowind.ini` still gave Tribunal and Bloodmoon. A config that already has the line keeps it until the line is deleted or the wizard is run again.
- The Steam Deck update script now follows the release marked "Latest" on GitHub, not the newest release. Every new release used to reach every player of the script on their next start, bugs included. New releases still start as pre-releases, which GitHub won't mark as the latest, so a release now reaches the script's players once it is marked as the latest by hand, after testers have tried it. Marking an older release as the latest rolls everyone back. The release workflow was changed to keep that mark. When a tag is moved, it used to set the release's pre-release flag again, which would have taken a promoted release off the script. It now only replaces the files of a published release. `ui-rework/releasing.md` describes the new steps. The script's 404, server error, unreachable and download paths were tested with a stand-in curl, and its parsing against v0.1.0's real description. The workflow change runs on the next tag. Copies of the old script keep following the newest release.
- Settled the Android plan's open questions. The package is `io.github.durhamg.modernmorrow`. Testing starts in the emulator, then moves to a Galaxy Z Fold 8. All Android builds run in a Linux Docker container on the Mac and in CI, with no cross-build on macOS. The NDK only ships x86-64 Linux tools, so the container runs under Rosetta. The harness has two new screen profiles, `fold` (2448x1848, the main screen) and `fold-cover` (1972x1248), and two matching emulator devices, `MM_Fold8_Main` and `MM_Fold8_Cover`. Both use the API 35 image already installed. The main-screen device was booted once without a window: it reports 1848x2448 at 400 dpi, and OpenGL ES 3.0 translated onto Metal. The community ports are cloned in `~/openmw-ref`. Work moved from `master` to the `ui-rework` branch.
- The Android app runs on the Galaxy Z Fold 8 (SM-F971U1, Android 17) and in the Fold 8 emulator. `android/build.sh` builds the dependency image, then `libopenmw.so` in it, then the APK with Gradle (`android/gradlew`, Gradle 9.6.0, Android Gradle plugin 9.4.1). The app's `MainActivity` sets up the files and finds the Morrowind data, and `GameActivity` runs the engine through SDL, drawing on the phone's GPU through gl4es. Its icon is OpenMW's emblem. Three engine changes were needed: the JNI path function is named after our package, `androidmain.cpp`'s `stderr` workaround skips API 23 and later, and on Android the shader manager merges each program's linked shaders into one per stage, adapted from Alpha3, because OpenGL ES links one shader object per stage. OpenSceneGraph draws on SDL's thread, since its own draw thread deadlocked with SDL's when the app came back from the background. The APK doesn't ship `gamecontrollerdb.txt`, whose Android entries number buttons for older drivers and scrambled a Switch Pro Controller, and Nintendo controllers' face buttons go by position, like an Xbox controller's. The emulator runs with `-gpu swiftshader`, since its default GPU mode crashed in Apple's OpenGL. Found along the way: the built-in `openmw.cfg` lacks the Ashstorm and Blight weather fallbacks, which come from `Morrowind.ini`, so the app has to import that file; and SDL 2.32.4's HIDAPI code throws on Android 14.
- GitHub CI builds the Android APK. `.github/workflows/android.yml` runs `android/build.sh` like a developer's machine does: a debug APK on every push, and a release APK signed with a key from the repository's secrets for tagged releases, which joins the other files in the draft release. The dependency image lives in the repository's container registry, tagged with a hash of the Dockerfile and patches, so it only rebuilds when they change. `android/build.sh release` builds a signed APK locally, and the version code and name come from the environment. Checked locally with a throwaway key. Not yet run on GitHub, and the signing key isn't made yet. The README has Android install steps, and `ui-rework/releasing.md` has the key's setup.
- The Notes tab's book preview scrolls with the mouse wheel, and so with a finger dragged on it, which before did nothing. The wheel, and a drag, on something that doesn't scroll, such as a topic link in the journal's entries, now scrolls the page under it instead of moving the selection. Tried the preview in the emulator.
- The harness has a `touch` command, which sends touch screen fingers as SDL finger events: a tap, a drag along a path, a pinch, or single fingers going down, moving and lifting.
- Touch controls for playing on Android, designed with the user in `ui-rework/design/touch.md` and tuned on the Fold 8, behind a new `[Input] touch controls` setting that only the Android build turns on, through an `android/settings.cfg` of Android defaults. There are no buttons on the screen. `MWInput::TouchManager` reads SDL's finger events. The left thumb walks and strafes like a stick. The right thumb looks, turning mouse-style within 10 mm of where it went down and stick-style past that, from no speed at the circle's edge to 130° a second 20 mm out. It taps to act in the current mode, and in attack mode charges when held still. Swiping in from the left edge opens the inventory, and from the right edge opens a mode picker shaped like half a plus: use under the thumb, attack and then the quick keys radial to its left, magic above and jump below, which pauses the game. The corners quicksave, quickload on a held press with a progress panel, and sneak. The swipes use the middle half of each side edge, which the app keeps from Android's back gesture: Android normally allows only 200 dp, but lifts the limit for immersive windows.
- Touch controls in menus. A tap clicks, through the controller menus' mouse support, but the first tap on a list row only selects it and shows its details, and a tap on the selected row acts. A drag up or down scrolls, and a drag sideways switches tabs as it goes, one tab every 12 mm: the big tabs on the left half of the screen, the screen's own tabs on the right half. Swiping in from either side edge goes back. A tap beside the dialogue or a service it opened ends the conversation. The map pans when dragged and zooms around the fingers when pinched, and names what's under its crosshair. A finger away from the rows, hints and scrolling areas works as the mouse's left button. With touch on, the inventory tab bar gains Rest and Menu.
- The controller menus' tab rows put the status at their right end on more lines when it would run into the tabs, such as the inventory's armour rating, encumbrance and gold on a 4:3 screen like the Fold 8's inner one.
- Touch controls have a tutorial of two pages, drawn over the game rather than screenshots. The first shows over the paused game: the corners, the edge swipes with a small mode picker, and what each thumb does. The second shows the next time the inventory screens open: switching screens and tabs, going back, and tapping the button hints. A tap, or a gamepad's A or B, turns the page. It shows on a new game, on loading a character that hasn't seen it, and after 14 days without playing with touch, from a record in `touch-tutorial.txt` in the user data folder. Tried on the Fold 8.
- Quick keys can be assigned by touch: tap the item or spell, the "Quick key" hint, then a slot. With touch controls the slot panel's instructions say to tap a slot, and its hint is B to cancel rather than the d-pad's. The hints under the slots couldn't be clicked before, since the area that stops the mouse wheel there covered them; it now sits behind them.
- Android debug builds are an app of their own, `io.github.durhamg.modernmorrow.debug`, called Modern Morrow Debug, so they install beside a released app with their own settings and saves. CI signs the debug builds of pushes to master with the release key, so testers can install each one over the last; other branches and pull requests still get a throwaway key.
- The Android start screen, when it can't find the Morrowind data, leads with the app's own Morrowind folder, which needs no permission and which the app now makes on its first start so it's there to copy into over USB. The Morrowind folder at the top of storage comes second, with its button to allow access to all files, and a "Check again" button looks again after copying. The README's install steps say the same.
- The Android app ships the Morrowind.ini settings that the desktop imports and the global openmw.cfg lacks, in `android/morrowind-ini.cfg`, appended to the APK's global openmw.cfg. Without the Ashstorm and Blight weathers the built-in weather script failed when a game loaded, which left those weathers and Snow and Blizzard unset. In the emulator all ten weathers now load, and a forced blight storm arrives with no errors.
- A tap skips a video that can be skipped, such as the Bethesda logo at startup, through a new `WindowManager::skipVideo`. Before, only Escape and a gamepad's A, B or Start skipped them. Tried in the emulator with real taps.
- A "Show Touches" option draws the fingers over the game, for recording videos of the touch controls with Android's screen recorder: a tap leaves a ring that grows and fades, a drag leaves a fading trail with a dot under the finger, a finger held still fills a ring, and each finger has its own colour. It's `[Input] show touches`, in the Prefs tab only when touch controls are on. See the "Showing touches" section of [design/touch.md](design/touch.md).
- The Android start screen offers three ways to give the game the Morrowind data, each with its own buttons, so a player with no computer can use files downloaded to the phone. "Choose folder" opens Android's folder picker in Downloads, and "Choose zip file" its file picker, and the app copies what was picked into its own Morrowind folder, without asking for any permission. A folder can be `Data Files` or up to two folders above it, and a zip can hold it anywhere. The copy shows its progress, can be cancelled, keeps going when the phone folds, and skips files already copied when tried again. A zip is unpacked beside `Data Files` first, then moved into place. Copying over USB and the all-files option are the other two ways, as before. Tested in the Fold 8 emulator with a folder in Downloads, a zip with `Data Files` inside a `Morrowind` folder, and a zip without the data, which shows why it failed. Cancelling wasn't tried.
- Started the automated testing plan in `ui-rework/testing-plan.md`, with its first phase: checks that need no changes to the game. CI now checks the UI data files with `CI/check_ui_data.py` (localisation keys, layers, files listed for the build, Android settings), parses every MyGUI layout with MyGUI's own parser in `openmw-tests`, tests the Steam Deck update script and the AppImage's `AppRun` with stand-in programs, checks file names, runs actionlint on the workflows, and runs upstream's Lua integration tests against the example suite. Each check was shown to fail on a broken copy of what it checks. The CI steps themselves run for the first time on the next push. The integration tests can't run on Windows: the example suite's player model crashes OpenSceneGraph while copying a texture's image, when the inventory builds its character preview at start. Upstream's own Windows build crashes the same way, so it comes from the Windows dependencies rather than the fork.
- Testing plan, phase 1: the save logic has unit tests. The pinned and archived quest files, the rules for OpenMW's saves folder and its backups, and the timed autosave's conditions moved out of the state manager into `mwstate/questlists`, `mwstate/savefolders` and `mwstate/autosave.hpp`, and have tests. So do character folders, old saves' recent items and spells, and the player's recent lists. Checking the moved save code in the game found a bug: a new game saved straight into OpenMW's folder made a new character folder for each save there, because the game didn't remember the folder. It now does. Character folders now prefer a name that matches exactly, so on Linux "Lendias" and "lendias" each find their own. That test only runs on a file system that tells case apart, such as the Linux CI job's.
- Testing plan, phase 2: the controller journal's rules have unit tests. A new test fixture fills a journal through `Journal::readRecord` from content built in the test, as loading a save does, with no window manager. The archive rule moved into `Journal::unarchiveQuest`, the list's order and groups into `QuestLog`, the topic linking into `mwgui/journallinks`, and the quest log's text rules were made callable. Tests cover the journal's part of the controller menus' save record, how quests are joined and named, notes, givers and factions, pinning and archiving, the list's order and groups on every tab, and the topic links. The journal scenario's UI dumps were the same before and after the moves.
- Testing plan, phase 3: the touch controls' arithmetic and the tutorial's record have unit tests. The fixed distances and times moved out of `TouchManager` into `mwinput/touchgestures`, as plain functions of the screen's size and its pixels per millimetre, and the tutorial's record and its "show again" rule into `mwinput/touchtutorial`. Tests cover the corners, the move and look halves, the edge swipes, taps, walking, turning, tab swipes, scrolling, the mode picker and when the tutorial shows. Checked in the game afterwards with the harness's touch command: the tutorial showed for a new game, the left thumb walked forward, the right thumb turned the camera, and the top left corner quicksaved.
- Testing plan, phase 4: the other rules that could be plain functions have unit tests. Moved out for it: the Run Fatigue arithmetic (`mwmechanics/runfatigue.hpp`), the controller lists' scrolling (`mwgui/listscroll`), the packing of status lines and button hints (`mwgui/textpacking`), the d-pad quick keys' press and hold rule (`QuickKeySlots::updatePress`), the scaling layer's arithmetic, and the Android shader merge, which every build now compiles (`components/shader/mergeshaders`). The automation server's JSON reader now refuses input nested more than 64 levels deep, which would otherwise overflow the stack, and has tests. The dialogue camera's framing script is tested by running it in a Lua sandbox with stand-in packages. The moves of the list scrolling, the status packing and the scaling layer were checked by comparing the scenarios' UI dumps before and after: they matched, apart from Lua-drawn widgets whose order varies from run to run and timing.
- Testing plan, phase 5: the ini importer's code builds as a library, `openmw-iniimporter-lib`, and `components-tests` tests which archives and plugins it keeps from a `Morrowind.ini`, whenever the importer is built. The library doesn't reuse the precompiled header of `components`, because with it MSVC reported the library's debug information as corrupt when another program linked it. Phase 6, the Android app's JVM tests, waits for the Mac: this machine has no JDK, and the phase changes the app's own Java code, which only a compiler can check.
- Testing plan, phases 7 and 9: the harness's scenarios check what they show. They have `expect-` lines for texts, their order, names, menus, the game's state and Lua values, `wait-` lines instead of fixed waits, checks on save files and other files, `golden` comparisons with stored UI dumps, `relaunch` lines, and a check that the game logged no errors. `ui-rework/tools/savefile.py` reads and edits saves, such as removing the controller menus' record. Every existing scenario checks the menu each shot shows, and new scenarios cover OpenMW's saves folder, old saves, archiving, the Weight tab, Run Fatigue, carrying on from the newest save and touch play. `python ui-rework/tools/prerelease.py` runs every local check before a release, and passes. CLAUDE.md now says how new fork logic gets tested. A review of the commits that moved game code found one bug, in the fix for new games saved into OpenMW's folder: such a game could join another playthrough's folder of the same name and overwrite its quicksaves. It is fixed, and a scenario covers it. Phases 6 and 8 are left, as `ui-rework/testing-plan.md` says, and the new CI steps first run on the next push.
- Testing plan, phase 6: the Android app's Java code has JVM unit tests, which `android/build.sh test` runs in about ten seconds without the native libraries, and which a new CI job runs beside the APK's build. The zip unpacking and the moves into `Data Files` moved out of `DataImport` into `DataFiles`, and the openmw.cfg writing out of `Files` into `GameConfig`. Neither new class uses anything from Android. 30 tests cover zips that try to write outside their folder, backslashes, empty and broken zips, cancelling, finding `Data Files` in any case and up to three folders down, moving into folders that already hold files, keeping `Morrowind.esm` until last when a move fails, and both config files. A test found that the app added an empty line to the end of the global openmw.cfg, which did no harm and is fixed. After each move, importing from a zip and from a folder in Downloads still worked in the Fold 8 emulator, and so did cancelling a zip part way, which leaves nothing behind. The user and global openmw.cfg files came out the same as before the move. The new CI job runs for the first time on the next push.
- The v0.1.1 release run failed in its Android job, the first release to build an APK. The Docker build left `android/out` owned by root, so the signed APK couldn't be copied into it. `android/build.sh` now makes that folder before it starts the container, and the second run made a draft with all five files.
- Planned cloud saves, which move a game between devices through Cloudflare Workers and R2, in [cloud-saves.md](cloud-saves.md). The save check from the first design brief rejected every real save: it expected the fixed 300-byte `HEDR` that only formats up to 22 write. With that fixed, and a rule that a save must be format 37 or later and end with Modern Morrow's `UIST` record, it accepts all 49 current saves on this machine and rejects all 38 saves at the old formats 42 and 43.
- Cloud saves, phase 1: the Worker is deployed at `https://saves.durhamg.workers.dev`, with its code, tests and setup steps in `cloudsaves/`. It stores one save for each phrase in R2, under a SHA-256 of the cleaned-up phrase, and refuses anything that isn't a save from a current Modern Morrow build. Reading a 15 MB upload into the Worker took 14 to 21 ms of CPU time, more than the free plan's 10 ms. So the Worker hands uploads straight to R2, checks only the stored file's start and end, and switches the phrase to the new save by writing a small details file, since R2 can't rename files. 15 MB uploads now take 2 to 12 ms. CI runs the Worker's 53 tests on every push.
- Cloud saves, phase 2: the game saves to the cloud and loads from it on Windows. The save and load screens in controller menus mode have a Cloud tab. Saving there makes a local save and uploads it, and loading downloads the phrase's save into that character's folder and loads it, so later saves continue that character. The phrase is typed with the on-screen keyboard and kept in the `cloud phrase` setting. Requests go through WinHTTP on a thread of their own. Linux and Android build with a stand-in that says cloud saves aren't available there yet. The main menu's Load always shows in controller menus mode, and opens on the Cloud tab on a device with nothing else to load. The harness runs the Worker from `cloudsaves/` on this computer for the `cloud-saves` and `cloud-errors` scenarios, and every other launch points the game at a port where nothing listens. A test of `CharacterManager::addSave` found that a character made from a folder that already held the downloaded file listed it twice, which is fixed.
- A real keyboard types again behind the on-screen keyboard, in every text dialog in controller menus mode. Hiding the dialog's window for the on-screen keyboard took the key focus from its edit box, which turned off SDL's text input. Scenarios can check the key focus with `expect-focus`.
- Cloud saves, phase 4: the game saves to the cloud and loads from it on Android. The app's Java class `CloudRequest` sends each request with Android's own `HttpURLConnection`, which checks HTTPS with the system's certificates, and `cloudtransportandroid.cpp` calls it through JNI. It looks up the class on the game's main thread, since the request thread can't find the app's classes. `HttpURLConnection` has no time limit for writing, so a watchdog closes the connection when an upload sends nothing for 60 seconds. 12 JVM tests run it against a small HTTP server, which stands in for the JDK's own because the tests compile against Android's classes. Debug builds may use plain HTTP to the Mac's Worker from the emulator. In the Fold 8 emulator, a save went up to the Worker on the Mac and came back byte for byte, and the error messages for an empty phrase and a stopped Worker showed, with no address or phrase in the log. Against the deployed Worker, a save loaded and another uploaded over HTTPS. The project owner moved a game from Windows to the Fold 8 with a Bluetooth controller and back. With touch only, the phrase dialog shows the game's own keyboard, its keys take taps, and Android's keyboard doesn't open. In the emulator, the harness's virtual gamepad presses buttons but its d-pad and stick don't move the controller menus' focus, which is still to look into.
- The main menu's New, Load, Options, Credits and Exit buttons, which are Morrowind's textures, were drawn at their own 48 units on every screen, so on the Fold 8 they were tiny next to the controller menus, which scale a canvas 720 units tall to the screen. In controller menus mode they now grow by the screen's height over 720, and never shrink, in `mainMenuButtonScale`, with Google Tests. On the Fold 8 they are about 2.6 times as big, and still take taps.
- Cloud saves no longer look like the default on a device with no saves. Since phase 2, Load always shows in controller menus mode, for its Cloud tab, so the main menu highlighted it on a new device, and the load screen then opened on the Cloud tab. The main menu now highlights Load only when there's a save to load, and New otherwise, in `mainMenuFirstButton`, with a Google Test. The load screen always opens on Modern Morrow's own saves, which say there are none yet. The `cloud-saves` and `cloud-errors` scenarios check both, and reach the Cloud tab with L1. Checked in the Fold 8 emulator.
- A pin or note placed on a hillside in the 3D map landed north of where the player clicked. The click was matched to level ground at the height of the place the view looks at, usually the player's feet, so a click on higher land went through it to ground further north. The click now follows the camera's line through the pointer until it meets the land, in `MWRender::findWhereLineMeetsLand`, with Google Tests. A drag or pinch moves the view at the height of the land that was under the pointer. The upstream version of the 3D map in `D:\Code\openmw-map3d` had the same bug and has the same fix. There, four notes double-clicked around Balmora's hills landed within a pixel of the clicks.
- A website for new players, in `website/`: a home page with what Modern Morrow is, its features with screenshots and the Android version, and a Getting Started page with the install steps for Windows, the Steam Deck, Linux and Android. It is plain HTML and CSS with no build step, styled like parchment with Modern Morrow's tab bar and the Mystic Cards font. Four other designs were tried as prototypes first. The banner is a silt strider at a dock near Vivec at sunset, taken with the harness. `website/wrangler.jsonc` publishes `website/public/` as a Cloudflare Worker with only static assets, kept apart from the cloud saves Worker so a site update never redeploys the save service. It hasn't been deployed yet.
- Touch on the settings screen. A tap on a slider's bar set the slider by comparing the tap's pixels with the bar's place on the controller menus' canvas, which is 720 units tall. On a phone, whose screen is much taller, a tap anywhere on the bar could set 100%, and sliders had no arrows to tap, so a player who set Minimum Interior Brightness to 100% couldn't set it back. The spellmaking and enchanting sliders had the same bug, and so did a mouse at any height other than 720. Slider bars are now made with `ControllerUi::addSliderPointerTarget`, which converts the point through the bar's layer. A finger dragging sideways along a bar moves the slider with it, past either end. A focused choice, such as the window mode, now changes when either half of its value is tapped, where only the small arrows at its ends worked before. In the settings window a sideways drag no longer switches tabs, and a finger can drag the pages the controller menus don't draw, such as the script settings and the list of key bindings, up and down. The `touch-settings` scenario checks the slider taps and drags, the tabs and a choice. It fails without the fix.
- A render scale setting, for GitHub issue 3, where a player with many mods wanted to draw the game below the screen's resolution to make it faster. `Video.render scale`, from 0.25 to 1.0, draws the world at that fraction of the screen's width and height and stretches it to fill the screen. The menus and the HUD are still drawn at the screen's own resolution. It is a slider on the Video tab and takes effect at once. The world was already drawn into textures of its own and copied to the screen at the end, and VR already drew them at a size other than the screen's, so the setting reuses that. `PostProcessor::renderWidth` and `renderHeight` scale the screen's size, in `MWRender::scaledRenderSize` with Google Tests. The scene's viewport, the post-processing passes and the shaders' screen size follow it. Checked in the game at 1920x1080: at 50% the world filled the screen with coarser edges and the HUD stayed sharp, moving the slider back to 100% took effect straight away, and post-processing with bloom and water with refraction looked right at 50%. It hasn't been tried on Android, which is where it should help most.
- Leaving an interior through a door built the distant terrain around the door's destination behind the loading screen, for GitHub issue 4. Indoors, the game asked the preloader for no terrain at all each frame, which also forgot any terrain it had built, so `changeCellGrid` always found the destination's terrain missing and built it while the player waited. Upstream OpenMW queued the terrain at each nearby door's exterior destination until commit 3f678c3b0a in 2023 dropped it by accident, so Modern Morrow inherited the bug. `Scene::preloadTeleportDoorDestinations` queues it again, with the position and grid of cells that `changeToExteriorCell` checks for. `addTerrainPreloadPosition` skips a destination that a queued one already covers, since each costs a preload of its own and several doors often lead to the same place. It has Google Tests. Leaving Caius Cosades' house in Balmora spent 0.69 s between unloading the house and loading the first exterior cell at the default view distance, and 1.17 s at a viewing distance of 57344. With the fix it spends no measurable time there in either case, including when leaving within a few seconds of arriving. The fix was written from the code before comparing it with the patch in the issue.
- A `Game.retroactive health` setting, off by default, with a row on the Options' Prefs tab. In Morrowind each level up adds a tenth of Endurance to health at the Endurance the player has then, so players learn to raise Endurance first. With the setting on, the player's base health is always the health character creation gave, half of the starting Strength plus the starting Endurance, plus a tenth of the current Endurance for each level after the first. The starting Strength and Endurance are worked out from the race and the class, as character creation sets them, so saves don't keep them, and each is no more than the attribute is now. `MechanicsManager` works the health out again whenever base Strength, base Endurance or level changes, and when the setting is turned on. The rules are `MWMechanics::retroactiveHealth` and `MWMechanics::startingAttribute`, with Google Tests. The `retroactive-health` scenario checks a Dark Elf Acrobat at level 10 with Endurance 60: 99 health with the setting, and unchanged without it. A balance review found that counting the current Strength and Endurance in the level 1 part, as a first version did, gave more health than Morrowind ever could, and that players of similar mods complained about it.
- A `Game.keep level up progress` setting, off by default, with a row on the Options' Prefs tab. In Morrowind a level up forgets every skill increase toward the attribute multipliers, including those of the attributes the player didn't raise and any past the 10 that give x5, so getting x5 three times a level takes planning. With the setting on, `NpcStats::levelUp` spends only the increases the raised attributes' multipliers need, the fewest that give the same multiplier, and the rest count toward the next level. The level up screen is unchanged. The rule is `MWMechanics::increasesSpent`, with Google Tests. The `keep-level-up-progress` scenario rests into a level up with 14 Strength, 6 Endurance and 2 Agility increases, raises Strength, Speed and Endurance, and checks that 4, 1 and 2 are kept, and that all are forgotten without the setting.
- Turning `Game.retroactive health` off now gives back the health Morrowind's rule would have given. Before, the player kept the raised health for good, so turning the setting on and off again gave free health. While the setting is on, `MechanicsManager` keeps the base health under Morrowind's rule in `MWWorld::Player`. It starts as the base health when the setting is turned on, and gains each level up's tenth of Endurance and every other change to base health that the setting didn't make, such as a werewolf's. Loading a save made with the setting on no longer works the health out again, so it changes nothing, and a werewolf's extra health survives the load. The rule is `MWMechanics::baseHealthToSet`, with Google Tests. Saves keep the value in Modern Morrow's `UIST` record, with a round-trip test, so OpenMW never sees it. A save with it can't be loaded by Modern Morrow builds from before this change. The `retroactive-health` scenario saves at 99 health, loads the save with the setting on and gets 99, then with it off and gets the 35 the player started with. The `retroactive-health-toggle` scenario turns the setting on and off in the Options menu and checks base and current health after each change: 35 and 25 become 99 and 89, a werewolf's doubled health stays while the setting is on, turning it off at 4 health leaves 1, and after a level up that raises Endurance to 63, turning it off gives 41.3, the 35 plus the level up's 6.3. That scenario fails without the fix.
- A `Game.glancing blows` setting, off by default, with a row on the Options' Prefs tab called Glancing Blows Instead of Missing. Players often name missing as Morrowind's worst mechanic: an attack that reaches its target rolls against a hit chance that is low for a new character, and a miss does nothing. With the setting on, the player's melee, hand-to-hand and ranged attacks that lose the roll do a tenth of a hit's damage. They don't train the skill, aren't critical strikes, and don't cast enchantments or set off elemental shields. Other actors still miss. Morrowind's combat script gives every hit at least 1 health damage after armor, so early on most glancing blows do 1. The rule is `MWMechanics::isGlancingBlow`, with Google Tests. The `glancing-blows` scenario attacks a still nix-hound with every roll to hit lost: six dagger swings do 6 damage and three arrows do 3, without skill progress, and with the setting off the swings do nothing.
- A `Game.minimum run speed` setting, off by default, with a row on the Options' Prefs tab called Increase Minimum Run Speed. In Morrowind a new character with low Speed and Athletics runs slowly. The slowest anyone runs is fMinWalkSpeed times fBaseRunMultiplier, 175, at Speed 0 with no Athletics and nothing carried. With the setting on, the player runs at least half again as fast, 262.5, with nothing carried. A load then slows them by the same share as in Morrowind, up to 30%, from the raised speed, so the minimum doesn't make up for what a load takes away. Faster runners are unchanged, so Speed and Athletics don't raise run speed any faster than before. Sneaking and other actors are unchanged. The rule is `MWMechanics::runSpeedWithMinimum`, with Google Tests. The `minimum-run-speed` scenario sets Speed and Athletics to 0: the run speed is 262.5 less the load's share, with the character's clothes and with four iron cuirasses, and two seconds of running cover about 620 units, against about 175 and 420 without the setting.
- Clearer names for the gameplay options on the Prefs tab, for new players who don't know which of Morrowind's rules they change. Retroactive Health is now Endurance Retroactively Raises Health, Keep Level Up Progress is Spare Skill Increases Carry to Next Level Up, and Minimum Run Speed is Increase Minimum Run Speed. Only the English labels changed. The settings keep their names in settings.cfg.
- New Game now shows a Gameplay Options screen before the intro plays, so new players learn about the options that smooth over Morrowind's rules before they start. It lists Endurance Retroactively Raises Health, Spare Skill Increases Carry to Next Level Up, Glancing Blows Instead of Missing, Increase Minimum Run Speed and Run Fatigue, each with its value, and shows the focused option's description beside the list. A, or a click, changes the focused option, and the d-pad's left and right set it. X begins the game, and B goes back to the main menu. Each change is saved at once, as on the Prefs tab, where the same options stay. The screen is `MWGui::GameOptionsDialog`, drawn as a controller screen, so it shows only in controller menus mode. With that mode off, New Game starts straight away as before. The choices for Run Fatigue and the step between them moved into `runfatiguechoices.hpp`, with Google Tests. The `new-game-options` scenario changes options, goes back and returns to see them kept, then begins a game.
- The UI dump that scenarios check no longer lists widgets that sit on no layer. MyGUI never draws them, but the dump counted them as visible. The options window builds its Lua settings pages that way before showing them, so a check for "On" passed on the text of a hidden page.
- Auto-run for touch controls. A quick flick up with the left thumb runs forward after the thumb lifts, so the player doesn't have to hold the thumb up to run. The left thumb touching the screen again stops it, and that touch then moves as usual. A menu opening stops it too. A flick lifts within 300 ms, having moved at least 10 mm up the screen, and more up than sideways. The rule is `MWInput::TouchGestures::isFlickUp`, with Google Tests. Running holds the move action at full forward, as the thumb does, so the player runs at their run speed. The touch tutorial's left thumb text says how. The `touch-play` scenario flicks, checks the player keeps moving forward, taps to stop, and checks that a slow drag up doesn't keep moving.
- A `Game.warn before exclusive choices` setting, off by default, with a row on the Options' Prefs tab called Warn Before Exclusive Choices. Some choices in Morrowind quietly close off other content, which new players often only learn afterwards. With the setting on, picking a topic or an answer whose line would make one of these choices first says only that it is a major choice that closes off other paths, so as not to spoil anything, and asks Continue, Not Now or Explain (Spoilers). Explain says what would be lost and asks Continue or Not Now. Not Now leaves things as if nothing was picked, and a choice stays open. `files/data/lockouts.yaml` lists the choices, checked against the dialogue of all three games: the three Great Houses, of which the player can only join one, the Fighters Guild's orders to kill the Thieves Guild's bosses and the Master Thief, the Thieves Guild's order to kill Sjoring Hard-Heart, and taking a side at Raven Rock in Bloodmoon. A mod can replace the list. `MWDialogue::Lockouts` reads a line's result script for the factions it joins and the quest stages it sets, and decides whether to ask, with Google Tests. `DialogueManager` asks before saying the line, with a message box that doesn't block the frame, and the dialogue window passes on the answer. The `exclusive-choices` scenario joins House Hlaalu: it is asked without spoilers, declines and stays out of the House with the choice still open, then asks for the explanation, which says the other Houses won't accept the player, and continues and joins. With the setting off it joins without being asked. The desktop Options window is too short at 1280x800 for the last rows of the Prefs tab, including this one, which was already so for Glancing Blows and Increase Minimum Run Speed. The controller Options screen shows them all.
- The Gameplay Options screen that New Game shows now lists Warn Before Exclusive Choices too, after Run Fatigue, with a description that doesn't name any of the choices.
- More exclusive choices, found in UESP's list of conflicting quests and community threads, and each checked against the game's dialogue. Handing Sottilde's code book to the Fighters Guild costs 10 Thieves Guild reputation, so a player who hasn't joined it can't any more. Eno Hlaalu's offer to step down as Grandmaster of the Morag Tong leaves nobody to take back the Threads of the Webspinner, and a Grandmaster can't start Mephala's quest. Percius Mercius's order to kill Sjoring's supporters makes Lorbumol gro-Aglakh attack on sight, and ends his and Eydis Fire-Eye's orders. The Temple's order to kill Raxle Berne ends the Berne vampire clan's quests. Becoming Archmagister ends Fast Eddie's chores. The warning for the Thieves Guild's order to kill Sjoring Hard-Heart now also says that Gentleman Jim Stacey then makes the player Master Thief and leaves, ending his Bal Molagmer quests. Leads that didn't fit: the Temple's hostility during the main quest ends later in it, killing the Ienith brothers or Carecalmo first only costs a Morag Tong reward, missable quests that depend on timing or a bug aren't choices, and Bloodmoon's werewolf path is taken by not curing the disease rather than in dialogue.
- A first prototype of quest markers, on the `quest-markers` branch, for GitHub issue 2. [design/quest-markers.md](design/quest-markers.md) has the plan, the analysis behind it, and a comparison with the mods that already mark quests.
  - **The analysis.** `MWGui::QuestTargets` works out each quest's ways forward from the content, in about 20 ms for the three official files. A way forward is a line of dialogue whose result script runs `Journal` or `SetJournalIndex`, or a script that does. Each way becomes things to do: talk to the speaker, kill an actor that a line needs dead, get an item that a line needs, or deal with the object a script is on. A line that needs someone who speaks in the quest dead is a failure branch, and is left out.
  - **Placing the markers.** `MWGui::QuestMarkers` tracks quests: one that starts or moves on is tracked, one that finishes isn't, and the newest quest is tracked when a game loads. It finds where each target is now, through the world model, and leaves out the dead, the disabled and the items the player already has.
  - **Doors.** `ESMStore` collects every door that leads elsewhere while it counts the content's objects at load. `MWWorld::findDoorRoute` finds the route through the fewest doors, so a target in another place is marked at the first door of the way there. On the world map, an indoor target is marked at its building's door.
  - **What the player sees.** The markers show on the 2D and 3D local maps, the HUD's minimap and the world map. A compass along the top of the HUD shows them too. A marker past the compass's ends stays at the nearer end, and an arrow says whether the target is above or below. The controller journal marks a tracked quest beside its name, and Back tracks or stops tracking the highlighted quest.
  - **Settings.** Four GUI settings: whether markers show, whether quests are tracked by themselves, which ways forward are marked (the next stage's only, or all of them), and the compass.
  - **Tests and limits.** Google Tests cover the analysis, the door routes and the compass's arithmetic. The `quest-markers` scenario checks tracking from the journal. The tracked quests aren't saved yet: they're rebuilt from the journal when a game loads.
- Quest markers measured against Comprehensive Objective Mod's hand-written objectives, which the project owner allowed
  downloading for that purpose only. A 50-stage hand audit of the disagreements found the causes that the content can
  fix, and these are fixed:
  - `QuestTargets` now reads the if blocks around each `Journal` command in a script, for what the player has to be near
    (`GetDistance`), which cell they have to be in (`GetPCCell`), what has to die (`OnDeath`, `GetDeadCount`), and what
    they have to carry (`GetItemCount`, `OnPCAdd`).
  - An item lying nowhere in the world is found on whoever starts with it, including a corpse, such as the skooma pipe
    on Ernil Omoran.
  - A line with no speaker marks the nearest faction member of the line's rank, such as a Morag Tong master. A line
    limited to a cell marks the door into it.
  - Answers to conversation choices only count when there's no other way. While playing, a way is left out when its
    line's conditions on global variables, other quests' stages or the speaker's local variables don't hold, before the
    rule chooses.
  - The default rule is now the lowest and the highest next stage.
  - The `quest-targets` harness command writes the analysis for every stage, for comparisons like this one.
  - [design/quest-markers.md](design/quest-markers.md) has the numbers. On the audited stages, ours went from right in
    12 to right in about 26, and theirs alone from 33 to about 19. The estimate over all stages is that ours went from
    78% right to 87%, against about 90% for theirs.
  - Quest markers and the compass are off by default, with a row for each on the Options' Prefs tab. The journal hides
    tracking while markers are off.
- A second round of quest marker fixes, on the `quest-markers` branch. In "Escort Itermerel", the markers pointed at
  the wrong door into the Halfway Tavern, and marked the tavern before the escort had started. A cell is now marked
  where the player comes into it, and a script's checks on quest stages and its early returns now rule stages out.
  A second audit against Comprehensive Objective Mod then judged 50 new stages where the markers disagreed with it, and
  found the first audit's estimate too high. These fixes followed, each with Google Tests:
  - Answers in a conversation are ways forward like any other line, so Caius Cosades is marked from the start.
  - A way that needs an escorted companion dead, such as Pemenie on the way to Gnaar Mok, is a failure. Failures are
    marked only when every way forward is one, which brings back the report after killing Hanarai Assutlanipal.
  - An item that a line takes with `Player->RemoveItem` is something to fetch, such as Auriel's Bow.
  - A script's test that something isn't so, such as `GetPCCell "Bal Isra" == 0`, is no longer a place to go.
  - While playing, a way that needs an item that doesn't exist yet is set aside, such as the reforged blade.
  - Rule C now agrees with Comprehensive Objective Mod at 75% of stages, up from 70%. By the hand audit, the markers
    are right at about 88% of stages, up from about 78%. [design/quest-markers.md](design/quest-markers.md) has the
    details and what's left.
- Hand-made corrections to the quest markers, on the `quest-markers` branch.
  [design/quest-marker-corrections.md](design/quest-marker-corrections.md) has the plan, which the user approved:
  optional steps as hollow, smaller markers left off the compass, no objective text for now, and the feature can ship
  once the main quest and the guilds are reviewed. The first milestone is done:
  - The `quest-markers` harness command lists the markers shown now, and the `expect-marker` and `expect-no-marker`
    scenario checks use it. `quest-markers-main-quest` is the scenario for the main quest's markers.
  - `files/data/questcorrections.yaml` says, at the stages that need it, which ways forward to mark (`next`) and which
    never to mark (`hide`). Entries that can't be read, or that name quests or journal indices the loaded content
    doesn't have, are left out with a warning in the log.
  - The first entries are for "Report to Caius Cosades". At its first stage, Caius is marked and Elone in Seyda Neen,
    who only gives directions, isn't.
  - A way whose person to talk to is dead or disabled is set aside, so the other ways are marked instead.
- Optional quest steps, the second milestone of the quest marker corrections. A correction's `optional` list marks
  side steps the player can take or leave. Their markers are a gold outline with a dark middle, a little smaller than
  the usual marker, on the local map, the 3D map and the world map, and the compass leaves them out. At the start of
  the main quest, the South Wall Cornerclub and then Bacola Closcius are optional, beside Caius Cosades.
- Targets and helper quests, the third milestone of the quest marker corrections. A correction's `targets` list marks
  steps that no line or script names, each until a quest reaches a stage, starts or finishes. Its `follow` list marks
  what helper quests mark, while they're under way, even when only the main quest is tracked. At the start of "Vivec
  Informants" the markers showed nothing, because Caius's report needs all three informants done. Now Addhiranirr,
  Huleeya and Mehra Milo are marked, then each one's own quest. The `quest-track` harness command tracks a quest or
  stops tracking it, for scenarios.
- The topic rule, the fourth milestone of the quest marker corrections. A line in a topic that only lines for a later
  stage of the same quest name, or add with AddTopic, isn't a way forward before then. It changed the default rule's
  choice at 61 stages of the three games, such as Caius Cosades no longer being marked through "Gra-Muzgob
  Informant", and later outcomes no longer marked early in "Bloodmoon Morale" and "Unrequited Love". The agreement with
  Comprehensive Objective Mod's first objective barely moved, from 68.6% to 68.7% of stages, when the ways are taken as
  the engine chooses them before the checks made while playing. Working out the quests now takes about 70 ms instead
  of 45 ms, once a session.
- Review tooling, the fifth milestone of the quest marker corrections. The `quest-review` harness command writes a
  review sheet per quest into `.automation/`, with the journal entries, what the markers show at each stage, each way
  forward with its checks, the lines and scripts that move the quest on, and a review record to judge. A review record
  in `ui-rework/quests/reviewed/<quest>.yaml` says what each reviewed stage should mark, worked out from the content
  files and the corrections alone. The `quest-review` scenario fails when a reviewed stage marks something else, when a
  correction entry doesn't match the content, or when an entry changes nothing, so `prerelease.py` catches them.
- Quest fingerprints, the last engine milestone of the quest marker corrections. Each corrected quest has a hash of its
  journal indices and of who and what moves it on, from which stage to which. When the loaded content gives a
  different hash, such as after a mod rewrote the quest, its corrections are left out with a warning. The
  `quest_records.py` tool writes review records from the sheets and a file of verdicts.
- The main quest is reviewed, the first batch of the quest marker review. Six agents judged its 306 stages in 100
  quests, and two more checked every corrected stage and over half of the rest. They disagreed at 31 stages, and a
  third agent resolved them. In all, 150 stages were right without a correction, 151 have one, and 5 can't be marked
  well. On the static comparison with Comprehensive Objective Mod's first objective, which tests checks as at a new
  game, the main quest's markers agree at 74.3% of 191 stages, up from 68.6%, and point somewhere else at 12.0%, down
  from 21.5%. The review also led to these engine changes, each in its own commit: ways with different checks stay
  apart, targets can be optional and wait for an after condition, conditions can test a death or a carried item, a
  kill named as next is marked, loading a game tracks every quest of the newest quest's name, and the sheets show who
  carries an item. Two steps can't be marked yet: the last step of the Hlaalu and Telvanni Hortator chapters, which
  need conditions on several quests at once or on a global variable.
- The guilds are reviewed, the second batch: the Fighters Guild, Mages Guild, Thieves Guild and Morag Tong, 332 stages
  in 146 quests. 217 were right without a correction, 112 have one, and 3 can't be marked well, such as gathering
  ingredients across a whole region. Second reviewers checked 279 stages and disagreed at 8. Engine changes that came
  out of it: a conversation's answers now get the conditions and speaker of the lines that offer the choice, which
  made six corrections unnecessary; targets can wait for several conditions at once, a global variable, or several of
  an item; and a quest's warning about a changed fingerprint gives the new one. With these, the last steps of the
  Hlaalu and Telvanni Hortator chapters could be marked, but they still need entries.
- The Imperial Cult, Imperial Legion and Tribunal Temple are reviewed, the third batch, and the three Great Houses,
  the fourth. Batch 3 has 255 stages: 138 right, 115 corrected, 2 unfixable. Batch 4 has 343: 167 right, 174
  corrected, 2 unfixable. Second reviewers disagreed at 16 and 13 stages. The last steps of the Hlaalu and Telvanni
  Hortator chapters are now marked, on the stage of each chapter's book quest. Engine changes from these batches:
  stages that a line sets without a journal entry are reviewed and can have entries, lines that need a faction rank
  the player lacks or gold the player doesn't carry are left out while playing, an answer in a conversation only
  counts at the stage its offering line sets, and the review sheets say when a placement is somewhere the markers
  can't reach.
- Morrowind's side quests are reviewed, the fifth batch: the miscellaneous Vvardenfell quests, vampire clans, Daedric
  shrines, East Empire and town quests, and the rest, 548 stages in 130 quests. 297 were right, 250 corrected and 1
  can't be marked well. Most corrections were escorts, whose destination was marked before the companion followed,
  and declined jobs that kept their markers. Second reviewers disagreed at 25 stages. Engine changes from this batch:
  a body the player is sent to is marked, the check for entries that change nothing looks at stages without a
  journal entry too, and the review tool reads quest IDs with spaces.
- Tribunal and Bloodmoon are reviewed, the last two batches: 293 Tribunal stages (124 right, 169 corrected) and 397
  Bloodmoon stages (207 right, 190 corrected). Every stage of all 758 quests in the three games is now reviewed:
  2,480 stages, 1,304 right as they were, 1,166 corrected, 10 that can't be marked well. Engine changes from these
  batches: choices written "Choice:" with a colon are read, only a correction's own visit marks a body, and while a
  correction's next ways wait for their checks nothing else is marked in their place.
- A live check, the quest-live-check harness command, sets every reviewed stage in a running game with only that quest
  tracked and compares what the markers show with the record. The first run found 64 stages showing a target their
  review didn't expect, mostly a correction falling back to spoilers while its next step waited for a check. After the
  fixes, 21 remain, nearly all caused by the test itself, which leaves every other quest at stage 0 and the player
  with no gold. On the static comparison with Comprehensive Objective Mod's first objective over all 2,071 stages it
  covers, the corrected markers agree at 70.3%, up from 67.8%, and point somewhere else at 18.9%, down from 22.9%,
  with 1.64 markers per stage instead of 1.80. That mod is itself wrong at about 10% of stages and often picks the
  goal where the review keeps a side step as optional, so the review records are the better measure.
- Known limits: a stage the game marks as finishing a quest can still have a report to give, but a finished quest
  isn't tracked; people a script places, such as Ranes Ienith, can't be marked; and a target can't test another
  actor's local variable.
- The Gameplay Options screen that New Game shows now lists Quest Markers (Experimental) and Quest Compass too, after
  Warn Before Exclusive Choices. The Quest Markers description says the option is experimental and that about 1 in 20 quest steps may
  still mark the wrong place or nothing at all. That figure comes from the review: the second reviewers disagreed
  with the first at about 5% of stages, and some mistakes surely slipped past both. The `new-game-options` scenario
  turns quest markers on and checks the description and that the value is kept.
- The quest compass's up and down arrow no longer looks like a second marker or flickers. It was drawn beside its
  marker, so on the street north of the South Wall Cornerclub in Balmora, where Caius Cosades' door is about 300 units
  up the hill, it read as a marker for the cornerclub pointing the wrong way. It now sits right above or below its
  marker. It also came and went with each step, because the street's height wanders across the 256 units that turn it
  on. It now stays until the target is within 192 units. The rule is `MWGui::Compass::level`, with Google Tests.
- Quest markers on the compass grow as the player gets closer, so the compass shows how near a target is. A marker is
  8 pixels for a target ten cells or more away. It grows slowly to 20 pixels at one cell away, so markers in the same
  direction at different distances, such as two towns, have different sizes. In the last cell it grows faster, to 26
  pixels within 512 units, to show the player is nearly there. Height doesn't count. The compass is 6 pixels taller to
  fit the largest marker with its up or down arrow. The rule is
  `MWGui::Compass::markerSize`, with Google Tests.
- The quest compass's up and down arrow now only shows for a target within a cell, across the ground. Farther away,
  almost every target is more than a storey above or below the player, so the arrows were noise.
- New quest markers, an experimental setting that's off by default, with rows on the Prefs tab and the new-game
  Gameplay Options screen. Finding quests is one of the harder parts of Morrowind for a new player, since most start
  when the player happens to talk to the right person about the right topic. With the setting on, the maps and the
  compass mark the people within a cell of the player who would start a quest, or make the player a member of a
  faction, if the player talked to them now. [design/new-quest-markers.md](design/new-quest-markers.md) has the design.
  - `MWGui::QuestStarts` finds the lines that start quests: lines whose result sets a quest's stage while their
    conditions allow the quest not to have started. It also finds the lines that make the player a member of a faction,
    with `PCJoinFaction` or `PCRaiseRank`. About 2000 lines, said by 845 people, found in 100 ms the first time
    they're needed. Each look for the people nearby, every two seconds, then takes about 2 ms.
  - `QuestMarkers` asks the game's dialogue filter whether each person nearby would say such a line now, leaving out
    disposition, and whether the player knows its topic or the person would bring it up. Someone indoors is marked on the
    door on the way to them, and someone who is also a tracked quest's target shows that quest's marker only.
  - The marker is a pale diamond with an exclamation mark. On the compass it's smaller than a tracked quest's, and only
    shows while it's in front of the player.
  - The harness's `quest-givers` command lists the people nearby with such a line, and why each is marked or not.
    `expect-marker` takes `newquest=yes` or `newquest=no`. The `new-quest-markers` scenario checks a door marker in
    Balmora, a quest whose topic the player must learn first, and a faction the player then joins. Google Tests cover
    which lines start quests or join factions, who is nearby, and the compass marker's size.
- In controller menus mode, A did nothing after the left stick had been used on a screen that shows a panel in place
  of its window. A book or scroll scrolled with the left stick couldn't be taken, which blocked the start of the game at
  the Seyda Neen census office, and alchemy wouldn't add an ingredient. Reported in GitHub pull request 8. The left
  stick brought up the gamepad's mouse cursor over the hidden window, and while the cursor shows, A is sent as a mouse
  click there rather than to the screen. Only some of these screens turned the cursor off. Every screen now hides its
  window with `WindowBase::hideForPanel`, which turns the cursor off too, so a new screen can't miss it. The
  `controller-left-stick` scenario takes a book and a scroll, and adds an alchemy ingredient, with A after using the
  left stick.
- New quest markers no longer mark someone who would only write a note in the journal, such as Elone in Seyda Neen,
  whose "rules" topic records the rules of the Blades. A start is left out when the quest's journal has no entry after
  the stage the line sets, which is `MWGui::QuestStarts::isNote`, with Google Tests. That leaves out 175 such quests,
  including every guild's rules, books handed over and rewards, and about 570 of the 2059 starting lines in all. The
  `new-quest-markers` scenario checks that Elone isn't marked once the main quest is under way.
- The timed autosave and the start straight into the newest save can be turned off on the Options menu's Prefs tab,
  for GitHub issue 6. The timed autosave has a new `[Saves] timed autosave` setting, so turning it off keeps the
  interval. Both stay on by default. The `load-newest-save` scenario starts at the main menu with the setting off,
  turns it on from the Prefs tab, and checks that the next start loads the save.
- An empty container's loot panel showed no button hints, so nothing said that the left stick button switches to the
  player's own items to put one in (GitHub issue 5). There were two causes. The hints were drawn with the focused
  item's details, which stop when no item is focused. And the panel was drawn when the window opened, before the
  window was given the container, then only drawn again when the items changed, which an empty container's don't.
  The panel now draws its hints without an item, and `ContainerWindow::setPtr` draws it again. The choice of hints is
  `MWGui::lootHints`, with Google Tests, and the `controller-loot` scenario opens Fargoth's emptied body again and
  checks for "Your items" and "Dispose of Corpse".
- The HUD's health, magicka and fatigue bars moved down into the bottom left corner, level with the bottom of the
  weapon, spell and sneak boxes. The active effect icons moved above them. The enemy's health bar stays just above the
  player's health bar, so it now sits between the effects and the bars.
- The breath window shown underwater is now a meter drawn in code, `MWGui::BreathMeter`, in the style of the quest
  compass: a translucent dark panel with a gold line along its bottom, "Breath" in the normal text size, and a blue
  bar. Once the breath runs out, the label turns red and the bar's track pulses red once a second, as the old flash
  did. It sits at the top of the HUD, just below the compass when the compass shows. The old window was on an unscaled
  layer, so it was small on handhelds and TVs, and it was placed using the HUD's scaled width, so it sat left of
  centre. The rules for the bar, its position and the pulse have Google Tests, and the `breath-meter` scenario
  takes the player underwater, waits for the breath to run out, and surfaces.
- Quest tracking changed. The tracked quests are now saved with the game, in an optional list in `ESM::UiState`, so a
  load tracks the same quests rather than only the newest one. Saving first brings the markers up to date with the
  journal, so a quest that started just before a quicksave is saved as tracked. Only a brand new quest starts being
  tracked by itself. A quest that moves on keeps what the player chose, and a new journal ID that shares a quest's
  name follows that quest. Notes are never tracked automatically, using `QuestLog::isNote`, which the journal uses
  too. The rule is `MWGui::QuestTracking::tracksNewQuest`, with Google Tests, and the `quest-markers-load` scenario
  checks a quicksave right after a quest starts, and that an untracked quest stays untracked when it moves on and
  after a load.
- With touch controls, a tap on either map names the marker nearest the finger, and a finger held still for half a
  second drops a red pin there, or removes the pin it is on. Before, a tap on the local map placed or removed a pin, and
  nothing named the World tab's towns, since their names were mouse tooltips and a finger doesn't hover. The touch
  code finds the hold, with `TouchGestures::isHold`, and passes taps and holds on the map to
  `MapWindow::touchTapped` and `touchHeld`. On the local map, the tap's label stays until the view moves, and then the
  crosshair names what's under it again. On the World tab, a hold places the pin outdoors, using
  `MWRender::globalMapImageToWorld`. Both rules have Google Tests, and the `touch-map` scenario taps and holds on both
  maps.
- The World tab shows a sharp picture of each explored cell when zoomed in, and zooms in until a cell is 256 pixels
  across. Exploring a cell keeps its local map picture at 256 by 256 in a cache folder in the user data folder, one
  for each load order, rather than only the 18 pixels the overlay has. The tiles fade out softly over the dark map
  where the cell beside them has no tile. See [design/world-map.md](design/world-map.md). The rules are in
  `MWRender::WorldMapTile`, with Google Tests, and the `world-map-tiles` scenario walks through twelve cells and zooms
  in and out.
- With controller menus, the right stick pans the World tab, as it does the local map. Before, only a mouse or a
  finger could move it, so a gamepad zoomed in on the World tab could only see the area around the player. The
  `world-map-tiles` scenario pans east, away from the explored cells, and checks no tiles show.
- A quest without journal entries is no longer tracked. A script can move a quest to a stage that has no entry. For
  example, reading the rock in the Maar Gan shrine starts the Temple's pilgrimage at stage 20, which has none. The
  tracker took it for a brand new quest and marked the Dremora in the shrine, but the journal only lists quests with
  entries, so the player couldn't tell what the marker was for or stop tracking it. Now a quest appears to the tracker
  when it gets its first entry, and a tracked quest without entries, such as one a save tracked, stops being tracked.
  The rule is `MWGui::QuestTracking::isTrackable`, with a Google Test, and the `quest-markers-no-entry` scenario
  checks the Maar Gan case.
- The maps name each quest marker's quest. The mouse over a marker shows a tooltip on the classic local map and the
  World tab, and a label on the 3D local map, which a tap on a touch screen and the crosshair show too. Before, only
  the compass and the journal said which quest a marker was for. Where markers of several quests share a place, such
  as a door, the label lists each quest on its own line. The rule is `MWGui::QuestMarkerLabels::labels`, with Google
  Tests, and the `map-quest-markers` scenario hovers and taps markers on each map.
- The map can show every quest's markers, to check for quest steps nearby, without changing which quests are tracked
  or what the compass shows. A button beside the World button switches it, or the Back button with controller menus,
  where a hint that a click or a tap also switches says so. `QuestMarkers` works out the map's own lists of markers,
  for every quest the player could track, but not the archived ones, while the map shows with the switch on. The
  rule is `MWGui::QuestTracking::showsWithAllQuests`, with a Google Test. The harness's `expect-marker` takes `on=map`
  to check the map's markers, and the `map-quest-markers` scenario switches with the Back button, a tap and the
  button.
- The journal's quest list fits a narrow screen, such as one shaped 4:3. At 1024x768, the Place and Faction columns
  kept their full widths and left a quest's name about 180 pixels, so names were cut off mid-letter and the tracking
  marker sat on top of them. Now the columns shrink to about a quarter of the row each on a narrow screen, which
  gives names about 250 pixels, and stay as they were on a wide one. A text too long for its room ends in "...", and
  the tracking marker goes just after the name. The rules are `MWGui::JournalLayout::columns` and `MWGui::TextFit::shorten`,
  with Google Tests, and the `journal-narrow` scenario, run with `-r 1024x768`, checks the list.
- The barter list fits a narrow screen too. Each row kept 120 pixels at the right for the price and the mark below
  it, such as "Better", though they need about 40 to 80, so at 1024x768 names were cut off after about 110 pixels.
  Now the name and the summary below it each have the room their line's right-hand text leaves, and a name still too
  long ends in "..." with the stack's size after it. The rules are `MWGui::TextFit::roomBeside` and `shorten`, with
  Google Tests, and the `barter-narrow` scenario, run with `-r 1024x768`, checks the names.
- The loot list gets the same fix as the barter list. Each row kept 110 pixels at the right for the mark, such as
  "Better", and the weight below it. Now the name and the summary have the room those leave, and end in "..." when
  they still don't fit. The `loot-narrow` scenario, run with `-r 1024x768`, checks the names.
- A new quest's marker on the maps showed a raw tag as its name, such as "#{Interface:QuestTalk} Fargoth", rather
  than "Talk to Fargoth". Its label falls back to the objective, which is a caption with a tag for its verb. The
  labels now replace the tag with its words. The harness's `expect-marker` takes `label=TEXT`, and the
  `new-quest-markers` scenario checks Sugar-Lips Habasi's label.
- Showing every quest's markers on the map made the map stutter. Working out every quest's markers takes around a
  fifth of a second for a game well under way, and the markers were worked out every half second. Now every quest's
  markers are worked out when the map's switch turns on, and again only when the journal, the player's place, the
  tracked quests or the people who would start a quest change. While the map shows, the game is paused, so they
  rarely do. With a save 26 days in, each update with every quest shown went from about 180 ms to 0.03 ms.
- On a phone, the World tab's label for a tapped marker was small, and a tiny mouse tooltip showed under it. The label
  had a fixed 18-pixel font, while the Local tab's label grows with the screen's height, as the button hints do. A
  tap also moves the mouse pointer onto the marker, which showed the marker's mouse tooltip. Now the World tab's label
  is sized as the Local tab's, and with touch controls the World tab's markers have no mouse tooltips. The
  `touch-map` scenario checks that no tooltip shows after a tap.
- The Stats screen shows how many of the game's quests the player has finished. A Quests tile beside the level shows
  the percentage, with a bar and the count, and selecting it lists each questline's count. Of the Great Houses and the
  vampire clans, only one counts, since a playthrough can only do one. See
  [design/quest-completion.md](design/quest-completion.md). The rule is `MWGui::QuestCompletion::compute`, with Google
  Tests, and the `stats-quests` scenario checks the tile, the breakdown and the Great House choice. A save 26 days in
  shows 14%, 66 of 442 quests.
- Pointing at a questline in the Stats screen's quest breakdown, or tapping it, shows its next quest: someone who would
  give one of its quests now, and where they are, the nearest of several. It uses the same check as the new quest
  markers, anywhere rather than nearby, in `MWGui::QuestMarkers::findQuestGiver`. The `stats-quests` scenario points
  at the main quest.
- The gamepad can now show a questline's next quest on the Stats screen too. Moving right from the Quests tile, or
  pressing A on it, moves into the breakdown's questlines. Up and down then move through them, and left goes back to
  the tiles. A d-pad hint at the right of the breakdown's title says so, as the bottom of the panel has no room for
  it. The `stats-quests` scenario moves through the questlines with the d-pad, and now passes at 4:3 too.
- The Stats screen's Quests tile no longer shows how many quests the game has, such as "66 / 442", so it doesn't spoil
  the number. It shows the percentage and the bar. Selecting the tile still shows the count in the details.
- The World tab's quest markers were small, and hard to tap on a phone. They had a fixed size of 16 pixels, while the
  Local tab's grow with the screen's height. Now they are as large as the Local tab's, 27 pixels on the Deck rather
  than 16, and the World tab's tap reach grows with the screen's height too, as the Local tab's does.
- The World tab keeps the player's zoom. With controller menus, it fitted the whole map to the screen every time the
  map showed, including after switching to another menu and back. Now it does that only until the player zooms, with
  the d-pad, the mouse wheel or a pinch. The `controller-map` scenario zooms in, switches to the inventory and back,
  and closes and reopens the menus, checking the map's width each time with a new `expect-size` check.
- The World tab's arrow for the player is larger. It was always 32 pixels, so it looked small on a tall screen, such as
  a phone's. Now it grows with the screen's height, as the World tab's quest markers do, and is 44 pixels on the Deck.
  The `controller-map` scenario checks its width.
- People no longer block the player for long. With the new "NPCs make way for player" setting, on by default, the
  player walks through their own followers and summons. Someone standing or wandering who the player keeps walking into
  for 0.4 seconds steps aside, and walks back to their spot later. When there is no room for them to step, the player
  slips through them. Someone fighting the player stays in the way. See [design/make-way.md](design/make-way.md). The
  rules are in `MWMechanics::MakeWay`, with Google Tests, and the `make-way` scenario checks stepping aside, a
  follower, someone fighting, and the setting turned off.
- On the Fold's inner screen, a long drag on a quest's entries in the journal switched to another quest. A drag that
  starts on a topic link looks for the scrolling page behind the link, and it compared the finger's screen position
  with the page's position on the menus' layer. That layer is scaled on a 4:3 screen, so the page wasn't found, and
  the drag pressed the d-pad instead, which moves through the quests. Now the finger's position is converted to the
  layer's units first. The new `touch-journal-links` scenario drags from a link on the Fold's screen. It runs only at
  that resolution, through a new `resolutions` line in the harness.
- Opening the menus took a moment when "Show All Quests" was on in the map. Every open worked out the markers for every
  quest in the journal, before the menus appeared. On a PC with a level 10 save, that took 230 to 510 ms, and a phone
  is several times slower. Most of the time went into finding the people the quests name. Each one was looked up by
  ID, and that lookup searches every cell the game has loaded, one after another. Now the quest markers look in the
  person's own cell first, and only fall back to the full search for someone a script has moved. The same open now
  takes 2 to 5 ms, and the markers came out the same as before on that save.
- Corprus Cure stayed tracked after Divayth Fyr gave the player the potion, and its marker kept pointing at Uupse Fyr
  in the Corprusarium. Four journal IDs share the name Corprus Cure. One of them is Uupse Fyr's request for a drum,
  which never finishes. The journal shows the quests that share a name as one, finished when any of them is, so it
  showed Corprus Cure as finished and offered no way to stop tracking it. The quest markers judged each ID on its own,
  so the drum request stayed tracked. Now the markers count a quest as finished when any quest with its name is, through
  `QuestTracking::FinishedNames`, with Google Tests. The new `quest-markers-shared-name` scenario checks Corprus Cure.
  A save that has the drum request tracked drops it when it loads.
- On the phone, some cells' tiles on the World tab, and their part of the blurry overlay, showed black land with the
  buildings and water drawn on top. Six cells in the player's save were like this. Far terrain is drawn with a texture
  per chunk of land, called its composite map, which the draw thread paints a few at a time. The terrain queued a new
  chunk's map before the chunk held its texture. The draw thread skips a map whose texture nothing else holds, because
  that means the chunk was thrown away. When it got to the new map in that gap, it marked the map done without painting
  it, and the land stayed black. The local map builds its own chunks for its view from above, so its pictures, and the
  tiles copied from them, were hit most. Now the map is queued only once the chunk holds its texture. The gap is too
  short to hit on a PC. With a 3 ms delay added there, the draw thread skipped 33 maps in the `world-map-tiles`
  scenario before the change and none after it. A black cell is painted again the next time the player walks into it.
- The camera no longer swings out behind the player and circles them after 30 seconds without input. That is
  Morrowind's idle camera, its vanity mode, set by the fVanityDelay setting in the game's data. On a handheld or a TV,
  putting the controller down for a moment shouldn't move the view. A script can still choose vanity mode. The new
  `idle-camera` scenario waits 40 seconds and checks the camera hasn't moved into it.
- In barter, A and a tap on the selected item put the whole stack into the deal. With touch controls there was no
  other way to change the count, so a player couldn't buy 3 of 20 arrows. Now each press or tap puts one more in, and
  once the whole stack is in, the next one takes it all back out. With touch controls, a finger sliding sideways along
  an item also changes the count: right puts more in, and left takes them out. The first five items take 5 mm each, and
  past that the rest of the stack goes by over the next 25 mm. The d-pad's hint says "Slide for more or less" with
  touch controls on. A sideways drag on an item no longer switches between Buy and Sell, so those tabs are tapped. The
  rules are `BarterQuantity::afterPress` and `afterSlide`, with Google Tests, and the new `barter-quantity` and
  `touch-barter` scenarios check them in the game.
- The Equipment tab's overview shows a paper doll again, as players asked in issue 10. The player stands at the right,
  drawn wearing what they have equipped, beside the two columns of areas. It replaces the panel on the right that
  listed the highlighted area's slots. Opening an area still shows
  its slots and the details panel. The screen draws the doll into a texture of its own, as the classic inventory
  window does, and draws it again when what the player wears changes. Making the doll ready takes under 2 ms when the
  menus open on a PC. The `controller-inventory` scenario checks the doll shows on the overview and not in an area.
- Wrote the design for placing items in the world with a gamepad or by touch, in `design/placing.md`, for issue 9.
  Holding X on an item in the inventory hides the menus and shows the item where the crosshair points, as it would
  land. The left stick aims and the shoulder buttons turn it. Releasing X puts it down, and releasing on a spot that
  doesn't count cancels. By touch, the item follows a held finger. Not built yet.
- Built placing items in the world, from `design/placing.md`, for issue 9. Before, X in the inventory dropped an item
  at the spot under the crosshair, which the menus hid, so the player couldn't choose where it went. Now a short press
  of X still drops, once X is let go. Holding X on an item for half a second hides the menus and shows a copy of the
  item standing where the crosshair points, as it would land. The left stick turns the camera while the game stays
  paused, LB and RB turn the item by 45°, and letting go of X puts one item down there. A spot that is out of reach, or
  a wall or a steep slope, shows the copy with a red shimmer, and letting go there cancels. By touch, a finger held
  still on an item's row does the same, and the item follows the finger until it lifts. The copy is the item's own
  model, added to the scene for display only, so scripts don't see it until the real item is dropped through the
  normal drop. `World::placeObjectAt` puts the item down with the turn the player chose. The rules are in
  `MWGui::Placing`, with Google Tests, and the new `controller-place` and `touch-place` scenarios place a bottle on the
  floor and on a table, and cancel on a wall and on the ceiling.
- The cloud refused the save of a level 10 game from Android, with "The cloud refused this save". The Worker checks
  that a save ends with the UIST record, and looked for it only in the file's last 64 KB. UIST keeps where each journal
  entry came from, about 112 bytes an entry, and the game's earlier cloud save already had a 60 KB UIST. The Worker now
  reads the last 1 MiB, and a new test uploads a save with a 400 KB UIST. The Worker also logs why it refuses an
  upload, which nothing logged before. The fixed Worker needs deploying with `wrangler deploy`.
- Fixed two problems with the Drop hint on Android. A tap on it put the item on the surface in front of the player,
  because a short press of X dropped at the spot under the middle of the screen, which the menus hide, and fell back to
  the player's feet only when there was no surface there. A short press of X, or a tap on its hint, now drops at the
  player's feet every time, and holding X places it at a chosen spot. A finger held on the hint did nothing, because a
  tapped hint presses its button for one frame only. A finger held on the Drop hint now places the highlighted item, as
  a finger held on its row does. The `controller-place` and `touch-place` scenarios check both.
- Let the mouse place items in the controller menus. Before, only a gamepad's X or a held finger could place an item
  at a chosen spot, and a mouse could only drop it. Now holding the left button for half a second on an item's row, or
  on the Drop hint, places the item the way a held finger does. The item follows the pointer, the wheel turns it by
  45°, and letting go puts it down, or cancels on a red spot. A bar along the bottom says so. A click on a row or hint
  that takes a hold now acts when the button comes up, rather than as it goes down, so that a hold can start first.
  `MouseManager` decides when a press has become a hold with the same rule touch uses, `TouchGestures::isHold`. The
  new `mouse-place` scenario puts a bottle on a table, turned with the wheel, clicks the Drop hint, and holds it.
- Made the checks before a release take under 3 minutes instead of about 15. `omw.py scenario --jobs N` runs up to N
  games at once, and `prerelease.py` runs 8, with the other checks running while the scenarios do. The scenarios that
  use the cloud saves Worker take turns, since the Worker has one fixed port. Games side by side showed a problem with
  ports: the harness picks a free port for each game, and when another game took it first, the new game showed an error
  box while the harness drove the other game. A ping now replies with the game's process id, and the harness launches
  the game again on another port when the wrong game answers.
- Fixed mods with menus of their own being hidden behind the controller menus, from GitHub issue #11 about Zerkish
  Hotkeys. Such a mod asks for the Interface mode with none of its windows, which shows the mouse pointer over its
  menu. The controller menus' screens stand in for those windows, but they ignored the mod hiding the windows, so the
  inventory opened on top of the mod's menu. Closing it with B ended the mode, and with it the pointer, so the mouse
  went back to turning the camera. Each screen now hides when a Lua script hides its window, and the journal tab hides
  when no other tab shows. The rule is `MWGui::shownMenuTabs`, with Google Tests. The new `mod-menu` scenario loads a
  small test mod with `omw.py launch --mod`, opens its menu, and clicks in it. A gamepad alone still can't use such a
  menu, because the controller menus mode turns off upstream's stick-driven pointer.
- Games that the harness launches no longer move the system's mouse pointer. The game moved it whenever a menu opened,
  and while a stick drove the menu pointer, which took the pointer away from someone working at the same computer.
- Wrote enchantments and potions out in full in the item details panel, from GitHub issue #12, where a player couldn't
  tell what an enchantment does. Before, the panel listed only the effects' names. Now each effect shows its icon and
  its full line, such as "Fortify Strength 5 to 20 pts for 30 secs on Self", in the same blue as the Magic screen. A
  heading says when the enchantment casts, such as "Enchantment: Cast When Used", and items that are used or strike
  show their charge. The Magic screen's effect list moved into the shared menu helpers so both screens draw it. A
  purple colour for the effects was tried and dropped, as the blue fits the menus better.
- Let the inventory's details panel scroll when an item's details don't fit, such as Wraithguard's eight effects on the
  Steam Deck's screen. The right stick scrolls it, as it scrolls a note's page, and an R3 Scroll hint shows only when
  there is more to see. The mouse wheel and a finger dragged over the panel scroll it too. The new
  `inventory-details-scroll` scenario checks both the stick and a touch drag.
- The harness's text checks now ignore widgets that lie entirely outside the game window. The controller menus keep
  screens such as the Magic screen drawn below the window, so their texts used to match. This showed that the
  `stats-quests` scenario had been checking the hidden Stats screen while the Map showed. It now checks the right one.
- Answered GitHub issue #13, which asked for a tab for ingredients and for category tabs in containers. A separate
  Ingredients tab would crowd the inventory's tab row, so ingredients instead have their own section at the bottom of
  the Consumables tab, after the potions and scrolls, which stay grouped by their main effect. The rule is
  `MWGui::consumableGroupBefore`, with Google Tests, and `inventory-screen` checks the order.
- Gave the loot panel tabs for a container's own items: All, then Equipment, Consumables, Notes, Tools and Misc, the
  inventory screen's categories. The panel opens on All, which shows the same grouped list as before, so the usual way
  of looting doesn't change. The shoulder buttons, a click or a swipe switch tabs, and skip categories with none of
  the container's items, which are drawn fainter. Take all on a category takes only that tab's items and leaves the
  window open on All while anything is left. On All it takes everything and closes the window, as before. The
  stealing warning moved below the tabs. The rules are in `mwgui/loottabs.hpp`, with Google Tests, and the new
  `controller-loot-tabs` scenario checks the tabs and Take all.
- Gave the World map a crosshair in the middle, as the local map has, for GitHub issue #14. Before, the gamepad moved a
  mouse pointer over the World map to read the markers' tooltips. Now the map moves under the crosshair, and the
  crosshair names the quest marker, town or pin under it, with the label a tap shows. X places a pin there or removes
  the one under it, on both maps. The `controller-map` scenario checks the label and the pin in Balmora.
- Made both maps use the sticks the same way. The left stick pans and the right stick zooms around the crosshair. Before,
  the local map panned with the left stick and zoomed with the d-pad, while the World map panned with the right stick
  and zoomed with the d-pad. This frees the d-pad for moving between floors. The mouse wheel zoomed the local map by
  working as the d-pad, so it now zooms the local map itself, around the pointer, as a pinch does. The
  `controller-map`, `map-quest-markers` and `world-map-tiles` scenarios now use the sticks.
- Let the d-pad move the indoor 3D map's cut up or down a floor, which is what GitHub issue #14 asked for. Indoors, the
  map cuts off everything a little above the player's feet, so the other floors of a building couldn't be seen. Now
  d-pad up and down move the cut 256 units at a time, which is about one storey in Morrowind's buildings. It goes
  down until the view looks at the interior's lowest part, and up until the cut is above everything, which shows the
  whole interior. A Floor hint shows how far the cut has moved, such as "Floor  +1". The hint only shows in interiors
  with more than one floor's height. Centring the map with Y, or entering another cell, goes back to the player's
  floor. With the mouse, the wheel with Shift held moves the cut, since the wheel alone zooms. With touch, two fingers
  dragged up or down together move it, a floor for each 10 mm. Two fingers on the map wait until both have started
  moving, and then either pinch to zoom or drag to move the cut. The rules are `MWGui::map3DFloorSteps` and
  `MWInput::TouchGestures::twoFingers`, with Google Tests. The new `map-floors` scenario moves up and down in the South
  Wall Cornerclub in Balmora with the d-pad, the wheel and two fingers. Arrows beside the hint, for a click or a tap,
  were tried first and dropped, as they looked out of place among the button hints.
- Let a click or a tap on a topic's blue text in a conversation ask about it, from GitHub issue #15. The controller
  menus' dialogue panel draws its answers as wrapped text, so the blue topics were only colour. The panel now keeps
  where each topic is in an answer, in the characters it shows, and a click asks MyGUI where those characters were
  drawn. The issue also suggested moving into the text with the d-pad, but the topics an answer mentions already lead
  the topic list, so the d-pad stays on the list. Areas that the wheel scrolls can now take clicks at a point too,
  through `ControllerUi::addWheelTarget`. The rule is `MWGui::dialogueLinkBoxes`, with Google Tests. The new
  `dialogue-topic-links` scenario clicks a topic on the Deck's screen, and `touch-dialogue-links` taps one on the
  Fold's, whose 4:3 screen scales the menus' layer.
- The harness can now check whether the game shows its mouse pointer, with `expect-cursor` and `expect-no-cursor`. The
  `state` reply has it as `cursor`.
- The controller menus now show the mouse pointer once the mouse is moved, clicked or turned in them, and hide it
  after three seconds without the mouse, or when the menus close. On a Steam Deck with the trackpad working as a
  mouse, the pointer used to flicker into view and hide again, because any controller input hid it. A controller no
  longer hides it. The rule is `MWInput::menuPointerShown`, and the `mouse-pointer-in-menus` scenario checks it.
- On Android, the third way to give the game its data now reads it in place from any folder the player chooses, on
  the device, an SD card or a USB drive, after a player asked to keep the data on an external drive. It used to read
  only `/sdcard/Morrowind`. With "All files access" on, "Choose folder" opens Android's folder picker, and
  `DataPaths.folderPath` turns what it gives back into a path, so nothing is copied. A `Morrowind` folder at the top of
  any volume is found without choosing. If the chosen folder is missing at start, the app names it and offers the
  options again. The rules are in `DataPaths.java`, with JVM tests in `DataPathsTest.java`. Tried in the emulator with
  a virtual SD card: the game reached the main menu reading from the card. Not yet tried with a real SD card or USB
  drive.
- Fixed a player's report that some of Caius's notes on the journal's Notes tab couldn't be selected: pointing at one
  moved the highlight to another. Notes have no quest name, so the journal names each one from the start of its text,
  and Caius's six notes about the Blades trainers all start "Caius says one of the Blades under his command,". The
  journal remembered the selection by that name, then highlighted the first row with it, so the d-pad couldn't step
  past it either. Two Morag Tong ring notes, two glove notes and three Imperial Cult token notes shared names the same
  way. Each quest now has a key no other shares, its name in lower case or a note's ID, and the journal selects, pins,
  archives and tracks by it. The rule is `QuestLog::focusIndex`, with a Google Test, and the
  `journal-same-name-notes` scenario checks it with two of Caius's notes.
- Gave those notes names of their own. Notes with no quest name whose names from their text come out the same now
  keep the words they share at the start, then add their own words from the first one that differs, up to a comma or
  the end of the sentence, such as "Caius says one of the Blades under his command, Nightblade Gildan". The list
  shortens the start of such a name rather than its end, so the trainer's name shows on every screen size, as in
  "Caius says one... Nightblade Gildan" on the Deck. When even that is too wide, the start is left out. The rules are
  `QuestLog::distinctUntitledNames` and `TextFit::shortenKeepingEnd`, with Google Tests. The
  `journal-same-name-notes` scenario now has all six Blades notes.
- A player's Android game stopped after the intro video with "widget name 'QuestsButton' in layout
  'openmw_map_window.layout' not found". Mods replace MyGUI files by name, and an older copy of the map window's
  layout in the player's data, from a UI mod made for upstream OpenMW, lacked the button the fork added. Upstream has
  the same weakness, but the fork changes layouts that UI mods often replace. The MyGUI files the fork changed now
  have names of their own: `mm_core.xml`, `mm_layers.xml`, `mm_map_window.layout`, `mm_inventory_tabs.layout` and
  `mm_settings_window.layout`, so a mod's older copies of upstream's files are ignored. The HUD keeps
  `openmw_hud.layout` on purpose: the fork's HUD looks up no widget that upstream's lacks, so HUD layout mods still
  replace it. `CI/check_ui_data.py` now fails when a file in `files/data/mygui` keeps an upstream name but differs
  from upstream's copy, using the hashes in `CI/upstream_mygui.txt`. In the Fold emulator, with upstream's copies of
  all six files in `Data Files/mygui`, the build before the change stopped with the player's error. The build after it
  started, drew the old HUD in the mod's arrangement, and opened the controller map with its hints and tab bar.
- Rebased the fork onto upstream's 0.52.0 release (the tag `openmw-0.52.0`, commit `6624b6b935`), on the branch
  `rebase-0.52`. The old base, `16b14001cf`, was the point where upstream branched 0.52 off, plus its bump to 0.53.0. So
  the version goes back to 0.52.0, and the fork gains the 34 fixes upstream made to 0.52 before the release. The save
  format is still 41. Upstream now shows a moon and star logo, with the star turning, while the game's files load.
  - Two commits conflicted: the README, which keeps the fork's text, and the crash message, which has upstream's new
    wording with Modern Morrow's name.
  - Two others merged cleanly but didn't compile, and were fixed in the commits that added the code. The conversation
    panel passed `onSelectListItem` an index that upstream dropped. The spellmaking and enchanting panel read
    `mButtonMapping`, which upstream replaced with an effect ID on each button.
- Fixed GitHub issue #16: a reply to choose in a conversation was cut off after four lines, because the fourth line held
  everything that was left. A reply now wraps onto as many lines as it needs. When the longest doesn't fit in the panel,
  the replies are drawn smaller. One that still doesn't fit, as a mod can have, is split into pages, and Down reads on
  through them, so every reply can be read whole. The rules are in `MWGui::ReplyFit`, with Google Tests. The
  `controller-dialogue-choice` scenario shows a long reply, and reads one with two pages.
- GitHub issue #17, magic effects without their strength in the item details, is the same as #12, fixed in v0.1.3. The
  player's picture looks like v0.1.2, which is still marked as the latest release. The `inventory-enchantments` scenario now
  also checks the scroll from the report, in the inventory and the barter panel.
- Fixed the Android part of GitHub issue #18: the app wrote the whole user `openmw.cfg` again on each start, so lines
  added for mods were lost. It now writes only its own part, at the top, and keeps the rest. Lines added to the file an
  older version wrote are kept too. When the player lists `Morrowind.esm` themself, the app leaves the game files out of
  its part, because the engine stops when a file is listed twice. The rules are in `GameConfig`, with JVM tests.
- A `Game.magicka regeneration time` setting, from issue #18, with a row on the Options' Prefs tab and the new game's
  Gameplay Options. It is how many seconds of play the player's magicka takes to fill from empty. The menus offer Off,
  the default, and 30 to 300 seconds in steps of 30. Stunted Magicka stops it, and waiting adds none. The rules are
  `MWMechanics::regenerateMagicka` and `magickaregenerationchoices.hpp`, with Google Tests, and the
  `magicka-regeneration` scenario checks it in the game.
- Fixed the Ubuntu build on GitHub, which stopped compiling at the start of January 2027. `CI/install_debian_deps.sh`
  added OpenMW's `openmw-daily` and `staging` archives, which moved to MyGUI 3.5.5 for OpenMW's development version. The
  script now uses only the release archive, whose MyGUI 3.4.3 is the version the Windows and Android builds use. Moving
  to MyGUI 3.5 takes more than a rebuild, as upstream changed its rendering code for it too.
