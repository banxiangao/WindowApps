set VCPKG_ROOT=C:\vcpkg
for /f %%b in ('jq -r ".\"builtin-baseline\"" vcpkg.json') do set BASE=%%b
git -C C:\vcpkg fetch -q origin %BASE%
git -C C:\vcpkg checkout -q -f %BASE%
call C:\vcpkg\bootstrap-vcpkg.bat -disableMetrics
cmake --preset release-windows-vs2022 || exit /b 1
cmake --build --preset release-windows-vs2022 || cmake --build build\release-windows-vs2022 --config Release --target dosbox_tests
