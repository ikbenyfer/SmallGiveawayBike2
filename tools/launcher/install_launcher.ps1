<#
  Installeert de Small Giveaway Bike-launcher (deel 1 en 2) op deze pc:
  kopieert hem naar %LOCALAPPDATA%\SmallGiveawayBikeLauncher en zet een snelkoppeling op het bureaublad
  en in het startmenu. Daarna start je de spellen altijd via die snelkoppeling; updates gaan vanzelf.

    powershell -ExecutionPolicy Bypass -File tools\launcher\install_launcher.ps1
#>
$ErrorActionPreference = "Stop"
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$Dst  = Join-Path $env:LOCALAPPDATA "SmallGiveawayBikeLauncher"
New-Item -ItemType Directory -Force $Dst | Out-Null
foreach ($f in @("launcher.ps1", "app.ico", "logo1.png", "logo2.png")) {
    $src = Join-Path $Here $f
    if (Test-Path $src) { Copy-Item $src $Dst -Force }
}

$ps = Join-Path $env:WINDIR "System32\WindowsPowerShell\v1.0\powershell.exe"
$arg = '-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File "' + (Join-Path $Dst "launcher.ps1") + '"'
$sh = New-Object -ComObject WScript.Shell
foreach ($dir in @([Environment]::GetFolderPath("Desktop"), [Environment]::GetFolderPath("Programs"))) {
    $old = Join-Path $dir "Small Giveaway Bike II.lnk"          # oude launcher (alleen deel 2)
    if (Test-Path $old) { Remove-Item $old -Force }
    $lnk = $sh.CreateShortcut((Join-Path $dir "Small Giveaway Bike.lnk"))
    $lnk.TargetPath = $ps
    $lnk.Arguments = $arg
    $lnk.WorkingDirectory = $Dst
    if (Test-Path (Join-Path $Dst "app.ico")) { $lnk.IconLocation = (Join-Path $Dst "app.ico") }
    $lnk.Description = "Small Giveaway Bike 1 en 2 (werkt zichzelf bij)"
    $lnk.Save()
}
$oldDir = Join-Path $env:LOCALAPPDATA "SmallGiveawayBike2\launcher"
if (Test-Path $oldDir) { Remove-Item -Recurse -Force $oldDir }
Write-Host "Launcher geïnstalleerd in $Dst; snelkoppeling 'Small Giveaway Bike' op het bureaublad en in het startmenu."
