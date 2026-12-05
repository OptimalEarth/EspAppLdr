# EspAppLdr operator manual

**Applies to** microWatt / classic ESP32, custom 8 MB layout  
**Source baseline** [EspAppLdr commit d23c706](https://github.com/OptimalEarth/EspAppLdr/tree/d23c706), firmware version `2026-12-03-3`

EspAppLdr is the maintenance firmware in `app1`. It can validate and install an operational firmware binary into `app0`, then select which image runs at reset. This manual starts with EspAppLdr installed. For a fresh board, see [Build, upload and provision EspAppLdr](EspAppLdr-Installation-Manual.md).

## 1. Connect to the loader

1. Use a USB data cable and open the ESP32 COM port in Arduino Serial Monitor, PuTTY, or another serial terminal. Set **115200 baud, 8 data bits, no parity, 1 stop bit**, and a newline terminator. Close other programs using that COM port.
2. If EspAppLdr is running, send the commands below. Reset to capture the startup banner only when a reset is appropriate for the connected equipment.
3. Before installing an application, confirm that **Running and AppLoader are app1**, **Target is app0**, and the layout and flash policy permit writes. Compare the device ID with the unit you intend to service.

```text
help?
identity?
status?
partitions?
bringup?
```

If the operational app answers instead, use that app's documented return-to-loader command or service procedure. An ordinary reset can restart the operational app. The loader's GPIO4 and SD recovery checks run only after the ESP32 has started EspAppLdr.

## 2. Prepare the SD card and select an application

The current firmware reads the following paths. Windows may hide extensions. Confirm the actual filenames before inserting the card.

| Path | Use |
|---|---|
| `/apps/Example.bin` | Raw operational ESP32 application binary built for this hardware and layout. Use the sketch's application `.bin`, such as `Sketch.ino.bin`. Keep merged, bootloader and partition binaries out of `/apps`. |
| `/boot.cfg` | Default-app configuration at the SD root. The repository supplies `boot.txt` as a template. Rename the copy placed on the card to `boot.cfg`. |
| `/setup.cfg` | Optional unit configuration. The loader reads `Unit_Num` here. |
| `/setup.private.cfg` | Local credentials, including the SD manager password if used. Keep it private. |
| `/RECOVERY.WTG` | Optional root marker that suppresses automatic app boot when the loader starts. Remove it after service if automatic fallback is wanted. |

Example SD root `boot.cfg`:

```ini
Boot_Protocol_Version=1
Default_App=Example.bin
```

Replace `Example.bin` with the actual application filename. An app image must fit the **0x3C0000-byte (3,932,160-byte)** app slot. Save the existing SD contents before replacing files.

## 3. Verify, install and boot

Send each line individually. Replace `Example.bin` with the actual name, or use its current number from `apps?`. The exact uppercase confirmation is `YES`. Any other response cancels the pending installation.

```text
apps?
startup Example.bin
boot?
verify default
install default
YES
verifyflash
bootapp
```

- `startup` selects the default. It does not write firmware or reboot.
- `verify` checks the SD image and reports its SHA-256. Compare it with the known distribution hash when available.
- `install` writes the selected binary to `app0`. Wait for the flash read-back SHA-256 match. Keep power connected through the operation.
- `verifyflash` inspects the existing image in flash. `bootapp` requires a valid SD default and an installation record naming that default. It checks that the target image is bootable before switching.
- After reboot, confirm the expected **operational app banner** or other application-specific startup evidence. `app0` can remain selected on subsequent resets. Arrange a return-to-loader path before booting an unfamiliar application.

For storage-independent recovery of an already installed app, use `verifyflash` followed by `bootapp existing`. This validates the flash image without requiring the SD installation record. Confirm independently that it is the intended firmware for the unit before booting it.

## 4. Transfer files without removing the SD card

### Application upload page

1. Run `addapp` with the SD mounted. Join the printed Wi-Fi SSID from a nearby computer. This AP is open, so use it only in a controlled local environment.
2. Open the printed URL, normally `http://192.168.4.1`, and upload the application `.bin`. An existing app with the same name is refused. An upload adds a validated file to SD.
3. Run `exitaddapp` or use the page's Exit link. Confirm the new file with `apps?`, then use the installation sequence above.

### SD file manager

1. In `/setup.private.cfg`, set `WiFi_Pass` or `WiFi_Password` to an 8–63-character printable password. Exit `addapp` first.
2. Send `sdmanager`. Join the printed AP and open the printed URL. Sign in as **admin** using the same password as the AP.
3. Use the browser to list, upload, download, view, edit or organize SD files. Leave loader records under `/apploader` alone during normal operation. Send `exitsdmanager` to stop the service and restore the ordinary command prompt.

### USB setup upload on Windows

Close the serial terminal, open PowerShell in the sketch directory and run one of the following. Replace COM7 and the local filenames. Add `-Replace` only when you intend to overwrite a file on the SD card.

```powershell
.\Send-WTgSetup.ps1 -Port COM7 -Path '.\my-setup.txt'
.\Send-WTgSetup.ps1 -Port COM7 -Path '.\my-private-setup.txt' -Private
```

The script's `-Path` selects your local file. The firmware writes to `/setup.cfg` or `/setup.private.cfg` regardless of that local extension. Reopen the terminal and use `identity?` after reboot to confirm a changed unit number.

## 5. Diagnostics and recovery

| Need | Command or action |
|---|---|
| Read device, build, storage and partition status | `identity?`, `status?`, `partitions?` |
| Test fitted peripherals | `bringup?` reports SD, RTC, LoRa, barometer and ADS1115. Compare results with the hardware actually fitted. |
| Read or set DS3231 time | `time?`; `setrtc YYYY-MM-DD HH:MM:SS`; or `unixtime UNIX_SECONDS` with a numeric value. Read back afterward. |
| Check current default, recovery, upload mode or event history | `boot?`, `startup?`, `recovery?`, `wifi?`, `logs?` |
| Wireless command terminal | With the loader already running, hold the supported GPIO4/reed control for more than 2 and less than 10 seconds, then release to toggle BLE. Connect with a BLE UART client, subscribe to TX notifications and send newline-terminated commands to RX. Use the authorization code supplied by the maintainer. USB setup uploads require USB. |
| Prevent automatic app boot while the loader starts | Place `RECOVERY.WTG` at the SD root or use the board's documented active-low GPIO4 recovery input during loader startup. Verify with `recovery?`. |
| Loader starts with SD missing or no app images | Without recovery or provisioning hold, the loader can validate and boot the existing `app0`. If validation fails it stays in the loader. A provisioning hold after `appLdr2App1 1` suppresses this fallback until a successful explicit boot path clears it. |
| Help or restart | `help?` lists available commands. `reboot` restarts the ESP32. Save logs before restarting if investigating a fault. |

If an installation fails before the hash match, stay in the loader and capture `status?`, `partitions?` and `logs?`. Correct the SD or image problem and retry before selecting `app0`. If the board cannot reach the loader through the installed application's service procedure, follow the supported USB recovery process in the installation manual.
