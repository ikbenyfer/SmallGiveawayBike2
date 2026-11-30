<#
  Zet de Small Giveaway Bike-launcher (deel 1 en 2) op deze pc, met een snelkoppeling op het bureaublad
  en in het startmenu.

    powershell -ExecutionPolicy Bypass -File install_launcher.ps1          (PowerShell-launcher, werkt overal)
    powershell -ExecutionPolicy Bypass -File install_launcher.ps1 -Exe     (SmallGiveawayBikeLauncher.exe)

  Let op: de exe is niet digitaal ondertekend. Sommige virusscanners (bijv. Malwarebytes) zetten hem daarom
  in quarantaine ("MachineLearning/Anomalous"). Dat is een vals alarm; je kunt hem in je scanner toestaan.
#>
param([switch]$Exe)
$ErrorActionPreference = "Stop"
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$Dst  = Join-Path $env:LOCALAPPDATA "SmallGiveawayBikeLauncher"
New-Item -ItemType Directory -Force $Dst | Out-Null

if ($Exe) {
    $target = Join-Path $Dst "SmallGiveawayBikeLauncher.exe"
    Copy-Item (Join-Path $Here "SmallGiveawayBikeLauncher.exe") $target -Force
    $args0 = ""
    $icon = "$target,0"
} else {
    foreach ($f in @("launcher.ps1", "app.ico", "logo1.png", "logo2.png")) { Copy-Item (Join-Path $Here $f) $Dst -Force }
    $target = Join-Path $env:WINDIR "System32\WindowsPowerShell\v1.0\powershell.exe"
    $args0 = '-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File "' + (Join-Path $Dst "launcher.ps1") + '"'
    $icon = Join-Path $Dst "app.ico"
}
$sh = New-Object -ComObject WScript.Shell
foreach ($dir in @([Environment]::GetFolderPath("Desktop"), [Environment]::GetFolderPath("Programs"))) {
    $old = Join-Path $dir "Small Giveaway Bike II.lnk"
    if (Test-Path $old) { Remove-Item $old -Force }
    $lnk = $sh.CreateShortcut((Join-Path $dir "Small Giveaway Bike.lnk"))
    $lnk.TargetPath = $target
    $lnk.Arguments = $args0
    $lnk.WorkingDirectory = $Dst
    $lnk.IconLocation = $icon
    $lnk.Description = "Small Giveaway Bike 1 en 2"
    $lnk.Save()
}
Write-Host "Launcher staat in $Dst; snelkoppeling 'Small Giveaway Bike' op het bureaublad en in het startmenu."
