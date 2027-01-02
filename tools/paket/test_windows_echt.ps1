# Prueft das entpackte Windows-Paket auf echtem Windows, ohne Disc: test_windows_echt.ps1 <Ordner MadWorld> [-Version v0.1.5]. Bilder nach work/echt.
# Ab v0.1.5 auch RecompLauncher-Schnittstelle und die Weitergabe der Schalter an das gebaute Spiel.
param([Parameter(Mandatory)][string]$Paket, [string]$Version = '')
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$Paket = (Resolve-Path $Paket).Path
$Aus = New-Item -ItemType Directory -Force work/echt
$Ziel = New-Item -ItemType Directory -Force (Join-Path ([IO.Path]::GetTempPath()) 'Spiel ü')
$script:Fehler = 0
function Pruefe($Name, $Gut, $Mehr = '') {
  Write-Host "$(if ($Gut) { 'OK    ' } else { $script:Fehler++; 'FEHLER' }) $Name $Mehr"
}
function Lauf($Exe, [string[]]$Argumente = @(), [hashtable]$Umgebung = @{}, [int]$Zeit = 90000) {
  $psi = [Diagnostics.ProcessStartInfo]::new()
  $psi.FileName = $Exe
  $psi.WorkingDirectory = Split-Path $Exe -Parent
  $psi.UseShellExecute = $false
  $psi.RedirectStandardOutput = $true
  $psi.RedirectStandardError = $true
  $psi.CreateNoWindow = $true
  $psi.StandardOutputEncoding = [Text.UTF8Encoding]::new($false)
  $psi.StandardErrorEncoding = [Text.UTF8Encoding]::new($false)
  foreach ($argument in $Argumente) { [void]$psi.ArgumentList.Add([string]$argument) }
  foreach ($key in $Umgebung.Keys) { $psi.Environment[[string]$key] = [string]$Umgebung[$key] }
  $process = [Diagnostics.Process]::Start($psi)
  $aus = $process.StandardOutput.ReadToEndAsync()
  $fehler = $process.StandardError.ReadToEndAsync()
  $fertig = $process.WaitForExit($Zeit)
  if (-not $fertig) { try { $process.Kill($true) } catch { try { $process.Kill() } catch {} } }
  [void]$process.WaitForExit(5000)
  $code = if ($fertig) { $process.ExitCode } else { $null }
  [pscustomobject]@{
    Fertig = $fertig
    Code = $code
    Aus = $aus.GetAwaiter().GetResult()
    Fehler = $fehler.GetAwaiter().GetResult()
  }
}

$NeuereTests = $true
if ($Version) {
  $m = [regex]::Match($Version, '\d+\.\d+\.\d+')
  if ($m.Success) {
    $gefunden = [version]$m.Value
    $NeuereTests = $gefunden -ge [version]'0.1.5'
  }
}

Write-Host (Get-CimInstance Win32_OperatingSystem).Caption
Get-CimInstance Win32_VideoController | ForEach-Object { Write-Host "Grafik: $($_.Name)" }

# Fehlen DLLs, endet schon das Laden
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Lader { [DllImport("kernel32", SetLastError = true, CharSet = CharSet.Unicode)] public static extern IntPtr LoadLibraryExW(string f, IntPtr h, uint flags); }
'@
foreach ($name in 'SDL3.dll', 'webgpu_dawn.dll') {
  $griff = [Lader]::LoadLibraryExW((Join-Path $Paket "beilagen\$name"), [IntPtr]::Zero, 0x1100)
  Pruefe "$name lädt" ($griff -ne [IntPtr]::Zero) "(Code $([Runtime.InteropServices.Marshal]::GetLastWin32Error()))"
}

# Startfenster: Seite "Wohin" und Auswahl der Disc in fuenf Sprachen
foreach ($sprache in 'de', 'en', 'fr', 'it', 'es') {
  $env:MADWORLD_SPRACHE = $sprache
  $env:MADWORLD_STARTBILD = Join-Path $Aus "start_$sprache.bmp"
  $env:MADWORLD_ORDNER = if ($sprache -eq 'de') { '' } else { $Ziel.FullName }
  $p = Start-Process (Join-Path $Paket 'MadWorld.exe') -PassThru
  $fertig = $p.WaitForExit(60000)
  if (-not $fertig) { $p.Kill() }
  $bild = Get-Item $env:MADWORLD_STARTBILD -ErrorAction SilentlyContinue
  Pruefe "Startfenster $sprache" ($fertig -and $bild.Length -gt 100000) "Code $($p.ExitCode), Bild $($bild.Length)"
}
Remove-Item env:MADWORLD_STARTBILD, env:MADWORLD_ORDNER, env:MADWORLD_SPRACHE -ErrorAction SilentlyContinue

