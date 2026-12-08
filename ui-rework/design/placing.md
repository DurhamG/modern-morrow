# Placing items

This is the design for putting an item down at a chosen spot in the world, such as a plate on a table, with a gamepad or by touch. It answers [issue 9](https://github.com/DurhamG/modern-morrow/issues/9), which asks how to decorate a house. The user agreed to the approach, and it is built.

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

- **Holding X places, and tapping X drops at the player's feet.** A tap of X on an item in the inventory drops it. Holding X for half a second starts placing it. Before placing, a tap put the item at the spot under the crosshair, which the menus hide. Now that holding puts it at a spot the player can see, a tap puts it at the feet, the one spot the player can predict. A tap on X's hint by touch does the same.
- **The item shows in the world while X is held.** The menus hide at once. The item itself, with its own model, stands where it would land, at the spot the crosshair points at. It follows the aim every frame and sits on the surface under it. It isn't a marker or an outline.
- **The left stick aims.** The right thumb is on X, so the right stick can't be used. While placing, the left stick turns the camera, left and right and up and down, instead of walking.
- **The shoulder buttons turn the item.** Each press turns it 45°, LB to the left and RB to the right. It starts turned the way the player faces, as a Morrowind drop is.
- **Releasing X puts the item down** exactly where it showed, and the menus come back.
- **A spot that doesn't count shows in red.** The rules are Morrowind's: within reach, on a surface flatter than 30°. Releasing X on a red spot cancels. Nothing drops, the item stays in the inventory, and the menus come back. That is the only way to cancel, since B is under the same thumb as X.
- **A stack places one item at a time.** Arranging plates one by one is the point, and the player holds X again for the next one.
- **The game stays paused** while placing, as it is with the menus open.
- **A hint bar** along the bottom says what the sticks, shoulders and release do, since this mode is new to every player.

### Touch

- **Holding an item's row for half a second starts placing it.** It's the same hold that places a pin on the map. Holding the Drop hint does the same for the highlighted item, since the hint says "hold to place". A tap on the hint drops at the player's feet, as a tap of X does.
- **The item follows the finger.** The menus hide, and the item stands at the spot under the finger, as under the mouse cursor on PC. So the finger aims, and touch needs no stick.
- **Lifting the finger puts the item down.** Lifting it on a red spot cancels, as on a gamepad.
- **The item can't be turned by touch.** It stays turned the way the player faces. The user chose to leave turning out of touch for now.

### Mouse

With controller menus on, the mouse places items the way a finger does. With controller menus off, the classic inventory already lets the mouse drag an item out onto the world, where it lands under the pointer.

- **Holding the left button on an item's row, or on the Drop hint, for half a second starts placing it.** The hold is touch's: half a second, moving less than 3 mm.
- **A click on those waits for the button to come up.** Elsewhere in the controller menus a click acts as the button goes down, but a press on the selected row would equip or use the item before a hold could start, and a press on the Drop hint would drop it. So a press on a row or hint that takes a hold acts when the button comes up within half a second, and a hold places instead.
- **The item follows the pointer,** and letting go of the button puts it down, or cancels on a red spot.
- **The wheel turns the item** 45° a step, as LB and RB do. Scrolling up turns it to the left.
- **A bar along the bottom** says that letting go puts it down or cancels, and that the wheel turns it.

### Not in the first version

- **Moving an item that is already in the world.** Holding A on an item in the world could pick it up straight into placing, which is what issue 9 describes. It would use the same mode.
- **Fine nudging,** such as moving an item a little at a time with the d-pad.

## Controls

| Button | While placing |
| --- | --- |
| X, held | Keeps placing. Releasing puts the item down, or cancels on a red spot. |
| Left stick | Turns the camera, which moves the spot the item goes to. |
| LB, RB | Turn the item 45° to the left or right. |

## How it's built

- **`MWGui::PlaceMode`** runs placing. The inventory screen starts it when X has been held on an item for half a second, or when a finger or the mouse button has been held on an item's row or the Drop hint. While it runs, the inventory screen draws only the hint bar, with no background, and the window manager hides the tab bar, so the world shows.
- **The rules are plain functions with Google Tests,** in `MWGui::Placing` in `mwgui/placingrules.cpp`. They say whether a spot counts, how far the left stick turns the camera in a frame, the turn from the shoulder buttons, and where an item rests on a spot.
- **The item shown while aiming is a copy for display only,** in `MWRender::PlacingPreview`. It is the item's model, added to the scene with no collision. Rays from the camera pass through it, and the game's scripts don't see it. On release, the game places the real item through its normal drop, so ownership, `OnPCDrop` scripts and Lua's `objectPlaced` work as they do for any drop. A cancel leaves the world untouched.
- **What shows matches where it lands.** A drop moves the item so that the middle of its bounding box is over the spot and its bottom rests on the surface, in `World::initObjectInCell`. The copy measures its box the same way and is offset to match. `World::placeObjectAt` puts the item at the spot with the player's chosen turn.
- **Aiming casts a ray** from the camera through the middle of the screen, or through the finger or the mouse pointer. It looks three times further than the reach, so a spot that is too far still shows the copy, in red.
- **The mouse's hold** is in `MouseManager`. A left press on a target that takes a hold waits. Each frame, `TouchGestures::isHold` decides whether it has become a hold, and `ControllerUi::pointerHoldStart` hands the pointer to the row's hold, as for a finger. The pointer's moves and the button's release go to the hold after that. A release before the hold clicks the target instead.
- **Turning the camera while paused** works by turning the player directly, as a script's rotation does. The camera follows at once. The player's usual turning waits for the game to run.
- **Reach counts from the player.** In third person, the camera's distance behind the player is added to the 200 units.
- **A red spot shows the item with a red shimmer,** the same effect as an enchanted item's glow, in red. The hint for X then says letting go cancels.
- **Scenarios.** `controller-place` holds X on a bottle, looks down with the left stick, turns the bottle, releases, and checks the bottle is in the world and one fewer is in the inventory. It then releases on a wall and checks nothing dropped. `touch-place` does the same with a held finger, on a table, and cancels on the ceiling. It then taps the Drop hint and checks the item lands at the player's feet, and holds the hint and puts a bottle down on the floor. Both scenarios check that a short press drops at the feet while the player looks at the floor in front. `mouse-place` does what `touch-place` does with the left mouse button held, and turns the bottle with the wheel.
