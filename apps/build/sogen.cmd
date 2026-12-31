set LDFLAGS=/DELAYLOAD:WinHvPlatform.dll delayimp.lib
cmake --preset=release -DSOGEN_ENABLE_RUST_CODE=OFF || exit /b 1
cmake --build --preset=release -- -k 0
