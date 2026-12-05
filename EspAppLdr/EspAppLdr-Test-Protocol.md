# EspAppLdr bench test protocol

**Platform** · microWatt, ESP32 Dev Module, 8 MB flash, custom partition table\
**Tester** __________________ **Date** __________________ **Supervisor** __________________\
**Git commit/tag** __________________ **Firmware version/build ID** __________________\
**Board ID / serial number** __________________ **COM port** __________________

## 1. Prepare the bench

Use a dedicated microWatt with USB data cable, stable power, a backed-up bench SD card and a spare empty card. Disconnect pumps, relays and other field loads. Use the board's documented recovery input and a bench computer with Arduino IDE or the validated CLion Arduino CLI tool. Use a BLE client, a browser and, if fitted, the DS3231, BMP280, ADS1115 and SX1276. Reserve write, boot and fault tests for a recoverable bench board.

Ask the supervisor for these fixtures before starting:

- **Loader image** built for the recorded commit with the custom 8 MB layout, plus the approved USB restore procedure.
- **Applications A and B** as raw ESP32 application binaries, with distinct serial startup banners, known SHA-256 hashes and a documented way to return to the loader. Use bench applications that leave field outputs off. A merged flash image is suitable only if the documented USB restore procedure calls for it.
- **Negative images** consisting of a truncated copy of A, a harmless file with a non-binary extension and a file larger than 3,932,160 bytes. Put valid A and B in `/apps`; keep negative fixtures separate until needed.
- **Bench configuration** with a distinctive unit number, test-only credentials and a boot file with `Boot_Protocol_Version=1` and `Default_App=<filename of A>`. Have the supervisor provide the BLE authorization code separately.

### Resolve the configuration filename before testing

The inspected source archive defines **`/boot.cfg`, `/setup.cfg`, and `/setup.private.cfg`** in `AppLdrCommon.h`, while the archive ships **`boot.txt`, `setup.txt`, and `setup.private.txt`**. Check the constants and the USB upload scripts in the exact commit under test. Use the runtime filenames for the main tests and record the mismatch as a packaging defect if present. Test the distributed files as shipped separately. In the inspected archive, `Upload-WTgSetup.ps1` also looks for a local `setup.cfg`; the protocol uses the explicit-path `Send-WTgSetup.ps1`.

### Know the expected flash layout

| Role or partition | Offset | Size |
|---|---:|---:|
| NVS | 0x9000 | 0x5000 |
| OTA data | 0xE000 | 0x2000 |
| Operational app0 | 0x10000 | 0x3C0000 |
| Loader app1 | 0x3D0000 | 0x3C0000 |
| SPIFFS | 0x790000 | 0x40000 |
| Core dump | 0x7D0000 | 0x30000 |

Use USB serial at **115200 baud** with a newline terminator. Capture serial output from power-on and note the time and test ID in your evidence. During an install confirmation, enter uppercase `YES` only when expressly instructed. Any other input cancels the pending install. Close the monitor before scripts or flashing tools open the same COM port. Keep credentials and transfer payloads out of evidence.

Mark each test **Pass**, **Fail**, **Blocked** or **N/A**. Record each failed substep. For Blocked or N/A, give the missing dependency or build limitation. A compile or upload success alone does not establish that the board booted the intended partition.

## 2. Provision and confirm the baseline

| ID | Procedure | Expected result and evidence |
|---|---|---|
| P01 | Build with the `microwatt` CLI profile. Confirm the intended ESP32 core and compare the generated partition table with the table above. If the release supports Arduino IDE, run Verify there with ESP32 Dev Module, 8 MB flash and Custom partitions. | Both requested builds succeed. Record versions and partition evidence. |
| P02 | On the recovery-capable bench board, use the approved USB procedure to load the loader into app0. Reset and run `identity?`, `status?`, `partitions?`. | Loader banner identifies the build. app0 is running and app1 is the loader destination. Record actual boot selection and flash policy. |
| P03 | From app0, try `appLdr2App1 2`. Then run `appLdr2App1 1` with stable power. Capture the reboot and repeat `partitions?` and `status?`. | Invalid argument rejected. Valid operation reports copying and reboots into app1. Loader stays active; app0 is the operational target. Check the provisioning hold report when applicable. |
| P04 | From app1 try `appLdr2App1 1` again. | Rejected because the running loader must be in app0. Partition roles and active image stay intact. |
| P05 | On a separately restored app0 loader, first try `appLdr2App1 0` with the SD default unavailable. Restore the valid default A, repeat the command and watch the complete handoff. | Missing default prevents provisioning mode 0. With A available the loader copies to app1, resumes handoff there, installs A to app0 and boots A. Confirm A’s banner and then return to app1 with the supplied fixture procedure. |

## 3. Commands, bring-up and setup

