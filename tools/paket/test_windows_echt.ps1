# Prueft das entpackte Windows-Paket auf echtem Windows, ohne Disc: test_windows_echt.ps1 <Ordner MadWorld>. Bilder nach work/echt
param([Parameter(Mandatory)][string]$Paket)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$Paket = (Resolve-Path $Paket).Path
$Aus = New-Item -ItemType Directory -Force work/echt
$Ziel = New-Item -ItemType Directory -Force (Join-Path ([IO.Path]::GetTempPath()) 'Spiel ü')
$script:Fehler = 0
function Pruefe($Name, $Gut, $Mehr = '') {
  Write-Host "$(if ($Gut) { 'OK    ' } else { $script:Fehler++; 'FEHLER' }) $Name $Mehr"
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
#include <stdexcept>
#include <vector>
int main() {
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
Write-Host "$script:Fehler Fehler"
exit $script:Fehler
