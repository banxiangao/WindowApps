cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DMZ_BUILD_TESTS=ON -DMZ_BUILD_UNIT_TESTS=ON -DMZ_FORCE_FETCH_LIBS=ON -DMZ_OPENSSL=OFF || exit /b 1
cmake --build build
