VOXEL TRACING & ILLUMINATION PATCH BETA 2
Kingdom Come: Deliverance (Steam, 1.9.8)
Author: mrtaxerman

WHAT IT DOES
The game's engine can trace light through a coarse 3D copy of the world
(voxels). The released game only uses the simplest form of it, and the better
form shows rainbow colours as soon as you move. This mod repairs it:
- light that bounces off a wall, grass or a red cloth takes on its colour;
- reflections also show things that are outside the picture;
- the light in the voxels follows the sun, the time of day and torches;
- screen reflections (wet ground, floors, armour) reach further and are
  cleaner. They use AMD's FidelityFX SSSR ray march.

THE COST
On an RTX 4070 at 1080p without upscaling it takes about 1 ms per frame more
than the game's own lighting with "Performance" (60 fps becomes about 57).
"Balanced" and "Quality" at the default distance take 3.5 to 4 ms.
Upscaling makes it cheaper. It has not been measured on other cards.

SETTINGS
In the game: Options > Advanced Graphics.
- Voxel Lighting: Off, Performance, Balanced, Quality
- Voxel Reflections: how sharp reflections of things outside the picture are
- Voxel Distance: how far light and reflections are traced
- Screen Reflections: the game's own or the improved ones
F11 switches between the game's own lighting and the mod while you play.
More settings, and another key, are in KCDVoxelGI.ini next to
KingdomCome.exe (a text file, changes count at once).

FILES IN THIS ARCHIVE
- install\KCDVoxelGI.asi: the mod, one small plugin. When the game starts it
  finds its places in WHGame.dll and changes them in memory only. No game file
  is changed.
- install\KCDVoxelGI.ini: the settings.
- install\version.dll: Ultimate ASI Loader 10.0.2 by ThirteenAG (MIT
  license, install\Ultimate-ASI-Loader-LICENSE.txt). It loads .asi plugins.
- install\AMD-FidelityFX-LICENSE.txt: licence of the AMD code (MIT).
- Install-Windows.bat, Uninstall-Windows.bat
- Install-Linux-SteamDeck.sh, Uninstall-Linux-SteamDeck.sh
  Plain text: open them in a text editor to see exactly what they do.

INSTALL (WINDOWS)
1. Extract the archive anywhere, for example to Downloads.
2. Double-click Install-Windows.bat in the extracted folder.
It finds Steam, GOG and Epic copies of the game and puts the files next to
KingdomCome.exe: Bin\Win64, on Epic Bin\Win64MasterMasterEpicPGO. If it can't
find the game, drag the game folder onto Install-Windows.bat. Windows needs no
launch options. The loader goes in twice, as version.dll and as dinput8.dll:
on some PCs another program loads the Windows version.dll first and the one
in the game folder is skipped.

INSTALL ON STEAM DECK / LINUX
1. Switch to Desktop Mode and extract the archive anywhere, for example to
   Downloads.
2. Exit Steam: right-click the Steam icon in the taskbar > Exit Steam.
3. Right-click an empty spot in the extracted folder > Open Terminal Here,
   type
     bash Install-Linux-SteamDeck.sh
   and press Enter.
It finds the game in every Steam library (SD card included, also Flatpak
Steam), in Heroic and in ~/Games, and tells Proton to load version.dll from
the game folder: in the game's launch options (Steam must be closed for this)
and in its Proton prefix. If neither was possible, it says so and shows the
exact launch options to type in. For a game somewhere else, add its folder:
  bash Install-Linux-SteamDeck.sh "/path/to/KingdomComeDeliverance"
A copy that Heroic or Lutris starts does not use Steam's settings: add the
environment variable WINEDLLOVERRIDES with the value version=n,b to the
game's settings there. The installer reminds you.

INSTALL BY HAND (NO SCRIPT)
In Steam, right-click Kingdom Come: Deliverance > Manage > Browse local files.
1. Copy KCDVoxelGI.asi, KCDVoxelGI.ini and version.dll from install into
   Bin\Win64, on Epic Bin\Win64MasterMasterEpicPGO (the folder with
   KingdomCome.exe).
2. Steam Deck / Linux only: set the game's launch options to
     WINEDLLOVERRIDES="version=n,b" %command%
   If there was something in the box already, keep it after %command%,
   for example: WINEDLLOVERRIDES="version=n,b" %command% -devmode

CHECK THAT IT WORKS
After starting the game, KCDVoxelGI.log next to KingdomCome.exe says
"places found 30 of 30", and Advanced Graphics has the four new rows. If there
is no such file, the loader did not start: on Linux check the launch options.

UPDATING
Run the installer of the new version. Your KCDVoxelGI.ini is kept.

UNINSTALL
- With the script: in the game folder, double-click VoxelTracingIllumination-Uninstall.bat
  (Windows), or run  bash VoxelTracingIllumination-Uninstall.sh  (Steam Deck / Linux, with Steam
  closed). The uninstallers in the extracted archive do the same.
- By hand: delete KCDVoxelGI.asi, .ini and .log and the loader (version.dll,
  dinput8.dll) from Bin\Win64. Keep the loader if you use other .asi mods. On
  Linux also remove WINEDLLOVERRIDES="version=n,b" from the launch options.

GOOD TO KNOW
- After loading a save the light needs some seconds to build up.
- Voxels are coarse, half a metre close by: small things do not appear in
  reflections that come from outside the picture, people and animals neither.
- Hair, eyes, glass and water keep the game's own reflections.
- Made on the Steam version 1.9.8. The plugin has no fixed addresses: it finds
  its places by the pattern of the code around them. GOG and Epic should work
  but are not tested. If a place is not found, the part that needs it stays
  off and the log says so. If you have GOG or Epic: please post your
  KCDVoxelGI.log.
- Works next to Native DLSS Support, CPU Performance Patch, 30 FPS Grass &
  Water Fix, Far Contact Shadows and Native HDR, in any order. They share one
  loader; each uninstaller removes it only when no other .asi plugin is left.

CHANGES
BETA 2
- Mac (CrossOver with D3DMetal): the improved screen reflections now start
  there too. A test build ran on a Mac, this exact version has not yet.
- Fixed a rare crash while the game starts, next to an older version of
  another mod that changes the same part of the game.
- Installers: a link in the game folder is replaced and never written
  through, also a dead one in the place of the loader.
- KCDVoxelGI.ini on Windows: a value saved by the menu keeps the blank
  before it.

BETA 1
- First release.
