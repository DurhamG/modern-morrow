# Placing items

This is the design for putting an item down at a chosen spot in the world, such as a plate on a table, with a gamepad or by touch. It answers [issue 9](https://github.com/DurhamG/modern-morrow/issues/9), which asks how to decorate a house. The user agreed to the approach. It hasn't been built yet.

## How placing works in Morrowind

- On PC, the player opens the menus, and the game pauses. The world stays visible around the windows, under a mouse cursor.
- Clicking an item in the world picks it up onto the cursor, as if it had been dragged out of the inventory. Taking someone else's item this way is stealing, as picking it up normally is.
- Clicking a spot in the world puts the item there. Dragging an item out of the inventory onto the world does the same.
- Only loose items move, such as plates, bottles, books, weapons and armour. Furniture, containers and walls stay where they are.
- The spot has to be within reach and roughly flat. OpenMW allows 200 units from the camera, and a surface tilted less than 30°. Anywhere else, the cursor changes, and the item lands at the player's feet instead.
- The item stands upright, turned the way the player faces. It can't be rotated. It doesn't fall or tumble once placed.
- OpenMW does this in `HUD::onWorldClicked`, `World::placeObject` and `World::canPlaceObject`.

## Why controller menus can't do it

- The controller menus cover the screen, and there's no mouse cursor. Touch controls turn off the phone's touch-as-mouse, so a finger can't stand in for the cursor either.
- X in the inventory drops the highlighted item. It already asks `World::placeObject` to put the item at the middle of the screen, where the crosshair is, and falls back to the player's feet. But the menus hide that spot, so the player can't see or choose where the item goes.

## Decisions

- **Holding X places, and tapping X still drops.** A tap of X on an item in the inventory drops it as before. Holding X for half a second starts placing it.
- **The item shows in the world while X is held.** The menus hide at once. The item itself, with its own model, stands where it would land, at the spot the crosshair points at. It follows the aim every frame and sits on the surface under it. It isn't a marker or an outline.
- **The left stick aims.** The right thumb is on X, so the right stick can't be used. While placing, the left stick turns the camera, left and right and up and down, instead of walking.
- **The shoulder buttons turn the item.** Each press turns it 45°, LB to the left and RB to the right. It starts turned the way the player faces, as a Morrowind drop is.
- **Releasing X puts the item down** exactly where it showed, and the menus come back.
- **A spot that doesn't count shows in red.** The rules are Morrowind's: within reach, on a surface flatter than 30°. Releasing X on a red spot cancels. Nothing drops, the item stays in the inventory, and the menus come back. That is the only way to cancel, since B is under the same thumb as X.
- **A stack places one item at a time.** Arranging plates one by one is the point, and the player holds X again for the next one.
- **The game stays paused** while placing, as it is with the menus open.
- **A hint bar** along the bottom says what the sticks, shoulders and release do, since this mode is new to every player.

### Touch

- **Holding an item's row for half a second starts placing it.** It's the same hold that places a pin on the map.
- **The item follows the finger.** The menus hide, and the item stands at the spot under the finger, as under the mouse cursor on PC. So the finger aims, and touch needs no stick.
- **Lifting the finger puts the item down.** Lifting it on a red spot cancels, as on a gamepad.
- **The item can't be turned by touch.** It stays turned the way the player faces. The user chose to leave turning out of touch for now.

### Not in the first version

- **Moving an item that is already in the world.** Holding A on an item in the world could pick it up straight into placing, which is what issue 9 describes. It would use the same mode.
- **Fine nudging,** such as moving an item a little at a time with the d-pad.

## Controls

| Button | While placing |
| --- | --- |
| X, held | Keeps placing. Releasing puts the item down, or cancels on a red spot. |
| Left stick | Turns the camera, which moves the spot the item goes to. |
| LB, RB | Turn the item 45° to the left or right. |

## How it could be built

- **A class of its own,** such as `MWGui::PlaceMode`, runs placing. The inventory screen starts it when X is held, and the window manager hides the menus while it runs and brings them back after. The touch manager starts it from a held row.
- **The rules go in plain functions with Google Tests.** These are whether a spot counts, how far the left stick turns the camera in a frame, and the turn from the shoulder buttons.
- **The item shown while aiming is a copy for display only.** It is the item's model, added to the scene, with no collision. The game's scripts don't see it. On release, the game places the real item through its normal drop, so ownership, `OnPCDrop` scripts and Lua's `objectPlaced` work as they do now. Moving the real item around while aiming would let scripts see it dropped and moved many times, and a cancel would have to take it back out of the world.
- **What shows must match where it lands.** A drop moves the item so that the middle of its bounding box is over the spot and its bottom rests on the surface, in `World::initObjectInCell`. The copy is offset the same way. The drop also needs to take the turn from the shoulder buttons, which `World::placeObject` doesn't take today.
- **Aiming casts a ray** from the camera through the middle of the screen, or through the finger, as `World::canPlaceObject` does.
- **Turning the camera while paused needs checking.** The Lua camera and controls scripts skip paused frames, so they won't turn the camera. Placing would turn the player directly, as mouse look and touch look do. Whether the camera follows while the world is paused is the first thing to try.
- **Reach in third person.** The 200 units are counted from the camera. In third person the camera is behind the player, so the reach is shorter. Placing could count from the player's eyes instead, or switch to first person while it runs.
- **Scenario checks.** A scenario holds X on an item, turns with the left stick, releases, and checks the item is in the world at the spot. A second scenario releases on a wall and checks the item is still in the inventory.

## Not decided yet

- Whether placing switches to first person, or counts its reach from the player's eyes.
- Whether the red spot should still show the item, tinted, or hide it and show a mark.
