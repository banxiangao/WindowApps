set PATH=%PATH%;C:\Program Files\Git\usr\bin
call gem install Mxx_ru
call mxxruexternals
cd dev
cmake -S . -B _build -G Ninja -DCMAKE_BUILD_TYPE=Release -DRESTINIO_SAMPLE=OFF -DRESTINIO_BENCHMARK=OFF || exit /b 1
cmake --build _build -- -k 0
