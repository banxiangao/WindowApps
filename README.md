# DLL loads of test runs on native Windows

GitHub Actions workflow that, for each repository in `targets.json`, builds the repository on a `windows-latest` runner,
then runs its tests while [Sysmon](https://learn.microsoft.com/sysinternals/downloads/sysmon) records process creation
and image loads. Only the test command's process tree is kept.

`targets.json` — list of targets:

```json
[{"id": "short-name", "repo": "owner/name", "ref": "", "kind": "dotnet|cmake|custom", "build": "", "test": ""}]
```

`build` / `test` are cmd.exe command lines run in the repository root; when empty, the defaults for `kind` are used
(`dotnet build` / `dotnet test`, or CMake + CTest). `id` names the artifact.

Run: Actions → trace-dll-loads → Run workflow. Each job uploads an artifact `trace-<id>` with

- `summary.json`: build and test exit codes, test counters (TRX / JUnit), traced processes, number of modules per
  category, and each Windows system DLL with the number of traced processes that loaded it
- `dll_loads.csv`: every (process role, process image, loaded module) triple (role: test, test-child or tool) with category, company and signature
- `processes.csv`, `build.log`, `test.log`, test result files

What is recorded is which DLLs the test processes *loaded*, not which functions they called.
