# Builds or tests the target in .\target. Commands come from the environment (BUILD_CMD / TEST_CMD, set per target in
# targets.json); if they are empty, defaults for the target's KIND are used (dotnet, cmake).
# The test command runs from a batch file named dlltrace_root.cmd: its process is the root of the traced process tree.
param([Parameter(Mandatory)][ValidateSet('build', 'test')] [string] $Phase)
$ErrorActionPreference = 'Stop'
$out = $env:OUT
New-Item -ItemType Directory -Force "$out\testresults" | Out-Null
$cmd = if ($Phase -eq 'build') { $env:BUILD_CMD } else { $env:TEST_CMD }
if ($Phase -eq 'test' -and $env:FRIDA -eq '1' -and $env:FRIDA_TEST_CMD) { $cmd = $env:FRIDA_TEST_CMD }   # e.g. all tests in one process
$bd = if ($env:BUILD_DIR) { $env:BUILD_DIR } else { 'build' }
# gtest-exe: TEST_EXE is the file name of the single gtest program, searched in the whole target directory
function Resolve-TestExe { (Get-ChildItem -Path "$env:GITHUB_WORKSPACE\target" -Recurse -File -Filter $env:TEST_EXE | Select-Object -First 1).FullName }
if (-not $cmd) {
    $defaults = @{
        'dotnet:build' = 'dotnet build -c Release'
        'dotnet:test'  = "dotnet test --no-build -c Release --logger trx --results-directory `"$out\testresults`""
        'cmake:build'  = "cmake -S . -B $bd -DBUILD_TESTING=ON && cmake --build $bd --config Release --parallel"
        'cmake:test'   = "ctest --test-dir $bd -C Release --output-on-failure --output-junit `"$out\testresults\ctest.xml`""
    }
    if ($env:KIND -eq 'gtest-exe' -and $Phase -eq 'test') {
        $defaults['gtest-exe:test'] = "`"$(Resolve-TestExe)`" --gtest_output=xml:`"$out\testresults\gtest.xml`""
    }
    $gj = "$env:GITHUB_WORKSPACE\target\global.json"
    if ((Test-Path $gj) -and ((Get-Content $gj -Raw) -match 'Microsoft\.Testing\.Platform')) {
        # Microsoft.Testing.Platform mode rejects VSTest's --logger; the results are read from test.log instead
        $defaults['dotnet:test'] = 'dotnet test --no-build -c Release'
    }
    $cmd = $defaults["$($env:KIND):$Phase"]
    if (-not $cmd) { throw "no $Phase command for kind '$($env:KIND)'" }
}
$name = if ($Phase -eq 'test') { 'dlltrace_root.cmd' } else { 'dlltrace_build.cmd' }
$bat = Join-Path $env:RUNNER_TEMP $name
Set-Content -Path $bat -Encoding ascii -Value "@echo off`r`ncd /d `"$env:GITHUB_WORKSPACE\target`"`r`n$cmd`r`n"
Write-Host "== $Phase command: $cmd"
if ($Phase -eq 'test' -and $env:FRIDA -eq '1') {
    # frida mode: the batch file records the exit code of the test command itself (Frida does not report it)
    Add-Content -Path $bat -Encoding ascii -Value "echo %ERRORLEVEL% > `"$out\test.exitcode.inner`"`r`n"
    & python "$PSScriptRoot\frida_trace.py" "$out\frida_calls.json" -- cmd.exe /d /c $bat 2>&1 | Tee-Object -FilePath "$out\$Phase.log"
} elseif ($Phase -eq 'test' -and $env:DR_HOME) {
    # calls mode: run the test command under DynamoRIO's drcov (child processes followed), one text log per process
    $drlogs = Join-Path $env:RUNNER_TEMP 'drcov'
    New-Item -ItemType Directory -Force $drlogs | Out-Null
    & "$env:DR_HOME\bin64\drrun.exe" -t drcov -dump_text -logdir $drlogs -- cmd.exe /d /c $bat 2>&1 | Tee-Object -FilePath "$out\$Phase.log"
} else {
    & cmd.exe /d /c $bat 2>&1 | Tee-Object -FilePath "$out\$Phase.log"
}
$code = $LASTEXITCODE
if (Test-Path "$out\test.exitcode.inner") { $code = [int]((Get-Content "$out\test.exitcode.inner" -Raw).Trim()) }
Set-Content -Path "$out\$Phase.exitcode" -Value $code
Write-Host "== $Phase exit code $code"
exit $code
