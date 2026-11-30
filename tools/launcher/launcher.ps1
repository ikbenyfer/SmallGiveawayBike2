<#
  Small Giveaway Bike II - launcher (Windows)
  Kijkt bij het openen of er een nieuwere release is, downloadt en installeert die zelf, en start het spel.
  Spel: %LOCALAPPDATA%\SmallGiveawayBike2\game   (opslag en instellingen staan los daarvan en blijven bewaard)

  De repo is privé: de launcher gebruikt de GitHub-login van 'gh' op deze pc (gh auth login),
  of een token in de omgevingsvariabele SGB2_TOKEN. Er wordt niets opgeslagen.
#>
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$ErrorActionPreference = "Stop"

$Repo    = "ikbenyfer/SmallGiveawayBike2"
$Root    = Join-Path $env:LOCALAPPDATA "SmallGiveawayBike2"
$GameDir = Join-Path $Root "game"
$VerFile = Join-Path $Root "version.txt"
$Here    = Split-Path -Parent $MyInvocation.MyCommand.Path
New-Item -ItemType Directory -Force $Root | Out-Null

function Get-Installed { if (Test-Path $VerFile) { (Get-Content $VerFile -Raw).Trim() } else { "" } }
function Get-Exe { Get-ChildItem -Path $GameDir -Recurse -Filter "SmallGiveawayBike2.exe" -ErrorAction SilentlyContinue | Select-Object -First 1 }

function Get-Token {
    if ($env:SGB2_TOKEN) { return $env:SGB2_TOKEN }
    $gh = Get-Command gh -ErrorAction SilentlyContinue
    if ($gh) {
        try { $t = (& $gh.Source auth token 2>$null | Out-String).Trim(); if ($t) { return $t } } catch {}
    }
    return $null
}

# ------------------------------------------------------------------ venster
$form = New-Object Windows.Forms.Form
$form.Text = "Small Giveaway Bike II"
$form.ClientSize = New-Object Drawing.Size(640, 470)
$form.FormBorderStyle = "FixedSingle"
$form.MaximizeBox = $false
$form.StartPosition = "CenterScreen"
$form.BackColor = [Drawing.Color]::FromArgb(18, 20, 26)
$form.ForeColor = [Drawing.Color]::White
$ico = Join-Path $Here "app.ico"
if (Test-Path $ico) { $form.Icon = New-Object Drawing.Icon($ico) }

$pic = New-Object Windows.Forms.PictureBox
$pic.SetBounds(20, 14, 600, 210)
$pic.SizeMode = "Zoom"
$logo = Join-Path $Here "logo.png"
if (Test-Path $logo) { $pic.Image = [Drawing.Image]::FromFile($logo) }
$form.Controls.Add($pic)

$status = New-Object Windows.Forms.Label
$status.SetBounds(20, 232, 600, 22)
$status.Font = New-Object Drawing.Font("Segoe UI", 10)
$status.Text = "Controleren op updates..."
$form.Controls.Add($status)

$bar = New-Object Windows.Forms.ProgressBar
$bar.SetBounds(20, 258, 600, 14)
$form.Controls.Add($bar)

$notes = New-Object Windows.Forms.TextBox
$notes.SetBounds(20, 282, 600, 120)
$notes.Multiline = $true
$notes.ReadOnly = $true
$notes.ScrollBars = "Vertical"
$notes.BackColor = [Drawing.Color]::FromArgb(28, 31, 40)
$notes.ForeColor = [Drawing.Color]::FromArgb(210, 214, 222)
$notes.BorderStyle = "None"
$notes.Font = New-Object Drawing.Font("Segoe UI", 9)
$form.Controls.Add($notes)

