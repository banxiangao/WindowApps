cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DMZ_BUILD_TESTS=ON -DMZ_BUILD_UNIT_TESTS=ON -DMZ_FORCE_FETCH_LIBS=ON -DMZ_OPENSSL=OFF || exit /b 1
cmake --build build
for /r build %%f in (*.dll) do (
  if not "%%~dpf"=="%CD%\build\" copy /y "%%f" build\ >nul
  if not "%%~dpf"=="%CD%\build\test\" copy /y "%%f" build\test\ >nul
)
if not exist build\Testing\Temporary md build\Testing\Temporary
echo x> build\Testing\Temporary\keep.txt
