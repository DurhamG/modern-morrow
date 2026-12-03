# People making way for the player

People in Morrowind often stand in doorways, on stairs and in narrow streets. Walking around them takes careful
steering, which is fiddly with a stick and worse on a touchscreen. Followers and summoned creatures get in the way too,
in corridors and at doors. The "NPCs make way for player" setting, on by default, deals with both. It is in the Game
tab of the classic settings window, and among the gameplay options at the start of a new game.

## What players see

- **Followers and summons.** The player walks straight through anyone on their side, such as a companion or a summoned
  creature. Nobody moves.
- **Someone standing or wandering.** When the player keeps walking into them for 0.4 seconds, they step aside, to
  whichever side they are already on. Brushing past someone takes less time, so it doesn't move them. Someone who stands
  in one place, such as a guard or a trader at a stall, walks back to their spot once the player is about four metres
  away from it.
- **No room to step aside.** When neither side has room, such as in a corridor, the player slips through them instead.
  The same happens when they take more than two seconds to step aside, or when the player still walks into them after
  they have stepped.
- **Anyone else.** Someone who can't move, such as someone paralysed or knocked out, or someone on their way somewhere,
  lets the player slip through.
- **Someone fighting.** They stay in the way. The way past an enemy is a fight.

## Why they walk rather than get pushed

Moving someone a little each frame, out of the player's way, can put them inside a wall or off a ledge. So here,
someone stepping aside walks to a spot that the navigation mesh says they can reach, using the AI's own travel package.
That is the same hidden package actors use to walk back to their post after a fight.

## How it is built

- The rules are plain functions in `apps/openmw/mwmechanics/makeway.cpp`, with Google Tests in
  `apps/openmw_tests/mwmechanics/testmakeway.cpp`. They decide when the player is walking into someone, what that
  person does, where they step to, and when they walk back.
- `MWMechanics::Actors::makeWayForPlayer` runs once a frame. It times how long the player has walked into each actor,
  starts the step aside, and sets the actor to let the player through when that is the answer.
- Letting the player through is a flag on the physics actor. The physics step skips collisions between the player and
  an actor with the flag. The flag stays until the two are apart again, so neither ends up stuck inside the other.
- The `make-way` scenario checks the four main cases in Seyda Neen: stepping aside and walking back, a follower, someone
  fighting, and the setting turned off.
