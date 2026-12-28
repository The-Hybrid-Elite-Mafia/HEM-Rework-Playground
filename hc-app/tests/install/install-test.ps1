<#
  Installs the finished Setup.exe on a machine that never had the Playground, opens it, updates older released
  versions with it (settings, presets, songs must survive) and uninstalls it. CI only: it deletes the Playground's
  data folders of the account it runs under, so it refuses to run anywhere but on a GitHub runner.
    install-test.ps1 -Setup <Setup.exe> -Version 0.11.3 -Olds 0.11.2,0.11.1,0.10.0 -Mesa <folder with Mesa's DLLs>
#>
param([string]$Setup, [string]$Version, [string[]]$Olds, [string]$Mesa)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Only for a GitHub cloud machine.' }
$here = $PSScriptRoot
$out = Join-Path $PWD 'install-test'; New-Item -ItemType Directory -Force $out | Out-Null
$app = "$env:ProgramFiles\Hybrid Elite Mafia\HEM Rework Playground"
$exe = "$app\HEM Rework Playground.exe"
$roam = "$env:APPDATA\Hybrid Elite Mafia"
$docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Hybrid Elite Mafia'
$data = "$roam\Rework Playground"
$key = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{D191F83F-FC9D-457D-9619-62DA702D0FB6}_is1'
$menu = "$env:ProgramData\Microsoft\Windows\Start Menu\Programs\Hybrid Elite Mafia"
$desk = "$env:PUBLIC\Desktop\HEM Rework Playground.lnk"
$script:fails = 0; $script:passes = 0; $script:stage = ''; $lines = [Collections.Generic.List[string]]::new()
Add-Type -AssemblyName System.Windows.Forms, System.Drawing

