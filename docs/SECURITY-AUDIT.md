# Security and resource review

Reviewed 2026-12-28. This is a limited source and runtime review, not a certification or a guarantee against all security issues.

## Observed runtime capture

The maintainer reported the following SHA-256 for the locally built, tested BattRow v0.11.4 executable:

`0C3341190BCB231C6690DE552F24D2F1EE512BCB2F85A91B43EBB2ADE75B1B3B`

Process Monitor filtered to BattRow.exe; registry, file system, process/thread and network categories were enabled. The maintainer exercised the running application and saved the filtered CSV. The review uses the provided PowerShell summaries, not the raw CSV or a full stack analysis.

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

One-minute Windows sample reported for the stable pre-rename DualBatteryTray v0.11.2 build (not the final release executable).

| Metric | Start | End |
| --- | ---: | ---: |
| Working set | 17.30 MB | 17.33 MB |
| Private memory | 2.66 MB | 2.70 MB |
| Handles | 204 | 204 |
| Threads | 6 | 6 |
| Cumulative CPU | 0.515625 s | 0.671875 s |

Approximate average CPU use: 0.26% of one logical core, not normalized to the full machine. The short sample showed no substantial resource growth; it is not a long-duration memory-leak test or a guarantee for other configurations.

## v1.0.0 release candidate

The maintainer reported a 60-second sample for the v1.0.0 candidate before the final logo update:

| Metric | Start | End |
| --- | ---: | ---: |
| Working set | 17.31 MB | 17.30 MB |
| Private memory | 2.64 MB | 2.71 MB |
| Handles | 203 | 203 |
| Threads | 5 | 5 |
| Cumulative CPU | 0.359375 s | 0.546875 s |

Approximate average CPU use: 0.31% of one logical core. The maintainer also reported no matches in an ASCII/UTF-16 binary string scan for personal Windows paths, the Windows username, computer name, email addresses, Windows SIDs, common secret patterns or PDB references. This was a limited pattern-based check of the earlier candidate, not a comprehensive privacy audit.

The final branding update changes the application icon assets and documentation. Application source, protocol logic and runtime taskbar artwork remain unchanged relative to v0.11.4. The v0.11.4 runtime capture remains tied to its original checksum; the final v1.0.0 executable has a different resource and version configuration. The final candidate was built locally on Windows. No new Process Monitor capture was performed after the branding update.

## Final v1.0.0 artifact verification (December 28, 2026)

| Artifact | SHA-256 |
| --- | --- |
| BattRow.exe | `4F9EF485F62F04D86928A5CE3ADF68EC3A65474751B76B72A0FED78D3EF4EFA2` |
| BattRow-1.0.0-Windows-x64-portable.zip | `DE22988B53E01D03E81D293E8909EAA8A684C396F6E86BEF248B7DC85CF52176` |

The maintainer repeated the limited ASCII and UTF-16 binary pattern scan for the final executable. No matches were reported for personal Windows paths, local username, computer name, email addresses, Windows SIDs, common secret patterns or PDB references. This does not rule out all sensitive information or establish absence of vulnerabilities. The executable copied into the portable staging directory matched the checked executable hash.

| VirusTotal report | Result observed |
| --- | --- |
| [Executable](https://www.virustotal.com/gui/file/4f9ef485f62f04d86928a5ce3adf68ec3a65474751b76b72a0fed78d3ef4efa2) | 1/70; Microsoft Defender reported `Program:Win32/Wacapew.C!ml`. |
| [Archive](https://www.virustotal.com/gui/file/de22988b53e01d03e81d293e8909eaa8a684c396f6e86bef248b7dc85cf52176) | 0/66 for the archive itself. |
| [Archive relations](https://www.virustotal.com/gui/file/de22988b53e01d03e81d293e8909eaa8a684c396f6e86bef248b7dc85cf52176/relations) | Bundled BattRow.exe has the same hash and 1/70 result; this is the same underlying detection. |

The maintainer submitted the executable to Microsoft for review as a suspected false positive on December 28, 2026. The final determination was pending when checked. No claim of a confirmed false positive or malware-free certification is made. Public binary release is pending review.

The archived documentation reflects the pre-scan candidate state because the ZIP was created before the scans. Current findings are recorded here in the repository and should also be reflected in the eventual release notes. Preserve the exact scanned ZIP and executable; do not repackage solely to update documentation.
