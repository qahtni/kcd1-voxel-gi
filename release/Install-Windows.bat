@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Voxel Tracing and Illumination Patch BETA 2 - installer for Windows.
rem Double-click it in the extracted archive, wherever that is (for example Downloads).
rem It finds the game itself: around this file, in every Steam library, else where GOG Galaxy and Epic
rem say they put it. To pick a folder yourself, drag the game folder onto this file.
rem What it does (nothing else):
rem   1. Checks the game is closed.
rem   2. Copies install\KCDVoxelGI.asi (the mod), install\KCDVoxelGI.ini (its settings, kept if you
rem      already have one) and install\version.dll (Ultimate ASI Loader) to Bin\Win64, next to
rem      KingdomCome.exe. The loader goes in twice, as version.dll and as dinput8.dll (reason below).
rem      A different version.dll or dinput8.dll that is already there is left alone.
rem   3. Copies the uninstaller to the game folder as VoxelTracingIllumination-Uninstall.bat.
rem No game file is changed. Windows needs no launch option: it loads version.dll from the game
rem folder by itself. The files of the archive are checked by their exact size in bytes.
title Voxel Tracing ^& Illumination Patch - install
set "ASI_SIZE=@ASI_SIZE@"
set "UAL_SIZE=@UAL_SIZE@"
set "SELF=%~dp0"
set "SELF=%SELF:~0,-1%"
set "ARG=%~1"
echo Voxel Tracing ^& Illumination Patch BETA 2 - install
call :findgame
if not defined GAME goto :nogame
rem the same name for lines inside brackets, where a ) in it would end the block
set "BNE=%BN:)=^)%"
echo Game folder: "%GAME%"
tasklist /fi "imagename eq KingdomCome.exe" 2>nul | find /i "KingdomCome.exe" >nul && goto :running
if not exist "%SELF%\install\KCDVoxelGI.asi" (set "ERR=install\KCDVoxelGI.asi is missing from the extracted folder." & goto :fail)
if not exist "%SELF%\install\KCDVoxelGI.ini" (set "ERR=install\KCDVoxelGI.ini is missing from the extracted folder." & goto :fail)
if not exist "%SELF%\install\version.dll" (set "ERR=install\version.dll is missing from the extracted folder." & goto :fail)
for %%F in ("%SELF%\install\KCDVoxelGI.asi") do set "SZ=%%~zF"
if not "%SZ%"=="%ASI_SIZE%" (set "ERR=install\KCDVoxelGI.asi is damaged. Download the mod again." & goto :fail)
for %%F in ("%SELF%\install\version.dll") do set "SZ=%%~zF"
if not "%SZ%"=="%UAL_SIZE%" (set "ERR=install\version.dll is damaged. Download the mod again." & goto :fail)
if not exist "%SELF%\Uninstall-Windows.bat" (set "ERR=Uninstall-Windows.bat is missing from the extracted folder." & goto :fail)

