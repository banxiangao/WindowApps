msbuild OpenConsole.slnx -t:Restore -p:Platform=x64 -p:Configuration=Release -v:minimal -m
nuget restore dep\nuget\packages.config
msbuild OpenConsole.slnx -p:Platform=x64 -p:Configuration=Release -v:minimal -m
