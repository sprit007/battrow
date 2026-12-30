# Release checklist

1. Confirm the source attribution and license notices.
2. Build and run the tests on Windows x64 using `build.cmd`. Verify operation with supported hardware.
3. Check the executable for unintended personal information and record its SHA-256.
4. Create a portable ZIP containing the executable, license and documentation. Use `package.ps1` if permitted by the local PowerShell policy.
5. Scan the executable and archive, review the results and resolve outstanding detections before publishing.
6. Verify the release archive checksum. Publish the archive, checksum and corresponding complete source with build instructions.
7. Review repository security settings and enable available vulnerability reporting and secret protection. Keep personal captures, settings, logs and build outputs out of source control.

## v1.0.0 status

- Windows build and automated GitHub Actions checks passed.
- The final executable's limited personal-information pattern scan found no matches.
- Executable and portable archive scan results and checksums are recorded in [SECURITY-AUDIT.md](SECURITY-AUDIT.md).
- Microsoft completed its review and removed the detection. VirusTotal reanalysis on December 30, 2026: executable 0/68, portable ZIP 0/67.

Preserve the exact scanned artifacts and their recorded checksums. Documentation-only repository changes do not require a new executable build.
