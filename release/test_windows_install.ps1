# Tests for Install-/Uninstall-Windows.bat on fake game folders in TEMP. Copies of the two files are changed so that they look for
# Steam, GOG and Epic in test places only: no real game folder can be reached.
#   powershell -ExecutionPolicy Bypass -File test_windows_install.ps1 BUILT_FOLDER   (the extracted archive, VoxelTracingIllumination)
param([string]$Src)
$ErrorActionPreference='Stop'; $script:P=0; $script:Bad=0; $id=[guid]::NewGuid().ToString('N').Substring(0,8)
$T=Join-Path $env:TEMP "kvg-test-$id"; $K="HKCU:\Software\KVGTest$id"; $Asi='KCDVoxelGI.asi'; $E='Win64MasterMasterEpicPGO'; $u=New-Object Text.UTF8Encoding $false
New-Item -ItemType Directory $T | Out-Null; New-Item -Force $K | Out-Null
function Check($n,$c){ if($c){$script:P++;"  ok   $n"}else{$script:Bad++;"  FAIL $n"; ($script:Out -split "`r?`n" | Select-Object -Last 12 | % {"       | $_"})} }
function Game($d,$bin='Win64'){ New-Item -ItemType Directory -Force "$d\Bin\$bin","$d\Bin\Win64Shared","$d\Engine","$d\Data" | Out-Null; [IO.File]::WriteAllText("$d\Bin\$bin\KingdomCome.exe",'exe') }
function Pack($d){ New-Item -ItemType Directory -Force $d | Out-Null; Copy-Item "$T\pkg\*" $d -Recurse }
function Run($bat,$arg){   # paths go in as variables, so a % in them arrives as it is
  $env:KVG_BAT=$bat; $env:KVG_ARG=$arg; $a=if($arg){' "!KVG_ARG!"'}else{''}
  $i=New-Object Diagnostics.ProcessStartInfo 'cmd.exe',"/v:on /d /c `"`"!KVG_BAT!`"$a <nul >`"$T\out.txt`" 2>&1`""; $i.UseShellExecute=$false
  $p=[Diagnostics.Process]::Start($i); $p.WaitForExit(); $script:RC=$p.ExitCode; $script:Out=[IO.File]::ReadAllText("$T\out.txt") }
