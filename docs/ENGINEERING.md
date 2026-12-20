# Engineering and validation

[English](../README.md) · [Русский](../README.ru.md) · [Agent guide](../AGENTS.md)

## Profile

The reference vehicle is a BMW F80 M3, S55, M DCT, HU_NBT Classic (QNX Neutrino 6.5.0 x86pc). The target HMI uses a 1280 × 480 display. The app supplies a transparent 1024 × 374 content area inside the iDrive frame.

| Check | Expected |
|---|---|
| SWFL pair | `00001A84-029.040.001` and `0000260B-029.040.254` |
| OBD CALID | `5054EDBD` |
| HMI | SHA-256 of libAppFramework.A.so and libCoreFramework.A.so in [install.py](../install.py) |
| Connector | Etch 216, VehicleInformation, weight 210, auto-start enabled |

[vehicle.py](../vehicle.py) accepts four fixed reads from the engine computer via the specified ENET gateway. It checks speed, the SWFL set and CALID support before reading CALID. The software profile narrows the target. It does not identify a unique car, verify gearbox hardware, prove stock calibration or verify screen size. No VIN is requested. The owner must select matching endpoints.

## Data path

1. [The plugin](../app/telemetry/plugin.cpp) receives focus through the native framework. iDrive manages the page and the menu. CDS delivers RPM, engine temperatures and language. Code 14 selects Russian, other recognized codes 1–23 select English. The initial layout is Russian until the first valid response.
2. While visible, the plugin refreshes a session request in volatile RAM. [The launcher](../app/diagnostics/isolated.hpp) starts a separate process with a private working directory and a single-reader lock. The public [reader](../app/diagnostics/reader.cpp) goes directly to MOST. It contains no car-specific gateway and needs no external app after installation.
3. [The MOST client](../app/diagnostics/most/runtime.hpp) reads one DME item at a time. The 18-slot sequence repeats pressure and flag reads three times. It leaves at least 120 ms between starts and 15 ms after a reply. This gives a theoretical ceiling near 1.39 Hz for fast channels and 0.46 Hz for slow channels. The display checks for changes every 200 ms. Repainting cannot increase the sensor sampling rate.
4. [The consumer](../app/diagnostics/consumer.hpp) validates the frame version, visit token and timestamps. The worker pauses when the UI request is 600 ms old and exits at 1600 ms. Back removes the request. Repeated starts are bounded. Up to 16 status events stay in RAM. The display replaces expired values with a dash.

| Channel | Source | Display expiry |
|---|---|---:|
| Engine speed | CDS 50 | 2.2 s |
| Oil temperature and coolant | CDS 52 | 5 s |
| Gearbox and intake temperature | DME 4650 and 580F | 3.5 s |
| Boost | 4205 relative to 4201 | 0.95 s |
| Engine oil pressure | 4436 relative to 4201 | 0.95 s |
| Misfires | 4B23, 4B24, 4B25, 4B30, 4B31, 4B32 | 4.5 s |
| Knock flag | 4A36, one byte, accepted values 0 and 1 | 0.95 s |

The reference pressure must be younger than 3 s. The misfire sum requires six valid samples in under 3 s. Its reset period is unknown. The exact sensor location for intake and the physical meaning of the transmission signal still need independent verification. See [decoding](../app/diagnostics/readings.hpp) and [frame assembly](../app/diagnostics/most/protocol.hpp).