function New-Button($text, $x, $w) {
    $b = New-Object Windows.Forms.Button
    $b.Text = $text
    $b.SetBounds($x, 414, $w, 40)
    $b.FlatStyle = "Flat"
    $b.Font = New-Object Drawing.Font("Segoe UI", 11, [Drawing.FontStyle]::Bold)
    $b.BackColor = [Drawing.Color]::FromArgb(40, 44, 56)
    $form.Controls.Add($b)
    return $b
}
$play   = New-Button "SPELEN" 20 260
$play.BackColor = [Drawing.Color]::FromArgb(200, 60, 40)
$update = New-Button "Opnieuw zoeken" 290 170
$open   = New-Button "Map openen" 470 150
$play.Enabled = $false

function Set-Status($t) { $status.Text = $t; [Windows.Forms.Application]::DoEvents() }
function Refresh-Play {
    $exe = Get-Exe
    $play.Enabled = [bool]$exe
    $v = Get-Installed
    if ($exe) { $play.Text = "SPELEN  ($v)" } else { $play.Text = "SPELEN" }
}

# ------------------------------------------------------------------ bijwerken
function Download($url, $token, $dest) {
    $req = [Net.HttpWebRequest]::Create($url)
    $req.UserAgent = "SGB2-launcher"
    $req.Accept = "application/octet-stream"
    $req.Headers.Add("Authorization", "Bearer $token")   # wordt bij de doorverwijzing naar de opslag automatisch weggelaten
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
            if ($total -gt 0) {
                $bar.Value = [int](100 * $done / $total)
                $status.Text = "Downloaden... {0:N0} / {1:N0} MB" -f ($done / 1MB), ($total / 1MB)
                [Windows.Forms.Application]::DoEvents()
            }
        }
    } finally { $out.Close(); $in.Close(); $resp.Close() }
}

function Check-Update {
    $update.Enabled = $false
    $bar.Value = 0
    try {
        $token = Get-Token
        if (-not $token) {
            Set-Status "Geen GitHub-login gevonden (gh auth login). Je speelt de geïnstalleerde versie."
            return
        }
        Set-Status "Controleren op updates..."
        $hdr = @{ Authorization = "Bearer $token"; "User-Agent" = "SGB2-launcher"; Accept = "application/vnd.github+json" }
        $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/$Repo/releases/latest" -Headers $hdr
        $notes.Text = ("Nieuwste versie: " + $rel.tag_name + "`r`n`r`n" + ($rel.body -replace "`r?`n", "`r`n"))
        $have = Get-Installed
        if ($have -eq $rel.tag_name -and (Get-Exe)) {
            Set-Status "Je hebt de nieuwste versie ($have)."
            $bar.Value = 100
            return
        }
        $a = $rel.assets | Where-Object { $_.name -like "*Windows*.zip" } | Select-Object -First 1
        if (-not $a) { Set-Status "In release $($rel.tag_name) staat geen Windows-zip."; return }
        Set-Status ("Nieuwe versie {0} downloaden..." -f $rel.tag_name)
        $zip = Join-Path $Root "download.zip"
        Download $a.url $token $zip
        Set-Status "Uitpakken..."
        $tmp = Join-Path $Root "new"
        if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
        Expand-Archive -Path $zip -DestinationPath $tmp -Force
        if (Test-Path $GameDir) { Remove-Item -Recurse -Force $GameDir }
        Move-Item $tmp $GameDir
        Remove-Item -Force $zip
        Set-Content -Path $VerFile -Value $rel.tag_name -Encoding ascii
        $bar.Value = 100
        Set-Status ("Bijgewerkt naar {0}. Klaar om te spelen!" -f $rel.tag_name)
    } catch {
        Set-Status ("Bijwerken lukte niet: " + $_.Exception.Message)
    } finally {
        $update.Enabled = $true
        Refresh-Play
    }
}

$play.Add_Click({
    $exe = Get-Exe
    if ($exe) {
        Start-Process -FilePath $exe.FullName -WorkingDirectory $exe.DirectoryName
        $form.Close()
    }
})
$update.Add_Click({ Check-Update })
$open.Add_Click({ if (-not (Test-Path $GameDir)) { New-Item -ItemType Directory -Force $GameDir | Out-Null }; Start-Process explorer.exe $Root })
$form.Add_Shown({ Refresh-Play; Check-Update })
[void]$form.ShowDialog()