| ID | Procedure | Expected result and evidence |
|---|---|---|
| C01 | Run `help?`, `status?`, `identity?`, `partitions?`, `recovery?`, `apps?`, `boot?`, `startup?`, `wifi?`, `logs?`, then send `status` and an unknown command. | Help and status complete. Outputs agree on identity, roles, SD, default and radio state. Bare status gets the query-suffix error; unknown input gets an actionable error. Record any help/dispatcher mismatch. |
| C02 | With the complete fixture connected, run `bringup?`. Then power down, disconnect one optional peripheral at a time, restart into loader service and rerun. Restore all peripherals. | SD, RTC, LoRa, barometer and ADS1115 report correctly for hardware fitted. Missing devices are identified and USB command access remains available. |
| C03 | Run `time` and `time?`. Set a valid time using `setrtc YYYY-MM-DD HH:MM:SS`, read it back, then set a known equivalent timestamp with `unixtime UNIX_TIME`. Check again after reboot and after short power removal with backup fitted. Try malformed calendar and Unix arguments. | Calendar, Unix value and temperature are reported when RTC is fitted. Time advances and survives power loss with working backup; malformed input is rejected. Restore the bench clock. |
| C04 | With A and B present, run `apps?`, `startup <filename B>`, `startup?`, `boot?`, then select A by its current list number. Try a nonexistent filename or out-of-range number. Reboot and check selection. | Both selectors resolve correctly. New default persists where the build supports it, without installing or rebooting on selection. Invalid selection preserves the prior default. |
| C05 | Back up bench setup files. Close the terminal and use the sender examples below. Test first upload, rejection when the target exists without `-Replace`, and replacement with `-Replace`. Inspect exact SD bytes offline and check unit identity after reloading or rebooting. | Public and private files go to their respective runtime paths. Refused replacement keeps original bytes. Successful upload reports completion; stored bytes match the input. |
| C06 | On the spare fixture, test upload without SD, empty and oversized input, transfer interruption and clean retry. For receiver-level checks use only an approved harness and a dummy file. Try an idle transfer frame without starting a session. | Invalid transfers are refused or time out, committed data remains intact, and a later valid transfer succeeds. Record whether rejection came from the script or firmware. Transfer frames are not echoed. |
| C07 | Record `logs?`, run `reboot`, reopen the monitor if needed and read logs again. | Reboot is visible on USB. Relevant startup and prior SD-backed events are available. Record empty or missing-log behavior on the spare card. |

```powershell
.\Send-WTgSetup.ps1 -Port COM7 -Path '.\bench-setup.txt' -Replace
.\Send-WTgSetup.ps1 -Port COM7 -Path '.\bench-private.txt' -Private -Replace
```

Substitute the actual COM port and fixture paths. Omit `-Replace` for the overwrite refusal test.

## 4. BLE and local Wi-Fi

| ID | Procedure | Expected result and evidence |
|---|---|---|
| T01 | Start with BLE off. Use a short GPIO4/reed actuation, then hold more than 2 seconds and less than 10 seconds and release. Check LED, serial state and BLE scan. Repeat the valid gesture to turn BLE off, then on. | Short gesture leaves state unchanged; valid gestures toggle BLE. Advertisement, USB reporting and observed LED behavior agree. Repeat with an overlong hold and record rejection. |
| T02 | Connect a new BLE peer using the firmware's command service. Wait for authorization; test an incorrect code, a fresh successful login using the bench code, and an unauthenticated idle connection through the 60-second timeout. Run `status?` and `apps?` after successful login; test `uploadsetup` over BLE. | Bad or missing authorization provides no command access; timeout disconnects. Authorized read commands work. Setup transfer requires USB. USB remains usable. |
| T03 | Reconnect the same authorized peer, then a different untrusted peer. With working RTC, reboot and check known-peer recognition. On a bench fixture, have the supervisor test after the 24-hour trust interval or advance the fixture clock and restore it afterward. | Peer trust is scoped to the authorized peer and expires. If RTC is missing, record any loss of trust across restart and its startup warning. |
| T04 | Run `addapp`, then `wifi?`. Join the printed open bench AP and browse to `http://192.168.4.1`. Upload a valid uniquely named app. Try a duplicate name, a wrong extension, corrupt or oversized image and cancel a transfer. Then run `exitaddapp`; repeat with the browser Exit action. | Valid app becomes visible in `apps?` and passes `verify`. Failed or interrupted files do not become usable apps or replace the original. Session exit stops the upload service and AP. Keep this open AP isolated from field use. |
| T05 | With a valid private Wi-Fi password, run `sdmanager`, join its reported AP and open the printed URL. Test login with incorrect and correct credentials (username `admin`, bench password). Repeat `sdmanager`, then send `status?` while it is active; stop with `exitsdmanager`. Test startup with password missing and while `addapp` is active. | Correct login grants access; incorrect credentials are rejected. Reissuing `sdmanager` reports the connection. Other commands are gated during the session. Exit stops the service and restores command access. Invalid configuration or conflicting mode is refused. |
| T06 | In the SD manager use a sacrificial folder only. List volumes/files, create a folder and text file, edit/save and reopen, upload/view/download a file, check details, search, rename, copy, move and delete. Compare downloaded bytes. Confirm that private setup and its staging/backup files are hidden or denied through ordinary UI controls. | File contents, metadata and directory changes match each operation. Sensitive setup files remain protected. Record duplicate/overwrite behavior and any unsupported feature. |

