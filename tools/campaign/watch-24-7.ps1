# watch-24-7.ps1 - the durable campaign watchdog, modelled on the loop in the GTA VI chat:
#   * one instance only (pid file), relaunchable from a scheduled task or a Traycer shell
#   * a status file (3ds-work/loop-status.json) and a history log (3ds-work/auto-summary.txt)
#   * prints a heartbeat every 10 minutes and an event line per finished run, so the agent is woken with signal
#   * stalls: a run that outlives its deadline by 10 minutes gets its emulator killed and is recorded as a failure
#   * stops on 3ds-work/auto-stop.txt or after -Hours (default 24)
#
# Start:  powershell -NoProfile -ExecutionPolicy Bypass -File 3ds-work/watch-24-7.ps1 -Hours 24
param([int]$Hours = 24)
$ErrorActionPreference = 'Continue'
$root = 'C:\Users\GigaChad\Documents\ChatGPT\projects-pc\gta-sa-new3ds-experiment\publish\codex-hardware-gpu-wait'
Set-Location $root
$status = Join-Path $root '3ds-work\loop-status.json'
$summary = Join-Path $root '3ds-work\auto-summary.txt'
$stopFile = Join-Path $root '3ds-work\auto-stop.txt'
$pidFile = Join-Path $root '3ds-work\watch.pid'
$deadline = (Get-Date).AddHours($Hours)

# --- single instance -------------------------------------------------------------------------------------------
# A named mutex, not just the pid file: the pid file was deleted by hand more than once during development, which let a
# second watchdog run alongside the first for hours (2026-12-12, a 05:10 instance survived every restart). The OS
# enforces this one, so only one campaign can hold the emulator at a time.
$mutex = New-Object System.Threading.Mutex($false, 'Global\PS2RC3DS-CampaignWatch')
# A mutex whose owner died is abandoned, and WaitOne then THROWS AbandonedMutexException instead of returning false.
# Uncaught, that killed every restart for two minutes on 2026-12-12 (shell exit 127) - treat it as "we own it now".
$mine = $false
try { $mine = $mutex.WaitOne(0) }
catch [System.Threading.AbandonedMutexException] { $mine = $true }
if (-not $mine) {
    Write-Output "watch-24-7: another campaign watchdog holds the mutex; exiting"
    exit 0
}
if (Test-Path $pidFile) {
    $old = Get-Content $pidFile -ErrorAction SilentlyContinue
    if ($old -and (Get-Process -Id $old -ErrorAction SilentlyContinue)) {
        Write-Output ("watch-24-7: already running as pid " + $old + "; exiting")
        exit 0
    }
}
Set-Content -Path $pidFile -Value $PID

function Log($line) {
    $text = "[" + (Get-Date -Format 'HH:mm:ss') + "] " + $line
    $text | Tee-Object -FilePath $summary -Append | Out-Host
}
function Write-Status($state) {
    $o = [ordered]@{
        updated  = (Get-Date).ToString('s')
        pid      = $PID
        state    = $state.state
        run      = $state.run
        runs     = $state.runs
        failures = $state.failures
        deadline = $deadline.ToString('s')
        note     = $state.note
    } | ConvertTo-Json
    Set-Content -Path $status -Value $o
}
function Wait-NoEmulator {
    # Also wait for a route harness: a restart of this watchdog mid-run leaves the old harness orphaned, and two
    # harnesses fight over the one shared emulator profile (they did on 2026-12-12 at 03:10).
    while ((Get-Process azahar -ErrorAction SilentlyContinue) -or
           (Get-CimInstance Win32_Process -Filter "Name='powershell.exe'" -ErrorAction SilentlyContinue |
            Where-Object { $_.CommandLine -like '*run-render-route*' })) {
        Start-Sleep -Seconds 5
    }
}
function Wait-NoBatch {
    while (Get-CimInstance Win32_Process -Filter "Name='powershell.exe'" -ErrorAction SilentlyContinue |
           Where-Object { $_.CommandLine -like '*auto-batch.ps1*' -or $_.CommandLine -like '*auto-loop.ps1*' }) {
        Start-Sleep -Seconds 20
    }
}

