# Benchmarks the installed build on the phone with no one at the controls: starts the game, lets the scripted pad
# (pads/mission.txt) go from the title through the menus into the campaign mission, waits for gameplay, then records
# GPU pass timings (user/gpu_times) and frame rates for a while and summarises them. The scripted pad file is removed
# again once the game has read it, so the next launch by hand is a normal one.
#   tools/bench.ps1 [-Name bench] [-Seconds 60] [-Profile] [-Install] [-Set no_state_skip,...] [-Clear rt32,...]
#   -Install   installs the release APK first (android/app/build/outputs/apk/release)
#   -Set       user/ switches to create for this run (removed again afterwards); -Clear: switches to remove
#   -Profile   also records 60 s of simpleperf (call graphs) once in gameplay
#   -Look      pad moves once in gameplay, ';'-separated, 2 s apart (default: look up from the ground; '' for none)
# Results: out/runs/<Name>/ (log, screen.png, perf reports).
param([string]$Name = 'bench', [int]$Seconds = 60, [switch]$Profile, [switch]$Install, [string[]]$Set = @(),
      [string[]]$Clear = @(), [int]$Timeout = 300, [string]$Look = 'RY=1 600')
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot\env.ps1"
$Pkg = 'com.lscardinali.bf2mc'
$Out = "$Root\out\runs\$Name"
New-Item -ItemType Directory -Force $Out | Out-Null
function Get-AdbOutput([string]$cmd) { "$(adb shell $cmd)".Trim() }

if ($Install) {
    adb install -r "$Root\android\app\build\outputs\apk\release\app-release.apk"
    if ($LASTEXITCODE) { throw "install failed" }
}
adb shell "am force-stop $Pkg"
$GameDir = Get-AdbOutput "run-as $Pkg cat files/user/game_dir 2>/dev/null"
$Logs = if ($GameDir -and $GameDir -notmatch "/data/(data|user/0)/$Pkg") { "$GameDir/logs" } else { "/data/data/$Pkg/files/user/logs" }
$before = Get-AdbOutput "ls -t $Logs/*.log 2>/dev/null | head -1"

# switches for this run, and the scripted pad
$switches = @('gpu_times') + $Set
foreach ($s in $switches) { adb shell "run-as $Pkg touch files/user/$s" }
foreach ($s in $Clear) { adb shell "run-as $Pkg rm -f files/user/$s" }
adb push -q "$Root\pads\mission.txt" /data/local/tmp/bf2mc_script.txt
adb shell "run-as $Pkg cp /data/local/tmp/bf2mc_script.txt files/user/script.txt"
adb shell "am start -n $Pkg/.MainActivity" | Out-Null
Write-Host "started; waiting for the mission (scripted pad)..."

# the new log, then gameplay: a frame line with 1000+ draws
$log = ''
$start = Get-Date
while (((Get-Date) - $start).TotalSeconds -lt $Timeout) {
    Start-Sleep 5
    $log = Get-AdbOutput "ls -t $Logs/*.log 2>/dev/null | head -1"
    if (-not $log -or $log -eq $before) { continue }
    $draws = Get-AdbOutput "grep -o '[0-9]* draws (' $log | tail -1"
    if ($draws -match '^(\d+)' -and [int]$Matches[1] -ge 1000) { break }
}
if (-not $log -or $log -eq $before) {
    adb shell "run-as $Pkg rm -f files/user/script.txt"
    throw "no new log after $Timeout s"
}
# The player spawns looking at the ground: look up at the buildings (a heavy, repeatable view). The scripted pad re-reads
# its file when it grows; its times count from about the launch.
if ($Look) {
    Start-Sleep 3
    $t = [int]((Get-Date) - $start).TotalSeconds + 2
    foreach ($step in $Look -split ';') {
        adb shell "run-as $Pkg sh -c 'echo $t $($step.Trim()) >> files/user/script.txt'"
        $t += 2
    }
    Start-Sleep ($t - [int]((Get-Date) - $start).TotalSeconds + 2)
}
# read at launch: gone now so a launch by hand isn't scripted
adb shell "run-as $Pkg rm -f files/user/script.txt"
Write-Host ("in gameplay after {0:N0} s; recording {1} s" -f ((Get-Date) - $start).TotalSeconds, $Seconds)
$mark = [int](Get-AdbOutput "grep -c 'gpu frame' $log")

if ($Profile) {
    adb shell "simpleperf record --app $Pkg -e cpu-clock -f 1000 --call-graph fp --duration $Seconds -o /data/local/tmp/perf.data 2>&1 | tail -1"
    adb shell "simpleperf report -i /data/local/tmp/perf.data --sort tid,comm 2>/dev/null" > "$Out\threads.txt"
    adb shell "simpleperf report -i /data/local/tmp/perf.data --sort tid,dso,symbol --percent-limit 0.3 2>/dev/null" > "$Out\symbols.txt"
} else {
    Start-Sleep $Seconds
}
adb shell "screencap -p /data/local/tmp/bf2mc_screen.png"; adb pull -q /data/local/tmp/bf2mc_screen.png "$Out\screen.png"
adb pull -q $log "$Out\log.txt"
foreach ($s in $Set) { adb shell "run-as $Pkg rm -f files/user/$s" }

# summary of the recorded part: GPU frames (main pass = the 1280x720 pass with the most draws) and frame rates
$lines = Get-Content "$Out\log.txt"
$gpu = @($lines | Where-Object { $_ -match 'gpu frame' -and $_ -notmatch 'without ps' } | Select-Object -Skip $mark)
$per = @(); $tot = @(); $dr = @()
foreach ($l in $gpu) {
    if ($l -notmatch 'total ([\d.]+) ms') { continue }
    $t = [double]$Matches[1]
    $best = $null
    foreach ($m in [regex]::Matches($l, '1280x720zf3 (\d+)d ([\d.]+)ms')) {
        $d = [int]$m.Groups[1].Value
        if (-not $best -or $d -gt $best[0]) { $best = @($d, [double]$m.Groups[2].Value) }
    }
    if ($best -and $best[0] -ge 500) { $per += $best[1] / $best[0] * 1000; $tot += $t; $dr += $best[0] }
}
$fps = @($lines | Where-Object { $_ -match 'bf2native: frame \d+: ([\d.]+) fps.* (\d+) draws' } | Select-Object -Last ([math]::Max(1, [int]($Seconds / 5))) |
         ForEach-Object { if ($_ -match ': ([\d.]+) fps, (\d+) ms/frame of it waiting.* (\d+) draws') { [pscustomobject]@{fps = [double]$Matches[1]; wait = [int]$Matches[2]; draws = [int]$Matches[3]} } })
function Median($a) { if (-not $a.Count) { return 'n/a' }; $s = $a | Sort-Object; '{0:N2}' -f $s[[int]($s.Count / 2)] }
"{0}: {1} GPU frames; main pass {2} ms per 1000 draws (avg {3} draws), GPU frame {4} ms; {5} fps, {6} ms/frame waiting on the GPU (medians)" -f `
    $Name, $per.Count, (Median $per), $(if ($dr.Count) { [int](($dr | Measure-Object -Average).Average) } else { 0 }), (Median $tot),
    (Median @($fps | ForEach-Object fps)), (Median @($fps | ForEach-Object wait)) | Tee-Object "$Out\summary.txt"
