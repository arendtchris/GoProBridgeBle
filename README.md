# GoPro Bridge BLE

**ESP32 ↔ GoPro BLE ↔ Flight Controller MSP**

GoProBridgeBle is an ESP32-based bridge for controlling a GoPro camera over BLE and exposing camera status, recording control, presets and selected camera settings to a flight controller over MSP.

The current development branch also contains **KISS-specific MSP test/injection support** and Betaflight Custom OSD Message support.

---

## Current features

| Feature | Description |
|---|---|
| **GoPro BLE** | Scan, connect, reconnect and maintain a bonded GoPro connection |
| **Blackmagic BLE (initial)** | Separate BLE transport, secure pairing, status/timecode notifications and Camera Control packet writes |
| **Session 5 keep-alive** | Periodic keep-alive handling for GoPro Session 5 connections |
| **Recording control** | Start/stop GoPro recording from MSP/RC or the web terminal |
| **RC / USER modes** | USER1 controls recording; USER2–USER4 load GoPro presets 1–3 |
| **USER mapping** | Reads Betaflight USER mode ranges and supports persistent local overrides |
| **Camera status** | Battery, recording state, recording duration and remaining video time |
| **Camera settings** | Query/set selected GoPro settings, including resolution and FPS |
| **Presets** | Discover, cache, list and load GoPro presets |
| **Hardware information** | Query camera hardware/model information |
| **Custom OSD** | Sends four camera status lines to the FC using MSP2 Custom Text |
| **MSP bridge** | MSP v1/v2 communication between ESP32 and FC |
| **KISS test support** | Dedicated sequential MSP test code for KISS flight controllers |
| **Web terminal** | Wi-Fi SoftAP with browser terminal, WebSocket logging and REC/STOP/Scan/Reconnect buttons |
| **Persistent configuration** | RC/USER mappings and license data are stored in ESP32 NVS |
| **License system** | Device-ID based license activation/checking |
| **Armed Wi-Fi shutdown** | SoftAP is switched off when the FC reports the craft as armed |

---

## OSD output

The bridge currently provides four Custom OSD messages:

```text
MSG1  REC 3:23
MSG2  85% 1H50M
MSG3  5.3K 25
MSG4  HERO11
```

The exact text is generated from the current GoPro state.

If the camera is disconnected, the bridge reports:

```text
OFFLINE
```

The four messages are sent through MSP2 Custom Text and can be displayed by Betaflight OSD.

---

## RC / USER mode control

The current firmware uses the Betaflight USER modes:

| FC mode | Bridge action |
|---|---|
| **USER1** | GoPro recording start/stop |
| **USER2** | Load GoPro preset 1 |
| **USER3** | Load GoPro preset 2 |
| **USER4** | Load GoPro preset 3 |

### Enable USER1–USER4 in Betaflight (Modes tab)

If **USER1–USER4** are not displayed in the Modes tab, open the **CLI** and enter:

```text
set pinio_box = 40,41,42,43
save
```

After the restart, USER1–USER4 will be available in the Modes tab.

1. Find **USER1**, click **Add Range**, select the desired AUX channel and adjust the yellow range for the desired switch position.
2. **USER1 ON** = Start Recording  
   **USER1 OFF** = Stop Recording
3. Optionally assign **USER2–USER4** the same way for GoPro presets 1–3.

The bridge requests these mode ranges from the FC via `MSP_MODE_RANGES` and can optionally override them locally via the terminal.

Example terminal command (local override, stored in NVS):

```text
aux 1 1 1700 2100
```

This assigns USER1 to AUX1 with an active range of 1700–2100 µs.

Remove a local override:

```text
aux clear 1
```

Show all USER mappings:

```text
aux
```

The mappings are stored persistently in ESP32 NVS.

---

## MSP / FC communication

The bridge uses:

### MSP v1

For normal FC communication, including:

- `MSP_STATUS` — armed state
- `MSP_RC` — RC channel values
- `MSP_MODE_RANGES` — USER mode ranges
- basic API/status requests

### MSP v2

The current custom GoPro commands are:

| Command | Direction | Function |
|---|---|---|
| `0x4001` | FC → ESP | Set GoPro setting |
| `0x4002` | ESP → FC | Setting result |
| `0x4003` | FC → ESP | Request settings |
| `0x4004` | ESP → FC | Settings report |
| `0x4005` | FC → ESP | Request setting capabilities |
| `0x4006` | ESP → FC | Setting capabilities report |

