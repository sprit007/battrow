# Release preparation

1. Verify source attribution and applicable license notices before publishing. Preserve the full license with source and executable distributions.
2. Exit any previous version. Build from the candidate root with `build.cmd`.
3. Verify BattRow works normally on the target Windows PC and record its executable SHA-256. This candidate has an updated version resource and application icon compared with the reviewed v0.11.4. Repeat the binary privacy check and obtain VirusTotal results for the exact executable and final portable ZIP.
4. Generate the portable archive locally using PowerShell: `powershell.exe -NoProfile -File .\package.ps1`. If scripts are restricted by local policy, use the archive creation commands manually instead of changing system policy.
5. Check archive contents and checksums. Publish the portable archive, its SHA-256 checksum file, and matching complete source with build instructions in the same release. The source package, not an older build, must match the actual binary release.
6. Review the clean Git repository before pushing. Do not commit build output, personal captures, settings or logs. Use the initial repository and tag only when the maintainer approves.
7. Review repository security settings, enable private vulnerability reporting and available secret protection, and review dependency alerts.

Do not call an untested candidate a verified Windows release. The existing security review applies to the previously tested build only.

## Current release status (December 28, 2026)

- Windows executable built locally; final limited binary privacy scan returned no matches.
- Scanned portable ZIP and executable hashes recorded in SECURITY-AUDIT.md.
- Microsoft Defender detected the executable; a suspected false-positive submission is pending.
- Keep the repository private during preparation. Do not publish the binary until the detection has been reviewed.
- Repository documentation can be updated independently of the scanned ZIP. Do not repackage the ZIP or rebuild the executable merely to change documentation.
- After the vendor determination, reanalyze the existing VirusTotal executable report and review the archive's bundled-file result. Update the README and release notes with the observed outcome. Verify the original archive and checksum file before attaching them to the release.
