<#
  Small Giveaway Bike - launcher (Windows) voor deel 1 en deel 2.
  Kijkt bij het openen of er een nieuwere release is, downloadt en installeert die zelf, en start het spel.
  Spellen: %LOCALAPPDATA%\SmallGiveawayBike1\game en %LOCALAPPDATA%\SmallGiveawayBike2\game
  (opslag en instellingen staan los daarvan en blijven bij een update bewaard).

  De repo's zijn openbaar: er is geen login nodig. Is 'gh' ingelogd (of staat er een token in SGB_TOKEN),
  dan wordt die gebruikt voor een ruimere API-limiet. Er wordt niets opgeslagen.
#>
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$ErrorActionPreference = "Stop"
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path

$Games = @(
    @{ Key = "2"; Title = "Small Giveaway Bike II"; Repo = "ikbenyfer/SmallGiveawayBike2"; Exe = "SmallGiveawayBike2.exe"; Logo = "logo2.png"
       Root = (Join-Path $env:LOCALAPPDATA "SmallGiveawayBike2") },
    @{ Key = "1"; Title = "Small Giveaway Bike 1"; Repo = "ikbenyfer/SmallGiveawayBike1"; Exe = "SmallGiveawayBike1.exe"; Logo = "logo1.png"
       Root = (Join-Path $env:LOCALAPPDATA "SmallGiveawayBike1") }
)
foreach ($g in $Games) {
    $g.GameDir = Join-Path $g.Root "game"
    $g.VerFile = Join-Path $g.Root "version.txt"
    $g.Notes = ""
    $g.Status = "Nog niet gecontroleerd"
    $g.Progress = 0
    $g.AssetUrl = ""
    New-Item -ItemType Directory -Force $g.Root | Out-Null
}
$Sel = $Games[0]

function Get-Installed($g) { if (Test-Path $g.VerFile) { (Get-Content $g.VerFile -Raw).Trim() } else { "" } }
function Get-Exe($g) { Get-ChildItem -Path $g.GameDir -Recurse -Filter $g.Exe -ErrorAction SilentlyContinue | Select-Object -First 1 }
function Get-Token {
    if ($env:SGB_TOKEN) { return $env:SGB_TOKEN }
    $gh = Get-Command gh -ErrorAction SilentlyContinue
    if ($gh) { try { $t = (& $gh.Source auth token 2>$null | Out-String).Trim(); if ($t) { return $t } } catch {} }
    return $null
}
$Token = Get-Token

# ------------------------------------------------------------------ venster
$form = New-Object Windows.Forms.Form
$form.Text = "Small Giveaway Bike - launcher"
$form.ClientSize = New-Object Drawing.Size(680, 530)
$form.FormBorderStyle = "FixedSingle"
$form.MaximizeBox = $false
$form.StartPosition = "CenterScreen"
$form.BackColor = [Drawing.Color]::FromArgb(18, 20, 26)
$form.ForeColor = [Drawing.Color]::White
$ico = Join-Path $Here "app.ico"
if (Test-Path $ico) { $form.Icon = New-Object Drawing.Icon($ico) }

function New-Btn($text, $x, $y, $w, $h, $size) {
    $b = New-Object Windows.Forms.Button
    $b.Text = $text
    $b.SetBounds($x, $y, $w, $h)
    $b.FlatStyle = "Flat"
    $b.FlatAppearance.BorderSize = 0
    $b.Font = New-Object Drawing.Font("Segoe UI", $size, [Drawing.FontStyle]::Bold)
    $b.BackColor = [Drawing.Color]::FromArgb(40, 44, 56)
    $form.Controls.Add($b)
    return $b
}
$tab2 = New-Btn "DEEL 2" 20 12 150 34 10
$tab1 = New-Btn "DEEL 1" 176 12 150 34 10

$pic = New-Object Windows.Forms.PictureBox
$pic.SetBounds(20, 56, 640, 200)
$pic.SizeMode = "Zoom"
$form.Controls.Add($pic)