Capability requests contain `[settingId]`. The ESP32 queries GoPro BLE Get Setting Capabilities (`0x32`) and replies with `[settingId, count, value...]`. Betaflight filters its local Resolution/FPS labels against those values. FPS capabilities are queried again after a resolution change.

Betaflight Custom Text is also used for the four OSD messages.

---

## KISS MSP test support

The repository contains a separate MSP test harness under `EspTest/`.

It supports two test profiles:

```text
Betaflight
KISS
```

The KISS profile uses a conservative command list containing only commands intended for the KISS FC. This test code is separate from the normal bridge startup and is useful when developing or verifying MSP communication with KISS hardware.

The test case is selected in:

```text
EspTest/EspTest.ino
```

---

## Hardware

The firmware supports:

- **ESP32-C3**
- **ESP32-C6**
- **ESP32-S3**

Default MSP pins:

| MCU | MSP RX | MSP TX |
|---|---:|---:|
| ESP32-C3 | GPIO 20 | GPIO 21 |
| ESP32-C6 | GPIO 17 | GPIO 16 |
| ESP32-S3 | GPIO 18 | GPIO 17 |

Connect:

```text
FC TX  → ESP RX
FC RX  ← ESP TX
GND    ↔ GND
```

MSP baud rate:

```text
115200
```

The board selection and pins are defined in:

```text
src/config.h
```

---

## Software requirements

The project is an Arduino ESP32 project.

Required libraries:

- **NimBLE-Arduino**
- **ESPAsyncWebServer**
- **AsyncTCP**
- **ArduinoJson**

The project uses its own lightweight GoPro preset/protobuf parsing code. **nanopb is no longer required.**

There is no Python/nanopb generation step in the current firmware.

---

## Quick start

1. Open the project in Arduino IDE.
2. Select the appropriate ESP32 board.
3. Install the required Arduino libraries.
4. Select the correct board-specific partition scheme if required by the build.
5. Flash `GoProBridgeBle.ino`.
6. Connect the ESP32 MSP UART to a free FC UART configured for MSP at 115200 baud.
7. Power the FC/ESP32.
8. Put the GoPro into pairing mode if it is not already bonded.
9. Use the web terminal or serial terminal to scan/connect.

---

## Web terminal

When the bridge is running, it creates a Wi-Fi SoftAP.

Default configuration:

| Setting | Value |
|---|---|
| SSID | `GoProBridge` |
| Password | `gopro1234` |
| Channel | 1 |
| Web interface | `http://192.168.4.1` |

The browser interface provides:

- REC
- STOP
- Scan
- Reconnect
- live terminal output
- command input

The SoftAP is automatically disabled after the FC reports **ARMED**.

---

## Terminal commands

Select the active camera with `camera`, `camera bm` or `camera gopro`. A selection change is saved and restarts the ESP32. For first-time Blackmagic pairing, keep the serial monitor open and enter the six-digit PIN shown by the camera when prompted.

Serial and web terminal use the same command interface.

### Connection

```text
scan
reconnect
bonded
bonded <n>
bonds
clear
channels
```

### Recording

```text
rec
stop
```

### Camera status

```text
status
hw
info
osd
```

### Settings

```text
settings
get <id>
set <id> <value>
```

Example:

```text
get 2
set 2 27
get 3
set 3 8
```

### Presets

```text
presets
load <index>
```

### USER mode mapping

```text
aux
aux <user> <auxChannel> <start> <end>
aux clear <user>
usermodes
```

### Device / license

```text
device
LICENSE:<json>
clearlicense
```

### Help

```text
help
```

---

## GoPro protocol implementation

The bridge communicates with the GoPro using the **Open GoPro BLE protocol**.

The implementation currently handles:

- BLE service/characteristics
- command requests/responses
- query requests/responses
- status updates
- setting updates
- hardware information
- preset discovery
- preset loading
- selected setting changes
- multi-packet message assembly
- bonded reconnect
- Session 5 keep-alive

GoPro protocol handling is implemented in the `src/` code and does not depend on generated nanopb sources.

---

## Project structure

