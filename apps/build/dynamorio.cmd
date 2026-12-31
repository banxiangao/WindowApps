cmake -S . -B build -G Ninja -DDEBUG=ON -DBUILD_TESTS=ON -DBUILD_DOCS=OFF -DCMAKE_ASM_COMPILER=ml64 || exit /b 1
cmake --build build -- -k 0
