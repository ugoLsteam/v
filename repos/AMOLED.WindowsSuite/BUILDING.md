# AMOLED.WindowsSuite — build guide

## Requirements

- Windows 11
- Visual Studio 2026 or Visual Studio 2022 with the **Desktop development with C++** workload
- MSVC v143 (VS 2022) or v145 (VS 2026)
- Windows 11 SDK
- WinUI application development components
- NuGet package restore enabled

## Build in Visual Studio

1. Open `repos/AMOLED.WindowsSuite/AMOLED.WindowsSuite.slnx`.
2. In Configuration Manager select **Debug** or **Release** and **x64**.
3. The repository currently includes cached package folders that may contain Git LFS pointer files instead of the original binaries. Before the first build, close Visual Studio, delete `repos/AMOLED.WindowsSuite/packages`, then restore packages from `repos/AMOLED.WindowsSuite/AMOLED.WindowsSuite/packages.config` with NuGet. For example, from the repository root:

   ```powershell
   Remove-Item .\repos\AMOLED.WindowsSuite\packages -Recurse -Force
   nuget restore .\repos\AMOLED.WindowsSuite\AMOLED.WindowsSuite\packages.config -PackagesDirectory .\repos\AMOLED.WindowsSuite\packages
   ```

   Then reopen the solution.
4. Select **Build → Build Solution**.
5. Run the packaged WinUI application from Visual Studio.

If the solution file format is not supported by your Visual Studio installation, open
`repos/AMOLED.WindowsSuite/AMOLED.WindowsSuite/AMOLED.WindowsSuite.vcxproj` directly.

## Current implementation

- AMOLED dark dashboard and page navigation.
- CPU load sampled with `GetSystemTimes`.
- Physical memory usage from `GlobalMemoryStatusEx`.
- Automatic CPU/RAM refresh and process-list selection preservation.
- Process enumeration and working-set readings with Toolhelp and PSAPI.
- Confirmed process termination with a static denylist, Windows critical-process detection, and creation-time checks that reject stale or reused PIDs.
- GPU adapter name and dedicated VRAM capacity via DXGI (not live utilization).
- File and folder browsing with direct path navigation.
- Opening selected files using the Windows shell.
- Links to Windows display and personalization settings.

## Known limitations

- GPU utilization and per-process GPU attribution are not implemented yet.
- File copy, move, rename, and delete operations are not implemented.
- Theme controls currently describe the palette; a persistent theme editor is still pending.
- Build and runtime behavior must be confirmed on a Windows machine. The GitHub workflow
  attempts Debug and Release x64 builds; its result is the authoritative CI signal.
