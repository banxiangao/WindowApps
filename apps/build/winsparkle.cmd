nuget restore WinSparkle.sln
msbuild -m -v:minimal -t:Build -p:Configuration=Release -p:Platform=x64 -p:EnableASAN=false WinSparkle.sln
