msbuild build\VStudio\testing\winfsp-tests.vcxproj -p:SolutionDir=%CD%\build\VStudio\ -p:Configuration=Release -p:Platform=x64 -p:MyTargetPlatformVersion=10.0.26100.0 -m -v:minimal
dir build\VStudio\build\Release
