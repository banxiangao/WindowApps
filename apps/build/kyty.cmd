set PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%
vcpkg install glslang[tools,opt]:x64-windows --classic --vcpkg-root=C:\vcpkg
set PATH=C:\vcpkg\installed\x64-windows\tools\glslang;%PATH%
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_PREFIX_PATH="%QT_ROOT_DIR%" || exit /b 1
powershell -NoProfile -Command "$t = ninja -C build -t targets all | Select-String '^(\w+_tests): phony' | %% { $_.Matches[0].Groups[1].Value }; Write-Host $t.Count targets; ninja -C build -k 0 $t"