```text
GoProBridgeBle.ino
│
├── src/
│   ├── Esp32CamBridge.*     Active camera selection and bridge control
│   ├── BlackmagicBle.*      Blackmagic BLE scan, pairing and GATT transport
│   ├── Blackmagic.*         Blackmagic camera state and control packet builder
│   ├── ICamera.h            Common camera interface
│   ├── Camera.*             GoPro protocol/state handling
│   ├── GoProProtocol.*      Protocol constants
│   ├── msp.*                MSP v1/v2 and Custom OSD
│   ├── MsgAssembler.*       Multi-packet response assembly
│   ├── PresetIdParser.*     Lightweight preset parsing
│   ├── ProtoBuff.*          Lightweight protobuf/preset handling
│   ├── PresetControl.*      Preset loading
│   ├── WebTerminal.*        SoftAP/WebSocket terminal
│   ├── AppSettings.*        Persistent NVS settings
│   ├── License.*             Device license handling
│   ├── config.h             MCU pins and configuration
│   └── SerialDebug.*        Debug output
│
└── EspTest/
    ├── EspTest.ino
    └── MspSequentialQueryTest.*
```

---

## Configuration

Main configuration is in:

```text
src/config.h
```

Important values include:

- MSP baud rate
- MSP RX/TX pins
- SoftAP SSID/password/channel
- default RC shutter channel
- RC recording thresholds
- polling intervals

Runtime USER mode overrides are stored in ESP32 NVS.

---

## Debugging

Set:

```cpp
bool appDebug = true;
```

in `GoProBridgeBle.ino` to enable verbose debug output.

The serial monitor uses:

```text
115200 baud
```

The web terminal mirrors relevant output over its WebSocket connection.

---

## Safety

This is experimental FPV/camera bridge firmware.

- Bench-test without propellers.
- The bridge does not control motors or flight modes.
- MSP is used for FC status/RC information and camera-related communication.
- The Wi-Fi SoftAP is intended for configuration on the ground.
- Do not rely on the camera bridge for any safety-critical flight function.

---

## License

The project contains a device-based license mechanism. The repository license terms should be treated separately from the runtime license/activation mechanism.

The project is an independent implementation and is not affiliated with GoPro.

---

## Credits