# --- the plan (ordered best-first; evidence is never re-run) ---------------------------------------------------
$plan = @(
  # Stage 11: what actually buys smoothness at the wide view. The recorded tail (share of frames over 40 ms, i.e. slipping
  # a whole vblank) falls with the view - 36 m 33.5%, 32 m 27.2%, 28 m 20.5% - so the next question is which of the two
  # rich-image settings owns that tail. Only one variable changes per run, against the wide baseline (36/60/42, shadows
  # on, 10/10, 33.5% over 40 ms); every run keeps x_framehist so p50/p90/p99 and the over-40 share are comparable.
  #   shadows: the preset table claims 0.37 ms at the wide view, which is a *mean* - the histogram above says the tail,
  #   not the mean, is what separates a smooth 25 from a jittery one, and shadows were never isolated on it.
  #   population: 10/10 costs 2.9 ms in the preset table (balanced vs performance), also never isolated at 36 m.
  @{ n='wide-noshadow'; b='b201-profile'; o=$false; d=720; cfg='x_shots=0;draw_distance=36;detail=60;drive_distance=42;shadows=0;peds=10;traffic=10;x_framehist=1;w3d_bb=0' },
  @{ n='wide-peds5';     b='b201-profile'; o=$false; d=720; cfg='x_shots=0;draw_distance=36;detail=60;drive_distance=42;shadows=1;peds=5;traffic=5;x_framehist=1;w3d_bb=0' },
  @{ n='wide-h34';       b='b201-profile'; o=$false; d=720; cfg='x_shots=0;draw_distance=34;detail=59;drive_distance=40;shadows=1;peds=10;traffic=10;x_framehist=1;w3d_bb=0' }
)

function Summarize($name, $log) {
    # Route-window mean, not the last line: the harness runs a fixed wall-clock budget, so a faster run gets further and
    # its last timing window covers different scenery. Lines 13..37 (0-based 12..36) are frames 1440-4440, the fixed
    # route window, and are the only like-for-like comparison across runs.
    $timing = Select-String -Path $log -Pattern 'Citro3D timing \(120 frames, ms/frame\): between-presents ([\d.]+) FrameBegin-wait [\d.]+ submit ([\d.]+).*?FrameEnd ([\d.]+)'
    $totals = @()
    foreach ($t in $timing) {
        $totals += ([double]$t.Matches[0].Groups[1].Value + [double]$t.Matches[0].Groups[2].Value + [double]$t.Matches[0].Groups[3].Value)
    }
    if ($totals.Count -ge 37) { $win = $totals[12..36] } else { $win = $totals }
    $mean = if ($win.Count -gt 0) { [math]::Round((($win | Measure-Object -Average).Average), 2) } else { '?' }
    $tex = (Select-String -Path $log -Pattern 'texture pressure frame' | Select-Object -Last 1).Line
    $ovl = (Select-String -Path $log -Pattern '2D overlay frame' | Select-Object -Last 1).Line
    $res = (Select-String -Path $log -Pattern '3DS resources:' | Select-Object -First 1).Line
    # Echo the settings the run actually used: a mismatch against the intended cfg is contamination, not a result.
    $set = (Select-String -Path $log -Pattern '^settings:' | Select-Object -First 1).Line
    $knobs = if ($set -and $set -match 'draw_distance=(\S+).*?detail=(\S+).*?drive_distance=(\S+).*?shadows=(\S+).*?peds=(\S+) traffic=(\S+)') {
        "cfg draw=$($Matches[1]) detail=$($Matches[2]) drive=$($Matches[3]) shadows=$($Matches[4]) peds=$($Matches[5]) traffic=$($Matches[6])"
    } else { 'cfg unknown' }
    $fails = if ($tex -and $tex -match 'failures=(\d+)') { $Matches[1] } else { '?' }
    $omis = if ($ovl -and $ovl -match 'omissions=(\d+)') { $Matches[1] } else { '?' }
    $drop = if ($ovl -and $ovl -match 'dropped=(\d+)') { $Matches[1] } else { '?' }
    return ("DONE " + $name + " | route-window mean " + $mean + " ms over " + $win.Count + " windows" +
            " | texfail " + $fails + " | omissions " + $omis + " | 2d-dropped " + $drop + " | " + $knobs + " | " + $res)
}

$state = @{ state='starting'; run=''; runs=0; failures=0; note='' }
Log ("watchdog start (pid " + $PID + ", stop at " + $deadline.ToString('s') + ")")
Write-Status $state
Wait-NoBatch
Wait-NoEmulator

