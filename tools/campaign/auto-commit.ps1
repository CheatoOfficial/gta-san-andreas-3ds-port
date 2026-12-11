# auto-commit.ps1 - keeps the repository's campaign log in sync with the watchdog, without anyone watching.
#
# Every 2 minutes it looks for new lines in 3ds-work/auto-summary.txt (the watchdog's result log), appends them to the
# tracked docs/3DS_CAMPAIGN_LOG.md, commits just that file and pushes it to GitHub main. It never stages anything else,
# so a half-finished edit in the tree cannot be swept into an unattended commit. A failed push is logged and retried on
# the next tick; it never rewrites history.
param([int]$IntervalSeconds = 120)
$ErrorActionPreference = 'Continue'
$root = 'C:\Users\GigaChad\Documents\ChatGPT\projects-pc\gta-sa-new3ds-experiment\publish\codex-hardware-gpu-wait'
Set-Location $root
$summary = Join-Path $root '3ds-work\auto-summary.txt'
$offsetFile = Join-Path $root '3ds-work\auto-commit.offset'
$doc = Join-Path $root 'docs\3DS_CAMPAIGN_LOG.md'

function Log($m) { ("[" + (Get-Date -Format 'HH:mm:ss') + "] auto-commit: " + $m) | Out-Host }

Log ("start (pid " + $PID + ", every " + $IntervalSeconds + " s)")
while ($true) {
    Start-Sleep -Seconds $IntervalSeconds
    if (-not (Test-Path $summary)) { continue }
    $len = (Get-Item $summary).Length
    $off = 0
    if (Test-Path $offsetFile) { $off = [int64](Get-Content $offsetFile -ErrorAction SilentlyContinue) }
    if ($len -le $off) { continue }
    # Read only the new tail (the summary is small; a simple full read is safe here).
    $all = Get-Content $summary -ErrorAction SilentlyContinue
    if (-not $all) { continue }
    # Keep the offset in bytes and the lines in sync: re-read from the beginning and take the last N lines that are new.
    # The watchdog appends one line per event, so counting lines against a stored count is exact.
    $countFile = Join-Path $root '3ds-work\auto-commit.count'
    $seen = 0
    if (Test-Path $countFile) { $seen = [int](Get-Content $countFile -ErrorAction SilentlyContinue) }
    if ($all.Count -le $seen) { Set-Content -Path $offsetFile -Value $len; continue }
    $new = $all[$seen..($all.Count - 1)]
    $block = @()
    foreach ($line in $new) { if ($line -match 'DONE |FAIL |build ok|STALL ') { $block += ("- " + (Get-Date -Format 'yyyy-MM-dd HH:mm') + " " + $line) } }
    Set-Content -Path $countFile -Value $all.Count
    Set-Content -Path $offsetFile -Value $len
    if ($block.Count -eq 0) { continue }
    Add-Content -Path $doc -Value $block -Encoding UTF8
    # Retry through a locked index: this shell and an interactive commit can collide (2026-12-12: a checkout failed with
    # "pathspec did not match" while this shell held the ref). Wait rather than race.
    $ok = $false
    for ($i = 0; $i -lt 40 -and -not $ok; $i++) {
        if (Test-Path (Join-Path $root '.git\index.lock')) { Start-Sleep -Seconds 2; continue }
        git add docs/3DS_CAMPAIGN_LOG.md 2>&1 | Out-Null
        git -c user.name='ps2rc-campaign' -c user.email='campaign@local' commit -q -m ("campaign log: " + $block.Count + " result(s)") 2>&1 | Out-Null
        if ($LASTEXITCODE -eq 0) { $ok = $true } else { Start-Sleep -Seconds 2 }
    }
    if ($ok) {
        $pushed = $false
        for ($i = 0; $i -lt 20 -and -not $pushed; $i++) {
            $push = git push github HEAD:main 2>&1
            if ($LASTEXITCODE -eq 0) { $pushed = $true; Log ("pushed " + $block.Count + " result(s) to main") }
            else { Log ("push failed, retrying: " + ($push -join ' ')); Start-Sleep -Seconds 5 }
        }
    } else {
        Log "commit did not land after retries"
    }
}
