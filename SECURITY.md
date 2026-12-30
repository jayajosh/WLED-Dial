# Security and recovery

Use a trusted private LAN. Keep HTTP and setup Wi-Fi off public networks. Anyone with network access can read addresses and names, alter settings and change the dial library. The setup AP initially has no password. Configure protection promptly. Avoid exposing the device to guests or forwarding ports.

Host checks and a custom request header reduce cross-origin browser submissions. They provide no LAN authentication. OTA and reset require a random eight-digit code displayed locally. HTTP can expose the code and Wi-Fi passwords in transit. Check image provenance and hashes independently. Header, board marker and ESP image validation provide compatibility and integrity checks only. USB recovery may be needed after a failed boot. Review [installation](docs/INSTALL.md).

Grant serial access only to a trusted HTTPS or local installer. Web Serial gives the site access to the device's entire flash. The installer reads backups into browser memory and offers a local download. Treat that file as a copy of your Wi-Fi credentials. The firmware hashes are delivered by the same site; verify the source independently.

Do not attach settings or scene exports, flash backups, binaries with credentials, network traces or identifiable logs to public issues. Use the sanitised diagnostics report, review it first, and report suspected vulnerabilities privately via GitHub Security Advisories if enabled. Otherwise ask the maintainer for a private channel without disclosing details.
