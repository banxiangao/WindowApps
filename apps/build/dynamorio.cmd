cmake -S . -B build -G Ninja -DDEBUG=ON -DBUILD_TESTS=ON -DBUILD_DOCS=OFF || exit /b 1
cmake --build build -- -k 0
