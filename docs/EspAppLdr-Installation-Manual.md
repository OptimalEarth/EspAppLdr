# EspAppLdr build and installation manual

**Applies to** microWatt / classic ESP32 with 8 MB flash  
**Source baseline** [EspAppLdr commit d23c706](https://github.com/OptimalEarth/EspAppLdr/tree/d23c706), firmware version `2026-12-03-3`

The installation has two stages. USB upload installs the initial loader image in **app0**. The running loader then copies and verifies itself into **app1**. When provisioning is complete, **app1** holds EspAppLdr and **app0** is available for the operational application. For daily commands see the [EspAppLdr operator manual](EspAppLdr-Operator-Manual.md).

## 1. Prepare the board and source

- Use stable USB power, a data cable and the correct microWatt COM port. Disconnect field loads for bench work. Back up the SD card and preserve the operational firmware and settings needed to restore an in-service unit.
- The initial serial upload writes the sketch to `app0` and can update the bootloader, partition table and boot-selection data. Provisioning then writes `app1`. Treat this as a fresh installation or a planned service operation on a device you can restore.
- Open or clone the [EspAppLdr repository](https://github.com/OptimalEarth/EspAppLdr). The sketch entry point is **`EspAppLdr/EspAppLdr.ino`** relative to the repository root. Keep `partitions.csv` and `sketch.yaml` beside the `.ino`, along with the source files. Use the normal firmware configuration with test mode disabled.

## 2. Compile and upload over USB

### Option A · Arduino IDE 2

1. In **Boards Manager**, install **esp32 by Espressif Systems 3.3.12**. If the package is absent, add the [Espressif stable board index](https://espressif.github.io/arduino-esp32/package_esp32_index.json) under **File → Preferences → Additional Boards Manager URLs**.
2. In **Library Manager**, install **RTClib 2.1.4** and **Adafruit BusIO 1.17.4**.
3. Open `EspAppLdr/EspAppLdr.ino` and select the settings below. Arduino IDE uses these menu settings. The CLI profile is stored separately in `sketch.yaml`.

| Arduino IDE setting | Value |
|---|---|
| Board | ESP32 Dev Module |
| Flash size | 8 MB |
| Partition scheme | Custom |
| Flash mode / frequency | QIO / 80 MHz |
| CPU frequency | 240 MHz |
| Upload speed | 921600 |
| Erase All Flash Before Sketch Upload | Disabled |
| PSRAM | Disabled |
| Arduino runs on / Events run on | Core 1 / Core 1 |
| Core Debug Level | None |
| Port | The microWatt COM port |

4. Click **Verify**. Inspect the result before proceeding. Confirm `partitions.csv` is present beside the sketch. The program-size maximum printed in the build summary is not proof that the intended partition table was used.
5. Close serial monitors, confirm the board and port, then click **Upload**. Wait for upload completion and reset before opening the monitor at **115200 baud**.

### Option B · Arduino CLI or CLion

Run these from the repository root in PowerShell. Use the actual location of `arduino-cli.exe`. This example uses the Windows Arduino IDE 2 bundled executable and its configuration.

```powershell
$cli = 'D:\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
$config = "$env:USERPROFILE\.arduinoIDE\arduino-cli.yaml"
$sketch = (Resolve-Path '.\EspAppLdr').Path
$build = "$env:LOCALAPPDATA\EspAppLdr\clion-build"
$port = 'COM7'

& $cli --config-file $config compile --profile microwatt --build-path $build $sketch
```

Continue after a successful compile. Set `$port` to the actual COM port, close any serial monitor using it and run:

```powershell
& $cli --config-file $config upload --profile microwatt --build-path $build --port $port $sketch
```

This uploads the binaries from that build directory. In CLion, the equivalent is your **Build EspAppLdr** external tool followed by **Upload EspAppLdr** against the same build directory. Or use **Build and Upload EspAppLdr** with `compile --upload` to build fresh before flashing. The `microwatt` profile pins the board and library settings. Add `--verbose` to the compile command if you need to inspect compile or upload preparation.

## 3. Confirm the initial loader in app0

Connect a serial terminal to the same port at **115200 baud** with a newline terminator. Reset if needed and capture the startup banner. Send:

```text
identity?
status?
partitions?
```

Before provisioning, **Running must be app0** at **0x10000** and the loader destination must be **app1** at **0x3D0000**. Each app slot is **0x3C0000 bytes**. The bootloader can select only the layout actually flashed, so use the reported partition values rather than assuming the build settings took effect.

The ordinary install policy can be disabled while the loader runs in `app0`. The dedicated provisioning command is the supported way to move it. Stop if the banner identifies another application, the layout differs, or the loader reports startup confirmation failure.

## 4. Provision into app1

### Recommended first install · Stay in the loader

Send this over USB serial while EspAppLdr is running in `app0`:

```text
appLdr2App1 1
```

Wait for the copy and verification, including `OK appLdr2App1 stage=copy_verified next_boot=app1`, then let the board reboot. Keep power connected. When the banner returns, run:

```text
identity?
partitions?
status?
```

Verify **Running = app1**, **Boot = app1**, **AppLoader = app1**, and **Target = app0**. Confirm the reported version/build and that flash/boot policy is enabled for the operational target. A provisioning hold is expected in this mode. The board remains in EspAppLdr so you can inspect it and install the operational app separately.

### Optional one-pass provisioning · Install and boot the SD default

Use this only while the loader still runs in `app0`, when you are ready to replace that image with the operational app. Prepare the SD card with a known-good raw application binary in `/apps`. Copy the repository's `boot.txt` to the card as **`/boot.cfg`**, using the real image filename:

```ini
Boot_Protocol_Version=1
Default_App=Example.bin
```

Run `apps?`, `boot?`, and `verify default`. With the expected image confirmed, send:

```text
appLdr2App1 0
```

The board copies the loader, boots into app1, installs the selected app into app0, and attempts to boot it. Capture the copy and install verification and confirm the operational app's banner. Have its documented return-to-loader method ready. To inspect or install manually first, use mode **1** instead.

## 5. Troubleshooting and handover

| Symptom | Check |
|---|---|
| Upload cannot open COM port | Close Arduino Serial Monitor, CLion Serial Monitor/Terminal sessions, or PuTTY if using the port. Confirm the COM port and data cable. |
| Upload succeeds but starts an unexpected image | Check the startup banner and `partitions?`. On a previously provisioned device, record the current boot target and use the board's approved recovery procedure before retrying. |
| `requires_loader_running_in_app0` | Check the running slot, image identity and partition labels. If the loader is already in app1 and its version is correct, provisioning is complete. |
| `sd_default_unavailable` | For mode 0, check the mounted SD card, root `boot.cfg`, `Default_App` and the binary in `/apps`. Mode 1 lets you provision and remain in the loader while you diagnose the SD files. |
| Reboot arrives back in loader after mode 0 | Capture the provisioning message and run `status?`, `partitions?`, `recovery?` and `logs?`. Check recovery/hold state and whether the install completed before issuing a boot command. |
| Need USB recovery | Use the documented microWatt USB bootloader entry for your board revision with the verified sketch and original partition table. Follow the provisioning checks again before installing operational firmware. |

Record the device ID, Git commit/tag, firmware version/build ID, the build method, and the final partition report. If the unit is handed over running the operational app, record that application's version and the exact method for returning to EspAppLdr.