# Einrichtung: laeuft und lehnt eine falsche Disc verstaendlich ab
$einrichtung = Join-Path $Paket 'werkzeug\einrichtung.exe'
& $einrichtung --paket $Paket --ziel $Ziel.FullName --pruefen | Out-Host
Pruefe 'Einrichtung meldet: Disc fehlt' ($LASTEXITCODE -eq 3) "Code $LASTEXITCODE"
$falsch = Join-Path $Ziel.FullName 'falsch.iso'
[IO.File]::WriteAllBytes($falsch, [byte[]]::new(4MB))
$text = & $einrichtung --paket $Paket --ziel $Ziel.FullName --disc $falsch 2>&1 | Out-String  # ohne Konsole gebaut: nur mit Weiterleitung wartet PowerShell
Pruefe 'Einrichtung lehnt falsche Datei ab' ($LASTEXITCODE -eq 1 -and "$text" -match 'FEHLER\|') "Code $LASTEXITCODE $("$text".Trim())"

# Compiler: der echte Vorkopf mit den echten Einstellungen, dazu ein eigenes Programm bauen und starten
$plan = Get-Content (Join-Path $Paket 'plan.json') -Raw | ConvertFrom-Json
$clang = Join-Path $Paket 'llvm\bin\clang++.exe'
$P = $Paket.Replace('\', '/')
Push-Location $Ziel.FullName
Copy-Item (Join-Path $Paket 'quellen\*') . -Recurse -Force
New-Item -ItemType Directory -Force work/teile | Out-Null
$uhr = [Diagnostics.Stopwatch]::StartNew()
& $clang @($plan.Vorkopf.Replace('{P}', $P)) -o work/teile/vorkopf.pch 2>&1 | Out-Host
Pruefe 'Compiler baut den Vorkopf' ($LASTEXITCODE -eq 0) "$([int]$uhr.Elapsed.TotalSeconds) s"
@'
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>
int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strncmp(argv[i], "--fake-out=", 11) == 0) {
            std::FILE* file = std::fopen(argv[i] + 11, "wb");
            if (file != nullptr) {
                for (int j = 1; j < argc; ++j) std::fprintf(file, "%s\n", argv[j]);
                std::fclose(file);
            }
        }
    }
    std::vector<int> v{3, 1, 2};
    std::sort(v.begin(), v.end());
    try { throw std::runtime_error("ok"); } catch (const std::exception& e) { std::printf("%d%d%d %s\n", v[0], v[1], v[2], e.what()); }
}
'@ | Set-Content eigen.cpp
& $clang @($plan.Teile.Replace('{P}', $P)) -c eigen.cpp -o eigen.o 2>&1 | Out-Host
Pruefe 'Compiler baut mit dem Vorkopf' ($LASTEXITCODE -eq 0)
$binden = $plan.Binden | Where-Object { $_ -notmatch '^\{|\.(lib|a|obj)$|^-l|^-mwindows|^-Wl,.*(map|def)' }
& $clang @binden eigen.o -o eigen.exe 2>&1 | Out-Host
$ausgabe = if (Test-Path eigen.exe) { & ./eigen.exe }
Pruefe 'Gebautes Programm läuft' ("$ausgabe" -eq '123 ok') "$ausgabe"
Pop-Location

