C:\vcpkg\vcpkg.exe install gtest:x64-windows-static-md --classic --vcpkg-root=C:\vcpkg
cmake -S simpleble -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSIMPLEBLE_TEST=ON -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static-md || exit /b 1
cmake --build build
