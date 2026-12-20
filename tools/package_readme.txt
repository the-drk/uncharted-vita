abyssport <version> - Uncharted: Golden Abyss on Windows
=======================================================

An unofficial, non-commercial fan project: a native Windows port of the
PS Vita game, made on your PC from your own copy. It is not affiliated
with, endorsed by or sponsored by Sony Interactive Entertainment, Bend
Studio or Naughty Dog. No game data is included or distributed. Please
do not ask for game files and do not share them.

The full guide, with pictures, is docs/README.md in this folder and online
at https://github.com/SickSartori/abyssport


WHAT IS IN THIS FOLDER
----------------------

  abyssport.exe        the launcher: start the game from here
  README.txt           this file
  recomplauncher.json  for RecompLauncher
  docs\                the guide, the changelog, the controls, the licences
  files\               what the launcher uses (Python, the compiler, the
                       runtime, its pictures): nothing to open there
  game\                made by the launcher on the first start, from
                       your copy (about 4 GB)


WHAT YOU NEED
-------------

- Windows 10 or 11, 64-bit, and a graphics card with Vulkan.
- Your copy of the game, version 1.00: the PCSA00029 (USA) or PCSF00012
  (Europe) folder copied off your PS Vita, with its licence
  sce_sys\package\work.bin.
- The PS Vita system update 3.74, PSVUPDAT.PUP, from Sony's page (the
  launcher's "Get it from Sony" opens it).
- About 9 GB free, once.


FIRST START
-----------

1. Portable zip: extract it where you like. Installer: run it; it
   installs for your user only, without administrator rights.
2. Start abyssport.exe. It is code signed (publisher: Open Source
   Developer Gabriel Sartori); Windows SmartScreen may still ask once:
   "More info", then "Run anyway".
3. Choose your copy's folder and the PSVUPDAT.PUP file, then Prepare.
   The game is made on your PC: about 15 minutes, once.
4. Play.


WHERE YOUR FILES ARE
--------------------

Your saves (the saves folder) and the logs (the logs folder) are in your
Documents folder: C:\Users\<you>\Documents\abyssport. The launcher's
About page opens both. Updates and uninstalling never touch them; to
remove everything, delete that folder too.

Version 0.1.2 and before kept the saves inside the game's folder
(game\library\decrypted\PCSA00029\recomp\fs\savedata0). The first time
you play this version, the launcher copies them to Documents\abyssport
\saves and checks the copy; the old ones stay where they were.

To back up your progress, copy the saves folder.

Portable mode: to keep saves and logs next to abyssport.exe instead (a
USB stick, say), create an empty file named portable.txt in the same
folder as abyssport.exe before you play.


UPDATING
--------

Your saves and the game already made are kept in every case: there is
no need to prepare the game again, only to compile it (a few minutes;
the launcher says so).

Installer: run the new installer; it installs over the old version and
removes the files the old version had that this one no longer uses.

Portable zip: the zip holds a folder named after its version
(abyssport-0.1.3, say). Extract it, then copy what is inside that folder
into your old abyssport folder (the one with game in it), replacing the
files. Do not start the new folder on its own: it has no game in it and
would make it again. Versions up to 0.1.2 had the python, toolchain, runtime,
tools, art, fonts, licenses and source folders here: the launcher
removes the ones it no longer uses, and you can delete them yourself.
Do not delete the game folder.

RecompLauncher: it updates abyssport by itself and removes the old
files.

What changed in each version: docs\CHANGELOG.md.


IF SOMETHING GOES WRONG
-----------------------

- Prepare stops with an error: check that the copy is PCSA00029 or
  PCSF00012 at version 1.00 with sce_sys\package\work.bin, and that the
  firmware file is PSVUPDAT.PUP of system update 3.74.
- The game closes or crashes: the launcher's About page opens the logs
  folder; abyss.log says what happened last, abyss-previous.log the run
  before. After a crash the launcher offers "Report the crash".
- The game is not smooth: choose 30 frames per second or a lower
  internal resolution in Settings.

To report a problem, press "Report a problem" in the launcher: it opens
the form on GitHub with your version filled in, and the folder with
abyss.log to attach. Or open an issue at
https://github.com/SickSartori/abyssport/issues


LICENCE
-------

abyssport's code is released under the GNU GPL, version 2 or later
(docs\licenses\abyssport-GPL-2.0.txt); its source is in docs\source.
Third-party parts keep their own licences: docs\THIRD_PARTY.md and
docs\licenses. The game itself belongs to its owners.
