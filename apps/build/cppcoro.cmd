rem the project's own build tool needs Python 2; these are the same sources and settings
md build
cl /nologo /MP /std:c++17 /await /EHsc /MD /O2 /DCPPCORO_RELEASE_OPTIMISED=1 /Iinclude /Fobuild\ lib\*.cpp test\*.cpp /Febuild\cppcoro_tests.exe /link ws2_32.lib mswsock.lib synchronization.lib
