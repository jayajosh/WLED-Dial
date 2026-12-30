# Owner acceptance · record pass, fail or unavailable for each

Use isolated test lights. Save initial states and private backups. Obtain permission before resets, intentional outages or lighting changes. Record build hash, board revision, WLED versions, timing and sanitised diagnostics.

1. Confirm flash size, PSRAM, port, backups and both hashes. In desktop Chrome or Edge check USB cancellation, a private 16 MiB backup against an independent flash read, and port release.
2. On an authorised spare board, verify that Fresh install requires explicit erase confirmation. Install, check the boot screen and version, and confirm setup opens with no saved lights or scenes.
3. Check display orientation, colours, touch alignment and ring.
4. Join first-use setup on a phone and configure protected Wi-Fi.
5. Add by mDNS and manual address; reject a duplicate.
6. Cold boot with lights on and off; confirm no writes.
7. Turn ten clicks each way and check step size and reversal.
8. Verify 0%, continued downward turn and resume after 450 ms.
9. Check one toggle per press and remapped button actions.
10. Swipe both axes; check hidden pages, order and wrapping.
11. Check dim, sleep, wake suppression and target fallback.
12. Verify primary hue selects Solid without saving a preset.
13. Test RGBW white, saturation and three independent slots.
14. Verify tunable white limits and absence on RGB-only devices.
15. Browse different effects lists, hide, favour, cancel and undo.
16. Test sliders, flags and changing effect during a pending edit.
17. Check palette previews, custom entries and unavailable palettes.
18. Select a segment, edit it, delete it externally and check recovery.
19. Recall sparse remote presets; cancel and undo.
20. Capture, batch import, edit, duplicate, reorder and disable scenes.
21. Check scene destinations, brightness overrides and unchanged source presets.
22. Compare shared and relative group changes and mixed power.
23. Check eight devices, overlapping groups and exclusions.
24. Disconnect one member mid-edit; verify partial feedback and no replay.
25. Change WLED externally, lose Wi-Fi, reconnect and check fresh state.
26. Review settings with phone, desktop and keyboard; inspect redacted diagnostics.
27. Upgrade an older configuration; verify settings and scene backups round-trip. Test the browser update after an OTA on the spare dial. Check reboot, Wi-Fi, controllers, settings and local scenes against the pre-update state.
28. Reject wrong-board, truncated and factory files; install valid OTA and verify USB recovery.
29. On a spare dial test cancelled, physical and web resets and restore backups.
30. Run a 24-hour idle/edit soak. Check heap, PSRAM, input latency and restarts. Restore test lights and compare preset files.
