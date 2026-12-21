# start:  installs Sysmon with sysmon.xml (process creation, process end, image loads of every process) on an empty log.
# export: writes the events as XML (out\sysmon_events.xml) for summarize.py.
param([Parameter(Mandatory)][ValidateSet('start', 'export')] [string] $Action)
$ErrorActionPreference = 'Stop'
$dir = Join-Path $env:RUNNER_TEMP 'sysmon'
$log = 'Microsoft-Windows-Sysmon/Operational'
if ($Action -eq 'start') {
    New-Item -ItemType Directory -Force $dir | Out-Null
    Invoke-WebRequest https://download.sysinternals.com/files/Sysmon.zip -OutFile "$dir\Sysmon.zip"
    Expand-Archive "$dir\Sysmon.zip" $dir -Force
    & "$dir\Sysmon64.exe" -accepteula -i (Join-Path $PSScriptRoot '..\sysmon.xml')
    if ($LASTEXITCODE) { throw "Sysmon install failed ($LASTEXITCODE)" }
    wevtutil sl $log /ms:4294967296      # 4 GB, so that a long test run does not overwrite its first events
    wevtutil cl $log
    Start-Sleep -Seconds 5
} else {
    New-Item -ItemType Directory -Force $env:OUT | Out-Null
    $evtx = Join-Path $env:RUNNER_TEMP 'sysmon.evtx'
    wevtutil epl $log $evtx
    $xml = Join-Path $env:OUT 'sysmon_events.xml'
    & cmd.exe /d /c "wevtutil qe `"$evtx`" /lf:true /f:xml > `"$xml`""     # redirect in cmd: the file can be large
    Write-Host "exported $((Get-Item $evtx).Length) bytes of events"
}
