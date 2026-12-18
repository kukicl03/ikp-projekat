# Pokrenuti iz korena projekta na Windowsu sa engleskim nazivima brojača.
# Za -Heap prvo uključiti praćenje alokacija prema docs/testiranje.md.
param([switch]$Heap)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path 'build/windows/Debug/udp_batch.exe').Path
$root = New-Item -ItemType Directory -Path ("build/receiver-" + (Get-Date -Format yyyyMMdd-HHmmss-fff))
$pause = if ($Heap) { 30 } else { 5 }
$paths = @('\Process(udp_batch)\ID Process', '\Process(udp_batch)\Handle Count',
    '\Process(udp_batch)\Thread Count', '\Process(udp_batch)\Private Bytes',
    '\System\Context Switches/sec')
if ($Heap) {
    $umdh = (Get-Command umdh.exe).Source
    $env:_NT_SYMBOL_PATH = Split-Path $exe
    $env:OANOCACHE = '1'
}
git rev-parse HEAD | Set-Content "$root/revision.txt"
$failed = 0
foreach ($trial in 1..3) {
    $dir = New-Item -ItemType Directory -Path "$root/trial-$trial"
    $log = "$dir/batch.txt"
    $proc = Start-Process -FilePath $exe -ArgumentList "--count 10000 --bytes 64 --pause-seconds $pause" `
        -PassThru -NoNewWindow -RedirectStandardOutput $log -RedirectStandardError "$dir/errors.txt"
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $snaps = @{}
    try {
        while (!$proc.HasExited) {
            if ($clock.Elapsed.TotalSeconds -gt 180) { throw 'Prekoračeno vreme probe' }
            $out = Get-Content $log -Raw
            if (!$out -or $out -notmatch 'snapshot=before') { Start-Sleep -Milliseconds 100; continue }
            $phase = if ($out -match 'snapshot=after') { 'after' }
                     elseif ($clock.Elapsed.TotalSeconds -lt $pause) { 'before' }
                     else { 'transfer' }
            $samples = (Get-Counter -Counter $paths).CounterSamples
            if ($proc.HasExited) { break }
            $v = @{}
            foreach ($item in $samples) { $v[($item.Path -split '\\')[-1]] = [long]$item.CookedValue }
            if ($v['ID Process'] -ne $proc.Id) { throw 'Pogrešan PID brojača' }
            $row = [pscustomobject]@{
                trial=$trial; pid=$proc.Id; phase=$phase; ms=$clock.ElapsedMilliseconds
                handles=$v['Handle Count']; threads=$v['Thread Count']
                private_bytes=$v['Private Bytes']; system_switches_s=$v['Context Switches/sec']
            }
            $row | Export-Csv "$dir/counters.csv" -Append -NoTypeInformation
            if ($phase -ne 'transfer' -and !$snaps[$phase]) {
                if ($Heap) {
                    & $umdh "-p:$($proc.Id)" "-f:$dir/$phase.txt"
                    if ($LASTEXITCODE) { throw "UMDH $phase" }
                }
                $snaps[$phase] = $row
                Write-Output ("sample " + ($row | ConvertTo-Json -Compress))
            }
            if ($phase -eq 'after') { break }
            Start-Sleep -Milliseconds 250
        }
        if (!$proc.WaitForExit(90000)) { throw 'Proces se nije ugasio' }
        Get-Content $log
        if ($proc.ExitCode -ne 0 -or !$snaps.before -or !$snaps.after) { $failed++ }
        if ($Heap -and $snaps.before -and $snaps.after) {
            & $umdh "$dir/before.txt" "$dir/after.txt" | Set-Content "$dir/diff.txt"
            if ($LASTEXITCODE) { throw 'UMDH poređenje nije uspelo' }
            Get-Content "$dir/diff.txt" | Select-String 'Total increase|Total decrease|Total difference'
        }
    } finally {
        if (!$proc.HasExited) { $proc.Kill(); $proc.WaitForExit() }
        $proc.Dispose()
    }
}
if ($failed) { throw "Neuspešnih proba ili nepotpunih uzoraka: $failed" }
