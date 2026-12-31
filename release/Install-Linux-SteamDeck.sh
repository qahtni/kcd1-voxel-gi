#!/usr/bin/env bash
# Voxel Tracing & Illumination Patch BETA 2 - installer for Steam Deck / Linux (Proton).
#   bash Install-Linux-SteamDeck.sh [game folder]
# Run it from the extracted archive, wherever that is (for example Downloads).
# It finds the game itself: in every Steam library (native and Flatpak Steam, SD cards and other
# drives Steam knows about), else in ~/Games (Heroic, Lutris). A game folder given as the first
# argument wins over all of that.
# What it does (nothing else):
#   1. Checks the game is closed.
#   2. Copies install/KCDVoxelGI.asi (the mod), install/KCDVoxelGI.ini (its settings, kept if you
#      already have one) and install/version.dll (Ultimate ASI Loader) to Bin/Win64, next to
#      KingdomCome.exe. A different version.dll that is already there is left alone.
#   3. Steam copy: adds the line "version"="native,builtin" to the game's Proton prefix
#      (DLL overrides in user.reg, backup kept), so Proton loads version.dll from the game folder.
#   4. Steam copy: puts WINEDLLOVERRIDES="version=n,b" in front of the game's launch options (the same
#      setting, kept by Steam even if the prefix is reset). Steam has to be closed for this: it
#      rewrites its settings file when it exits. If Steam is running, the installer asks you to close
#      it, or tells you what to type into the launch options yourself. Backup kept.
#      A copy from Heroic or Lutris: nothing is set there, the installer tells you what to enter.
#   5. Copies the uninstaller to the game folder as VoxelTracingIllumination-Uninstall.sh.
# No game file is changed.
set -u

