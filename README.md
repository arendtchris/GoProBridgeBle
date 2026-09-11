# GoPro Bridge BLE (ESP32)

**ESP32 ↔ GoPro (Open GoPro BLE) ↔ Betaflight (MSP)**

Bridge that puts live action-cam status into your FPV OSD, starts/stops recording from an AUX channel, and can change GoPro settings from the flight controller over MSP.

> Hardware: **ESP32-C3** (primary) · Firmware focus: **Betaflight** (Custom Messages + MSP)  
> Camera: **GoPro** via [Open GoPro BLE](https://gopro.github.io/OpenGoPro/)

---

## What it does

| Feature | Description |
|--------|-------------|
| **OSD telemetry** | 4× Betaflight Custom Messages (CAMLINK-style layout) |
| **RC shutter** | Configurable AUX channel → start/stop recording |
| **BLE link** | Scan, bond, reconnect; multi-packet Open GoPro responses |
| **Status / settings** | Battery, REC time, remaining time, resolution, FPS, model |
| **MSP settings API** | Generic set/get settings (e.g. from OSD menu / Lua) |
| **Web terminal** | SoftAP for BLE config: scan, reconnect, bonds, REC/STOP |
| **Armed → Wi‑Fi off** | SoftAP disabled while the craft is armed (less RF noise) |

### OSD layout (Custom Message 0–3)

```text
REC 3:23          ← recording + clip duration  /  REC OFF  /  NOLINK
85% 1H50M         ← battery + remaining video time
5.3K 25           ← resolution + FPS
HERO11            ← model (max. 6 chars, uppercase)
```

Serial log mirrors the same four lines (`MSG0`…`MSG3`).

---

## Hardware

| Signal | ESP32-C3 (default) | Notes |
|--------|-------------------|-------|
| MSP RX | GPIO 20 | ← FC TX |
| MSP TX | GPIO 21 | → FC RX |
| 5 V / GND | from FC | common ground |

Cross **TX ↔ RX**. One free UART on the FC, **MSP @ 115200**.

**Board (Arduino IDE):** ESP32C3 Dev Module · partition scheme **Huge APP** (≈3 MB app) recommended.

---

## Betaflight setup

1. **Ports:** enable **MSP** on the UART used by the ESP (115200).
2. **OSD:** enable **Custom Message 1–4** (indices 0–3 in firmware) and place them on the screen.
3. Optional: map an AUX switch for recording (thresholds default 1700 / 1300).

Works with analog, HDZero, Walksnail, DJI video links — the ESP talks to the **FC**, not the VTX.

---

## Quick start

1. Flash this sketch (ESP32 Arduino core, **NimBLE-Arduino**, **ESPAsyncWebServer**, **AsyncTCP**, **ArduinoJson**).
2. Power the board, open Serial (115200) or join Wi‑Fi:
   - SSID: `GoProBridge`
   - Password: `gopro1234`
   - URL: `http://192.168.4.1`
3. Put the GoPro in pairing mode → **Scan** / **Reconnect** in the web UI (or Serial commands).
4. Confirm OSD lines update; test AUX shutter and/or web **REC** / **STOP**.

---

## Python / Nanopb

Create the Python virtual environment from the project root:

```bash
python -m venv .venv
(source .venv/bin/activate) or (.venv\Scripts\activate)
python -m pip install nanopb 
python -m pip install grpcio-tools
python tools/generate_nanopb.py
```

Activate it:

```bash
# Windows
.venv\Scripts\activate

# macOS / Linux
source .venv/bin/activate
```

---

## Web terminal commands

| Command | Action |
|---------|--------|
| `scan` | BLE scan + connect |
| `reconnect` | Disconnect and connect via bonds |
| `rec` / `stop` | Shutter on / off |
| `bonds` / `clear` | List / delete bonds |
| `aux` / `aux <n>` | Show / set RC shutter channel (0-based, stored in NVS) |
| `status` / `hw` | Link status / hardware info |
| `settings` / `get` / `set` | Query and change GoPro settings |
| `presets` | List cached GoPro presets |
| `help` | Help |

Buttons: **REC**, **STOP**, **Scan**, **Reconnect**.

---

## MSP API (custom, FC ↔ ESP)

| ID | Direction | Role |
|----|-----------|------|
| `0x4001` | FC → ESP | **SET_SETTING** `[id][len][value…]` (generic Open GoPro setting) |
| `0x4002` | ESP → FC | **SET_RESULT** `[id][status][len][value…]` |
| `0x4003` | FC → ESP | **GET_SETTINGS** |
| `0x4004` | ESP → FC | **SETTINGS_REPORT** (currently Res + FPS) |

Also used internally: MSP_STATUS (armed), MSP_RC (AUX), MSP2_SET_TEXT (Custom OSD).

---

## Project layout

```text
GoProBridgeBle.ino   Main loop, MSP handlers and OSD
Camera.h / .cpp      NimBLE client, Open GoPro query/command, bonds
msp.h / .cpp         MSP v1/v2, Custom Text / OSD
WebTerminal.h / .cpp SoftAP, WebSocket, command handling and logging
CommandParser.*      JSON/text command helper
config.h             Pins, Wi‑Fi, RC defaults
```

---

## Compared to similar products

This project is in the same problem space as commercial modules such as **CAMLINK** (it’s FPV) and **RECon32**, with a different trade-off: **own protocol extensions** and flexible Betaflight requirements. Licensing is up to you (private, shared, or open source later).

| | This project | CAMLINK | RECon32 |
|--|--------------|---------|---------|
| Source / license | Your choice | Closed product | Early-access / private source |
| MCU | ESP32-C3 | Custom module | ESP32-C3 / S3 |
| Cameras | GoPro (Open GoPro) | Multi-brand (model list) | GoPro + some DJI |
| OSD | 4 custom messages | 4 custom messages | 2 custom messages |
| BF requirement | Flexible (Custom Msg + MSP) | ≥ 2025.12 | ≥ 2025.12.1 (API 1.47) |
| Settings from FC | MSP `0x4001`… | Presets / setup UI | Portal / RC focus |
| Setup | SoftAP web terminal | SoftAP + polished UI | SoftAP portal + USB web install |

Use this if you want to **modify behaviour**, add MSP features, or run on an ESP32-C3 you already own.

---

## Configuration (`config.h`)

- `MSP_RX_PIN` / `MSP_TX_PIN` – per chip
- `MSP_RC_SHUTTER_CH` – default AUX index (runtime: `aux <n>`, NVS)
- `MSP_RC_HIGH_THRESHOLD` / `LOW` – REC on/off
- `WIFI_AP_SSID` / `PASS` – SoftAP

Debug: set `appDebug` in the sketch to enable verbose BLE/MSP logs.

---

## Safety notes

- Experimental DIY firmware — bench-test without props.
- The bridge does **not** control motors or flight modes; it only uses MSP telemetry/RC and camera BLE.
- Wi‑Fi SoftAP is for ground configuration; it is turned off when the FC reports **armed**.

---

## License

**Not required to be open source.** Choose what fits you (private, shared, commercial, or an open license later).

Open GoPro is a protocol by GoPro; this project is an independent implementation and is not affiliated with GoPro, it’s FPV, or RECon32.

---

## Credits

- [Open GoPro](https://gopro.github.io/OpenGoPro/) – BLE protocol documentation  
- NimBLE-Arduino, ESPAsyncWebServer, ArduinoJson  
- Betaflight MSP / Custom Messages ecosystem  
