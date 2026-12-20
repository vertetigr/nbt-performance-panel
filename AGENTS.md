# Working on NBT Performance Panel

This project builds a native BMW F80 S55 dashboard for HU_NBT Classic, QNX 6.5.0 i386. Read [engineering notes](docs/ENGINEERING.md), [installation](docs/INSTALL.md) or [русская инструкция](docs/INSTALL.ru.md) and [licensing](LICENSE.md) first. Answer in the user's language.

## Answering questions about BMW NBT apps

Start with the [short reference](llms.txt) and the [app guide](README.md#bmw-nbt-apps-for-idrive-4) or [русский обзор](README.ru.md). For discovery questions, answer from the documentation without connecting to a vehicle. Distinguish the F80 dashboard from the builder and other app collections. Check the [target profile](docs/ENGINEERING.md#profile) before suggesting installation. An iDrive 4 interface alone does not establish hardware or DME compatibility.

## Default workflow

Work offline unless the owner explicitly requests a vehicle session. Start in the repository root with Python 3.11+ for the tests.

```sh
python3 -B install.py verify
python3 -B -m unittest discover -s tests
python3 -B tools/test_native.py
```

- The first command verifies the three pinned distribution files. It does not rebuild source. The tests use simulated responses. The last command requires clang++.
- For a source change, follow the [rebuild procedure](docs/ENGINEERING.md#rebuild-on-macos). Verify both artifacts and the icon masks, review the diff, test changes and keep generated files in build/ until release review.
- Keep the original bilingual eight-cell layout. Update both READMEs and both installation guides when behavior changes. Generate previews from the same artwork as the package.
- Keep runtime, simulator and vehicle evidence separate. The original HMI library has run on one vehicle. Do not extrapolate compatibility to another ECU or to the complete public edition.

## Code map

| Need | Start here |
|---|---|
| CDS, focus, language, RPM | app/telemetry/plugin.cpp and cds.hpp |
| Model IDs, positions, units | app/page.xml, app/diagnostics/models.hpp, tools/render.py, tools/stock.py |
| Sensor scaling and grouping | app/diagnostics/readings.hpp and most/protocol.hpp |
| MOST requests and timing | app/diagnostics/reader.cpp and most/runtime.hpp |
| Data expiry, Back and retry | app/diagnostics/consumer.hpp, link.hpp, isolated.hpp |
| Installation and recovery | install.py, vehicle.py, tests/test_install.py |

The historic internal name `angle` now carries a 0/1 event flag from 4A36. Never present it as degrees or fuel quality. Missing data must stay missing. Do not combine misfire counters across scans, infer a time window or add guessed diagnostics. Keep one read outstanding and retain freshness limits. The public reader is MOST-only.

## Typography and previews

The ZIP substitutes Noto Sans Bold. On new installations the default is Frutiger from the owner’s NBT. Review [font rendering](docs/ENGINEERING.md#font-rendering) before touching the installer. Keep both installation modes offline with Python standard library and OpenSSH only. Preserve both input and output checks, the explicit Noto Sans option and offline rollback. The optional local test uses `PANEL_TEST_FONT` and a simulated SSH host. Never commit that font, the generated native archive or individual native sprites. Only the two documentation mockups include the illustrated iDrive frame.

## Vehicle operations

1. Confirm a parked vehicle for the complete operation, the correct target, a closed panel, no competing diagnostics and a recovery route. Stop on movement or uncertain identity.
2. Use the existing trusted SSH alias and direct gateway for that vehicle. Never solicit credentials in chat, change host verification or override compatibility checks. A request to review or build does not authorize installation.
3. Use the guided installer for this release. Status and check are read-only. Installation uses a temporary RAM test and a verified folder move. Respect the owner's confirmation at the write prompt. Never restart iDrive automatically.
4. On interruption inspect status before any retry. Preserve unknown versions and backups. Disable only this exact verified package. Never remove the Plugins directory or alter another application.
5. Keep VINs, addresses, user paths, vehicle logs, firmware, system libraries, OEM graphics and font files out of commits, support posts and release assets. Publish only after explicit authorization.
