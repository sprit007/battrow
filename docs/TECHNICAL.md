# BattRow — technical details

A lightweight Windows x64 horizontal taskbar battery monitor for **Kreo Pegasus Wireless** and **AULA F75**, with their physical USB 2.4 GHz receivers. No separate application window, GUI toolkit, telemetry, network access, Bluetooth, HID keyboard input monitoring, settings changes, background services or startup registration. The application only sends the two documented battery/status queries to selected vendor HID collections. No administrator access expected.

The only display is the horizontal taskbar strip. The ten selected themes are White (default), Mint Green, Arctic Blue, Electric Cyan, Rose Pink, Golden Amber, Lime, Frosted Mint, Cyberpunk and Northern Lights. All use the approved outline icons, native Segoe UI font, dimensions and spacing. Mint Green retains the original battery-dependent amber (#FFCE63 at 21–40%) and red (#FF7979 at 20% or below) colors; the other themes use fixed colors. Right-click anywhere within the strip for Appearance, Refresh now and Exit. No notification-area icons are created or needed; no caret dragging or pinning. No registry edits or Explorer modifications. The strip uses the visible primary horizontal taskbar and its notification-area geometry, with UI Automation to find free space and to locate newer taskbars that omit a usable legacy tray rectangle. A geometry fallback can be used if the real legacy tray anchor is available but UIA is unavailable; verify the strip is not overlapping other controls. If no safe location is available, the strip is hidden and placement is retried. A hidden or genuinely fullscreen-covered taskbar hides the strip; merely opening the caret/Explorer flyout does not invalidate the accepted location. The primary display is now a layered child of the actual Explorer taskbar, so it uses the taskbar’s own window ordering. An ownerless layered popup is the alternative composition path, with actual hit-testing used to detect when Explorer covers an otherwise visible strip and retry the alternative. A confirmed location is retained during shell flyouts, but a stable change in notification-area width (for example a microphone icon appearing or disappearing) triggers a fresh placement. The old safe strip remains visible during the search. Legacy tray geometry is sampled every 250 ms and confirmed after 250 ms of stability. Rightward movement into newly released tray space is applied directly when the old strip was adjacent to the notification area. Other moves use asynchronous placement; UIA-only taskbars require two agreeing scans with a 750 ms rescan interval. A missing legacy anchor expires after 750 ms. Explorer retaining focus does not freeze geometry; actual visible, uncloaked overflow flyouts do. Geometry is checked every 250 ms; unchanged surfaces retain the original 750 ms promotion and repair cadence without repainting. Repositioning waits until an actual overflow flyout has closed; an occupied position is not used. The full strip has a near-invisible nonzero alpha floor to receive right-clicks between glyphs. The right-click menu has a temporary, activatable transparent menu owner and layout refresh is paused while the menu is open. The status file now reports attachment mode and actual hit-test results (0–3 sample points), measured/accepted tray anchor and overflow freeze state. These Windows-specific behaviors require target-PC testing.

A device appears only when it returns a valid battery reading. Two failed polls hide it, a missing or ambiguous receiver hides it at the next scan and a successful poll restores it. Either device can be used independently, and the entire strip disappears when both devices are absent. Battery protocol and receiver polling are unchanged, including the independent 2.5-second sleeping workers. No more frequent battery polling is introduced. The keyboard's status query retries once. The widget does not write hardware settings. If neither device is present or the strip is inaccessible, run `Start-Process .\build\BattRow.exe -ArgumentList '--exit' -Wait` to exit the running program. `--mint` or `--white` selects the corresponding theme, also when an instance is running. The selected theme is saved immediately in `%LOCALAPPDATA%\BattRow\theme.txt` using an atomic replacement. It survives exiting, restarting and extracting a new version. On the first launch after upgrading from DualBatteryTray, the previous preference in `%LOCALAPPDATA%\DualBatteryTray\theme.txt` is imported if the new preference is not present. Exit the old version before starting BattRow. If the file is absent or invalid, White is the default. No registry changes. Alternatively, use `--theme=<key>` with one of: white, mint, arctic-blue, electric-cyan, rose-pink, golden-amber, lime, frosted-mint, cyberpunk, northern-lights. See horizontal-status.txt in the working directory for placement state and coordinates only. 

The executable includes the original BattRow keyboard, battery and mouse logo on a rounded dark background, at ten Windows icon resolutions (16–256 pixels). The source artwork and simplified small-size artwork are included in assets/. The taskbar strip artwork remains unchanged.

## Accuracy and scope
- Pegasus Wireless battery: the original Pegasus Control fine-grained interpolation algorithm (src/research.rs, interpolated_percent), with exactly the same voltage anchors, integer rounding and below-range handling. The horizontal strip displays the percentage with no extra label. This is a voltage-derived estimate rather than a direct measured state-of-charge report. Values below 3.2 V are unavailable rather than extrapolated. The status query uses the known 248A:FA02 2.4 GHz receiver interface and rejects the known wired/receiver-only placeholders and mismatched response/checksum.
- AULA F75: percentage from the keyboard report, not an estimate. AULA receiver 3554:FA09, USB collection 01, vendor usage page FF02 or FF04, usage 2, 20-byte input/output. The prototype accepts only checksum-valid replies with on-battery status 0x01, no cable/charging readings. Other revisions, especially FA08, are not queried by default. Probe before enabling broader support.
- The displayed mouse value is voltage-derived and the keyboard value is firmware-reported; neither establishes calibrated capacity. No claim of measuring battery health/degradation.
- These receiver IDs are shared with some other devices, so the exact physical association must be confirmed on your PC. If more than one candidate of a kind is found, no query is sent for that kind. Do not use on unrelated receivers.
- Do not run Pegasus Control or the original device utilities during initial tests: they may compete for the same vendor HID responses. No firmware or device configuration writes.
- See SECURITY-AUDIT.md for the earlier Windows resource-usage measurement and its scope. The native Win32 implementation uses two independent sleeping workers and a message loop in one process, no dependency downloads or runtime frameworks.

## Build and test (Windows x64)
Requires existing MSVC x64 C++ build tools and Windows SDK (usually already present if you used the Rust MSVC toolchain). The script locates them with vswhere.

Extract the ZIP, open PowerShell in this folder and run:
```powershell
.\build.cmd
```
The script runs protocol unit tests and compiles the Windows icon and version resources before building `build\BattRow.exe`. No installer. This package is source, not a precompiled release: the Windows executable must be built and tested on a Windows PC.

### 1. Confirm receiver identities — no report writes
Disconnect any device data cables, switch both devices to 2.4 GHz, plug in both receivers, close official utilities/Pegasus Control.
```powershell
Start-Process .\build\BattRow.exe -ArgumentList '--probe' -Wait; Get-Content .\receiver-probe.txt
```
With both receivers attached, the expected selected mouse and keyboard count is one each. With just one, only that receiver should have one candidate. This examines only receiver family metadata, not keystrokes or mouse movements. Report excludes serial numbers and full HID paths. If a count is zero for a connected receiver or more than one, stop and send the output for review.

### 2. One read-only status exchange
If probe matches the connected device(s), wake them by moving the mouse and pressing an ordinary key, then run:
```powershell
Start-Process .\build\BattRow.exe -ArgumentList '--once' -Wait; Get-Content .\battery-check.txt
```
Compare both levels with previously observed official utility levels (do not run simultaneously). If one is unavailable, send the output; no guessed fallback protocols are used.

### 3. Horizontal strip test
```powershell
Start-Process .\build\BattRow.exe
```
Both devices should appear directly on the taskbar with percentages to their right. Open and close the Windows caret menu repeatedly, including leaving it open for over ten seconds. The strip should remain visible and return above the taskbar if Explorer changes z-order. Right-click the visible keyboard, mouse or percentage and choose any of the ten themes. Select a non-white theme, exit, relaunch without arguments and confirm the same theme and menu checkmark are restored. Repeat with one of the two-tone themes. Start and stop microphone use, then verify the strip moves toward or away from the caret automatically after the tray stabilizes. Test unplugging and reconnecting each receiver and switching each device off/on. Allow 5–10 seconds; disconnected devices should not have placeholder symbols. If both disappear, the process remains available to rediscover them. Verify Exit removes the strip. If placement fails or the strip disappears unexpectedly, run `Get-Content .\horizontal-status.txt` from the project folder. No tray icons or pinning are used in this version.

### 4. Memory test
After both strip readings have updated and the tool is idle:
```powershell
Get-Process BattRow | Select-Object ProcessName,CPU,@{N='WorkingSetMB';E={[math]::Round($_.WorkingSet64/1MB,2)}},@{N='PrivateMB';E={[math]::Round($_.PrivateMemorySize64/1MB,2)}}
```
Repeat after one minute. CPU is accumulated seconds, not instantaneous utilization. No autostart until hardware validation passes.

## License
GPL-3.0. See [LICENSE.txt](../LICENSE.txt) and [SOURCES.md](../SOURCES.md).