# Started by double-click (no terminal): reopen in a terminal so the messages stay readable.
if [ ! -t 1 ] && [ -z "${KVG_TERM:-}" ] && { [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; }; then
  command -v konsole >/dev/null && KVG_TERM=1 exec konsole --hold -e bash "$0" "$@"
  command -v xterm >/dev/null && KVG_TERM=1 exec xterm -hold -e bash "$0" "$@"
fi

ASI_SHA=@ASI_SHA@   # install/KCDVoxelGI.asi
UAL_SHA=@UAL_SHA@   # install/version.dll
LINE='"version"="native,builtin"'
die() { echo; echo "ERROR: $*"; echo "Nothing more was changed."; exit 1; }
@KCD_COMMON@

SELF=$(cd "$(dirname "$0")" && pwd -P)
echo "Voxel Tracing & Illumination Patch BETA 2 - install"
if [ $# -ge 1 ]; then
  is_game "$1" || die "No Kingdom Come: Deliverance in $1 (it is the folder with Bin, Data and Engine)."
  GAME=$(cd "$1" && pwd -P)
else
  mapfile -t found < <(find_game | awk '!seen[$0]++')
  if [ ${#found[@]} -eq 0 ]; then
    die "Kingdom Come: Deliverance not found. Run it with the game folder:
  bash Install-Linux-SteamDeck.sh \"/path/to/KingdomComeDeliverance\""
  elif [ ${#found[@]} -eq 1 ]; then
    GAME=${found[0]}
  else
    echo "Found more than one copy of the game:"; for i in "${!found[@]}"; do echo "  $((i + 1))) ${found[$i]}"; done
    [ -t 0 ] || die "Run it again with the game folder as the first argument."
    read -r -p "Install into which one? Number: " n
    [[ "$n" =~ ^[0-9]+$ ]] && [ "$n" -ge 1 ] && [ "$n" -le ${#found[@]} ] || die "No such number."
    GAME=${found[$((n - 1))]}
  fi
fi
echo "Game folder: $GAME"
B=$(bin_dir "$GAME"); BN=${B#"$GAME"/}
pgrep -f '[K]ingdomCome\.exe' >/dev/null && die "The game is running. Close it first."
[ -f "$SELF/install/KCDVoxelGI.asi" ] && [ -f "$SELF/install/KCDVoxelGI.ini" ] && [ -f "$SELF/install/version.dll" ] || die "The install folder is missing from $SELF."
[ "$(sha "$SELF/install/KCDVoxelGI.asi")" = "$ASI_SHA" ] || die "install/KCDVoxelGI.asi is damaged. Download the mod again."
[ "$(sha "$SELF/install/version.dll")" = "$UAL_SHA" ] || die "install/version.dll is damaged. Download the mod again."

# 1. The files next to KingdomCome.exe (--remove-destination: a file that is a link into another copy must not change that copy)
cp --remove-destination "$SELF/install/KCDVoxelGI.asi" "$B/KCDVoxelGI.asi" || die "Could not copy KCDVoxelGI.asi to $B."
echo "Plugin: $BN/KCDVoxelGI.asi copied."
if [ -e "$B/KCDVoxelGI.ini" ]; then
  echo "Settings: $BN/KCDVoxelGI.ini is already there. Kept."
else
  cp --remove-destination "$SELF/install/KCDVoxelGI.ini" "$B/KCDVoxelGI.ini" || die "Could not copy KCDVoxelGI.ini to $B."
  echo "Settings: $BN/KCDVoxelGI.ini copied."
fi
if [ -e "$B/version.dll" ] && [ "$(sha "$B/version.dll")" != "$UAL_SHA" ]; then
  echo "Loader: $BN/version.dll is already there and is a different file. Left alone."
  echo "        If it is an ASI loader, the mod loads through it. Check $BN/KCDVoxelGI.log after a start."
else
  cp --remove-destination "$SELF/install/version.dll" "$B/version.dll" || die "Could not copy version.dll to $B."
  cp --remove-destination "$SELF/install/Ultimate-ASI-Loader-LICENSE.txt" "$B/Ultimate-ASI-Loader-LICENSE.txt" 2>/dev/null
  echo "Loader: $BN/version.dll copied (Ultimate ASI Loader)."
fi

# 2. Proton: let it load version.dll from the game folder (Wine prefers its own copy otherwise)
PFX=0; PFXSEEN=0; LO=0
if steam_copy; then
while IFS= read -r r; do
  [ -n "$r" ] || continue
  PFXSEEN=1
  pfx=$(dirname "$r")
  for i in 1 2 3 4 5 6 7 8 9 10; do prefix_busy "$pfx" || break; sleep 1; done
  prefix_busy "$pfx" && die "Proton is still running for this game. Wait a few seconds and run this again."
  if prefix_has "$r"; then
    echo "Proton prefix: override already set."; PFX=1; continue
  fi
  if LC_ALL=C awk '/^\[Software\\\\Wine\\\\DllOverrides\]/ {f=1; next} f && /^$/ {f=0} f && /^"\*?version"=/ {found=1} END {exit !found}' "$r"; then
    echo "Proton prefix: a different setting for version.dll is already there. Left alone: $r"; continue
  fi
  LC_ALL=C grep -q '^\[Software\\\\Wine\\\\DllOverrides\]' "$r" || { echo "Proton prefix: no DLL override list in $r. Left alone."; continue; }
  cp -p "$r" "$r.kcdvoxelgi-backup" || die "Could not back up $r."
  LC_ALL=C awk -v line="$LINE" '
    /^\[Software\\\\Wine\\\\DllOverrides\]/ {f=1}
    f && /^$/ {print line; f=0}
    {print}
    END {if (f) print line}' "$r.kcdvoxelgi-backup" > "$r.kcdvoxelgi-tmp" && mv -f "$r.kcdvoxelgi-tmp" "$r" ||
    die "Could not edit $r (backup: $r.kcdvoxelgi-backup)."
  echo "Proton prefix: override added (backup: user.reg.kcdvoxelgi-backup)."; PFX=1
done < <(steam_libs | while IFS= read -r lib; do
           r=$lib/steamapps/compatdata/379430/pfx/user.reg; [ -f "$r" ] && echo "$(cd "$(dirname "$r")" && pwd -P)/user.reg"
         done | awk '!seen[$0]++')
[ $PFXSEEN = 1 ] || echo "Proton prefix: none found for this game yet (it appears after the first start)."

# 3. Steam launch option (Steam must be closed)
mapfile -t cfgs < <(user_configs)
if [ ${#cfgs[@]} -eq 0 ]; then
  echo "Steam launch option: no Steam user settings found."
elif ! command -v python3 >/dev/null; then
  echo "Steam launch option: python3 is missing, so it can't be added automatically."
elif lo_py check "${cfgs[@]}"; then
  echo "Steam launch option: already set."; LO=1
elif wait_steam_closed; then
  echo "Steam launch option:"
  lo_py add "${cfgs[@]}" && LO=1
fi
if [ $LO = 0 ]; then
  SUG=
  [ ${#cfgs[@]} -gt 0 ] && command -v python3 >/dev/null && SUG=$(lo_py suggest "${cfgs[@]}" 2>/dev/null)
  echo
  if [ ${#cfgs[@]} -gt 0 ] && command -v python3 >/dev/null && lo_py conflict "${cfgs[@]}"; then
    echo "IMPORTANT: the mod will not load yet. The game's launch options give version.dll another setting, and that one wins."
  elif [ $PFX = 1 ]; then
    echo "Steam launch option: not added. The mod still loads through the Proton prefix setting."
    echo "To add the launch option as well (it survives a reset of the prefix), close Steam and run this"
    echo "again, or add it yourself:"
  else
    echo "IMPORTANT: the mod will not load yet. Close Steam and run this again, or add the launch option yourself:"
  fi
  if [ -n "$SUG" ]; then
    echo "  Steam: right-click Kingdom Come: Deliverance > Properties > General > Launch Options, and set it to:"
    echo "    $SUG"
  else
    echo "  Steam: right-click Kingdom Come: Deliverance > Properties > General > Launch Options."
    echo "  If the field is empty, enter: WINEDLLOVERRIDES=\"version=n,b\" %command%"
    echo "  If something is there already, keep it:"
    echo "  - without a WINEDLLOVERRIDES in it, put this directly in front of %command%: env WINEDLLOVERRIDES=version=n,b"
    echo "    (no %command% in it: put the line above in front of it);"
    echo "  - with one, put its whole value in single quotes and start it with version=n,b, for example"
    echo "    WINEDLLOVERRIDES='version=n,b;dxgi=n,b'"
  fi
fi
else
  echo "This copy of the game is not from Steam, so nothing was set in Steam."
  echo
  echo "IMPORTANT: one step is left, without it the mod does not load."
  echo "  Heroic: the game's Settings > Advanced > Environment Variables. Lutris: Configure > System options >"
  echo "  Environment variables. Add the name WINEDLLOVERRIDES with the value version=n,b"
  echo "  If you added the game to Steam yourself, set its launch options there to:"
  echo "    WINEDLLOVERRIDES=\"version=n,b\" %command%"
fi

cp --remove-destination "$SELF/Uninstall-Linux-SteamDeck.sh" "$GAME/VoxelTracingIllumination-Uninstall.sh" &&
  echo "Uninstaller copied to the game folder: VoxelTracingIllumination-Uninstall.sh"

echo
steam_copy && echo "Done. Start the game." || echo "Done, except for the step under IMPORTANT. Then start the game."
echo "$BN/KCDVoxelGI.log then says \"places found 30 of 30\". Settings: $BN/KCDVoxelGI.ini (a text file)."
echo "If that file does not appear, the loader did not start: see README.txt."
