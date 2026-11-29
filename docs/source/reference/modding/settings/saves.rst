Saves Settings
##############

.. omw-setting::
   :title: character
   :type: string
   :default: ""

   The default character shown in the Load Game menu.
   Automatically updated when a different character is selected.

.. omw-setting::
   :title: autosave
   :type: boolean
   :range: true, false
   :default: true
   :location: :bdg-info:`In Game > Options > Prefs`

   Determines whether the game auto-saves when the character rests.

.. omw-setting::
   :title: max quicksaves
   :type: int
   :range: >0
   :default: 1
   :location: :bdg-success:`Launcher > Settings > Miscellaneous`

   Number of quicksave and autosave slots available.
   If greater than 1, quicksaves are created sequentially.
   When the max is reached, the oldest quicksave is overwritten on the next quicksave.
   Unused while :ref:`quicksave history` is on.

.. omw-setting::
   :title: quicksave history
   :type: boolean
   :range: true, false
   :default: true

   Whether each quicksave and autosave makes a new save, keeping a history of saves to go back to.
   Older quicksaves thin out with the time played since them, so recent play keeps many saves and older play few.
   The newest 10 quicksaves are always kept.
   Older ones keep one save every 5 minutes of play for the last hour, every 30 minutes for the last 6 hours,
   every 2 hours for the last day, and every 4 hours before that.
   Quicksaves and autosaves thin out separately, and saves made from the save menu are never deleted.

.. omw-setting::
   :title: timed autosave
   :type: boolean
   :range: true, false
   :default: true
   :location: :bdg-info:`In Game > Options > Prefs`

   Whether the game autosaves after :ref:`autosave interval` minutes of play without a save.

.. omw-setting::
   :title: autosave interval
   :type: int
   :range: >=0
   :default: 5

   With :ref:`timed autosave` on, autosaves after this many minutes of play without a save.
   The autosave waits for a moment when no menu is open and the player isn't in combat.
   Time spent in menus doesn't count, and any save or load starts the count again.
   0 turns it off.

.. omw-setting::
   :title: load newest save
   :type: boolean
   :range: true, false
   :default: true
   :location: :bdg-info:`In Game > Options > Prefs`

   Whether the game starts straight into the newest save, without the logos or the main menu.
   With no saves, the main menu shows as usual.
   A save or ``--skip-menu`` given on the command line comes first.

.. omw-setting::
   :title: openmw saves folder
   :type: string
   :default: ""

   The saves folder of an OpenMW install.
   In controller menus mode, the save and load menus show its saves in a tab beside this game's own,
   so a game can be loaded from OpenMW or saved into its folder.
   Empty looks for OpenMW in its usual folders, and on Linux in the folder of its Flatpak too.
   When several are installed, the one saved to most recently is shown.

.. omw-setting::
   :title: cloud address
   :type: string
   :default: https://saves.durhamg.workers.dev

   The address of the service that keeps cloud saves.
   A cloud save moves a game from one device to another:
   the save and load menus' Cloud tab uploads a save on one device and loads it on another.
   Tests point it at a copy of the service running on the same computer.

.. omw-setting::
   :title: cloud phrase
   :type: string
   :default: ""

   The phrase that names the player's cloud save.
   The game asks for it the first time the Cloud tab is used, and keeps the last one typed.
   It is kept as plain text, and anyone with the phrase can load or replace the save.
