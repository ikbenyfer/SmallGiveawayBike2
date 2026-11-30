<#
  Installeert de launcher van Small Giveaway Bike II op deze pc:
  kopieert hem naar %LOCALAPPDATA%\SmallGiveawayBike2\launcher en zet een snelkoppeling op het bureaublad
  en in het startmenu. Daarna start je het spel altijd via die snelkoppeling; updates gaan vanzelf.

    powershell -ExecutionPolicy Bypass -File tools\launcher\install_launcher.ps1
#>
$ErrorActionPreference = "Stop"
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$Root = Join-Path $env:LOCALAPPDATA "SmallGiveawayBike2"
$Dst  = Join-Path $Root "launcher"
New-Item -ItemType Directory -Force $Dst | Out-Null
Copy-Item (Join-Path $Here "launcher.ps1") $Dst -Force
$repoRoot = Resolve-Path (Join-Path $Here "..\..")
$logo = Join-Path $repoRoot "assets\logo_ii.png"
if (Test-Path $logo) { Copy-Item $logo (Join-Path $Dst "logo.png") -Force }
$ico = Join-Path $Here "app.ico"
if (Test-Path $ico) { Copy-Item $ico $Dst -Force }

$ps = Join-Path $env:WINDIR "System32\WindowsPowerShell\v1.0\powershell.exe"
$args = '-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File "' + (Join-Path $Dst "launcher.ps1") + '"'
$sh = New-Object -ComObject WScript.Shell
foreach ($dir in @([Environment]::GetFolderPath("Desktop"), (Join-Path ([Environment]::GetFolderPath("Programs")) ""))) {
    $lnk = $sh.CreateShortcut((Join-Path $dir "Small Giveaway Bike II.lnk"))
    $lnk.TargetPath = $ps
    $lnk.Arguments = $args
    $lnk.WorkingDirectory = $Dst
    if (Test-Path (Join-Path $Dst "app.ico")) { $lnk.IconLocation = (Join-Path $Dst "app.ico") }
    $lnk.Description = "Small Giveaway Bike II (werkt zichzelf bij)"
    $lnk.Save()
}
Write-Host "Launcher geïnstalleerd in $Dst; snelkoppeling op het bureaublad en in het startmenu."
