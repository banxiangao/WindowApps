python -c "p='externals.rb';s=open(p).read().replace('fmt/archive/12.0.0.zip','fmt/archive/12.0.0.tar.gz');open(p,'w').write(s)"
call gem install Mxx_ru
call mxxruexternals
cd dev
cmake -S . -B _build -G Ninja -DCMAKE_BUILD_TYPE=Release -DRESTINIO_SAMPLE=OFF -DRESTINIO_BENCHMARK=OFF || exit /b 1
cmake --build _build -- -k 0
