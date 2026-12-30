# Limitations for testing

- Physical operation of this build, OTA, reset and extended reliability require owner verification. Use a spare dial for destructive tests.
- Web Serial installation and backup still require a physical test. Use desktop Chrome or Edge with the native USB port. The installer checks chip, memory and USB identifiers; other boards can share them. Updates require the expected layout and a recognised first application slot. A USB update overwrites that slot in place. A power loss can require USB recovery.
- Trusted LAN only. HTTP is unencrypted. Settings and scenes are accessible on the LAN. The physical code, application header and board marker do not authenticate a publisher. No signed update or guaranteed boot rollback.
- mDNS depends on WLED advertisements and multicast support. Enter addresses manually on filtered networks. Browser import requires direct WLED access and CORS.
- Group advanced controls use the first powered, available member as the browsing reference. Members without a matching named effect or palette may reject a change. High-ID custom palettes advertised by palx are individual-only, labelled by ID and verified before use. Previews use up to eight explicit RGB stops. Placeholder and procedural colours can have no preview.
- Basic hue and temperature refer to the main segment. Advanced selections are temporary. Scene destinations store a snapshot of controller IDs. Review after removing or replacing devices. The physical All Lights menu respects All Lights exclusions. Browser selection can explicitly target other devices.
- Settings exports omit passwords but contain network information. Protect them. Scene backups are separate. Older firmware may reject scenes with newer fields. Keep pre-upgrade copies.