if (-not $NeuereTests) {
  Write-Host "RecompLauncher- und Weitergabetests uebersprungen: $Version ist aelter als v0.1.5"
} else {
  $Arbeit = Join-Path $env:RUNNER_TEMP 'mw-recomp'
  if (Test-Path $Arbeit) { Remove-Item $Arbeit -Recurse -Force }
  [void](New-Item -ItemType Directory -Force $Arbeit)
  $ordnerA = Join-Path $Arbeit 'ordner-a'
  $ordnerB = Join-Path $Arbeit 'ordner-b'
  $ordnerC = Join-Path $Arbeit 'ordner-c'
  foreach ($ordner in $ordnerA, $ordnerB, $ordnerC) { [void](New-Item -ItemType Directory -Force $ordner) }
  $start = Join-Path $Paket 'MadWorld.exe'

  $r = Lauf -Exe $start -Argumente @('--ordner') -Umgebung @{ RECOMPLAUNCHER_DATA = $ordnerA; MADWORLD_ORDNER = $ordnerB }
  Pruefe 'RecompLauncher-Datenordner hat Vorrang' ($r.Fertig -and $r.Code -eq 0 -and [string]::Equals($r.Aus.Trim(), $ordnerA, [System.StringComparison]::OrdinalIgnoreCase)) "Code $($r.Code), Ausgabe $($r.Aus.Trim())"
  $r = Lauf -Exe $start -Argumente @('--ordner', "--data=$ordnerC") -Umgebung @{ RECOMPLAUNCHER_DATA = $ordnerA; MADWORLD_ORDNER = $ordnerB }
  Pruefe '--data schlaegt den RecompLauncher-Ordner' ($r.Fertig -and $r.Code -eq 0 -and [string]::Equals($r.Aus.Trim(), $ordnerC, [System.StringComparison]::OrdinalIgnoreCase)) "Code $($r.Code), Ausgabe $($r.Aus.Trim())"

  $falschPrep = Join-Path $Arbeit 'falsch.iso'
  [IO.File]::WriteAllBytes($falschPrep, [byte[]]::new(4MB))
  $zielPrepare = Join-Path $Arbeit 'ziel'
  $r = Lauf -Exe $start -Argumente @('--prepare', "--game=$falschPrep", "--data=$zielPrepare") -Umgebung @{ MADWORLD_SPRACHE = 'en' } -Zeit 120000
  Pruefe 'RecompLauncher-Einrichtung laeuft ohne Fenster' ($r.Fertig -and $r.Code -eq 1 -and ($r.Aus -match '(?m)^progress ')) "Code $($r.Code), Ausgabe $($r.Aus.Trim())"
  Pruefe 'RecompLauncher-Einrichtung liest die Disc und meldet sie als falsch' (($r.Aus -match '(?m)^wrong-input game This is not a Wii disc in a known format ') -and (Test-Path $zielPrepare)) "Ausgabe $($r.Aus.Trim())"

  $eigen = Join-Path $Ziel.FullName 'eigen.exe'
  if (-not (Test-Path $eigen)) {
    Pruefe 'Startprogramm reicht die Cheat-Schalter an das Spiel weiter' $false 'eigen.exe fehlt'
  } else {
    $daten = Join-Path $Arbeit 'daten'
    $spiel = Join-Path $daten 'spiel'
    foreach ($ordner in $spiel, (Join-Path $daten 'work\disc\sys')) { [void](New-Item -ItemType Directory -Force $ordner) }
    Copy-Item $eigen (Join-Path $spiel 'WiiCompiled.exe') -Force
    [IO.File]::WriteAllText((Join-Path $spiel 'fassung.txt'), $plan.Fassung)
    [IO.File]::WriteAllBytes((Join-Path $daten 'work\disc\sys\main.dol'), [byte[]]::new(8))
    $argumente = Join-Path $Arbeit 'argumente.txt'
    $r = Lauf -Exe $start -Argumente @("--data=$daten", '--cheat-health', '--cheat-lives', '--cheat-saw', '--cheat-weak', "--fake-out=$argumente") -Umgebung @{ MADWORLD_SPRACHE = 'en' } -Zeit 90000
    $weiter = @()
    if (Test-Path $argumente) { $weiter = @(Get-Content $argumente -Encoding UTF8) }
    Pruefe 'Startprogramm reicht die Cheat-Schalter an das Spiel weiter' ($r.Fertig -and $r.Code -eq 0 -and ($weiter -contains '--cheat-health') -and ($weiter -contains '--cheat-lives') -and ($weiter -contains '--cheat-saw') -and ($weiter -contains '--cheat-weak')) "Code $($r.Code), $($weiter -join ' ')"
  }
}

Write-Host "$script:Fehler Fehler"
exit $script:Fehler
