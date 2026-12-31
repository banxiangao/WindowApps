pip install -q -r requirements.txt uv
set VCPKG_ROOT=%CD%\tools\vcpkg
call tools\vcpkg\bootstrap-vcpkg.bat -disableMetrics
call build-sln.bat x64 Release
