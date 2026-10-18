PACIFIC RECOMPILED
==================
Pacific Rim: The Video Game (Xbox 360, 2013), recompiled to run natively on
your computer. It contains no game data: you need your own copy of the game.

SETUP
-----
1. Copy your Pacific Rim files from the Xbox 360 to this PC. On the console
   they are under  Content\0000000000000000\584112C1\
       000D0000\...   the game (one file)
       00000002\...   the add-on packs (optional)
       00000001\...   your saved game (optional)
   Get them off with FTP from a console running Aurora or FSD, or with a PC
   tool that reads Xbox 360 storage (Party Buffalo or Xplorer360 for a hard
   drive, USBXTAFGUI for a USB stick; Windows cannot read a console-
   formatted stick by itself). The setup finds the right files in whatever
   folder you copied them to.
2. Windows: run PacificRecompiled.exe in this folder, press "Find my Pacific
   Rim files..." and point it at the folder you copied.
   Linux / Steam Deck: run pacificrim-setup (in Desktop Mode on the Deck).
3. Windows: press Play in PacificRecompiled.exe (or start pacificrim.exe).
   Linux: start.sh.  Steam Deck: add start.sh to Steam as a non-Steam game
   and launch it from Gaming Mode.

The game opens windowed at 1280x720 (F11 switches to fullscreen). F1 (or
clicking both sticks) opens the settings page anywhere in the game: display,
graphics, audio and controls. Saves are in Documents\pacificrim (Windows) or
~/.local/share/pacificrim (Linux). Settings are saved in pr_settings.cfg
beside the game.

CONTROLS (keyboard defaults, change them on the settings page)
--------
  Move: W A S D      Attacks: J K      Guard / dodge: Shift, Ctrl
  Special: U I       Camera: arrow keys      Confirm: Space
  Back: Backspace    Menu: Enter    Settings: F1

EXTRAS
------
F12 saves a screenshot to the screenshots folder. The ACHIEVEMENTS entry of
the main menu opens the list the console showed.

The game's own online features (Xbox LIVE multiplayer, leaderboards) are not
available.

LICENCES
--------
This port is built with ReXGlue (licenses/ReXGlue-LICENSE.txt). Third-party
notices for the libraries inside are in licenses/THIRD-PARTY-LICENSES.txt.
