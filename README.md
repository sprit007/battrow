<p align="center"><img src="assets/BattRow.png" width="112" alt="BattRow logo"></p>
<h1 align="center">BattRow</h1>

BattRow is a lightweight Windows utility that displays the battery percentages of supported wireless mice and keyboards directly on the taskbar. No separate application window, installer or tray icon pinning is required.

<p align="center"><img src="assets/taskbar.png" width="550" alt="BattRow on the Windows taskbar"></p>

## Supported devices

| Device | Connection |
| --- | --- |
| Kreo Pegasus Wireless | 2.4 GHz USB receiver |
| AULA F75 | 2.4 GHz USB receiver |

You can use either device on its own or both together. Bluetooth, USB cable mode and the separate Kreo Pegasus Wired model are not supported.

## Features

- Battery icons and percentages next to the Windows notification area.
- Automatic detection of connected and disconnected devices.
- Automatic repositioning as taskbar space changes.
- Ten themes with saved preferences.
- Lightweight native C++ implementation.
- Works offline without administrator access.
- No changes to device settings or firmware.

## Themes

Right-click BattRow on the taskbar and select **Appearance** to change the theme. Your selection is saved automatically.

<p align="center"><img src="assets/themes.png" width="820" alt="BattRow themes"></p>

## Download and use

Download the portable Windows x64 release from the [Releases page](https://github.com/sprit007/battrow/releases).

1. Extract the portable ZIP.
2. Run `BattRow.exe`.
3. Connect a supported device using its 2.4 GHz receiver.

Right-click the battery display to change the theme, refresh the readings or exit. If both devices are disconnected, the display is hidden until a supported device reconnects.

## Performance

A 60-second test of a v1.0.0 pre-release build on Windows 11 x64 with both devices connected produced the following results:

| Metric | Result |
| --- | --- |
| Working set | ~17.3 MB |
| Private memory | ~2.7 MB |
| CPU usage | ~0.31% of one logical core |

Actual usage may vary.

## Security

BattRow uses local USB communication to retrieve battery information. It does not require an internet connection or include telemetry.

| File | VirusTotal detections |
| --- | --- |
| [BattRow.exe](https://www.virustotal.com/gui/file/4f9ef485f62f04d86928a5ce3adf68ec3a65474751b76b72a0fed78d3ef4efa2) | **0/68** |
| [Portable ZIP](https://www.virustotal.com/gui/file/4a5cff298bbc3249544370434c19d3666f2dd7bac906adf6a3783403494044c5) | **0/68** |

Results as of December 30, 2026. Microsoft removed its initial false-positive detection.

[Security and performance tests](docs/SECURITY-AUDIT.md)

## Compatibility

Tested on Windows 11 x64 with the supported 2.4 GHz receivers. Other Windows versions, device revisions and taskbar configurations have not been validated. If there is insufficient space on the taskbar, BattRow hides its display.

The Pegasus battery percentage is estimated from the reported voltage. The AULA F75 reports its percentage directly; readings are unavailable in some charging or cable states. Avoid running other utilities that query the same receiver at the same time.

## Build from source

Requires MSVC x64 C++17 build tools and the Windows SDK.

Open PowerShell in the source directory and build:

```powershell
.\build.cmd
```

After the build succeeds, launch BattRow:

```powershell
Start-Process .\build\BattRow.exe
```

See the [technical documentation](docs/TECHNICAL.md) for troubleshooting.

## License

Copyright © 2026 sprit007 (original BattRow contributions).

BattRow is licensed under [GNU GPL version 3 only](LICENSE.txt) (GPL-3.0-only).

See [source attribution](SOURCES.md) for upstream contributions and licensing information. Source code and SHA-256 checksums are available alongside the portable package on the [release page](https://github.com/sprit007/battrow/releases).

## Acknowledgements

Special thanks to [krisgfx9 and contributors](https://github.com/krisgfx9/Wireless-Device-Battery-Monitor) for the AULA battery protocol implementation and taskbar placement inspiration.

BattRow also builds upon my earlier project, [Pegasus Control](https://github.com/sprit007/pegasus-control), for Kreo Pegasus Wireless battery monitoring.

BattRow is an independent project and is not affiliated with Kreo or AULA.
