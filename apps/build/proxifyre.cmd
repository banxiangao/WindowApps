C:\vcpkg\vcpkg.exe integrate install
C:\vcpkg\vcpkg.exe install ms-gsl:x64-windows --classic --vcpkg-root=C:\vcpkg
msbuild netlib-tests\netlib-tests.vcxproj -t:Restore -p:RestorePackagesConfig=true "-p:SolutionDir=%CD%\\" -p:Platform=x64 -v:minimal
msbuild socksify.sln -t:netlib-tests -m -v:minimal -p:Configuration=Release -p:Platform=x64
