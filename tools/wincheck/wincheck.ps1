<#
  Exe-check op deze pc, verplicht voor elke release (zie AGENTS.md).

  Start de Windows-exe een paar keer met een aparte opslagmap (--appdata), volledig scherm op de
  bureaubladresolutie, en een vaste camerarit (--bench). Controleert elke 100 ms of het venster
  reageert (Process.Responding), meet de laadtijd (tot ready.txt verschijnt) en leest de fps uit.

  Gebruik:
    powershell -ExecutionPolicy Bypass -File tools\wincheck\wincheck.ps1 -Zip <pad\naar\SmallGiveawayBike2-Windows.zip>
    powershell -ExecutionPolicy Bypass -File tools\wincheck\wincheck.ps1 -Exe <pad\naar\SmallGiveawayBike2.exe>
  Opties: -Seconds 20  -Runs "low:0,high:0,high:2"   (kwaliteit:tijd, tijd 0 = dag, 2 = nacht)
#>
param(
    [string]$Zip = "",
    [string]$Exe = "",
    [int]$Seconds = 20,
    [string]$Runs = "low:0,high:0,high:2",
    [string]$Out = ""
)
$ErrorActionPreference = "Stop"
$work = Join-Path $env:TEMP ("sgb2_check_" + (Get-Date -Format "yyyyMMdd_HHmmss"))
New-Item -ItemType Directory -Force $work | Out-Null

if ($Zip -ne "") {
    Expand-Archive -Path $Zip -DestinationPath $work -Force
    $Exe = (Get-ChildItem -Path $work -Recurse -Filter "SmallGiveawayBike2.exe" | Select-Object -First 1).FullName
}
if ($Exe -eq "" -or -not (Test-Path $Exe)) { throw "Geen exe gevonden." }
Write-Host "exe: $Exe"
$gpu = (Get-CimInstance Win32_VideoController | Select-Object -First 1).Name
$cpu = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name.Trim()

$results = @()
$allOk = $true
foreach ($run in $Runs.Split(",")) {
    $q, $tod = $run.Split(":")
    $appdata = Join-Path $work ("appdata_" + $q + "_" + $tod)
    New-Item -ItemType Directory -Force $appdata | Out-Null
    $procArgs = @("--appdata", "`"$appdata`"", "--fullscreen", "--quality", $q, "--tod", $tod, "--bench", "$Seconds")
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $Exe -ArgumentList $procArgs -WorkingDirectory (Split-Path $Exe) -PassThru
    $notRespMs = 0; $maxNotRespMs = 0; $cur = 0; $loadS = -1
    $deadline = $Seconds + 60
    while (-not $p.HasExited) {
        Start-Sleep -Milliseconds 100
        try { $p.Refresh() } catch {}
        if (-not $p.HasExited -and $p.MainWindowHandle -ne 0 -and -not $p.Responding) {
            $notRespMs += 100; $cur += 100
            if ($cur -gt $maxNotRespMs) { $maxNotRespMs = $cur }
        } else { $cur = 0 }
        if ($loadS -lt 0 -and (Test-Path (Join-Path $appdata "ready.txt"))) { $loadS = [math]::Round($sw.Elapsed.TotalSeconds, 2) }
        if ($sw.Elapsed.TotalSeconds -gt $deadline) { Write-Host "TE LANG: proces gestopt"; $p.Kill(); $allOk = $false; break }
    }
    $bench = @{}
    $bf = Join-Path $appdata "bench.txt"
    if (Test-Path $bf) {
        foreach ($l in Get-Content $bf) { $k, $v = $l.Split("=", 2); $bench[$k] = $v }
    } else { $allOk = $false; Write-Host "geen bench.txt (zie $appdata\log.txt)" }
    $ok = ($maxNotRespMs -lt 1000) -and ($loadS -ge 0) -and ($loadS -lt 10)
    if (-not $ok) { $allOk = $false }
    $r = [pscustomobject]@{
        kwaliteit = $q.ToUpper(); tijd = @("dag", "schemer", "nacht")[[int]$tod]
        resolutie = "$($bench['width'])x$($bench['height'])"
        laadtijd_s = $loadS; laadtijd_intern_s = $bench['load_s']
        fps_gem = $bench['avg_fps']; fps_1pct = $bench['low1_fps']; frametijd_ms = $bench['avg_ms']; max_ms = $bench['max_ms']
        draw_calls = $bench['draw_calls']; driehoeken = $bench['triangles']; lichten = $bench['lights']
        ram_mb = $bench['ram_mb']; vram_schatting_mb = $bench['vram_est_mb']
        niet_reagerend_ms = $notRespMs; langste_hapering_ms = $maxNotRespMs; ok = $ok
    }
    $results += $r
    $r | Format-List
}

$summary = [pscustomobject]@{ gpu = $gpu; cpu = $cpu; exe = $Exe; seconden = $Seconds; alles_ok = $allOk; runs = $results }
if ($Out -eq "") { $Out = Join-Path $work "wincheck.json" }
$summary | ConvertTo-Json -Depth 4 | Out-File -Encoding utf8 $Out
Write-Host "resultaat: $Out"
Write-Host ("ALLES OK: " + $allOk)
