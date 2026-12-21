# Packs what is needed to run the target's tests elsewhere (under Wine on Linux) into $OUT\bundle\tests.zip:
#   cmake:  the build directory without intermediate files, the source tests\ directory (test data),
#           and ctest's test list with commands and working directories (ctest_tests.json)
#   dotnet: the bin\Release output directories of the test projects (directories whose path contains "test"),
#           and the list of test assemblies and app hosts found there (dotnet_tests.txt)
# Paths in the lists are relative to the target directory.
$ErrorActionPreference = 'Stop'
$t = "$env:GITHUB_WORKSPACE\target"
$b = "$env:OUT\bundle"
$stage = "$env:RUNNER_TEMP\bundle"
New-Item -ItemType Directory -Force $b, $stage | Out-Null
Set-Location $t
$bd = if ($env:BUILD_DIR) { $env:BUILD_DIR } else { 'build' }
if ($env:KIND -eq 'gtest-exe') {
    # the gtest program and everything next to it (DLLs, data); gtest_exe.txt: its path relative to the target
    $exe = Get-ChildItem -Path $t -Recurse -File -Filter $env:TEST_EXE | Select-Object -First 1
    $dir = $exe.DirectoryName.Substring($t.Length + 1)
    New-Item -ItemType Directory -Force "$stage\$dir" | Out-Null
    Copy-Item -Recurse "$t\$dir\*" "$stage\$dir" -Exclude '*.obj', '*.pdb', '*.ilk', '*.lib', '*.exp', '*.iobj', '*.ipdb'
    Set-Content -Encoding utf8 "$stage\gtest_exe.txt" -Value $exe.FullName.Substring($t.Length + 1)
} elseif ($env:KIND -eq 'cmake') {
    ctest --test-dir $bd -C Release --show-only=json-v1 | Set-Content -Encoding utf8 "$stage\ctest_tests.json"
    $skip = @('.obj', '.pdb', '.ilk', '.lib', '.exp', '.iobj', '.ipdb', '.tlog', '.pch', '.idb')
    Get-ChildItem -Recurse -File $bd | Where-Object { $skip -notcontains $_.Extension.ToLower() } | ForEach-Object {
        $rel = $_.FullName.Substring($t.Length + 1)
        New-Item -ItemType Directory -Force (Split-Path "$stage\$rel") | Out-Null
        Copy-Item $_.FullName "$stage\$rel"
    }
    if (Test-Path tests) { Copy-Item -Recurse tests "$stage\tests" }
} else {
    $dirs = Get-ChildItem -Recurse -Directory -Filter Release | Where-Object {
        $_.FullName -match '\\bin\\' -and $_.FullName.Substring($t.Length) -match '(?i)test' }
    $list = @()
    foreach ($d in $dirs) {
        $rel = $d.FullName.Substring($t.Length + 1)
        Copy-Item -Recurse $d.FullName "$stage\$rel" -Force
        $list += Get-ChildItem -Recurse -File $d.FullName -Include '*test*.dll', '*test*.exe' |
            Where-Object { $_.Name -notmatch '(?i)^(microsoft|xunit|nunit|mstest|testhost|coverlet|moq|fluentassertions|tunit)' -and
                           $_.Name -notmatch '(?i)\.resources\.dll$' } |
            ForEach-Object { $_.FullName.Substring($t.Length + 1) }
    }
    $list | Sort-Object -Unique | Set-Content -Encoding utf8 "$stage\dotnet_tests.txt"
    Copy-Item -ErrorAction SilentlyContinue global.json "$stage\global.json"
}
Set-Content -Encoding utf8 "$stage\test_command.txt" -Value $env:TEST_CMD
Compress-Archive -Path "$stage\*" -DestinationPath "$b\tests.zip" -CompressionLevel Optimal -Force
Write-Host "bundle: $((Get-Item "$b\tests.zip").Length) bytes"
