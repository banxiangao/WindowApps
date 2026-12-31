set VCPKG_ROOT=C:\vcpkg
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -DCMAKE_PREFIX_PATH="%QT_ROOT_DIR%" -DWITH_TESTS=ON -DKPXC_FEATURE_DOCS=OFF || exit /b 1
cmake --build build -- -k 0
rem the Qt libraries next to the tests
windeployqt --release --no-translations build\src\KeePassXC.exe --dir build\tests
for %%d in (Test Concurrent) do copy "%QT_ROOT_DIR%\bin\Qt6%%d.dll" build\tests\
for /r build\vcpkg_installed\x64-windows\bin %%f in (*.dll) do copy "%%f" build\tests\ >nul
exit /b 0