function Say($t) { $lines.Add($t); Write-Host $t }
function Stage($t) { $script:stage = $t; Say "== $t" }
function Check($what, [bool]$ok, $detail = '') {
  if ($ok) { $script:passes++; Say "PASS $what $detail" } else { $script:fails++; Say "FAIL $what $detail"; Write-Host "::error title=install test::$($script:stage): $what $detail" }
}
function Info($t) { Say "INFO $t" }
function Shot($name) {
  $b = [Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object Drawing.Bitmap $b.Width, $b.Height; $g = [Drawing.Graphics]::FromImage($i)
  $g.CopyFromScreen(0, 0, 0, 0, $i.Size); $i.Save("$out\$name.png"); $g.Dispose(); $i.Dispose()
}
function Run-Setup($file, $log) {
  $p = Start-Process $file -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=`"$out\$log.log`"" -PassThru -Wait
  $p.ExitCode
}
function Files($dir) {   # relative path -> SHA-256
  $h = [ordered]@{}
  if (Test-Path $dir) { Get-ChildItem $dir -Recurse -File -Force | Sort-Object FullName | ForEach-Object { $h[$_.FullName.Substring($dir.Length + 1)] = (Get-FileHash $_.FullName).Hash } }
  $h
}
function User-Files { $h = [ordered]@{}; foreach ($d in $roam, $docs) { $f = Files $d; foreach ($k in $f.Keys) { $h["$(if ($d -eq $roam) { 'AppData' } else { 'Documents' })\$k"] = $f[$k] } }; $h }
function Differences($a, $b) { @(@($a.Keys) + @($b.Keys) | Sort-Object -Unique | Where-Object { $a[$_] -ne $b[$_] }) }
function Program-Files-Only { $f = Files $app; foreach ($k in @($f.Keys)) { if ($k -like 'unins0*') { $f.Remove($k) } }; $f }
function Playground { @(Get-Process | Where-Object { $_.Path -eq $exe }) }

# This machine has no graphics card: Mesa's software OpenGL is put next to the program while it runs, then taken away.
function Mesa-On { Get-ChildItem $Mesa -Filter *.dll | ForEach-Object { Copy-Item $_.FullName $app -Force } }
function Mesa-Off { Get-ChildItem $Mesa -Filter *.dll | ForEach-Object { Remove-Item "$app\$($_.Name)" -Force -ErrorAction SilentlyContinue } }

function Open-And-Close($what, $target, $argList, $wantTitle, $shot) {
  Mesa-On
  try {
    $a = @{ FilePath = $target }; if ($argList) { $a.ArgumentList = $argList }
    Start-Process @a
    $p = $null; $title = ''; $end = (Get-Date).AddSeconds(90)
    while ((Get-Date) -lt $end) {
      Start-Sleep 1
      $p = Playground | Select-Object -First 1
      if ($p) { $null = $p.Handle; $p.Refresh(); $title = $p.MainWindowTitle; if ($title -like $wantTitle) { break }
        if ($title -eq 'Sound card') { Info "$what says there is no sound card (true here): closed that message"; $null = $p.CloseMainWindow() } }
    }
    Check "$what opens" ($null -ne $p -and $title -like $wantTitle) "(window: '$title')"
    if ($null -eq $p) { return }
    Start-Sleep 12
    if ($shot) { Shot $shot }
    Check "$what stays open" (-not $p.HasExited)
    if (-not $p.HasExited) { $null = $p.CloseMainWindow(); $null = $p.WaitForExit(20000) }
    if (-not $p.HasExited) { Shot "$shot-not-closed" }
    Check "$what closes normally" ($p.HasExited -and $p.ExitCode -eq 0) "(exit $(if ($p.HasExited) { $p.ExitCode } else { 'none, had to be stopped' }))"
    if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; Start-Sleep 2 }
  } finally { Start-Sleep 1; Mesa-Off }
}
function Picture($name, $argList) {
  Mesa-On
  try {
    $p = Start-Process $exe -ArgumentList (@('--offline', '--exit-after', '8', '--size', '1920', '1080', '--screenshot', "`"$out\$name.png`"") + $argList) -PassThru -Wait
    Check "picture $name" ($p.ExitCode -eq 0 -and (Test-Path "$out\$name.png")) "(exit $($p.ExitCode))"
  } finally { Start-Sleep 1; Mesa-Off }
}
function Uninstall($log) {
  $u = (Get-ItemProperty $key).UninstallString.Trim('"')
  $before = User-Files
  $p = Start-Process $u -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=`"$out\$log.log`"" -PassThru -Wait
  $end = (Get-Date).AddSeconds(60); while ((Test-Path $app) -and (Get-Date) -lt $end) { Start-Sleep 1 }
  Check 'uninstall finishes' ($p.ExitCode -eq 0) "(exit $($p.ExitCode))"
  Check 'program folder is gone' (-not (Test-Path $app)) "$(if (Test-Path $app) { (Get-ChildItem $app -Recurse -File | Select-Object -First 5 -Expand Name) -join ', ' })"
  Check 'gone from the Windows app list' (-not (Test-Path $key))
  Check 'Start menu and desktop icons are gone' (-not (Test-Path "$menu\HEM Rework Playground.lnk") -and -not (Test-Path $desk))
  Check '.hemplay no longer points to it' (-not (Test-Path 'HKLM:\SOFTWARE\Classes\HybridEliteMafia.HemPlaySession'))
  $d = Differences $before (User-Files)
  Check 'songs, presets and settings are left alone' ($d.Count -eq 0 -and $before.Count -gt 0) "($($before.Count) files$(if ($d) { '; changed: ' + ($d -join ', ') }))"
}
function Check-Installed($v) {
  $r = Get-ItemProperty $key -ErrorAction SilentlyContinue
  Check "Windows lists version $v" ($r.DisplayVersion -eq $v) "($($r.DisplayName) $($r.DisplayVersion), $($r.Publisher))"
  Check "the program says version $v" ((Get-Item $exe -ErrorAction SilentlyContinue).VersionInfo.ProductVersion -like "$v*") "($((Get-Item $exe -ErrorAction SilentlyContinue).VersionInfo.ProductVersion))"
  $n = @(Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall', 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall', 'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall' -ErrorAction SilentlyContinue | Where-Object { $_.GetValue('DisplayName') -like 'HEM Rework Playground*' }).Count
  Check 'listed once, not twice' ($n -eq 1) "($n)"
  Check 'Start menu icon' (Test-Path "$menu\HEM Rework Playground.lnk"); Check 'desktop icon' (Test-Path $desk)
}
function New-Song($root) {   # a saved song with four made-up stems, in the normal songs folder
  $f = "$docs\Rework Playground\$root"; New-Item -ItemType Directory -Force "$f\stems" | Out-Null
  Copy-Item demo-stems\*.wav "$f\stems"; Copy-Item "$here\Install Test Song.hemplay" $f; "$f\Install Test Song.hemplay"
}
function Clear-User { foreach ($d in $roam, $docs) { if (Test-Path $d) { Remove-Item $d -Recurse -Force } } }

$sha = (Get-FileHash $Setup).Hash.ToLower()
Say "Setup $(Split-Path $Setup -Leaf), $((Get-Item $Setup).Length) bytes, SHA-256 $sha"
Info "machine: $((Get-CimInstance Win32_OperatingSystem).Caption), signature: $((Get-AuthenticodeSignature $Setup).Status)"

# ---------------------------------------------------------------------------------------------------------------
Stage "Clean install of $Version"
Check 'machine never had it' (-not (Test-Path $key) -and -not (Test-Path $app) -and -not (Test-Path $roam) -and -not (Test-Path $docs))
$rc = Run-Setup $Setup 'install-clean'; Check 'installer finishes' ($rc -eq 0) "(exit $rc)"
Check-Installed $Version
$fresh = Program-Files-Only
Check 'sound pack, faceplate and licences are there' ((Test-Path "$app\assets\fonts") -and (Test-Path "$app\License.txt") -and (Test-Path "$app\licenses\Steinberg-ASIO-SDK-LICENSE.txt") -and @(Get-ChildItem "$app\Sounds\HEM Sound Pack" -Recurse -File).Count -gt 50) "($($fresh.Count) files, $([math]::Round((Get-ChildItem $app -Recurse -File | Measure-Object Length -Sum).Sum / 1mb)) MB)"
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$dumpbin = Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" | Select-Object -First 1
$deps = @(& $dumpbin.FullName /dependents $exe | Where-Object { $_ -match '^\s+\S+\.dll$' } | ForEach-Object { $_.Trim() })
Check 'needs nothing extra installed (no Visual C++ package)' ($deps.Count -gt 0 -and -not ($deps -match '^(vcruntime|msvcp|ucrtbased|concrt)')) "($($deps -join ', '))"
Open-And-Close 'Start menu icon' "$menu\HEM Rework Playground.lnk" $null 'HEM Rework Playground*' 'clean-start-menu'
$song = New-Song 'Clean Test'
Open-And-Close 'double-clicked song' $song $null '*Install Test Song*' 'clean-song'
Picture 'clean-multiband' @('--tab', '1', '--plugin', 'elite-multiband')
Picture 'clean-deess' @('--tab', '1', '--plugin', 'elite-de-ess')
Check 'nothing in the program folder changed by using it' (@(Differences $fresh (Program-Files-Only)).Count -eq 0)
Uninstall 'uninstall-clean'
Clear-User

# ---------------------------------------------------------------------------------------------------------------
$mine = [ordered]@{ audioKind = 'wasapi-shared'; audioId = ''; bandGenre = '3'; bandKey = '4'; bandMinor = '1'; bandShort = '1'; bandBpm = '92'; bandAutoAdd = '0'; bandMix = '1'
  exportFinish = '1'; exportBits = '2'; exportRate = '2'; exportTail = '5.5'; exportFolder = "$docs\Rework Playground\My Exports"; exportName = 'My Own Name'
  forgeMode = '0'; forgeStyle = 'dark trap, 808, choir'; forgeLyrics = "line one`nline two"; forgeSeconds = '95'; forgeBpm = '141'; forgeKey = '5'; forgeTakes = '3'; forgeInstrumental = '1' }
foreach ($old in $Olds) {
  Stage "Update from $old to $Version"
  $rel = gh release list --repo $env:GITHUB_REPOSITORY --limit 50 --json tagName | ConvertFrom-Json | Where-Object tagName -like "playground-$old-run-*" | Select-Object -First 1
  gh release download $rel.tagName --repo $env:GITHUB_REPOSITORY --pattern '*.exe' --dir "old-$old" --clobber
  $oldSetup = Get-ChildItem "old-$old\*.exe" | Select-Object -First 1
  Info "$($oldSetup.Name) SHA-256 $((Get-FileHash $oldSetup).Hash.ToLower())"
  $rc = Run-Setup $oldSetup.FullName "install-$old"; Check "$old installs" ($rc -eq 0) "(exit $rc)"
  Check-Installed $old
  # his kind of data: chosen settings, a preset of his own, a saved song, the Song Forge file
  New-Item -ItemType Directory -Force "$data\Presets\elite-comp" | Out-Null
  Copy-Item "$here\My Vocal Glue.xml" "$data\Presets\elite-comp"
  $song = New-Song 'My Song'
  $legacy = $old -like '0.10.*'
  $xml = { param($h) '<?xml version="1.0" encoding="UTF-8"?>' + "`n`n<PROPERTIES>`n" + (($h.GetEnumerator() | ForEach-Object { "  <VALUE name=`"$($_.Key)`" val=`"$([Security.SecurityElement]::Escape($_.Value).Replace("`n", '&#10;'))`"/>" }) -join "`n") + "`n</PROPERTIES>`n" }
  Set-Content "$roam\SongForge.settings" (& $xml ([ordered]@{ keepMe = 'yes, please' })) -NoNewline
  if ($legacy) { Set-Content "$roam\Rework Playground.settings" (& $xml $mine) -NoNewline }
  else { Set-Content "$data\settings.json" ($mine | ConvertTo-Json) -NoNewline }
  # the old version runs once with that song, so the files are as it leaves them
  Open-And-Close "$old with the song" $exe "`"$song`"" '*Install Test Song*' "before-$old"
  $before = User-Files
  $rc = Run-Setup $Setup "update-$old"; Check 'the update finishes' ($rc -eq 0) "(exit $rc)"
  Check-Installed $Version
  $d = Differences $before (User-Files)
  Check 'the update touches none of his files' ($d.Count -eq 0) "($($before.Count) files$(if ($d) { '; changed: ' + ($d -join ', ') }))"
  $d = Differences $fresh (Program-Files-Only)
  $left = @($d | Where-Object { -not $fresh.Contains($_) }); $bad = @($d | Where-Object { $fresh.Contains($_) })
  Check 'program files are the same as after a clean install' ($bad.Count -eq 0) "$(if ($bad) { $bad -join ', ' })"
  if ($left) { Info "left over from ${old}: $($left.Count) files ($(($left | Select-Object -First 6) -join ', '))" }
  Open-And-Close "$Version with the song" $song $null '*Install Test Song*' "after-$old"
  $now = Get-Content "$data\settings.json" -Raw | ConvertFrom-Json -AsHashtable
  $lost = @($mine.Keys | Where-Object { "$($now[$_])" -ne $mine[$_] })
  Check 'every setting is kept' ($lost.Count -eq 0) "($($mine.Count) settings$(if ($lost) { '; lost: ' + (($lost | ForEach-Object { "$_ was '$($mine[$_])' is '$($now[$_])'" }) -join ', ') }))"
  Check 'the song is in the recent list' ("$($now['recentSessions'])" -like '*Install Test Song.hemplay*')
  $after = User-Files
  $d = @(Differences $before $after | Where-Object { $_ -notlike '*\settings.json' })
  Check 'his song, stems, preset and Song Forge file are the same after using it' ($d.Count -eq 0) "$(if ($d) { $d -join ', ' })"
  Picture "after-$old-band-forge" @('--tab', '2'); Picture "after-$old-master" @('--tab', '3')
  Uninstall "uninstall-after-$old"
  Clear-User
}

Say "INSTALL TEST SUMMARY: $($script:passes) passed, $($script:fails) failed"
$lines | Set-Content "$out\results.txt"
exit $(if ($script:fails) { 1 } else { 0 })
