cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DLIBIPC_BUILD_TESTS=ON || exit /b 1
cmake --build build
