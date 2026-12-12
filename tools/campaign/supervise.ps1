# supervise.ps1 - keeps the campaign watchdog alive.
#
# The watchdog died mid-run on 2026-12-12 (shell exit 127) and took its harness and emulator with it: nothing restarted
# it, because relaunchOnHostRestart only covers a host restart, not a process crash. This supervisor is the missing
# piece - it checks every minute whether a watchdog is running and starts one if not. It never holds the campaign mutex
# itself, so a watchdog that is still starting up is not fought over.
$ErrorActionPreference = 'Continue'
$root = 'C:\Users\GigaChad\Documents\ChatGPT\projects-pc\gta-sa-new3ds-experiment\publish\codex-hardware-gpu-wait'
Set-Location $root
$stopFile = Join-Path $root '3ds-work\auto-stop.txt'

Write-Output ("[" + (Get-Date -Format 'HH:mm:ss') + "] supervisor start (pid " + $PID + ")")
while (-not (Test-Path $stopFile)) {
    $alive = @(Get-CimInstance Win32_Process -Filter "Name='powershell.exe'" -ErrorAction SilentlyContinue |
               Where-Object { $_.CommandLine -match 'watch-24-7\.ps1' -and $_.CommandLine -notmatch 'LarpVodka' })
    if ($alive.Count -eq 0) {
        Write-Output ("[" + (Get-Date -Format 'HH:mm:ss') + "] watchdog absent - starting it")
        # Keep the watchdog's own output: a supervisor-started watchdog used to have no log at all, so a crash left
        # nothing to read. The pair of files is rotated on each start.
        # One log per start: -RedirectStandardOutput truncates, so a shared name destroyed the crashed instance's
        # output (the only evidence of a death). Timestamped names keep every death readable; old ones are pruned.
        $stamp = Get-Date -Format 'MMdd-HHmmss'
        $out = Join-Path $root ('3ds-work\watchdog-' + $stamp + '.out.log')
        $err = Join-Path $root ('3ds-work\watchdog-' + $stamp + '.err.log')
        Get-ChildItem (Join-Path $root '3ds-work') -Filter 'watchdog-*.out.log' -ErrorAction SilentlyContinue |
            Sort-Object LastWriteTime -Descending | Select-Object -Skip 8 |
            ForEach-Object { Remove-Item $_.FullName -Force -ErrorAction SilentlyContinue }
        Start-Process -FilePath 'powershell.exe' -WindowStyle Hidden -ArgumentList @(
            '-NoProfile','-ExecutionPolicy','Bypass','-File','tools/campaign/watch-24-7.ps1','-Hours','24'
        ) -WorkingDirectory $root -RedirectStandardOutput $out -RedirectStandardError $err | Out-Null
        Start-Sleep -Seconds 20
    }
    Start-Sleep -Seconds 40
}
Write-Output ("[" + (Get-Date -Format 'HH:mm:ss') + "] stop file present - supervisor exiting")
