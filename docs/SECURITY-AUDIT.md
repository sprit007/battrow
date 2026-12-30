# Security and resource review

Reviewed 2026-12-28. This is a limited source and runtime review, not a certification or a guarantee against all security issues.

## Observed runtime capture

SHA-256 of the BattRow v0.11.4 executable used for the runtime test:

`0C3341190BCB231C6690DE552F24D2F1EE512BCB2F85A91B43EBB2ADE75B1B3B`

Process Monitor filtered to BattRow.exe; registry, file system, process/thread and network categories were enabled. The application was exercised during the capture. The analysis is based on PowerShell summaries of the filtered CSV, not a full stack analysis.

| Observation | Count | Assessment |
| --- | ---: | --- |
| Captured events | 2,551 | Overall filtered capture |
| TCP/UDP events | 0 | None observed |
| Process Create events | 0 | No child creation observed |
| WriteFile to horizontal-status.txt | 17 | Expected local placement status |
| WriteFile to local BattRow/theme.txt.tmp | 1 | Expected preference storage |
| SetRenameInformationFile on theme.txt.tmp | 1 | Expected atomic update |
| RegSetValue in Windows BAM execution tracking | 1 | Consistent with OS background activity tracking |
| RegSetInfoKey | 8 | All KeySetHandleTagsInformation, length 0 |
| Total matching successful write-related events | 28 | No unexplained targets in summaries |

No unexplained successful write operations were identified in those summaries. This does not establish absence of all possible side effects, kernel/device activity, indirect network activity, or vulnerabilities outside the observed period. The source selects specific receiver collections and sends battery/status request reports; it does not intentionally write hardware settings or firmware. The HID exchanges are not passive USB reads.

## Source review

Reviewed the application, build script, artwork, protocol, presence, placement and preference code. No application network operations, child-process launching, keyboard input hooks, explicit registry-write API calls, startup registration or telemetry were identified. The build script invokes the installed MSVC and Windows SDK tools. Portable unit tests validate known protocol cases, presence handling, theme preferences, artwork and placement decisions; they do not exercise Win32 APIs or live USB hardware.

## Resource usage

60-second Windows test of v0.11.2 (then named DualBatteryTray).

| Metric | Start | End |
| --- | ---: | ---: |
| Working set | 17.30 MB | 17.33 MB |
| Private memory | 2.66 MB | 2.70 MB |
| Handles | 204 | 204 |
| Threads | 6 | 6 |
| Cumulative CPU | 0.515625 s | 0.671875 s |

Approximate average CPU use: 0.26% of one logical core, not normalized to the full machine. The short sample showed no substantial resource growth; it is not a long-duration memory-leak test or a guarantee for other configurations.

## v1.0.0 release candidate

60-second Windows test of v1.0.0 before the application logo update:

| Metric | Start | End |
| --- | ---: | ---: |
| Working set | 17.31 MB | 17.30 MB |
| Private memory | 2.64 MB | 2.71 MB |
| Handles | 203 | 203 |
| Threads | 5 | 5 |
| Cumulative CPU | 0.359375 s | 0.546875 s |

Approximate average CPU use: 0.31% of one logical core. An ASCII/UTF-16 binary string scan found no matches for personal Windows paths, the Windows username, computer name, email addresses, Windows SIDs, common secret patterns or PDB references. This was a limited pattern-based check of the earlier candidate, not a comprehensive privacy audit.

The final v1.0.0 executable was built on Windows with updated icon and version resources. The application code, device protocols and runtime taskbar artwork are unchanged from v0.11.4. The Process Monitor results above apply to v0.11.4 only.

## Final v1.0.0 artifact verification (December 28, 2026)

| Artifact | SHA-256 |
| --- | --- |
| BattRow.exe | `4F9EF485F62F04D86928A5CE3ADF68EC3A65474751B76B72A0FED78D3EF4EFA2` |
| BattRow-1.0.0-Windows-x64-portable.zip | `DE22988B53E01D03E81D293E8909EAA8A684C396F6E86BEF248B7DC85CF52176` |

The ASCII and UTF-16 binary pattern scan of the final executable found no matches for personal Windows paths, local username, computer name, email addresses, Windows SIDs, common secret patterns or PDB references. This does not rule out all sensitive information or establish absence of vulnerabilities. The executable copied into the portable staging directory matched the checked executable hash.

| VirusTotal report | Result observed |
| --- | --- |
| [Executable](https://www.virustotal.com/gui/file/4f9ef485f62f04d86928a5ce3adf68ec3a65474751b76b72a0fed78d3ef4efa2) | 0/68 on December 30, 2026. Initial result: 1/70 (`Program:Win32/Wacapew.C!ml`), subsequently removed by Microsoft. |
| [Archive](https://www.virustotal.com/gui/file/de22988b53e01d03e81d293e8909eaa8a684c396f6e86bef248b7dc85cf52176) | 0/67 on December 30, 2026. Initial result: 0/66. |
| [Archive relations](https://www.virustotal.com/gui/file/de22988b53e01d03e81d293e8909eaa8a684c396f6e86bef248b7dc85cf52176/relations) | The bundled executable has the same SHA-256 as the executable report above. |

A false-positive submission was sent to Microsoft on December 28, 2026. Microsoft determined that the submitted files did not meet its malware or potentially unwanted application criteria and removed the detection. VirusTotal reanalysis on December 30, 2026 confirmed zero detections for both artifacts. These results are a snapshot, not an absolute guarantee of security.

The checksums and scan results above identify the exact artifacts tested. Antivirus results may change over time.