$status = New-Object Windows.Forms.Label
$status.SetBounds(20, 264, 640, 22)
$status.Font = New-Object Drawing.Font("Segoe UI", 10)
$form.Controls.Add($status)

$bar = New-Object Windows.Forms.ProgressBar
$bar.SetBounds(20, 290, 640, 14)
$form.Controls.Add($bar)

$notes = New-Object Windows.Forms.TextBox
$notes.SetBounds(20, 314, 640, 140)
$notes.Multiline = $true
$notes.ReadOnly = $true
$notes.ScrollBars = "Vertical"
$notes.BackColor = [Drawing.Color]::FromArgb(28, 31, 40)
$notes.ForeColor = [Drawing.Color]::FromArgb(210, 214, 222)
$notes.BorderStyle = "None"
$notes.Font = New-Object Drawing.Font("Segoe UI", 9)
$form.Controls.Add($notes)

$play   = New-Btn "SPELEN" 20 468 250 44 12
$play.BackColor = [Drawing.Color]::FromArgb(200, 60, 40)
$update = New-Btn "Updates zoeken" 280 468 140 44 9
$open   = New-Btn "Map openen" 430 468 110 44 9
$remove = New-Btn "Verwijderen" 550 468 110 44 9
$remove.ForeColor = [Drawing.Color]::FromArgb(255, 150, 130)
$remove.FlatAppearance.BorderSize = 1
$remove.FlatAppearance.BorderColor = [Drawing.Color]::FromArgb(200, 80, 60)

function Show-Game {
    $g = $script:Sel
    $tab2.BackColor = if ($g.Key -eq "2") { [Drawing.Color]::FromArgb(200, 60, 40) } else { [Drawing.Color]::FromArgb(40, 44, 56) }
    $tab1.BackColor = if ($g.Key -eq "1") { [Drawing.Color]::FromArgb(200, 60, 40) } else { [Drawing.Color]::FromArgb(40, 44, 56) }
    $lp = Join-Path $Here $g.Logo
    if ($pic.Image) { $pic.Image.Dispose(); $pic.Image = $null }
    if (Test-Path $lp) { $pic.Image = [Drawing.Image]::FromFile($lp) }
    $status.Text = $g.Status
    $bar.Value = [Math]::Max(0, [Math]::Min(100, $g.Progress))
    $notes.Text = $g.Notes
    $exe = Get-Exe $g
    $v = Get-Installed $g
    $play.Text = if ($exe) { "SPELEN  ($v)" } else { "INSTALLEREN" }
    $play.Enabled = [bool]$exe -or [bool]$g.AssetUrl
    $remove.Enabled = [bool]$exe
    [Windows.Forms.Application]::DoEvents()
}
function Set-Status($g, $t, $p) {
    $g.Status = $t
    if ($p -ge 0) { $g.Progress = $p }
    if ($g -eq $script:Sel) { $status.Text = $t; if ($p -ge 0) { $bar.Value = [Math]::Max(0, [Math]::Min(100, $p)) } }
    [Windows.Forms.Application]::DoEvents()
}

# ------------------------------------------------------------------ bijwerken
function Download($g, $url, $dest) {
    $req = [Net.HttpWebRequest]::Create($url)
    $req.UserAgent = "SGB-launcher"
    $req.Accept = "application/octet-stream"
    if ($Token) { $req.Headers.Add("Authorization", "Bearer $Token") }   # valt weg bij de doorverwijzing naar de opslag
    $req.AllowAutoRedirect = $true
    $resp = $req.GetResponse()
    $total = $resp.ContentLength
    $in = $resp.GetResponseStream()
    $out = [IO.File]::Create($dest)
    $buf = New-Object byte[] 262144
    $done = 0
    try {
        while (($n = $in.Read($buf, 0, $buf.Length)) -gt 0) {
            $out.Write($buf, 0, $n)
            $done += $n
            if ($total -gt 0) { Set-Status $g ("Downloaden... {0:N0} / {1:N0} MB" -f ($done / 1MB), ($total / 1MB)) ([int](100 * $done / $total)) }
        }
    } finally { $out.Close(); $in.Close(); $resp.Close() }
}

