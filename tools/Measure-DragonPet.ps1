# SPDX-License-Identifier: GPL-3.0-only
# Read-only process sampling. Start DragonPet with client linking disabled.
[CmdletBinding()]
param(
    [ValidateRange(1,1440)][int]$Minutes = 480,
    [ValidateRange(1,60)][int]$IntervalSeconds = 60,
    [int]$ProcessId = 0,
    [string]$OutputFile = (Join-Path (Get-Location) ("DragonPet-{0}.csv" -f (Get-Date -Format yyyyMMdd-HHmmss)))
)
$ErrorActionPreference = 'Stop'
if (Test-Path -LiteralPath $OutputFile) { throw 'Choose a new output file.' }
$items = @(Get-Process -Name DragonPet | Where-Object { ($ProcessId -eq 0) -or ($_.Id -eq $ProcessId) })
if ($items.Count -ne 1) { throw 'Run one DragonPet.exe without linking or specify -ProcessId for the pet.' }
$process = $items[0]
$cores = [Environment]::ProcessorCount
$clock = [Diagnostics.Stopwatch]::StartNew()
$last = 0.0
$cpu = $process.TotalProcessorTime.TotalSeconds
$duration = 60 * $Minutes
Write-Output "Recording PID $($process.Id) to $OutputFile"
try {
    do {
        $process.Refresh()
        if ($process.HasExited) { throw 'The monitored instance exited. Partial samples are retained.' }
        $now = $clock.Elapsed.TotalSeconds
        $current = $process.TotalProcessorTime.TotalSeconds
        $percent = $null
        if ($last -gt 0 -and $now -gt $last) {
            $percent = [Math]::Round(100 * ($current - $cpu) / ($now - $last) / $cores, 3)
        }
        [pscustomobject]@{
            ElapsedSeconds = [Math]::Round($now,2)
            CpuPercent = $percent
            PrivateMiB = [Math]::Round($process.PrivateMemorySize64 / 1MB,3)
            WorkingSetMiB = [Math]::Round($process.WorkingSet64 / 1MB,3)
            Handles = $process.HandleCount
            Threads = $process.Threads.Count
        } | Export-Csv -LiteralPath $OutputFile -NoTypeInformation -Append -Encoding UTF8
        $last = $now
        $cpu = $current
        if ($now -ge $duration) { break }
        $wait = [Math]::Min([double]$IntervalSeconds, $duration - $now)
        Start-Sleep -Milliseconds ([int][Math]::Ceiling(1000 * $wait))
    } while ($true)
} finally {
    $process.Dispose()
}
Write-Output 'Sampling complete. Compare the first and last steady-state periods.'