while (-not (Test-Path $stopFile) -and (Get-Date) -lt $deadline) {
    $pending = @($plan | Where-Object { -not (Test-Path (Join-Path $root ("3ds-work\emu-logs\" + $_.n + "\session.log"))) })
    if ($pending.Count -eq 0) {
        # plan measured: keep re-checking the best known configuration so a regression cannot pass unseen
        $stamp = Get-Date -Format 'MMdd-HHmm'
        $pending = @(@{ n = ('regress-' + $stamp); b='b201-profile'; o=$false; d=720; cfg='x_shots=0;x_preset=performance;w3d_bb=0' })
    }
    $r = $pending[0]
    # On-demand build for a lane whose artifact does not exist yet (the Old-lane exheader is a different file). This
    # runs only while no emulator is up, so it never disturbs a measurement.
    if ($r.build) {
        $needsPath = Join-Path $root ('3ds-work\himem-cia\' + $r.needs)
        if (-not (Test-Path $needsPath)) {
            Wait-NoEmulator
            $state.state = 'building'; $state.run = $r.n; $state.note = $r.build
            Write-Status $state
            Log ("build " + $r.build + " (artifact " + $r.needs + " missing)")
            $blog = '3ds-work\' + ($r.build -replace '\.sh$', '.log')
            & 'C:\devkitPro\msys2\usr\bin\bash.exe' -c ("cd /c/Users/GigaChad/Documents/ChatGPT/projects-pc/gta-sa-new3ds-experiment/publish/codex-hardware-gpu-wait && /usr/bin/bash 3ds-work/" + $r.build + " > " + ($blog -replace '\\','/') + " 2>&1") | Out-Null
            if (-not (Test-Path $needsPath)) {
                Log ("FAIL build " + $r.build + ": " + $r.needs + " not produced; skipping " + $r.n)
                $state.failures++
                if ($state.failures -ge 3) { Log "three failures in a row: stopping"; break }
                continue
            }
            Log ("build ok: " + $r.needs)
        }
    }
    $log = Join-Path $root ("3ds-work\emu-logs\" + $r.n + "\session.log")
    $state.state = 'running'; $state.run = $r.n; $state.note = ''
    Write-Status $state
    Log ("start " + $r.n + " (" + $r.b + ", old=" + $r.o + ", deadline " + $r.d + "s)")
    $a = @('-NoProfile','-ExecutionPolicy','Bypass','-File','3ds-work/run-render-route.ps1',
           '-Build',$r.b,'-RunName',$r.n,'-DeadlineSeconds',$r.d,'-ShotSeconds','20','-AsyncDisc','-ExtraCfg',$r.cfg)
    if ($r.o) { $a += '-OldModel' }
    # Hard reset the emulator cfg from the canonical base BEFORE the harness snapshots and patches it. Without this, a
    # leftover x_preset from a killed run silently overrides the keys this run sets (2026-12-12: three sweep runs and
    # one repeat measured the performance preset instead of their own settings).
    $live = 'C:\Users\GigaChad\Documents\ChatGPT\projects-pc\gta-sa-new3ds-experiment\publish\verify\azahar-codex-long-strip-73ea124\user\sdmc\3ds\ps2rc-sa\ps2rc.cfg'
    Copy-Item (Join-Path $root 'tools\campaign\emu-cfg-base.cfg') $live -Force
    if (Test-Path $log) { Remove-Item $log -Force }
    $proc = Start-Process -FilePath 'powershell.exe' -ArgumentList $a -PassThru -WindowStyle Hidden
    $started = Get-Date
    $lastBeat = Get-Date
    $overdue = $r.d + 600
    while (-not $proc.HasExited) {
        Start-Sleep -Seconds 30
        $proc.Refresh()
        $elapsed = ((Get-Date) - $started).TotalSeconds
        if ($elapsed -gt $overdue) {
            Log ("STALL " + $r.n + ": " + [int]$elapsed + "s, killing the emulator and the harness")
            Get-Process azahar -ErrorAction SilentlyContinue | Stop-Process -Force
            try { $proc.Kill() } catch {}
            Wait-NoEmulator
            break
        }
        if (((Get-Date) - $lastBeat).TotalMinutes -ge 10) {
            $lastBeat = Get-Date
            Log ("tick " + $r.n + ": " + [int]$elapsed + "s of " + $r.d + "s, emulator " +
                 $(if (Get-Process azahar -ErrorAction SilentlyContinue) { 'up' } else { 'down' }))
            Write-Status $state
        }
        if (Test-Path $stopFile) { Log "stop file: killing the current run"; Get-Process azahar -ErrorAction SilentlyContinue | Stop-Process -Force; try { $proc.Kill() } catch {}; break }
    }
    Wait-NoEmulator
    $state.runs++
    if (Test-Path $log) {
        $line = Summarize $r.n $log
        Log $line
    } else {
        $state.failures++
        Log ("FAIL " + $r.n + ": no session.log after the run")
        if ($state.failures -ge 3) { Log "three failures in a row: stopping so a broken loop cannot spin"; break }
    }
    $state.state = 'idle'; $state.run = ''
    Write-Status $state
    # Every planned measurement has landed and the loop is verifying the shipped build: one control every ~25 minutes is
    # enough to catch a regression without burning the machine. Planned runs still follow each other immediately.
    # Interruptible idle: sleep in 10 s steps and honour the stop file (and the deadline) while idling, so stopping the
    # campaign never waits out a 25-minute gap.
    # Both watchdog deaths on 2026-12-12 happened during the long idle sleep, never mid-run, so the idle is walked in
    # 60 s steps with a status write each step: the process stays visibly active and loop-status.json stays fresh.
    $wait = if ($r.n -like 'regress-*') { 1500 } else { 5 }
    for ($s = 0; $s -lt $wait -and -not (Test-Path $stopFile) -and (Get-Date) -lt $deadline; $s += 60) {
        Start-Sleep -Seconds 60
        Write-Status $state
    }
}
Log ("watchdog stop (runs " + $state.runs + ", failures " + $state.failures + ")")
Remove-Item $pidFile -Force -ErrorAction SilentlyContinue
