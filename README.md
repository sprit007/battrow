<p align="center"><img src="assets/BattRow.png" width="112" alt="BattRow logo"></p>
<h1 align="center">BattRow</h1>
<p align="center">Wireless peripheral battery monitor for Windows.</p>

BattRow is a lightweight native Windows utility that shows the battery percentages of supported wireless peripherals directly on the taskbar, next to the notification area. It has no separate main application window.

<p align="center"><img src="assets/taskbar.png" width="550" alt="Enhanced preview of BattRow beside the Windows notification area, showing keyboard and mouse battery percentages"></p>

<p align="center"><sub>Enhanced image based on a real Windows capture. <a href="assets/taskbar-original.png">Original capture</a></sub></p>

<p align="center">v1.0.0 portable release candidate — Microsoft Defender review pending.</p>

## Supported devices

| Device | Connection | Battery reading |
| --- | --- | --- |
| Kreo Pegasus Wireless | 2.4 GHz USB receiver (248A:FA02, validated collection and firmware) | Voltage-derived percentage |
| AULA F75 | 2.4 GHz USB receiver (3554:FA09, validated collection) | Device-reported percentage |

Either device can be used independently. Unavailable devices are hidden automatically; when both are unavailable the strip is hidden. The distinct Kreo Pegasus Wired model, Bluetooth, USB cable mode, different hardware revisions and other devices are not supported by this release. AULA cable/charging status and certain unavailable readings are not displayed. Shared receiver IDs do not guarantee compatibility.

## Features

- Horizontal taskbar icons and percentages; no tray pinning required.
- Automatic connection and disconnection detection.
- Repositions when notification-area space changes.
- Ten themes, with automatic preference saving.
- Native C++ implementation, one process, no downloaded runtime framework.
- No telemetry, network functionality, administrator requirement or startup registration.
- No device configuration or firmware writes.

## Themes

Choose from ten themes by right-clicking the taskbar strip and selecting **Appearance**. BattRow remembers the last selected theme after restarting.

<p align="center"><img src="assets/themes.png" width="820" alt="Illustrative preview of the ten BattRow themes: White, Mint Green, Arctic Blue, Electric Cyan, Rose Pink, Golden Amber, Lime, Frosted Mint, Cyberpunk, Northern Lights"></p>

## Run

Build on Windows x64 with MSVC C++17 build tools and the Windows SDK, or use the matching portable executable if available from Releases. No installer is required.

Extract the archive and open PowerShell in the source directory:

```powershell
.\build.cmd; if ($LASTEXITCODE -eq 0) { Start-Process .\build\BattRow.exe }
```

Right-click the strip to choose **Appearance**, **Refresh now** or **Exit**. If neither device is connected, the process continues waiting for either supported receiver; to exit from PowerShell:

```powershell
Start-Process .\build\BattRow.exe -ArgumentList '--exit' -Wait
```

Themes are stored locally at `%LOCALAPPDATA%\BattRow\theme.txt`. The executable imports a previous DualBatteryTray preference if necessary. Close previous versions before launching BattRow. A local `horizontal-status.txt` reports placement status and coordinates; it is not sent anywhere.

## Performance and security

Measured on the maintainer's Windows 11 x64 system with both devices attached, using the v1.0.0 candidate before the final logo update: approximately 17.3 MB working set, 2.7 MB private memory and 0.31% of one logical CPU core over a 60-second sample. Results vary by machine and workload.

The later v0.11.4 Process Monitor review recorded 2,551 filtered events, with zero observed TCP/UDP events, zero observed child process creations and no unexplained write-related activity in the reviewed summaries. See the [security audit](docs/SECURITY-AUDIT.md) for the tested checksum, method and limitations.

### v1.0.0 release candidate scans

Results observed on December 28, 2026:

| Artifact | VirusTotal detection count |
| --- | --- |
| [BattRow.exe](https://www.virustotal.com/gui/file/4f9ef485f62f04d86928a5ce3adf68ec3a65474751b76b72a0fed78d3ef4efa2) | 1/70 (Microsoft Defender: `Program:Win32/Wacapew.C!ml`) |
| [Portable ZIP](https://www.virustotal.com/gui/file/de22988b53e01d03e81d293e8909eaa8a684c396f6e86bef248b7dc85cf52176) | 0/66 (archive itself) |

The ZIP's bundled executable has the same SHA-256 and the same 1/70 detection. A suspected false-positive report has been submitted to Microsoft; its determination is pending. Public binary release is pending that review. The final executable's limited personal-information pattern scan returned no matches. See the [security audit](docs/SECURITY-AUDIT.md) for exact checksums, scope and limitations. Antivirus results may change over time and do not guarantee safety.

## Compatibility and limitations

Tested on the maintainer's Windows 11 x64 system with the named receivers. Other hardware, taskbar configurations and Windows builds have not been validated. If taskbar space is unavailable the strip may be hidden. Do not use other applications that simultaneously query the same vendor HID collection.

The Pegasus percentage is estimated from reported voltage; it is not a calibrated measurement of remaining capacity. The AULA percentage is reported by the keyboard. Neither is a battery-health measurement.

For more information, see the [technical details and test instructions](docs/TECHNICAL.md), [security review](docs/SECURITY-AUDIT.md), and [source attribution](SOURCES.md).

## License and credits

GPL-3.0-only. See [LICENSE.txt](LICENSE.txt) and [SOURCES.md](SOURCES.md).

Thanks to the maintainers and contributors of [Wireless-Device-Battery-Monitor](https://github.com/krisgfx9/Wireless-Device-Battery-Monitor) for the AULA protocol reference and placement inspiration, and to [Pegasus Control](https://github.com/sprit007/pegasus-control) for the Pegasus protocol and interpolation.

Independent project; not affiliated with Kreo, AULA or the upstream projects.
