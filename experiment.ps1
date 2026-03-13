$ErrorActionPreference = "Stop"

# ============================================
# Config
# ============================================
$exe = ".\build\Release\cs223_txn_engine.exe"
$outDir = ".\experiment_results"
$dbRoot = ".\experiment_dbs"
$csvPath = Join-Path $outDir "results.csv"

$txnPerThread = 500

# Workload-specific settings
# Adjust hotset for workload2 if your implementation expects a different value.
$workloads = @(
    @{
        Name = "w1"
        Input = ".\examples\input1.txt"
        Workload = ".\examples\workload1.txt"
        Hotset = 10
    },
    @{
        Name = "w2"
        Input = ".\examples\input2.txt"
        Workload = ".\examples\workload2.txt"
        Hotset = 5
    }
)

$protocols = @("occ", "c2pl")
$threadCounts = @(1, 2, 4, 8, 16)

# For throughput-vs-threads
$lowHighContentions = @(0.1, 0.7)

# For retry / throughput / avg RT vs contention at 8 threads
$contentionSweep = @(0.0, 0.3, 0.5, 0.7, 0.9)

# For response-time distribution points at 8 threads
$rtDistributionContentions = @(0.1, 0.5, 0.9)

# ============================================
# Helpers
# ============================================
function Ensure-Dir {
    param([string]$Path)

    if (-not (Test-Path $Path)) {
        New-Item -ItemType Directory -Path $Path | Out-Null
    }
}

function Remove-Dir-IfExists {
    param([string]$Path)

    if (Test-Path $Path) {
        Remove-Item -Recurse -Force $Path
    }
}

function Parse-Output {
    param([string]$Text)

    $result = @{
        protocol               = $null
        threads                = $null
        transactions_committed = $null
        retries                = $null
        failed_validations     = $null
        lock_failures          = $null
        elapsed_seconds        = $null
        throughput_txn_per_sec = $null
        avg_response_time_us   = $null
    }

    foreach ($rawLine in ($Text -split "`r?`n")) {
        $line = $rawLine.Trim()

        if ($line -match '^protocol=(.+)$') {
            $result.protocol = $Matches[1].Trim()
        }
        elseif ($line -match '^threads=(.+)$') {
            $result.threads = $Matches[1].Trim()
        }
        elseif ($line -match '^transactions_committed=(.+)$') {
            $result.transactions_committed = $Matches[1].Trim()
        }
        elseif ($line -match '^retries=(.+)$') {
            $result.retries = $Matches[1].Trim()
        }
        elseif ($line -match '^failed_validations=(.+)$') {
            $result.failed_validations = $Matches[1].Trim()
        }
        elseif ($line -match '^lock_failures=(.+)$') {
            $result.lock_failures = $Matches[1].Trim()
        }
        elseif ($line -match '^elapsed_seconds=(.+)$') {
            $result.elapsed_seconds = $Matches[1].Trim()
        }
        elseif ($line -match '^throughput_txn_per_sec=(.+)$') {
            $result.throughput_txn_per_sec = $Matches[1].Trim()
        }
        elseif ($line -match '^avg_response_time_us=(.+)$') {
            $result.avg_response_time_us = $Matches[1].Trim()
        }
    }

    return $result
}

function To-NullableUInt64 {
    param($Value)

    if ($null -eq $Value -or $Value -eq "") {
        return $null
    }

    try {
        return [UInt64]$Value
    }
    catch {
        return $null
    }
}

function To-NullableDouble {
    param($Value)

    if ($null -eq $Value -or $Value -eq "") {
        return $null
    }

    try {
        return [double]$Value
    }
    catch {
        return $null
    }
}

