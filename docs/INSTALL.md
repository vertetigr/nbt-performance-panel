# Install Performance Panel

[Overview](../README.md) · [Русский](INSTALL.ru.md) · [Rollback](#rollback)

## Before you start

Use this experimental edition only on your own matching system. The app loads at iDrive startup. If startup fails, recovery depends on continued access to both NBT and the gateway. **Stop here if you have no independent recovery route.** The installer cannot recover an unreachable unit. Keep your existing backup and an extracted copy of this exact release.

| Requirement | Check |
|---|---|
| Head unit | HU_NBT Classic, QNX 6.5.0 x86pc, matching HMI library hashes. Tested layout uses a 1280 × 480 display |
| Vehicle | F80 M3, S55, M DCT. Both SWFLs and CALID must match the [reference profile](ENGINEERING.md#profile) |
| Computer | Python 3.9+ and OpenSSH client on PATH. Check with `python3 --version` and `ssh -V`. On Windows use `py -3 --version` |
| Connection | A single direct ENET link to the parked vehicle. Have the **ZGW IPv4 address** from your existing ENET diagnostic setup and the **NBT SSH alias** ready |
| Access | A verified host key, noninteractive SSH authentication and permission to read HMI files, create a private test directory in RAM and manage the plugin folder |

The SSH alias identifies the head unit. The gateway is a separate address on the same car, normally in the 169.254.x.x range. Use your actual values. The installer cannot verify that two addresses belong to the same car. Disconnect other vehicle networks. Do not use a remote gateway, guess addresses or paste passwords into the prompts.

If your alias is `my-nbt`, the following read should print `QNX 6.5.0 x86pc` without a password prompt.

```sh
ssh -T -o BatchMode=yes -o StrictHostKeyChecking=yes my-nbt "uname -srm"
```

If it fails, stop and resolve access with your authorized administrator. The installer does not set up SSH or change host trust. Keep host checking enabled.

## Download and verify

1. [Download the complete ZIP](https://github.com/vertetigr/nbt-performance-panel/archive/refs/heads/main.zip) and extract it to a local folder. Keep `tools/`, `bundle/`, `vehicle.py` and `install.py` together. Leave the ZIP inside `bundle/` intact.
2. On macOS open **Performance Panel.command**. On Windows use **Performance Panel.cmd**. If a launcher is unavailable, open a terminal in the extracted folder and use the commands below. Inspect the scripts first and follow your system's security policy.
3. Press Enter for English. Choose **1** to check the local ZIP, icons and RAM helper offline. The installer checks their SHA-256 values on every launch. This catches accidental changes. Obtain the installer itself from a trusted copy of the repository.

## Panel font

The ZIP uses Noto Sans Bold instead of the original BMW typeface. No font files are included. The [full display mockup](panel-en.png) shows the default NBT font option. iDrive provides the actual screen frame.

The ZIP includes the offline renderer. No additional packages are needed. After first-install confirmation the installer reads `Frutiger.ttf` from your NBT via SSH. It verifies the font, renders 277 images locally for both languages and checks the resulting archive before the RAM test. The installer processes the font in memory. It never installs it on your computer or sends it to external services.

Press **Enter** for NBT Frutiger. Choose **2** at the font prompt if you prefer the bundled Noto Sans. If the font or rendering differs from the tested version, installation stops. Choose Noto Sans explicitly on the next launch or investigate the mismatch.

Use the same font choice when resuming an interrupted transfer. Verification of a partially transferred native archive may repeat the font read. An existing active or disabled panel keeps its graphics, including the first public release. This installer does not change fonts in place.

## Install while parked

Keep the car parked, iDrive awake and power stable until the procedure finishes. Exit Performance Panel with Back if present. Stop all other diagnostic sessions. Keep the cable connected and leave the controller alone during the transfer. Use one installer at a time.

1. Launch the installer. Press **Enter** for English, **Enter** to install and **Enter** for Frutiger. Confirm that you are parked, enter the SSH alias and ZGW address. The installer checks the folder state, QNX version, HMI libraries, plugin connectors, speed and DME identity. Use **3** if you only want the check. An existing exact installation returns `active` without a fresh compatibility trial. Unknown versions and connector conflicts stop installation.
2. Review the selected car and the warning. Type **INSTALL** to continue. Any other reply cancels before writing.
3. The tool copies a verified one-pass MOST reader to RAM, checks 12 DME fields and removes the temporary reader. It then stages six app files outside the active plugin folder. After a byte comparison, another compatibility check and a zero-speed check it moves the folder into place. There is no DME programming or automatic restart. Speed checks are intermittent.
4. Wait for **Final state on disk · active**. Restart iDrive using the normal method for your vehicle while parked. Wait for the main menu to return. Open **Vehicle information → Performance Panel**. An active folder alone does not establish a successful launch.
5. Check both temperature rows and RPM when data is available. If desired, disconnect ENET after installation, leave via Back and reopen. Watch for 45 seconds. A dash means no fresh sample. Do not induce knock or misfires to test the display.

### Terminal options

Run one command per session. Windows users can substitute `py -3` for `python3`.

| Command | Effect |
|---|---|
| `python3 install.py verify` | Offline integrity check |
| `python3 install.py status` | Inspect the folder through SSH. No gateway required |
| `python3 install.py check` | Read-only compatibility checks for a new installation |
| `python3 install.py install --font noto` | First install with bundled Noto Sans Bold |
| `python3 install.py install` | Guided first install or re-enable this same release |
| `python3 install.py disable` | Move this verified release out of the active folder |

## Rollback

This installer only adds a new panel. It refuses to overwrite a different installation. To return to the previous menu, close the panel if reachable, park and select **5**. Enter the same connection details and type **DISABLE**. After `disabled`, restart iDrive while parked. The files remain outside Plugins for re-enabling with **4**. No other plugin is moved.

If iDrive loops, keep the car parked. If SSH and speed checks still work and the panel reader is idle, try **5**. The disable path requires the exact package but does not require a running HMI or another MOST trial. If connectivity, speed or file verification fails, stop and use your established recovery procedure. Never delete the Plugins directory.

## If something stops

| Result | Next step |
|---|---|
| `absent` | No public installation. Run compatibility checks |
| `staged` | Incomplete, recognized transfer. Restore the link, run status, then use **4** with the same release |
| `disabled` | A complete copy is outside Plugins. A transfer interrupted immediately before activation can also leave this state |
| `active` | Exact files found on disk. Check the screen after restart |
| Unknown files / Etch 216 conflict | Keep the existing installation. Do not rename files or change the ID to force installation |
| Timeout or SSH error | Stop. Restore the connection and use **2** before retrying. Loss of SSH can leave a temporary helper in RAM |
| Unsupported HMI, DME or MOST | Keep the previous configuration. Report the failed check without personal data |
| Only oil, coolant and RPM | The iDrive data path is working. Exit via Back, close external diagnostics, wait and reopen. If this persists, disable the panel and report it |