function Has($d){ (Test-Path -LiteralPath "$d\$Asi") -and (Test-Path -LiteralPath "$d\version.dll") -and (Test-Path -LiteralPath "$d\dinput8.dll") -and (Test-Path -LiteralPath "$d\KCDVoxelGI.ini") }
function Only($d){ ((Get-ChildItem -LiteralPath $d | % Name) -join ',') -eq 'KingdomCome.exe' }
try {
  Copy-Item $Src "$T\pkg" -Recurse
  foreach($n in 'Install','Uninstall'){ $f="$T\pkg\$n-Windows.bat"
    $b=[IO.File]::ReadAllText($f).Replace('HKCU\Software\Valve\Steam',"HKCU\Software\KVGTest$id\Steam").Replace('HKLM\SOFTWARE\WOW6432Node\Valve\Steam',"HKCU\Software\KVGTest$id\SteamLM").Replace('%ProgramFiles(x86)%',"$T\none").Replace('%ProgramFiles%',"$T\none").Replace('%ProgramData%',"$T\pd").Replace('HKLM\SOFTWARE\WOW6432Node\GOG.com\Games',"HKCU\Software\KVGTest$id\GOG").Replace('HKLM\SOFTWARE\GOG.com\Games',"HKCU\Software\KVGTest$id\GOG2").Replace('imagename eq KingdomCome.exe','imagename eq KVGTest.exe')   # a real game that runs meanwhile does not matter
    if($b -match 'Valve\\|%ProgramFiles|%ProgramData|GOG\.com\\'){ throw "a real place is left in $f" }; [IO.File]::WriteAllText($f,$b) }
  $In="$T\pkg\Install-Windows.bat"; $Un="$T\pkg\Uninstall-Windows.bat"
  Run $In; Check 'no game anywhere: says so' ($RC -eq 1 -and $Out -match 'not found\. Drag')
  $g="$T\a b (x86) & c\KCD"; Game $g; Run $In $g; Check 'dragged folder with spaces, brackets and &' ($RC -eq 0 -and (Has "$g\Bin\Win64"))
  Run "$g\VoxelTracingIllumination-Uninstall.bat"; Check 'uninstall from the game folder' ($RC -eq 0 -and (Only "$g\Bin\Win64") -and -not (Test-Path -LiteralPath "$g\VoxelTracingIllumination-Uninstall.bat"))
  $h1="$T\own1"; $h2="$T\own2\steamapps\common\KingdomComeDeliverance"; Game $h1; Game $h2; Run $In $h1; Run $In $h2; Remove-Item "$h1\Bin\Win64\KingdomCome.exe"
  New-Item -Force "$K\Steam" | Out-Null; New-ItemProperty "$K\Steam" SteamPath -Value "$T\own2".Replace('\','/') | Out-Null
  Run "$h1\VoxelTracingIllumination-Uninstall.bat"; Check 'uninstaller in a folder without the game: error, the other copy stays as it is' ($RC -eq 1 -and (Has "$h2\Bin\Win64") -and (Test-Path "$h2\VoxelTracingIllumination-Uninstall.bat")); Remove-Item "$K\Steam" -Recurse
  $g="$T\par"; Game $g; Run $In $g; New-Item -ItemType Directory "$g\old" | Out-Null; Copy-Item "$g\VoxelTracingIllumination-Uninstall.bat" "$g\old\"; Run "$g\old\VoxelTracingIllumination-Uninstall.bat"; Check 'uninstaller moved into a folder below the game: error, the game stays as it is' ($RC -eq 1 -and (Has "$g\Bin\Win64"))
  $g="$T\100%Safe %S"; Game $g; Run $In $g; $r1=$RC; $h=Has "$g\Bin\Win64"; Run "$g\VoxelTracingIllumination-Uninstall.bat"; Check 'folder name with %S: install and uninstall' ($r1 -eq 0 -and $h -and $RC -eq 0 -and (Only "$g\Bin\Win64"))
  $g="$T\br"; Game $g 'Win64 (2)'; Run $In $g; $r1=$RC; Set-Content "$g\Bin\Win64 (2)\Other.asi" p; Run $Un $g; $r2=$RC; $o=$Out; Remove-Item "$g\Bin\Win64 (2)\Other.asi"; Run $Un $g; Check 'exe folder with brackets in its name' ($r1 -eq 0 -and $r2 -eq 0 -and $o -match 'left in place' -and $RC -eq 0 -and (Only "$g\Bin\Win64 (2)"))
  $g="$T\hl"; Game $g; Set-Content "$T\hl.txt" mine; New-Item -ItemType HardLink -Path "$g\Bin\Win64\$Asi" -Target "$T\hl.txt" | Out-Null; Run $In $g; Check 'a plugin file that is a link into another place: that place is not changed' ($RC -eq 0 -and (Get-Content "$T\hl.txt") -eq 'mine' -and (Has "$g\Bin\Win64"))
  $g="$T\hm"; Game $g; $n=@("Bin\Win64\Ultimate-ASI-Loader-LICENSE.txt","VoxelTracingIllumination-Uninstall.bat"); 0..1 | % { Set-Content "$T\hm$_.txt" mine; New-Item -ItemType HardLink -Path "$g\$($n[$_])" -Target "$T\hm$_.txt" | Out-Null }; Run $In $g; Check 'licence and uninstaller that are links into another place: that place is not changed' ($RC -eq 0 -and (Get-Content "$T\hm0.txt") -eq 'mine' -and (Get-Content "$T\hm1.txt") -eq 'mine' -and (Get-Item "$g\$($n[0])").Length -gt 500 -and (Get-Item "$g\$($n[1])").Length -gt 500)
  $g="$T\hd"; Game $g; $d=1; foreach ($f in 'version.dll','dinput8.dll') { cmd /c mklink "$g\Bin\Win64\$f" "$T\gone-$f" 2>&1 | Out-Null; if ($LASTEXITCODE) { $d=0 } }; Run $In $g; Check "loader places that are dead links (links made: $d): replaced by the loader, nothing is written to where they point" ($RC -eq 0 -and !(Test-Path "$T\gone-version.dll") -and !(Test-Path "$T\gone-dinput8.dll") -and (Get-Item "$g\Bin\Win64\version.dll").Length -gt 1000000 -and (Get-Item "$g\Bin\Win64\dinput8.dll").Length -gt 1000000)
  $g="$T\dl"; Game $g; Set-Content "$g\Bin\Win64\version.dll" other; $q='mine.txt'; $d=1; $i=0; foreach ($f in "Bin\Win64\$Asi",'VoxelTracingIllumination-Uninstall.bat') { New-Item -ItemType Directory "$T\dl$i" | Out-Null; Set-Content "$T\dl$i\$q" mine; cmd /c mklink /d "$g\$f" "$T\dl$i" 2>&1 | Out-Null; if ($LASTEXITCODE) { $d=0 }; $i++ }
  Run $In $g; $r1=$RC; $k1=(Test-Path "$T\dl0\$q") -and (Test-Path "$T\dl1\$q"); cmd /c rmdir "$g\Bin\Win64\$Asi"; Run $In $g; Check "a folder link with the name of our plugin or uninstaller (links made: $d): nothing in that folder is deleted" ($d -and $r1 -eq 1 -and $k1 -and $RC -eq 0 -and (Test-Path "$T\dl1\$q") -and (@(Get-ChildItem "$T\dl1").Count -eq 1) -and (Test-Path "$g\Bin\Win64\$Asi"))
  $g="$T\mu"; Game $g; Run $In $g; Pack "$T\part"; Remove-Item "$T\part\Uninstall-Windows.bat"; Run "$T\part\Install-Windows.bat" $g; Check 'an archive without the uninstaller: error, the installed uninstaller stays' ($RC -eq 1 -and $Out -match 'Uninstall-Windows\.bat is missing' -and (Test-Path "$g\VoxelTracingIllumination-Uninstall.bat"))
  $g="$T\sz"; Game $g; [IO.File]::WriteAllBytes("$g\Bin\Win64\version.dll",(New-Object byte[] (Get-Item "$T\pkg\install\version.dll").Length)); $w=[Diagnostics.Stopwatch]::StartNew(); Run $In $g; $w.Stop(); "       same size, other content: $([int]$w.Elapsed.TotalSeconds) s"; Check 'a foreign version.dll of the same size stays' ($w.Elapsed.TotalSeconds -lt 30 -and $RC -eq 0 -and $Out -match 'different file' -and [IO.File]::ReadAllBytes("$g\Bin\Win64\version.dll")[0] -eq 0)
  $g="$T\e"; Game $g $E; Game $g; Run $In "$g\Bin\$E\KingdomCome.exe"; Check 'dragged KingdomCome.exe, Epic folder wins' ($RC -eq 0 -and (Has "$g\Bin\$E") -and (Only "$g\Bin\Win64"))
  $g="$T\100% %TEMP% ^x\KCD"; Game $g; Run $In $g; Check 'dragged folder with % and ^' ($RC -eq 0 -and (Has "$g\Bin\Win64"))
  Run $Un $g; Check 'uninstall there' ($RC -eq 0 -and (Only "$g\Bin\Win64"))
  $g="$T\p"; Game $g; Pack "$T\Voxel%20GI"; Run "$T\Voxel%20GI\Install-Windows.bat" $g; Check 'archive in a folder with %20' ($RC -eq 0 -and (Has "$g\Bin\Win64"))
  $g="$T\x"; Game $g; Pack "$g\VoxelTracingIllumination"; Run "$g\VoxelTracingIllumination\Install-Windows.bat"; Check 'archive extracted into the game folder' ($RC -eq 0 -and (Has "$g\Bin\Win64"))
  Run "$g\VoxelTracingIllumination\Uninstall-Windows.bat"; Check 'uninstall from there' ($RC -eq 0 -and (Only "$g\Bin\Win64"))
  $g="$T\z"; Game $g; Pack "$g\Bin\Win64"; Run "$g\Bin\Win64\Install-Windows.bat"; Check 'archive extracted into Bin\Win64' ($RC -eq 0 -and (Has "$g\Bin\Win64"))
  $g="$T\k2"; Game $g; New-Item -ItemType Directory "$g\Data\Levels\trosecko" -Force | Out-Null; Run $In $g; Check 'Kingdom Come 2 in a folder with another name is refused' ($RC -eq 1 -and (Only "$g\Bin\Win64"))
  $g="$T\r"; Game $g; Run $In $g; Get-ChildItem "$g\Bin\Win64" | % { $_.IsReadOnly=$true }; Run $In $g; Check 'install over read-only files' ($RC -eq 0)
  Get-ChildItem "$g\Bin\Win64" | % { $_.IsReadOnly=$true }; Run $Un $g; Check 'uninstall read-only files' ($RC -eq 0 -and (Only "$g\Bin\Win64"))
  $g="$T\o"; Game $g; Run $In $g; $h=[IO.File]::Open("$g\Bin\Win64\version.dll",'Open','Read','Read'); try { Run $Un $g } finally { $h.Close() }
  Check 'loader in use: error instead of Done' ($RC -eq 1 -and $Out -match 'could not be deleted' -and $Out -notmatch 'Done\.' -and (Test-Path "$g\Bin\Win64\version.dll"))
  $g="$T\k"; Game $g; Run $In $g; Set-Content "$g\Bin\Win64\KCDPerf.asi" p; Run $Un $g; Check 'another plugin mod keeps the loader' ($RC -eq 0 -and -not (Test-Path "$g\Bin\Win64\$Asi") -and (Test-Path "$g\Bin\Win64\version.dll"))
  Remove-Item "$g\Bin\Win64\KCDPerf.asi"; Run $In $g; New-Item -ItemType Directory "$g\Bin\Win64\plugins\a\b" | Out-Null; Set-Content "$g\Bin\Win64\plugins\a\b\Other.asi" p; Run $Un $g; Check 'another plugin in a folder below keeps the loader' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\version.dll"))
  $g="$T\v"; Game $g; Set-Content "$g\Bin\Win64\version.dll" other; Run $In $g; Run $Un $g; Check 'a foreign version.dll stays' ((Get-Content "$g\Bin\Win64\version.dll") -eq 'other' -and -not (Test-Path "$g\Bin\Win64\$Asi"))
  $g="$T\ini"; Game $g; Set-Content "$g\Bin\Win64\KCDVoxelGI.ini" 'Preset = 3'; Run $In $g; Check 'an existing settings file is kept' ($RC -eq 0 -and (Get-Content "$g\Bin\Win64\KCDVoxelGI.ini") -eq 'Preset = 3'); Run $Un $g; Check 'and removed by the uninstaller' ($RC -eq 0 -and (Only "$g\Bin\Win64"))
  $g="$T\d8"; Game $g; Set-Content "$g\Bin\Win64\dinput8.dll" other; Run $In $g; Run $Un $g; Check 'a foreign dinput8.dll stays, version.dll goes' ((Get-Content "$g\Bin\Win64\dinput8.dll") -eq 'other' -and -not (Test-Path "$g\Bin\Win64\version.dll"))
  $l="$T\Lib 50% "+[char]0x00FC; $g="$l\steamapps\common\KingdomComeDeliverance"; Game $g; New-Item -ItemType Directory -Force "$T\Steam\steamapps" | Out-Null; New-Item -Force "$K\Steam" | Out-Null; New-ItemProperty "$K\Steam" SteamPath -Value "$T\Steam".Replace('\','/') | Out-Null
  [IO.File]::WriteAllText("$T\Steam\steamapps\libraryfolders.vdf","`"libraryfolders`"`n{`n`t`"1`"`n`t{`n`t`t`"path`"`t`t`"$($l.Replace('\','\\'))`"`n`t}`n}`n",$u)
  Run $In; Check 'found through Steam, library with % and an umlaut' ($RC -eq 0 -and (Has "$g\Bin\Win64")); Remove-Item "$K\Steam" -Recurse
  Run $Un $g; New-Item -Force "$K\SteamLM" | Out-Null; New-ItemProperty "$K\SteamLM" InstallPath -Value "$T\Steam" | Out-Null; Run $In; Check 'found through Steam for all users (run as another administrator)' ($RC -eq 0 -and (Has "$g\Bin\Win64"))
  Run $Un $g; Run $In "$T\k2"; Check 'a dragged folder that is not the game: error, the Steam copy stays as it is' ($RC -eq 1 -and (Only "$g\Bin\Win64")); Remove-Item "$K\SteamLM" -Recurse
  $g2="$T\GOG\Kingdom Come Deliverance II"; Game $g2; New-Item -Force "$K\GOG\101" | Out-Null; New-ItemProperty "$K\GOG\101" path -Value $g2 | Out-Null
  $g="$T\GOG 5% Games\KCD"; Game $g; New-Item -Force "$K\GOG\171" | Out-Null; New-ItemProperty "$K\GOG\171" path -Value $g | Out-Null; Run $In; Check 'found through GOG, not the Kingdom Come 2 next to it' ($RC -eq 0 -and (Has "$g\Bin\Win64") -and (Only "$g2\Bin\Win64")); Remove-Item "$K\GOG" -Recurse
  $g="$T\Epic, 5% (x86)\"+[char]0x0644+[char]0x0639+"\KCD"; Game $g $E; $m="$T\pd\Epic\EpicGamesLauncher\Data\Manifests"; New-Item -ItemType Directory -Force $m | Out-Null
  [IO.File]::WriteAllText("$m\BB.item","{`r`n`t`"InstallLocation`": `"$($g.Replace('\','\\'))`",`r`n`t`"AppName`": `"Eel`"`r`n}",$u); Run $In; Check 'found through Epic, comma and Arabic letters' ($RC -eq 0 -and (Has "$g\Bin\$E"))
} finally { Get-ChildItem $T -Recurse -File -ErrorAction SilentlyContinue | ? IsReadOnly | % { $_.IsReadOnly=$false }; Remove-Item -Recurse -Force $T,$K -ErrorAction SilentlyContinue }
"passed $script:P, failed $script:Bad"; exit [int]($script:Bad -gt 0)