function Run-OneExperiment {
    param(
        [string]$ExperimentType,
        [string]$WorkloadName,
        [string]$InputPath,
        [string]$WorkloadPath,
        [int]$Hotset,
        [string]$Protocol,
        [int]$Threads,
        [double]$HotProb,
        [int]$TxnPerThread
    )

    $safeP = $HotProb.ToString("0.0").Replace(".", "_")
    $dbPath = Join-Path $dbRoot "${ExperimentType}_${WorkloadName}_${Protocol}_t${Threads}_p${safeP}"
    $logFile = Join-Path $outDir "${ExperimentType}_${WorkloadName}_${Protocol}_t${Threads}_p${safeP}.log"

    Remove-Dir-IfExists $dbPath
    Ensure-Dir $dbRoot
    Ensure-Dir $outDir

    $args = @(
        "--db", $dbPath,
        "--input", $InputPath,
        "--workload", $WorkloadPath,
        "--protocol", $Protocol,
        "--threads", $Threads,
        "--txn-per-thread", $TxnPerThread,
        "--hot-prob", $HotProb,
        "--hotset", $Hotset
    )

    Write-Host ""
    Write-Host "====================================================" -ForegroundColor Cyan
    Write-Host "Running: type=$ExperimentType workload=$WorkloadName protocol=$Protocol threads=$Threads p=$HotProb hotset=$Hotset"
    Write-Host "$exe $($args -join ' ')"
    Write-Host "====================================================" -ForegroundColor Cyan

    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $output = & $exe @args 2>&1 | Out-String
    $sw.Stop()

    $output | Set-Content -Path $logFile

    $parsed = Parse-Output $output

    $committed = To-NullableUInt64 $parsed.transactions_committed
    $retries = To-NullableUInt64 $parsed.retries
    $failedValidations = To-NullableUInt64 $parsed.failed_validations
    $lockFailures = To-NullableUInt64 $parsed.lock_failures
    $elapsedSeconds = To-NullableDouble $parsed.elapsed_seconds
    $throughput = To-NullableDouble $parsed.throughput_txn_per_sec
    $avgRtUs = To-NullableDouble $parsed.avg_response_time_us

    $retryPct = $null
    if ($null -ne $committed -and $committed -gt 0 -and $null -ne $retries) {
        $retryPct = [math]::Round((([double]$retries) / [double]$committed) * 100.0, 3)
    }

    return [PSCustomObject]@{
        experiment_type       = $ExperimentType
        workload              = $WorkloadName
        protocol              = $parsed.protocol
        threads               = To-NullableUInt64 $parsed.threads
        hot_prob              = $HotProb
        hotset                = $Hotset
        txn_per_thread        = $TxnPerThread
        committed             = $committed
        retries               = $retries
        retry_pct             = $retryPct
        failed_validations    = $failedValidations
        lock_failures         = $lockFailures
        elapsed_seconds       = $elapsedSeconds
        throughput_txn_s      = $throughput
        avg_response_time_us  = $avgRtUs
        wall_clock_ms         = [math]::Round($sw.Elapsed.TotalMilliseconds, 2)
        db_path               = $dbPath
        log_file              = $logFile
    }
}

# ============================================
# Main
# ============================================
Ensure-Dir $outDir
Ensure-Dir $dbRoot

$results = New-Object System.Collections.Generic.List[object]

# 1) Throughput vs threads at p=0.1 and p=0.7
foreach ($w in $workloads) {
    foreach ($p in $protocols) {
        foreach ($hp in $lowHighContentions) {
            foreach ($t in $threadCounts) {
                $results.Add((Run-OneExperiment `
                    -ExperimentType "throughput_vs_threads" `
                    -WorkloadName $w.Name `
                    -InputPath $w.Input `
                    -WorkloadPath $w.Workload `
                    -Hotset $w.Hotset `
                    -Protocol $p `
                    -Threads $t `
                    -HotProb $hp `
                    -TxnPerThread $txnPerThread))
            }
        }
    }
}

# 2) Retry / throughput / response time vs contention at 8 threads
foreach ($w in $workloads) {
    foreach ($p in $protocols) {
        foreach ($hp in $contentionSweep) {
            $results.Add((Run-OneExperiment `
                -ExperimentType "contention_sweep" `
                -WorkloadName $w.Name `
                -InputPath $w.Input `
                -WorkloadPath $w.Workload `
                -Hotset $w.Hotset `
                -Protocol $p `
                -Threads 8 `
                -HotProb $hp `
                -TxnPerThread $txnPerThread))
        }
    }
}

# 3) Response-time distribution points at 8 threads, p=0.1 / 0.5 / 0.9
foreach ($w in $workloads) {
    foreach ($p in $protocols) {
        foreach ($hp in $rtDistributionContentions) {
            $results.Add((Run-OneExperiment `
                -ExperimentType "rt_distribution" `
                -WorkloadName $w.Name `
                -InputPath $w.Input `
                -WorkloadPath $w.Workload `
                -Hotset $w.Hotset `
                -Protocol $p `
                -Threads 8 `
                -HotProb $hp `
                -TxnPerThread $txnPerThread))
        }
    }
}

$results | Export-Csv -Path $csvPath -NoTypeInformation

Write-Host ""
Write-Host "Done. Results saved to: $csvPath" -ForegroundColor Green
Write-Host "Total runs: $($results.Count)" -ForegroundColor Green