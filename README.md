# GoPro Bridge BLE

**ESP32 ↔ GoPro BLE ↔ Flight Controller MSP**

GoProBridgeBle is an ESP32-based bridge for controlling a GoPro camera over BLE and exposing camera status, recording control, presets and selected camera settings to a flight controller over MSP.

The current development branch also contains **KISS-specific MSP test/injection support** and Betaflight Custom OSD Message support.

---

## Current features

| Feature | Description |
|---|---|
| **GoPro BLE** | Scan, connect, reconnect and maintain a bonded GoPro connection |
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
│   ├── Esp32CamBridge.*     BLE connection and bridge control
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
