git submodule update --init -- ext/googletest ext/libgit2 ext/simpleini ext/tgit ext/zlib ext/pcre2 ext/json
cd ext\libgit2
for %%G in (..\libgit2-*.patch) do git apply --whitespace=nowarn %%G
cd ..\..
msbuild src\TortoiseGit.sln -t:test\UnitTests -m -v:minimal -p:Configuration=Release -p:Platform=x64
rem git.exe for the tests, the same on Windows and Wine
powershell -NoProfile -Command "$a = (Invoke-RestMethod https://api.github.com/repos/git-for-windows/git/releases/latest).assets | ? name -match '^MinGit-[\d.]+-64-bit.zip$'; Invoke-WebRequest $a.browser_download_url -OutFile mingit.zip; Expand-Archive mingit.zip _mingit"
if exist bin\Release64\bin\tests.exe exit /b 0
exit /b 1
