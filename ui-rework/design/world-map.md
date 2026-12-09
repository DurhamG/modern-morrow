# World map: sharp pictures of explored cells

The World tab draws Vvardenfell from the land's heights, and darkens what the player hasn't explored. When the player
enters an outdoor cell, the game paints that cell's local map picture onto the world map's overlay, which shows the
explored cells in colour. The overlay has only 18 pixels for each cell (the `global map cell size` setting). So the
explored areas were blurry, and there was no point zooming in far.

## Tiles

Each explored cell now also keeps its local map picture at full size, 256 by 256 pixels, called its tile:

- **Capture.** When the overlay is painted for a cell, `MWRender::GlobalMap::requestTileCapture` renders the same local
  map texture at 256 by 256, and reads it back. The local map's own texture is 256 pixels times the interface scale, so
  the tile is the same size on every device. It is read back as RGBA, which OpenGL ES requires.
- **Cache.** `MWRender::WorldMapTiles` writes each tile as a PNG in the user data folder, in
  `worldmap/<content key>/<x>_<y>.png`. The content key is a hash of the content file names in load order
  (`WorldMapTile::contentKey`), so each load order keeps its own pictures. The tiles aren't in the save. The save's
  overlay still says which cells are explored, so a tile only shows for a cell that the loaded game has explored. A cell
  explored before tiles were kept shows the blurry overlay until the player passes through it again.
- **Drawing.** Once a cell covers more of the World tab's pixels than the overlay has for it, so that the overlay would
  be stretched, the map draws a tile over each explored cell in view. Each tile is its own image widget, above the
  overlay and below the markers. Tiles load in the background, at the smallest power of two that covers the cell on
  screen (`WorldMapTile::textureSize`, from 32 to 256), so zooming out doesn't load more pixels than it shows. Until a
  size loads, a tile keeps the one it had.
- **Zoom.** The World tab zooms in until a cell is 256 pixels across, the local map's detail. Town markers stop growing
  at 24 pixels. With controller menus, the World tab shows the whole map until the player zooms it. After that, it
  keeps their zoom whenever the map shows again, until the game quits. While the player moves, the map stays centred
  on them, as it always has.
- **The player's arrow** grows with the screen's height, as the quest markers do. It is 40 pixels on a screen 720
  pixels high, such as 44 on the Deck, where it was always 32.
- **Panning and zooming.** With controller menus, the left stick pans the World tab and the right stick zooms it
  around the crosshair, as on the local map. At full tilt, the view crosses most of its width in a second, at any
  zoom, and the zoom changes threefold in a second. Before, the right stick panned and the d-pad zoomed in steps, while
  the left stick moved a mouse pointer.
- **The crosshair.** With controller menus, the World tab has a crosshair in the middle of the map, as the Local tab
  does, and no mouse pointer for the gamepad. The map pans under the crosshair, which names the marker under it with
  the label a tap shows: a quest marker first, or else a town or a pin with a note. X places a pin there, or removes the
  pin under it, with a hint that says which. A tap's label stays until the map moves, and then the crosshair names
  what is under it again. Before, the left stick moved a mouse pointer over the map to read the markers' tooltips.

## Soft edges

A tile that has a neighbour without a tile fades out over the map beside it, over a quarter of a cell
(`WorldMapTile::edgeAlpha`). The tile's texture has a margin a quarter of the cell wide all round, so the fade happens
outside the cell, over the dark map. Fading inside the cell would only show the cell's own blurry overlay under it, with
its hard edge. A margin pixel beside an edge is the average of the edge pixels near it, over a width that grows with
its distance from the edge, so the colours soften as they fade instead of streaking. Past a corner, the fade is round
the corner. Where the neighbour has a tile, the margin is clear, except for its first pixel, which repeats the edge so
filtering doesn't leave a line between the two tiles.

A cell that is all water never counts as explored, since the overlay leaves water out, so the tiles beside it fade
into the sea.

## Left for later

- Each tile is about 100 KB as a PNG, so all of Vvardenfell would be around 110 MB. JPEG would be about a fifth of
  that, if every platform's build has OpenSceneGraph's JPEG plugin.
- Old cells could be filled in by rendering their local maps in the background, rather than waiting for the player to
  pass through them.
- The cache keeps tiles for load orders that are no longer used.
