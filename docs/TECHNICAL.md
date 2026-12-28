# Technical documentation

BattRow uses native Win32 APIs, two independent battery polling workers and a Windows message loop. It has no separate main window, background service, network client, analytics or external GUI framework.

## Device communication

| Device | USB receiver | HID interface |
| --- | --- | --- |
| Kreo Pegasus Wireless | 248A:FA02 | Usage page 0001, usage 0000, 33-byte input/output reports |
| AULA F75 | 3554:FA09 | Collection 01, usage page FF02 or FF04, usage 0002, 20-byte input/output reports |

The mouse percentage uses the voltage interpolation algorithm from Pegasus Control. Values below 3.2 V are unavailable. The keyboard percentage comes from a checksum-valid device report with on-battery status (0x01); values outside 1–100% and charging/cable responses are rejected.

Receiver IDs may be shared by other models. BattRow checks the HID collection before communicating and skips ambiguous receiver matches. Other hardware revisions have not been validated.

The application sends battery/status request reports to the receivers. These exchanges include USB output reports, but do not change device settings or firmware. Close other utilities that query the same HID collection concurrently.

## Device presence and taskbar placement

Each device is polled independently at a 2.5-second interval, with a retry for the keyboard status request. Two failed polls hide a device; a missing or ambiguous receiver is hidden at the next scan. A valid reply restores the display. BattRow keeps running when neither device is available.

The display uses a layered taskbar child window, with an alternative layered popup when necessary. It locates available space beside the primary taskbar notification area using window geometry and Windows UI Automation. No Explorer code injection or shell file modification is required.

Legacy tray geometry is checked every 250 ms, with a 250 ms stability check. UI Automation placement requires two agreeing scans at a 750 ms interval. The display retains its last safe position during overflow flyouts, repositions as available space changes and hides when no suitable space is available.

## Appearance and local files

The default theme is White. Mint Green uses amber at 21–40% and red at 20% or below; other themes use fixed color palettes.

- `%LOCALAPPDATA%\BattRow\theme.txt`: selected theme, saved atomically. An existing DualBatteryTray theme preference is imported if necessary.
- `horizontal-status.txt`: local taskbar placement diagnostics in the working directory.
- `receiver-probe.txt` and `battery-check.txt`: diagnostic reports created only when the corresponding command is requested. Receiver metadata excludes serial numbers and full HID paths.

## Build from source

Install MSVC x64 C++17 build tools and the Windows SDK. From the source directory, run:

```powershell
.\build.cmd
```

The build script locates the installed toolchain, runs unit tests and builds `build\BattRow.exe` with the application resources.

## Diagnostics

The following commands use the executable built from source. For the portable distribution, replace `.\build\BattRow.exe` with `.\BattRow.exe`.

**Inspect receiver metadata**

```powershell
Start-Process .\build\BattRow.exe -ArgumentList '--probe' -Wait; Get-Content .\receiver-probe.txt
```

Connect the intended 2.4 GHz receiver(s) and check that each connected device has exactly one selected candidate. This command does not send battery requests.

**Request battery readings**

```powershell
Start-Process .\build\BattRow.exe -ArgumentList '--once' -Wait; Get-Content .\battery-check.txt
```

Wake the devices before running this command. Close competing device utilities first.

**Launch**

```powershell
Start-Process .\build\BattRow.exe
```

**Exit when the display is hidden**

```powershell
Start-Process .\build\BattRow.exe -ArgumentList '--exit' -Wait
```

**Choose a theme from PowerShell**

```powershell
Start-Process .\build\BattRow.exe -ArgumentList '--theme=northern-lights'
```

Supported keys: `white`, `mint`, `arctic-blue`, `electric-cyan`, `rose-pink`, `golden-amber`, `lime`, `frosted-mint`, `cyberpunk`, `northern-lights`.

## Testing and troubleshooting

- Switch each device off and on, or disconnect and reconnect its receiver. Allow several seconds for the battery polling cycle.
- Open and close the notification area overflow menu and start or stop microphone use. The battery display should remain visible where space permits and follow changes in available taskbar space.
- Select a theme, exit and reopen BattRow to check preference persistence.
- If the display disappears unexpectedly, inspect `horizontal-status.txt` in the working directory.

To inspect process resource usage:

```powershell
Get-Process BattRow | Select-Object ProcessName,CPU,Handles,@{N='Threads';E={$_.Threads.Count}},@{N='RAM_MB';E={[math]::Round($_.WorkingSet64/1MB,2)}},@{N='Private_MB';E={[math]::Round($_.PrivateMemorySize64/1MB,2)}}
```

Repeat after 60 seconds. CPU is cumulative processor time in seconds, not instantaneous utilization.

See [security and performance tests](SECURITY-AUDIT.md) for recorded results and [source attribution](../SOURCES.md) for protocol references.
