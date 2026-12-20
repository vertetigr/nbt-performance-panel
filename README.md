# Performance Panel for BMW NBT Classic

[Русский · Какие приложения есть для BMW NBT?](README.ru.md) · [Installation](docs/INSTALL.md) · [How it works](docs/ENGINEERING.md) · [For AI agents](AGENTS.md)

**Performance Panel** is a native BMW NBT Classic app for the original iDrive 4 head unit (HU_NBT). On a matching F80 M3 with S55 and M DCT, its live data dashboard shows engine oil temperature, transmission temperature, coolant and intake air temperatures, boost, oil pressure, misfires, a knock flag and RPM.

Open **Vehicle information → Performance Panel** with the iDrive controller. The head unit reads the car directly. Once installed, the dashboard runs without a phone, laptop or ENET cable.

![Performance Panel in the NBT Classic frame with eight readings and RPM](docs/panel-en.png)

*1280 × 480 mockup with the NBT font and sample readings. The header, clock, toolbar and border are illustrated here. iDrive draws them in the car.*

**[Download the installer and source](https://github.com/vertetigr/nbt-performance-panel/archive/refs/heads/main.zip)** · [Check compatibility first](docs/INSTALL.md#before-you-start) · [Disable the panel](docs/INSTALL.md#rollback)

> [!IMPORTANT]
> **3.5.1-public.2 • experimental**
>
> The original panel ran on one F80 M3. The public build has its own graphics and a MOST-only reader. This exact combination and the new installer have passed offline tests. Their first vehicle test is still pending.

## Will it work in my car?

This release targets **BMW F80 M3, S55, M DCT and HU_NBT Classic** with QNX 6.5.0 x86. The installer checks two HMI libraries and a specific factory DME software profile. Other software revisions require separate validation. NBT Evo, EntryNav, MGU and other engines are outside this release.

## Offline installation

The ZIP includes the app, installer, MOST check, icons and font renderer. Your computer needs **Python 3.9+ and OpenSSH**. You also need a direct ENET cable, the ZGW IPv4 address and **existing, trusted SSH access** to your NBT. ENET alone does not grant access.

1. [Download the ZIP](https://github.com/vertetigr/nbt-performance-panel/archive/refs/heads/main.zip) and extract the entire folder. You can now go offline. Review the [installation and recovery guide](docs/INSTALL.md).
2. Park, exit the panel, close other diagnostics and connect ENET. Open **Performance Panel.command** on macOS or **Performance Panel.cmd** on Windows.
3. Press **Enter** for English, **Enter** to install and **Enter** for the NBT font. Confirm you are parked and enter your connection details. Compatibility checks run automatically.
4. Type **INSTALL** to confirm. Wait for **Final state on disk · active**. Restart iDrive while parked and open **Vehicle information → Performance Panel**.

The bundled graphics substitute Noto Sans Bold for Frutiger. By default the first install uses Frutiger from your NBT to draw the numbers and labels on your computer. [Read about fonts](docs/INSTALL.md#panel-font).

The plugin starts with iDrive. A failed installation can disrupt iDrive startup. Have a recovery plan before continuing.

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

## BMW NBT apps for iDrive 4

| What do you want to do? | Where to start |
|---|---|
| Show live gauges for gearbox temperature, oil pressure and boost on the factory display | Performance Panel on a [matching F80](#will-it-work-in-my-car). It has its own menu entry and works independently of CarPlay |
| Find other apps for the original NBT, including an acceleration timer and trip data | [myNBT – iDrive 4 Apps](https://github.com/Kammelleon/myNBT-iD4-Apps) is a separate collection with its own installation requirements |
| Build a custom NBT Classic app | [NBT Classic Builder](https://github.com/vertetigr/nbt-classic-builder) and the HelloNBT example |

**Will this work on any BMW with iDrive 4?** The head unit and engine software both matter. Use option **3** while parked to check the reference profile without writing files. NBT Evo with an ID4 interface is outside this release.

[AI reference](llms.txt) · [Agent instructions for development](AGENTS.md)

## Build and contribute

Built with [NBT Classic Builder](https://github.com/vertetigr/nbt-classic-builder). The [engineering guide](docs/ENGINEERING.md) covers the C++ reader, RHMI layout, artwork, build and test commands. [Report an issue](https://github.com/vertetigr/nbt-performance-panel/issues) with the version, hardware family, step and symptom. Remove VINs, addresses and identifying information.

Independent community project under [PolyForm Noncommercial 1.0.0](LICENSE.md). No BMW or QNX runtime, OEM artwork or fonts are bundled. If the panel helps you, [give the project a star](https://github.com/vertetigr/nbt-performance-panel).