The knock label follows the S55 description in [BMW Unified Database](https://github.com/gediz/bmw-unified-db) for a different software revision. Only zero was observed on the reference vehicle. A sampled one remains visible through fresh samples until the first clear sample at least two seconds after the last one. Invalid or stale input resets the hold. There is no knock-retard angle, fuel grade estimate, per-cylinder view or engine protection function.

## Installer boundaries

[install.py](../install.py) uses the system OpenSSH client with strict host-key checking and batch mode. It never prompts for keys or passwords. It checks active plugin descriptors including TerminalUIApp, two HMI libraries and the running HMI process. The check helper runs once in a new directory under `/fs/ram3` during installation. It is not part of the installed plugin. Unknown targets stop the procedure.

| Directory relative to `/var/opt/hmi/data/rw/` | Purpose |
|---|---|
| `Plugins/PerformancePanel` | Active six-file app |
| `PerformancePanel.public-351-1` | Staging and disabled copy, outside the plugin loader |

Only one installer may run at a time. Both folders present, unknown files, links in place of expected files or incompatible hashes require investigation. An interrupted staging directory can be resumed if every existing file is an exact prefix of the expected file. Disable only moves a complete matching app. Rollback depends on working SSH, a confirmed stationary vehicle and an idle reader. See [recovery](INSTALL.md#rollback).

## Font rendering

The release ZIP substitutes Noto Sans Bold for Frutiger. On first install the default `nbt` mode reads `/opt/hmi/data/ro/common/font/Frutiger.ttf` over the existing SSH connection. The installer checks a pinned SHA-256 before passing font bytes to the included [offline renderer](../tools/stock.py). The renderer handles only the glyphs and outlines needed from this revision. It uses standard Python modules and the eight project icons from `bundle/icons.gray`. It replaces only `PerformancePanel_ALL_Images.zip` in the in-memory file set. No vehicle files are embedded in the download. The 277 PNG names match the bundled set. The XML and all five other files stay byte-identical.

The installer accepts only the bundled graphics or the tested output digest in [install.py](../install.py). Platform or compression differences may cause a rejection. A complete recognized folder can be verified, disabled and re-enabled without reading the font. For a truncated native pack the installer reconstructs the expected bytes and verifies the prefix. Keep the staging path shared with public.1 to avoid overlooking an older disabled copy. There is no automatic conversion of existing installations.

[Frame drawing](../tools/frame.py) is documentation-only. The full previews illustrate a Classic screen around the same 1024 × 374 sprites used by the local font option. The title, status icons, flag, clock, border and sample values are illustrative. No header pixels are shipped in RHMI.

## Validation

| Layer | Evidence | Limits |
|---|---|---|
| Earlier private builds | v3.2 updated on the F80 after Back and reopen with no ENET. The owner confirmed v3.3 matched the current iDrive language | No full language-switch matrix |
| Private v3.5 | 174 flag reads in 43.849 s over HSFZ, 124 RAM frames sampled. All six additional fields were fresh in those frames | 3.97 Hz applied to HSFZ. The public reader uses MOST only |
| Private v3.5.1 | Parked MOST test passed all 12 channels including three zero flag samples. Plugin loaded after restart | No visual confirmation of the new label after restart |
| Public edition | Same HMI library SHA-256 as private v3.5.1. Original icons and bundled Noto Sans graphics. Optional local rendering with the NBT font. Independent MOST-only worker and separately built test helper | No full public-package installation on hardware yet |
| Public app offline | Native tests including 1,000 focus/Back cycles. Local i386 emulation ran the actual worker for 45 simulated seconds, exercised flag hold, delays, timeout, lost focus, busy replies, RAM journal failure, segmented and incorrect replies | The maintainer's QNX simulation harness is separate from the public host tests. It cannot certify real firmware |
| Public installer offline | In-memory QNX filesystem tests with the real ZIP, simulated DME, incompatible profiles, busy panel, changed package, cancelled operation, interrupted upload, resume, disable and re-enable | Live SSH, Windows launcher and recovery from an actual startup failure remain unverified |

On macOS Python 3.9, 3.12 and 3.14 produced identical native image archives with third-party packages disabled. The installer tests also exercised the saved reference font against a simulated host, rendered both languages, verified the archive and disabled the resulting installation without reading the font again. No on-car font transfer has been tested with this installer.

Remaining checks include a parked installation, visual inspection in both languages, reopening after ENET removal, a full sleep/wake cycle and a real disable/re-enable cycle. Positive flag semantics need an independent reference. Never provoke knock for testing.

## Rebuild on macOS

Both installation paths use only Python’s standard library and the system OpenSSH client. Pillow is used solely by developers to rebuild the bundled artwork and the illustrated screen frame. Development additionally needs Apple Clang, [NBT Classic Builder](https://github.com/vertetigr/nbt-classic-builder), Pillow and a local [Noto Sans Bold](https://github.com/notofonts/latin-greek-cyrillic) TTF. The reference build used Apple Clang 17, builder 0.1.0a4 and Pillow 13.0.0. The input font SHA-256 was `3a08a47daa00cade516425c15c57615aef2fd418ec9811a7b9f465088f92cc05`. Different font versions and rendering libraries may change the graphics.

From the project root with Python 3.11 or newer for the tests, run the following in a development environment.

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install "git+https://github.com/vertetigr/nbt-classic-builder.git@7253abd3d9a670eff7f1f27344430dae9a5f4671" Pillow==13.0.0
python -B -m unittest discover -s tests
python -B tools/test_native.py
python -B tools/build.py /path/to/NotoSans-Bold.ttf
cmp bundle/PerformancePanel.zip build/PerformancePanel.zip
cmp bundle/check_most build/check_most
cmp bundle/icons.gray build/icons.gray
```

[render.py](../tools/render.py) draws the public sprites and puts Noto Sans previews in `build/`. To verify the default mode with an authorized local copy of the exact reference font, set `PANEL_TEST_FONT` to its path and rerun the tests. In the Pillow environment, `python -B tools/render.py --preview-native < "$PANEL_TEST_FONT"` regenerates the two full illustrations in `docs/`. Keep the font and any individual native sprites out of the repository.

[build.py](../tools/build.py) invokes the builder with link-only stubs and verifies both outputs. It writes under build/ and leaves the pinned bundle intact. Inspect differences before any release. The stubs supply import names only. The head unit supplies runtime implementations. Never deploy a stub.

See [LICENSE.md](../LICENSE.md) for notices and upstream references.