- [Open GoPro](https://gopro.github.io/OpenGoPro/) — GoPro BLE protocol documentation
- NimBLE-Arduino
- ESPAsyncWebServer
- AsyncTCP
- ArduinoJson
- Betaflight MSP / Custom Text ecosystem


---

## Blackmagic Pocket Cinema Camera 4K (BLE)

This section documents the Bluetooth Low Energy interface of the **Blackmagic Pocket Cinema Camera 4K (BMPCC 4K)**. It is based on Blackmagic Design's official Pocket Cinema Camera 4K manual and the Blackmagic Camera Control protocol documentation.

### BLE services

The camera exposes the standard Bluetooth Device Information Service and a Blackmagic-specific camera service.

| Service / Characteristic | UUID | Access / purpose |
|---|---|---|
| Device Information Service | `180A` | Standard device information |
| Camera Manufacturer | `2A29` | Read manufacturer name (`Blackmagic Design`) |
| Camera Model | `2A24` | Read camera model (for example, `Pocket Cinema Camera 4K`) |
| Blackmagic Camera Service | `291D567A-6D75-11E6-8B77-86F30CA893D3` | Main camera-control service |
| Outgoing Camera Control | `5DD3465F-1AEE-4299-8493-D2ECA2F8E1BB` | Encrypted; write Camera Control protocol messages to the camera |
| Incoming Camera Control | `B864E140-76A0-416A-BF30-5876504537D9` | Encrypted; enable notifications to receive Camera Control messages |
| Timecode | `6D8E2110-86F1-41BF-9AEF-451D87E976C8` | Encrypted; notifications provide timecode |
| Camera Status | `7FE8691D-95DC-4FC5-8ABD-CA74339B51B9` | Encrypted; notifications provide camera state |
| Device Name | `FFAC0C52-C9FB-41A0-B063-CC76282EB89C` | Write a device name (maximum 32 characters) shown in the camera Bluetooth menu |
| Protocol Version | `8F1FD018-B508-456F-8F82-3D392BEE2706` | Read the supported Camera Control protocol version |

**Important:** Use the Timecode UUID documented in the Pocket Cinema Camera 4K manual above. Some general Blackmagic protocol references and other camera manuals show a different Timecode UUID; do not silently substitute it.

### BLE security and pairing

The Camera Control, Timecode and Camera Status characteristics are encrypted.

1. Connect to the camera and discover its services and characteristics.
2. Initiate access to an encrypted characteristic. A write to Camera Status with value `0x01` (power on) is one documented way to trigger pairing.
3. The camera displays a six-digit PIN in its Bluetooth Setup menu.
4. Enter/confirm that PIN through the ESP32 BLE security interface.
5. After successful bonding/pairing, the encrypted characteristics can be read, written and subscribed to for notifications.

The ESP32 implementation must support BLE bonding and the passkey/PIN flow. A successful GATT connection alone is not sufficient.

### Camera Status flags

Camera Status is an 8-bit bit field delivered through notifications.

| Flag | Meaning |
|---:|---|
| `0x00` | None |
| `0x01` | Camera Power On |
| `0x02` | Connected |
| `0x04` | Paired |
| `0x08` | Versions Verified |
| `0x10` | Initial Payload Received |
| `0x20` | Camera Ready |

Writing `0x00` to Camera Status powers a connected camera off; writing `0x01` powers it on.

### Timecode

Subscribe to notifications on the Timecode characteristic. The timecode is encoded as a 32-bit BCD value in `HH:MM:SS:mm` format.

Example:

```text
09:12:53:10 -> 0x09125310
```

### Camera Control messages

The Outgoing and Incoming Camera Control characteristics carry the Blackmagic Camera Control protocol. The BLE transport uses the same message definitions as the Blackmagic SDI Camera Control Protocol; BLE does not define a separate set of camera-control commands.

Use the official protocol manual for:
- message framing and packet structure;
- command, category and parameter identifiers;
- data types and operation values;
- supported camera-control parameters;
- example packets and multi-packet handling.

Do not assume that every command documented for another Blackmagic camera is supported by the Pocket Cinema Camera 4K. Verify the supported behavior on the target camera and firmware.

### Suggested ESP32 integration sequence

1. Scan for the camera and identify it using the Device Information Service and/or advertised device name.
2. Connect and discover the Blackmagic Camera Service.
3. Read the Protocol Version characteristic where available.
4. Establish bonding using the six-digit PIN flow.
5. Subscribe to Camera Status and Incoming Camera Control notifications.
6. Subscribe to Timecode notifications if timecode is required.
7. Send Camera Control messages through Outgoing Camera Control.
8. Parse incoming Camera Control messages and update the bridge camera state.

### Official references

- [Blackmagic Pocket Cinema Camera 4K – Installation and Operation Manual (Developer Information / Bluetooth Camera Control)](https://documents.blackmagicdesign.com/UserManuals/BlackmagicPocketCinemaCamera4KManual.pdf)
- [Blackmagic Camera Control – Developer Manual (Bluetooth and SDI Camera Control Protocol)](https://documents.blackmagicdesign.com/DeveloperManuals/BlackmagicCameraControl.pdf)
- [Blackmagic Camera Control protocol data (JSON, community-maintained)](https://docs.rs/crate/blackmagic-camera-control/latest/source/PROTOCOL.json)

The official Blackmagic manuals are authoritative. The JSON protocol definition is a useful machine-readable development aid, but should be checked against the official manual and the actual BMPCC 4K firmware.


## Camera abstraction

The application-facing camera state is exposed through `ICamera` (`src/ICamera.h`). The existing GoPro implementation (`Camera`) implements this interface, and `Blackmagic` (`src/Blackmagic.h/.cpp`) provides the first Blackmagic state/protocol implementation.

- Use `Esp32CamBridge::camera()` for protocol-independent camera state and OSD data.
- Use `Esp32CamBridge::goproCamera()` only for GoPro-specific features such as presets, GoPro setting IDs, payload builders and response waiters.
- Blackmagic BLE UUIDs, status flags, timecode decoding and Camera Control packet construction are defined in `BlackmagicProtocol.h` and `Blackmagic.h/.cpp`.

**Integration status:** the bridge now selects either the GoPro or Blackmagic BLE transport at startup. The selection is stored in NVS and can be changed from the terminal:

```text
camera
camera bm
camera gopro
```

Changing the camera restarts the ESP32 so the BLE security configuration and transport are initialized cleanly. The Blackmagic driver scans for the Blackmagic Camera Service, connects, performs encrypted/bonded pairing, subscribes to Camera Status, Timecode and Incoming Camera Control, and can write Camera Status or a caller-built Camera Control packet. The terminal command `power on|off` sends the documented Camera Status power value. On first pairing, enter the six-digit PIN displayed by the camera in the **serial monitor** when prompted.

**Current limitations:** incoming Camera Control packets are logged but not yet decoded into all camera properties. The BMPCC 4K recording start/stop command mapping is not enabled yet; GoPro-specific settings and presets remain GoPro-only. Battery/storage values are unavailable until the camera exposes a supported status mapping.