call :put KCDVoxelGI.asi KCDVoxelGI.asi || goto :copyfail
del /q "%B%\KCDVoxelGI.log" 2>nul
echo Plugin: %BN%\KCDVoxelGI.asi copied.
if exist "%B%\KCDVoxelGI.ini" (echo Settings: %BNE%\KCDVoxelGI.ini is already there. Kept.& goto :loader)
call :put KCDVoxelGI.ini KCDVoxelGI.ini || goto :copyfail
echo Settings: %BN%\KCDVoxelGI.ini copied.
:loader
rem The loader goes in twice: on some PCs another program loads the Windows version.dll first and ours is skipped
rem (no KCDVoxelGI.log, no error). The game also asks for dinput8.dll by name, so the same file under that name is the fallback.
set "CUR2="
rem a link to a file that is gone counts as "exist" and has size 0, but cannot be read: that is no loader
for %%F in ("%B%\dinput8.dll") do if "%%~zF"=="0" type "%B%\dinput8.dll" >nul 2>nul || goto :loader0
if exist "%B%\dinput8.dll" for %%F in ("%B%\dinput8.dll") do set "CUR2=%%~zF"
if defined CUR2 if not "%CUR2%"=="%UAL_SIZE%" (echo Loader: %BNE%\dinput8.dll is already there and is a different file. Left alone.& goto :loader1)
if not defined CUR2 goto :loader0
fc /b "%SELF%\install\version.dll" "%B%\dinput8.dll" >nul 2>nul && (echo Loader: %BNE%\dinput8.dll is already there.& goto :loader1)
echo Loader: %BN%\dinput8.dll is already there and is a different file. Left alone.
goto :loader1
:loader0
call :put version.dll dinput8.dll || goto :copyfail
echo Loader: %BN%\dinput8.dll copied, a second copy of the loader.
:loader1
set "CUR="
for %%F in ("%B%\version.dll") do if "%%~zF"=="0" type "%B%\version.dll" >nul 2>nul || goto :loader2
if exist "%B%\version.dll" for %%F in ("%B%\version.dll") do set "CUR=%%~zF"
if defined CUR if not "%CUR%"=="%UAL_SIZE%" goto :foreign
if not defined CUR goto :loader2
fc /b "%SELF%\install\version.dll" "%B%\version.dll" >nul 2>nul || goto :foreign
echo Loader: %BN%\version.dll is already there (Ultimate ASI Loader).
goto :uninstaller
:loader2
call :put version.dll version.dll || goto :copyfail
call :put Ultimate-ASI-Loader-LICENSE.txt Ultimate-ASI-Loader-LICENSE.txt
echo Loader: %BN%\version.dll copied (Ultimate ASI Loader).
goto :uninstaller
:foreign
echo Loader: %BN%\version.dll is already there and is a different file. Left alone.
echo         If it is an ASI loader, the mod loads through it. Check %BN%\KCDVoxelGI.log after a start.

:uninstaller
if exist "%GAME%\VoxelTracingIllumination-Uninstall.bat\" goto :done
del /f /q "%GAME%\VoxelTracingIllumination-Uninstall.bat" >nul 2>nul
copy /y "%SELF%\Uninstall-Windows.bat" "%GAME%\VoxelTracingIllumination-Uninstall.bat" >nul && echo Uninstaller copied to the game folder: VoxelTracingIllumination-Uninstall.bat
:done
echo.
echo Done. No launch options are needed on Windows. Start the game.
echo %BN%\KCDVoxelGI.log then says "places found 30 of 30". Settings: %BN%\KCDVoxelGI.ini (a text file).
echo.
pause
exit /b 0

:copyfail
set "ERR=Could not copy into %BN% (no permission?). Try right-click, Run as administrator."
goto :fail
:nogame
set "ERR=Kingdom Come: Deliverance not found. Drag the game folder (the one with Bin, Data and Engine) onto this file."
goto :fail
:running
set "ERR=The game is running. Close it first."
:fail
echo.
setlocal EnableDelayedExpansion
echo ERROR: !ERR!
endlocal
echo Nothing more was changed.
echo.
pause
exit /b 1

rem put FILE NAME: install\FILE goes to the folder with KingdomCome.exe as NAME. The old one is deleted first: a file that is a link (mod managers
rem do that) would change in the other place too. A folder with that name is left alone, del would empty it.
:put
if not exist "%SELF%\install\%~1" exit /b 1
if exist "%B%\%~2\" exit /b 1
del /f /q "%B%\%~2" >nul 2>nul
copy /y /b "%SELF%\install\%~1" "%B%\%~2" >nul 2>nul || exit /b 1
exit /b 0

rem Game folder search: around this file, the dragged folder, then what Steam, GOG and Epic have written down themselves.
rem Sets GAME and B, the folder in Bin that holds KingdomCome.exe (its name differs: Win64, on Epic Win64MasterMasterEpicPGO).
@KCD_FINDGAME@