## 5. Image verification, install and boot

Start these cases with the loader in app1 and a documented return-to-loader method. Record the active and selected boot partitions at each transition.

| ID | Procedure | Expected result and evidence |
|---|---|---|
| I01 | Run `verify <filename A>`, `verify <number for A>` and `verify default` with A selected. Check the SHA-256 against the fixture. Try missing, truncated, invalid and oversized images. | Valid image length, hash and available metadata are reported; invalid inputs fail. Running and boot selections stay unchanged. |
| I02 | Record the pre-test image using `verifyflash`. Run `install <filename A>` and enter `NO`; repeat with lowercase `yes`. Try `install` on a corrupt image. | Only uppercase `YES` authorizes the write. Cancel and validation failures preserve the existing target image and boot selection. |
| I03 | Run `install default`, confirm with `YES` and capture flash read-back. Repeat with B selected by filename or list number. Use `verifyflash` after each installation. | Source and flash hashes match; installed record and install log agree. Loader remains running in app1 until boot is requested. Confirm app0 was the target each time. |
| I04 | With a valid installed record and B in app0, run `bootapp` and observe B’s banner. Return to app1, temporarily move the installed record off the SD, and repeat `bootapp`. Use `verifyflash` then `bootapp existing`; observe B and restore the record afterward. | Managed boot runs the recorded matching image and refuses a missing/invalid record. The existing-image command validates and can boot the valid app0 without the SD record. |
| I05 | With supervisor approval use a spare board or fixture with an invalid app0 and app1 loader intact. Run `verifyflash` and `bootapp existing` with recovery active. Separately test a supplied test-mode or invalid-layout build. | Invalid target cannot boot. In disabled-write mode, flash/boot mutations are refused. Restore the baseline before continuing. |

## 6. Recovery, fallback and rollback

| ID | Procedure | Expected result and evidence |
|---|---|---|
| R01 | On a loader with provisioning hold cleared through the approved procedure, prepare valid A in app0. Reset from app1 with SD removed; repeat with a mounted SD whose `/apps` directory is empty. | Fallback validates app0 and boots A independently of its SD record. Capture startup evidence for each case. |
| R02 | Repeat the fallback conditions, first with the documented GPIO4 recovery input asserted at reset and then with root `/RECOVERY.WTG` on an empty-apps card. With marker present, run `recovery?`. Remove the trigger and repeat. | Each recovery trigger suppresses automatic app boot and permits loader access. `recovery?` reports applicable input/marker states. Removing the trigger restores normal fallback, assuming hold is clear. |
| R03 | On a spare board, repeat with no valid app0. If available, also exercise a provisioning-hold fixture with a valid app0 and missing or empty SD. | Invalid fallback leaves loader accessible. Provisioning hold suppresses automatic fallback. Record the reason printed at startup. |
| R04 | On a supervisor-prepared fixture with ESP-IDF OTA rollback enabled, arrange a loader boot in pending-verification state. Capture successful confirmation. Separately use an approved failing image to exercise rollback before confirmation, then identify the running slot and image. | A healthy candidate confirms and stays bootable. The failing candidate reverts to the expected known-good image on an applicable rollback-enabled fixture. A plain serial flash or successful app boot alone does not demonstrate rollback. |
| R05 | Supervisor-only fault case on a spare board. Interrupt a staged file transfer, then on a separately recoverable fixture interrupt one app0 write and restart into app1. Restore via the documented procedure if necessary. | No partial SD transfer is offered as a valid app. Partial app0 is rejected; intact loader remains available or is recovered by the approved USB procedure. Record the observed recovery path and any data loss. |

## 7. Close out and sign off

1. Restore the normal bench SD files, RTC setting and expected boot target. Remove recovery markers, corrupt images and temporary folders. Stop the AP and disconnect BLE.
2. Capture final `identity?`, `partitions?`, `status?` and `logs?`. Save before/after hashes, serial transcripts, relevant screenshots and test build identifiers. Use a fresh copy of the following row for each test and link the evidence by filename.
3. For a failure, report exact steps, expected and observed results, first error, board and build, partition context, and whether it reproduced after a clean reset.

| Test ID | Result | Observed result / evidence filename | Issue or blocked reason |
|---|---|---|---|
| | | | |
| | | | |
| | | | |

**Pass** ____ **Fail** ____ **Blocked** ____ **N/A** ____\
**Tester signature** __________________ **Reviewer signature** __________________

**Coverage basis** · Corrected EspAppLdr source archive, including AppLdrMgr command dispatch, AppLdrCommon, AppLdrConfig, AppLdrStartupPolicy, AppLdrRollbackMgr, WebFileManager, the serial upload scripts and partitions.csv. Test cases are procedures with expected results. Hardware results must be recorded by the tester. Review command names and config filenames against the exact commit before running the protocol.
