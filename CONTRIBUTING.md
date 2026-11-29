Contributing to Modern Morrow
============================

Bug reports, ideas and pull requests are all welcome. Everything goes through this GitHub repository.

Modern Morrow is a fork of [OpenMW](https://gitlab.com/OpenMW/openmw), but please don't send reports about this fork to the OpenMW developers. Report them here, even if you think the bug is in OpenMW itself. If it turns out to be an OpenMW bug, I'll pass it on.

Reporting a bug
---------------

Open an [issue](https://github.com/DurhamG/modern-morrow/issues). These details help the most:

- The version you're playing, such as v0.1.2, and where you got it: the Windows installer, the Windows zip, the Linux AppImage or the Android APK.
- Your device and controller, such as a Steam Deck, or a Windows PC with an Xbox controller.
- What you did, what you expected to happen, and what happened instead.
- A screenshot, if the problem is something you can see.
- `openmw.log`, if the game crashed or something failed to load. It's in the settings folder: `Documents\My Games\Modern Morrow` on Windows, and `~/.config/modern-morrow` on Linux.
- A save from just before the problem, if it only happens in one place or with one character.

Suggesting a change
-------------------

Open an issue for ideas too. Say what's awkward now and what you'd like instead.

Modern Morrow tries to keep Morrowind's gameplay as it is. The interface can change as much as it needs to. A change to the gameplay, such as less fatigue from running, goes behind an option in the Prefs tab, and that option is off by default.

Sending a pull request
----------------------

1. For anything bigger than a small fix, open an issue first, so we can agree on the approach before you put work into it.
2. Fork this repository and make your change on a branch.
3. Build and test it. The game builds the same way as OpenMW. [CLAUDE.md](CLAUDE.md) has notes on building on Windows and Linux, and on running the unit tests.
4. Open a pull request against `master`. Say what it fixes or adds, and how you tested it. GitHub builds it and runs the tests on Linux, Windows and Android.

Some things that make a pull request easier to review:

- Keep each pull request to one fix or one feature.
- Make each commit build on its own.
- Format the lines you changed with clang-format, using the repository's `.clang-format`. Please don't reformat lines you didn't otherwise change.
- Put text that players see in the localisation files in `files/data/l10n/`, not in C++ code.
- If you change a screen, check it with a controller as well as a mouse and keyboard.

The design notes for each screen are in [ui-rework/](ui-rework/README.md). That folder also explains the test harness, which drives the game with a virtual gamepad and takes screenshots. A change to what a screen shows should update or add a scenario there, if one covers that screen.
