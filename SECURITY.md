# Security policy

Please report suspected security vulnerabilities privately through GitHub private vulnerability reporting when enabled. If unavailable, contact the repository maintainer privately before disclosing exploitable details. Include the affected BattRow version, relevant receiver model and sanitized reproduction steps. Do not attach credentials, private paths, serial numbers or unfiltered diagnostic captures to public issues.

The application uses native Windows APIs and communicates with selected USB HID receiver collections. Run as a standard user, use trusted source/releases, and do not point it at incompatible receivers. See [the security review](docs/SECURITY-AUDIT.md) for the test scope and limitations.
