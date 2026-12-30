# Voxel Tracing & Illumination Patch for Kingdom Come: Deliverance

**Beta.** A small plugin for the first game that turns on the better form of the engine's voxel light: coloured bounce light, reflections of things outside the picture, and longer and cleaner screen reflections. Windows, Steam Deck and Linux.

## What it does

The game's engine can trace light through a coarse 3D copy of the world (voxels). The released game uses only the simplest form of it. The better form is still in the game, but shows rainbow colours as soon as you move: the voxel file that ships with the game holds only the opacity of each block, and the loader takes colour and normal from whatever lies behind it in memory. The mod repairs this and adds what was missing:

- Voxels are built with their real colours while you play, so light that bounces off a wall, grass or cloth takes on its colour.
- Reflections also show things outside the picture.
- The light in the voxels follows the sun, the time of day and torches.
- Screen reflections use AMD's FidelityFX SSSR ray march: longer reach, no dark rims.

Everything happens in memory. No game file is changed.

## Install

Take `VoxelTracingIllumination-BETA-1.7z` from the Releases page and extract it anywhere.

- **Windows:** double-click `Install-Windows.bat`. If it can't find the game, drag the game folder onto it.
- **Steam Deck / Linux:** exit Steam, open a terminal in the extracted folder and run `bash Install-Linux-SteamDeck.sh`.

To remove it, run `VoxelTracingIllumination-Uninstall` in the game folder. All details: [release/README.txt](release/README.txt).

## Settings

Options > Advanced Graphics has four new rows: Voxel Lighting (Off, Performance, Balanced, Quality), Voxel Reflections, Voxel Distance and Screen Reflections. F11 switches between the game's own lighting and the mod. More in `KCDVoxelGI.ini` next to `KingdomCome.exe`.

## Cost

RTX 4070, 1080p without upscaling: about 1 ms per frame more than the game's own lighting with Performance, 3.5 to 4 ms with Balanced and Quality. Not measured on other cards.

## Good to know

- After loading a save the light needs some seconds to build up.
- Voxels are coarse (half a metre close by). Small things, people and animals do not appear in reflections that come from outside the picture.
- Hair, eyes, glass and water keep the game's own reflections.
- Made on the Steam version 1.9.8. The plugin finds its places by code patterns, so GOG and Epic should work, but are not tested. Please post your `KCDVoxelGI.log`.

## Build

`plugin/build.sh` needs MinGW-w64 (`x86_64-w64-mingw32-gcc`). `release/build_release.sh` makes the archive; it needs `dinput8.dll` of [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) 10.0.2.

## Credits

Ultimate ASI Loader by ThirteenAG (MIT). FidelityFX SSSR by AMD (MIT), see [THIRD_PARTY.md](THIRD_PARTY.md). Written with Claude (Anthropic's AI).