function Check-Update($g, $install) {
    $update.Enabled = $false
    try {
        Set-Status $g "Controleren op updates..." 0
        $hdr = @{ "User-Agent" = "SGB-launcher"; Accept = "application/vnd.github+json" }
        if ($Token) { $hdr.Authorization = "Bearer $Token" }
        $rel = Invoke-RestMethod -Uri ("https://api.github.com/repos/{0}/releases/latest" -f $g.Repo) -Headers $hdr
        $g.Notes = ("Nieuwste versie: " + $rel.tag_name + "`r`n`r`n" + ($rel.body -replace "`r?`n", "`r`n"))
        if ($g -eq $script:Sel) { $notes.Text = $g.Notes }
        $have = Get-Installed $g
        if ($have -eq $rel.tag_name -and (Get-Exe $g)) { Set-Status $g ("Je hebt de nieuwste versie ({0})." -f $have) 100; return }
        $a = $rel.assets | Where-Object { $_.name -like "*Windows*.zip" } | Select-Object -First 1
        if (-not $a) { Set-Status $g ("In release {0} staat geen Windows-zip." -f $rel.tag_name) 0; return }
        $g.AssetUrl = $a.url
        if (-not (Get-Exe $g) -and -not $install) { Set-Status $g ("Niet geïnstalleerd - {0} beschikbaar" -f $rel.tag_name) 0; return }
        Set-Status $g ("Nieuwe versie {0} downloaden..." -f $rel.tag_name) 0
        $zip = Join-Path $g.Root "download.zip"
        Download $g $a.url $zip
        Set-Status $g "Uitpakken..." 100
        $tmp = Join-Path $g.Root "new"
        if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
        Expand-Archive -Path $zip -DestinationPath $tmp -Force
        if (Test-Path $g.GameDir) { Remove-Item -Recurse -Force $g.GameDir }
        Move-Item $tmp $g.GameDir
        Remove-Item -Force $zip
        Set-Content -Path $g.VerFile -Value $rel.tag_name -Encoding ascii
        Set-Status $g ("Bijgewerkt naar {0}. Klaar om te spelen!" -f $rel.tag_name) 100
    } catch {
        $msg = $_.Exception.Message
        if (Get-Exe $g) { Set-Status $g ("Geen update gelukt (" + $msg + "). Je speelt de geïnstalleerde versie.") -1 }
        else { Set-Status $g ("Downloaden lukte niet: " + $msg) -1 }
    } finally {
        $update.Enabled = $true
        if ($g -eq $script:Sel) { Show-Game }
    }
}

$tab2.Add_Click({ $script:Sel = $Games[0]; Show-Game })
$tab1.Add_Click({ $script:Sel = $Games[1]; Show-Game })
$play.Add_Click({
    $exe = Get-Exe $script:Sel
    if ($exe) { Start-Process -FilePath $exe.FullName -WorkingDirectory $exe.DirectoryName; $form.Close() }
    else { Check-Update $script:Sel $true }
})
$remove.Add_Click({
    $g = $script:Sel
    $r = [Windows.Forms.MessageBox]::Show($form, ($g.Title + " verwijderen?`n`nDe spelbestanden gaan van deze pc. Je opslag en instellingen blijven bewaard."), "Verwijderen", "YesNo", "Question", "Button2")
    if ($r -ne "Yes") { return }
    try {
        if (Test-Path $g.GameDir) { Remove-Item -Recurse -Force $g.GameDir }
        if (Test-Path $g.VerFile) { Remove-Item -Force $g.VerFile }
        Set-Status $g "Verwijderd" 0
    } catch { Set-Status $g ("Verwijderen lukte niet (draait het spel nog?): " + $_.Exception.Message) -1 }
    Show-Game
})
$update.Add_Click({ Check-Update $script:Sel $false })
$open.Add_Click({ Start-Process explorer.exe $script:Sel.Root })
$form.Add_Shown({
    Show-Game
    foreach ($g in $Games) { Check-Update $g $false }
})
[void]$form.ShowDialog()
