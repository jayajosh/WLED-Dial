# Contributing

Start with the [build guide](docs/BUILD.md). Keep board settings in `src/board.cpp`. Separate input processing, state transitions, WLED translation, storage, and rendering. Add synthetic examples and a regression test for each change. Leave personal settings, compiled images, logs, backups and device names out of pull requests.

Build all three profiles with PlatformIO Core 6.1.19. Run `python tools/test_firmware.py --zig zig` with Zig 0.14.1, `node --test tests/*.test.js`, `python -m unittest discover -s tests` and `git diff --check`. The native suite needs `crowpanel` dependencies. For browser checks generate the [offline fixture](tools/preview.py). Report hardware tests separately, including unavailable capabilities.

Discuss substantial changes with the maintainer. The project licence is pending; confirm contribution terms before submitting code.
