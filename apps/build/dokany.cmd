powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build_fstest.ps1 -Configuration Release -CacheDir "%RUNNER_TEMP%\fstest-deps"
