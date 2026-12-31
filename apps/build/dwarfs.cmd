pip install -q markdown-it-py
set PATH=C:\Program Files (x86)\WinFsp\bin;%PATH%
echo C:\Program Files (x86)\WinFsp\bin>>%GITHUB_PATH%
choco install winfsp -y --no-progress
set VCPKG_ROOT=%VCPKG_INSTALLATION_ROOT%
cmake -B build -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static -DWITH_TESTS=ON -DWITH_BENCHMARKS=OFF || exit /b 1
cmake --build build
