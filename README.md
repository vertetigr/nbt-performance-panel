# Performance Panel for BMW NBT Classic

[Русский](README.ru.md) · [Installation](docs/INSTALL.md) · [How it works](docs/ENGINEERING.md) · [For AI agents](AGENTS.md)

Eight live readings and engine speed on one native iDrive page. Open **Vehicle information → Performance Panel** with the iDrive controller. The head unit reads the car directly. Once installed, the dashboard runs without a phone, laptop or ENET cable.

![English preview of the eight gauges and RPM strip](docs/panel-en.png)

*Preview assembled from the public app’s graphics with sample values. iDrive supplies the surrounding menu and status bar.*

**[Download the installer and source](https://github.com/vertetigr/nbt-performance-panel/archive/refs/heads/main.zip)** · [Check compatibility first](docs/INSTALL.md#before-you-start) · [Disable the panel](docs/INSTALL.md#rollback)

> [!IMPORTANT]
> **3.5.1-public.1 • experimental**
>
> The original panel ran on one F80 M3. The public build has its own graphics and a MOST-only reader. This exact combination and the new installer have passed offline tests. Their first vehicle test is still pending.

## Will it work in my car?

This release targets **BMW F80 M3, S55, M DCT and HU_NBT Classic** with QNX 6.5.0 x86. The installer checks two HMI libraries and a specific factory DME software profile. Other software revisions require separate validation. NBT Evo, EntryNav, MGU and other engines are outside this release.

For installation you need a computer with Python 3.10+, OpenSSH, a direct ENET connection, the gateway IPv4 address and **existing, trusted SSH access** to your own head unit. ENET alone does not grant access. The ZIP includes the app and guided installer. No compiler, QNX SDK, AI assistant or Python packages are needed.

1. Extract the complete download. On macOS open **Performance Panel.command**. On Windows with the Python launcher use **Performance Panel.cmd**. Or run `python3 install.py`.
2. Park, exit the panel with **Back**, close other diagnostic tools and choose **3 · Check compatibility**. This performs reads only.
3. Review the [installation and recovery guide](docs/INSTALL.md) before choosing **4 · Install**. The plugin starts with iDrive. A bad installation can disrupt iDrive startup. There is no automatic reboot.

## Reading the panel

| Display | What it shows |
|---|---|
| Engine oil · Coolant | Temperatures from iDrive car data services, °C |
| Gearbox · Intake | Temperatures reported by the engine computer, °C |
| Boost · Oil pressure | Charge pressure and engine oil pressure relative to ambient, bar |
| Misfires | Sum of six counters from one completed scan. Reset interval unknown |
| Knock | Sampled DME flag. An observed `1` is held in amber for at least two seconds while samples stay fresh |
| Engine speed | RPM in the lower strip |

**A dash means unavailable or expired data.** A zero in Knock means the flag was clear when sampled. Brief events can be missed. This field cannot quantify ignition retard, identify a cylinder or estimate octane. The panel follows iDrive language settings for Russian and English and uses metric units.

## Evidence and limits

| Tested | Result |
|---|---|
| Original v3.2 • F80 | Owner observed updates after disconnecting ENET and reopening the page |
| Original v3.5 • F80 | Six additional fields were fresh in 124 sampled frames over 43.85 s with ENET attached. That transport differed from this release |
| Original v3.5.1 • F80 | All 12 MOST reads passed. iDrive loaded the plugin after restart. Only a clear knock flag was observed |
| Public edition • offline | The HMI library matches the installed v3.5.1 byte for byte. Simulated MOST, flag hold, stale data, recovery, installation and rollback tested |

[Read the validation notes](docs/ENGINEERING.md#validation) for timing, limitations and the remaining vehicle checks. Keep factory warnings and service diagnostics as your primary references.

## Build and contribute

Built with [NBT Classic Builder](https://github.com/vertetigr/nbt-classic-builder). The [engineering guide](docs/ENGINEERING.md) covers the C++ reader, RHMI layout, artwork, build and test commands. [Report an issue](https://github.com/vertetigr/nbt-performance-panel/issues) with the version, hardware family, step and symptom. Remove VINs, addresses and identifying information.

Independent community project under [PolyForm Noncommercial 1.0.0](LICENSE.md). No BMW or QNX runtime, OEM artwork or fonts are bundled. If the panel helps you, [give the project a star](https://github.com/vertetigr/nbt-performance-panel).
