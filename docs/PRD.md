# Product Requirements Document (PRD): DIY RFID Cat Litter Box Latch

**Status:** Draft v1.0
**Hardware Baseline:** Rev 2.0 ([rfid_cat_litter_box_controller_rev_2_5v_boost_n_p_high_side_drivers.html](rfid_cat_litter_box_controller_rev_2_5v_boost_n_p_high_side_drivers.html)) + Rev 2.1 Green Status LED addition
**Context Reference:** [PROJECT_CONTEXT.md](PROJECT_CONTEXT.md)
**Target Framework:** PlatformIO / Arduino-ESP32 (`-std=c++14`, native Unity unit-test suite)

---

## 1. Purpose & Scope

### 1.1 Problem Statement
Build a battery-powered, RFID-gated cat litter box latch that prevents an unauthorized resident cat from entering a new cat's litter box while remaining mechanically fail-safe for any cat exiting the box.

### 1.2 Core Goals
- **Default-Locked Entry:** Inward access is blocked until an authorized 125 kHz collar tag is verified.
- **Fail-Safe Mechanical Exit:** The litter box flap swings freely outward at all times; firmware failure or battery depletion can never trap a cat inside.
- **Multi-Month Battery Life:** Power-gate both the 5 V boost converter + RFID reader (Stage 1) and the SG90 servo (Stage 2) so heavy loads draw 0 µA at idle, using low-power sleep between proximity checks.
- **Simple Local Operation:** Support multiple authorized tags, button-driven enrollment and wipe, manual override, and clear visual status feedback via a single external green LED.
- **Bench-Friendly & Testable:** Support an optional pin-compatible 0.42" OLED debug board, an interactive USB-CDC Serial diagnostic/calibration CLI, and host-side Unity unit tests mirroring the `servo-skull-onboard-controller` architecture.

### 1.3 Non-Goals (v1.0)
- Wi-Fi, BLE, MQTT, Home Assistant, or cloud telemetry (omitted to maximize battery life and simplify firmware).
- Battery voltage telemetry (`VBAT` ADC divider is not present in Rev 2.0 hardware).
- Automated litter cleaning cycles or weight sensing.

---

## 2. Hardware Contract

### 2.1 Target Boards
- **Production:** **ESP32-C3 SuperMini** (16-pin footprint, RISC-V, native USB-CDC, no ULP coprocessor; RTC wake pins are `GPIO 0–5`).
- **Bench Debug Drop-In:** **ESP32-C3 0.42" OLED** (pin-compatible 16-pin footprint; integrated 72×40 SSD1306 I2C OLED on `GPIO 5` SDA / `GPIO 6` SCL).

### 2.2 Pinout Contract (Rev 2.0 + Green Status LED)

| Signal | ESP32-C3 Pin | Direction / Mode | Hardware Interface & Constraints |
| :--- | :--- | :--- | :--- |
| `IR_ADC` | `GPIO 0` (`ADC1_CH0`) | Analog Input | `R2` (10 kΩ) pull-up to `+3.3V`; 940 nm black phototransistor collector→pin, emitter→GND. Reflected IR pulls voltage **DOWN** (`delta = ambient - pulsed`). |
| `SERVO_PWM` | `GPIO 1` | PWM / Digital Out | Via `R11` (1 kΩ) anti-backfeed resistor to SG90 PWM. **Must detach PWM and drive LOW before turning `SERVO_EN` OFF.** |
| `BTN_LEARN` | `GPIO 3` | RTC Wake Input | External `R7` (10 kΩ) pull-up to `+3.3V`, active-LOW to GND. Software-debounced. |
| `BTN_OVERRIDE` | `GPIO 4` | RTC Wake Input | External `R8` (10 kΩ) pull-up to `+3.3V`, active-LOW to GND. Software-debounced. |
| `OLED_SDA` | `GPIO 5` | Reserved / I2C SDA | Unconnected in production; used only when `ENABLE_OLED_DEBUG` is enabled. |
| `OLED_SCL` | `GPIO 6` | Reserved / I2C SCL | Unconnected in production; used only when `ENABLE_OLED_DEBUG` is enabled. |
| `BOOST_RFID_EN` | `GPIO 7` | Digital Out (`HIGH`=ON) | Stage 1 N/P high-side driver (`Q1A` AO3400 + `R3` 100 kΩ pull-down → `Q1B` SI2301 + `R4` 47 kΩ pull-up to `VBAT`). Switches `VBAT` upstream of DC-DC 5.00 V Boost + Grove 125 kHz RFID. |
| `BOOST_RFID_EN` | `GPIO 7` | Digital Out (`HIGH`=ON) | Stage 1 N/P high-side driver (`Q1A` AO3400 + `R3` 100 kΩ pull-down → `Q1B` SI2301 + `R4` 100 kΩ pull-up to `VBAT`). Switches `VBAT` upstream of DC-DC 5.00 V Boost + Grove 125 kHz RFID. |
| `STATUS_LED` | `GPIO 8` *(recommended)* | Digital Out (**Active-LOW**) | **Rev 2.1 addition:** External Green LED wired **active-LOW** (`+3.3V` → `R12` 330–470 Ω → Green LED → `GPIO 8`). See §2.3 for strapping rationale & `GPIO 2` alternative. |
| `SERVO_EN` | `GPIO 10` | Digital Out (`HIGH`=ON) | Stage 2 N/P high-side driver (`Q2A` AO3400 + `R5` 100 kΩ pull-down → `Q2B` SI2301 + `R6` 47 kΩ pull-up to `+5.00V`). Switches regulated `+5.00V` to SG90 servo (`C1` 100–220 µF optional). |
| `SERVO_EN` | `GPIO 10` | Digital Out (`HIGH`=ON) | Stage 2 N/P high-side driver (`Q2A` AO3400 + `R5` 100 kΩ pull-down → `Q2B` SI2301 + `R6` 100 kΩ pull-up to `+5.00V`). Switches regulated `+5.00V` to SG90 servo (`C1` 220 µF 10 V optional). |
| `RFID_RX` | `GPIO 20` | UART RX (`9600 8N1`) | Grove RFID 5 V TX via `R9` (2.2 kΩ) / `R10` (3.3 kΩ to GND) divider → `3.00V`. Bind to `HardwareSerial(1)` (`rx=20, tx=-1`) so UART never touches `GPIO 21`; keep debug `Serial` on native USB-CDC. |
| `IR_LED_DRV` | `GPIO 21` | Digital Out (`HIGH`=ON) | Via `R1` (100 Ω, ~20 mA) to Clear 940 nm IR LED anode; cathode→GND. Pulsed for ~100 µs only during proximity reads. |

### 2.3 Green Status LED Wiring Note (ESP32-C3 Strapping Safety)
On the ESP32-C3, the only remaining free header pins are strapping pins (`GPIO 2`, `GPIO 8`, `GPIO 9`), where `GPIO 2` **must be HIGH** during both SPI Boot and Download Boot, and `GPIO 8` **must be HIGH** during Download Boot (don't care for SPI Boot):
- **Recommended (`GPIO 8`, active-LOW):** Wire `+3.3V → R12 (330–470 Ω) → Green LED (Anode→Cathode) → GPIO 8`. This never pulls `GPIO 8` LOW at reset (safe for both normal boot and flashing), draws `0 µA` when `GPIO 8` is HIGH or high-Z in sleep, and requires no extra resistor. *(Side effect: the SuperMini's onboard blue LED on `GPIO 8` blinks in sync inside the enclosure.)*
- **Alternative (`GPIO 2`, active-LOW + 10 kΩ pull-up):** If completely separating the external green LED from the onboard blue LED is preferred, wire `+3.3V → R12 (330–470 Ω) → Green LED → GPIO 2` **plus** a `10 kΩ` pull-up resistor directly from `GPIO 2` to `+3.3V` (ensuring `GPIO 2` stays solidly above `VIH` at boot below the LED forward voltage). Changing the pin is a single constant in `src/config/Pins.h`.
- **Avoid:** Do not wire an active-HIGH LED directly from `GPIO 2` or `GPIO 8` to `GND`, as it can pull the strapping pin below `VIH` during reset/flashing.

### 2.4 Critical Electrical Sequencing Invariants
Firmware **must** enforce these hardware safety rules at all times:
1. **Stage 2 Depends on Stage 1:** In Rev 2.0, `Q2B` taps the `+5.00V` output of the boost converter gated by `Q1B`. Therefore, **any servo actuation** (unlock, relock, manual override, or bench test) must:
   1. Set `BOOST_RFID_EN` (`GPIO 7`) `HIGH` (if not already on) and wait `BOOST_SETTLE_MS` (default `50 ms`).
   2. Set `SERVO_EN` (`GPIO 10`) `HIGH` and wait `SERVO_POWER_SETTLE_MS` (default `20 ms`).
   3. Attach LEDC PWM on `SERVO_PWM` (`GPIO 1`), command target angle, and hold for `SERVO_MOVE_MS` (default `450 ms`).
   4. **Detach PWM and call `digitalWrite(SERVO_PWM, LOW)`** (anti-backfeed through `R11`).
   5. Set `SERVO_EN` (`GPIO 10`) `LOW`.
   6. Set `BOOST_RFID_EN` (`GPIO 7`) `LOW` (unless an RFID scan is actively in progress).
2. **Sleep Pin Hygiene:** Before entering sleep, guarantee: `IR_LED_DRV = LOW`, `SERVO_PWM = LOW`, `SERVO_EN = LOW`, `BOOST_RFID_EN = LOW`, `STATUS_LED = OFF` (HIGH / input).
3. **Cold-Boot Latch Sync:** On power-on reset, initialize `SERVO_PWM = LOW` and power rails OFF first, then perform a single controlled move to `LOCK_ANGLE` so physical latch position is guaranteed to match firmware state (`SLEEP_POLL` / Locked).
4. **USB Flashing Reminder:** Flip `SW_PWR` OFF before connecting USB-C to the ESP32-C3 so USB 5 V cannot backfeed `VBAT`.

---

## 3. Functional Requirements & State Machine

### 3.1 Top-Level Finite State Machine

```mermaid
stateDiagram-v2
    [*] --> BOOT_INIT
    BOOT_INIT --> SLEEP_POLL: Servo synced to LOCKED

    SLEEP_POLL --> RFID_SCAN: IR delta >= threshold
    SLEEP_POLL --> LEARN_MODE: BTN_LEARN held >= 1.0s
    SLEEP_POLL --> WIPE_TAGS: BTN_LEARN held >= 5.0s
    SLEEP_POLL --> MANUAL_OVERRIDE: BTN_OVERRIDE short press
    SLEEP_POLL --> BENCH_DIAG: Serial CLI command received

    RFID_SCAN --> UNLOCKED: Authorized tag matched
    RFID_SCAN --> DENIED_COOLDOWN: Unauthorized tag OR scan timeout
    RFID_SCAN --> MANUAL_OVERRIDE: BTN_OVERRIDE short press

    UNLOCKED --> RELOCKING: Grace elapsed & IR clear OR max timeout
    UNLOCKED --> MANUAL_OVERRIDE: BTN_OVERRIDE short press

    RELOCKING --> SLEEP_POLL: Servo locked & power cut

    DENIED_COOLDOWN --> SLEEP_POLL: Cooldown elapsed & IR clear (or cap)

    LEARN_MODE --> SLEEP_POLL: Tag saved / duplicate / list full / timeout / cancel
    WIPE_TAGS --> SLEEP_POLL: NVS cleared & LED cue complete

    MANUAL_OVERRIDE --> MANUAL_OVERRIDE: BTN_OVERRIDE short press (toggle Lock/Unlock)
    MANUAL_OVERRIDE --> RELOCKING: BTN_OVERRIDE long press >= 1.0s (exit to Auto)

    BENCH_DIAG --> SLEEP_POLL: 'exit' command or idle timeout
```

### 3.2 Proximity Wake Polling (`SLEEP_POLL`)
- Wake periodically every `POLL_INTERVAL_MS` (default **250 ms**) via light-sleep timer, or immediately via GPIO wake on `BTN_LEARN` (`GPIO 3` LOW) / `BTN_OVERRIDE` (`GPIO 4` LOW).
- **Ambient-Rejected IR Measurement:**
  1. Read `ambient = analogRead(IR_ADC)` (optionally average 2–4 fast samples).
  2. Drive `IR_LED_DRV` `HIGH` for `IR_PULSE_US` (default **100 µs**).
  3. Read `pulsed = analogRead(IR_ADC)`.
  4. Immediately drive `IR_LED_DRV` `LOW`.
  5. Compute `delta = ambient - pulsed` (clamped at 0 if negative).
- Trigger transition to `RFID_SCAN` when `delta >= ir_threshold` (optionally require 2 consecutive positive triggers if bench tests show noise spikes, configurable via `IR_CONFIRM_SAMPLES`, default `1`).
- If below threshold and no button is pressed, return to light sleep immediately.

### 3.3 RFID Scanning & Protocol Parsing (`RFID_SCAN`)
- Enable Stage 1 (`BOOST_RFID_EN = HIGH`), wait `RFID_STARTUP_MS` (default **120 ms**) for DC-DC boost + Grove 125 kHz reader startup, flush stale UART RX bytes.
- Listen on `HardwareSerial(1)` (`9600 bps, 8N1`, `RX = GPIO 20`) for up to `RFID_SCAN_WINDOW_MS` (default **1800 ms**).
- **Grove 125 kHz EM4100/EM4200 UART Frame Contract (14 bytes):**
  - Byte `0`: `STX` (`0x02`)
  - Bytes `1..10`: 10 uppercase ASCII hex characters (`0-9`, `A-F`) representing 5 data bytes (1-byte version/customer + 4-byte tag ID)
  - Bytes `11..12`: 2 ASCII hex characters representing the 1-byte XOR checksum of the 5 data bytes (`b0 ^ b1 ^ b2 ^ b3 ^ b4`)
  - Byte `13`: `ETX` (`0x03`)
- **Validation Rules:**
  - Reject malformed framing, non-hex characters, buffer overflows, or checksum mismatches.
  - On first valid tag:
    - If present in authorized tag store → cut/transition cleanly to `UNLOCKED`.
    - If **not** present in authorized tag store → cut Stage 1 immediately, play Denied LED cue, enter `DENIED_COOLDOWN`.
  - If `RFID_SCAN_WINDOW_MS` expires with no valid tag → cut Stage 1, enter `DENIED_COOLDOWN` (no error blink needed, or subtle debug log only).

### 3.4 Authorized Unlock & Relock (`UNLOCKED` → `RELOCKING`)
- On entering `UNLOCKED`:
  - Play Authorized LED cue (2× quick blinks).
  - Execute safe servo sequence (§2.4) to move latch to `UNLOCK_ANGLE` (default `90°`, tunable via NVS/CLI), then cut both Stage 2 and Stage 1 power while the gearbox holds the latch open with 0 mA draw.
- **Relock Timing Policy:**
  - Maintain a base grace window of `UNLOCK_GRACE_MS` (default **6000 ms**).
  - Sample the IR sensor periodically (every ~250–500 ms in light sleep) during `UNLOCKED`. Each time IR detects presence (`delta >= ir_threshold`), extend the grace timer up to a hard maximum cap of `UNLOCK_MAX_MS` (default **25000 ms**).
  - Once either (a) the grace window expires with IR clear, or (b) `UNLOCK_MAX_MS` is reached → enter `RELOCKING`.
- On entering `RELOCKING`:
  - Execute safe servo sequence (§2.4) to move latch to `LOCK_ANGLE` (default `0°`, tunable via NVS/CLI) and cut power → return to `SLEEP_POLL`.

### 3.5 Unauthorized / Timeout Cooldown (`DENIED_COOLDOWN`)
- Prevents continuous boost/RFID power draw if the unauthorized cat lingers in the entrance tunnel.
- Keep Stage 1 and Stage 2 OFF for at least `DENIED_COOLDOWN_MS` (default **3000 ms**), then wait until IR reads clear (`delta < ir_threshold`) or a max re-check backoff (e.g., **10000 ms**) before returning to `SLEEP_POLL`.

### 3.6 Multi-Tag Enrollment & Wipe (`BTN_LEARN` on `GPIO 3`)
- Software-debounced (default `DEBOUNCE_MS = 30 ms`, non-blocking state machine).
- **Short accidental tap (< 1.0 s):** Ignored (prevents accidental enrollment if a cat brushes the button).
- **Hold `1.0 s .. < 5.0 s` (released before 5.0 s, or entered at 1.0 s and upgraded if held to 5.0 s):**
  - Recommended UX:
    - At `1.0 s` continuous hold, start blinking Green LED slowly to indicate **Learn ready**; if released between `1.0 s` and `5.0 s`, enter `LEARN_MODE`.
    - If kept held continuously until `5.0 s`, transition directly to `WIPE_TAGS` (so the user gets immediate tactile/visual clarity and never accidentally wipes).
- **`LEARN_MODE` Behavior:**
  - Energize Stage 1 (`BOOST_RFID_EN = HIGH`) and scan for up to `LEARN_TIMEOUT_MS` (default **15000 ms**), blinking Green LED steadily.
  - On valid tag read:
    - If tag is already enrolled → confirm with Learn Success cue (no duplicate created).
    - Else if stored count < `MAX_AUTHORIZED_TAGS` (`8`) → persist to NVS and play Learn Success cue.
    - Else (storage full) → play Error/Full cue.
  - Pressing `BTN_LEARN` briefly during `LEARN_MODE` cancels early.
  - Always cut Stage 1 before returning to `SLEEP_POLL`.
- **`WIPE_TAGS` Behavior:**
  - Erase all authorized tags from NVS (`count = 0`).
  - Play Wipe Confirmed LED cue.
  - Return to `SLEEP_POLL` (locked).

### 3.7 Manual Override (`BTN_OVERRIDE` on `GPIO 4`)
- Software-debounced (`DEBOUNCE_MS = 30 ms`).
- **Short press (< 1.0 s):**
  - If in automatic mode (`SLEEP_POLL`, `RFID_SCAN`, `UNLOCKED`, `DENIED_COOLDOWN`) → enter `MANUAL_OVERRIDE` in **Manual Unlocked** state (actuate servo to `UNLOCK_ANGLE`, cut power, play Override-Unlocked LED cue).
  - If already in `MANUAL_OVERRIDE` → toggle between **Manual Unlocked** and **Manual Locked** (actuate servo accordingly, cut power, play corresponding LED cue).
- **Long press (≥ 1.0 s) while in `MANUAL_OVERRIDE`:**
  - Play Exit-Override LED cue, transition to `RELOCKING` (ensuring latch is Locked), and resume automatic `SLEEP_POLL`.
- **Power Behavior in `MANUAL_OVERRIDE`:**
  - IR polling and RFID scanning are **completely paused**.
  - After LED cue finishes, MCU sleeps with **GPIO-only wakeup** on `BTN_OVERRIDE` (`GPIO 4` LOW) — deep sleep (or zero-timer light sleep) for minimum quiescent draw (~20–35 µA target in deep sleep; see §4).

### 3.8 Green Status LED Patterns (`STATUS_LED`)
All cues are non-blocking and turn the LED completely OFF before sleep.

| Event / State | Green LED Pattern |
| :--- | :--- |
| Boot / Ready | 1× short blink (150 ms ON) |
| Authorized Tag → Unlock | 2× quick blinks (100 ms ON / 100 ms OFF) |
| Unauthorized Tag → Denied | 1× long blink (600 ms ON) |
| Learn Hold Armed (at 1.0 s) / `LEARN_MODE` Waiting | Slow blink (250 ms ON / 250 ms OFF) |
| Learn Success (saved or already enrolled) | 3× quick blinks (100 ms) + 500 ms solid |
| Learn Timeout / Storage Full / Cancelled | 4× rapid blinks (80 ms ON / 80 ms OFF) |
| Wipe All Tags Confirmed (held ≥ 5.0 s) | 5× rapid blinks (100 ms) + 800 ms solid |
| Manual Override → Unlocked | 1× long (500 ms) + 1× short (150 ms) |
| Manual Override → Locked | 1× long (500 ms) |
| Exit Manual Override → Auto Mode | 2× medium blinks (250 ms ON / 250 ms OFF) |

### 3.9 Persistent Storage Schema (NVS / `Preferences`)
Namespace: `"rfid_box"`
- `schema_ver` (`uint8_t`): Schema version (`1`)
- `tag_count` (`uint8_t`): `0..8`
- `tag_0` .. `tag_7` (`String` / 10-char uppercase ASCII hex, e.g. `"0A1B2C3D4E"`)
- `lock_angle` (`uint16_t`, default `0`)
- `unlock_angle` (`uint16_t`, default `90`)
- `ir_thresh` (`uint16_t`, default `150` ADC counts — to be tuned on bench)
- `grace_ms` (`uint32_t`, default `6000`)
- `max_unlock_ms` (`uint32_t`, default `25000`)

### 3.10 Optional 0.42" OLED Debug Display (`-DENABLE_OLED_DEBUG`)
- Compiled **only** in the `esp32c3_oled_debug` PlatformIO environment; production builds omit `U8g2` and leave `GPIO 5`/`6` untouched.
- Driver (verified against `noise-pendant` on the exact same ESP32-C3 0.42" OLED board):
  - Library: `olikraus/U8g2@^2.36.15`
  - Constructor: `U8G2_SSD1306_72X40_ER_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE, /* SCL */ 6, /* SDA */ 5)`
  - Bus setup: `begin()`, `setBusClock(400000)`, `setContrast(255)`.
- Compact 4-line layout (72×40 px):
  - Line 1: State (`POLL`, `SCAN`, `OPEN`, `DENY`, `LRN`, `OVR-U`, `OVR-L`, `DIAG`) + Tag count (`T:2`)
  - Line 2: IR readings (`A:3900 D:420`)
  - Line 3: Last tag ID (truncated/full 10-char)
  - Line 4: Last event (`OK`, `NO MATCH`, `SAVED`, `WIPED`)

### 3.11 Serial Bench Diagnostic & Calibration CLI
- Runs on native USB-CDC `Serial` (`115200 bps`), non-blocking line parser.
- When any valid CLI command is received, enters `BENCH_DIAG` (pauses sleep so USB-CDC stays connected and interactive) until `exit` or an idle timeout (e.g., 5 minutes).
- **Commands:**
  - `help` — Print command summary.
  - `status` — Dump current state, pin states, tag count, calibration settings, and last IR/RFID values.
  - `ir sample` — Take one ambient + 100 µs pulsed reading and print `ambient`, `pulsed`, `delta`, `threshold`, `triggered`.
  - `ir stream <on|off>` — Stream IR samples every 250 ms for fur/lighting calibration.
  - `rfid scan [ms]` — Energize Stage 1, print raw hex bytes received from Grove UART, decoded 10-char ID, checksum status, and match result (supports verifying Sure Petcare MPF001 vs EM4100).
  - `servo lock` / `servo unlock` / `servo move <0-180>` — Execute safe power-gated servo move.
  - `servo set-lock <0-180>` / `servo set-unlock <0-180>` — Save tuned angles to NVS.
  - `power boost <0|1>` / `power servo <0|1>` — Manual rail control for bench probing (refuses `servo 1` if `boost` is `0`; enforces `SERVO_PWM = LOW` before `servo 0`).
  - `led test` — Cycle through status LED patterns.
  - `tags list` / `tags add <10HEX>` / `tags remove <10HEX>` / `tags wipe` — Manage NVS authorized tags.
  - `config get` / `config set <ir_thresh|grace_ms|max_unlock_ms> <val>` / `config reset` — Inspect/tune NVS parameters.
  - `sleep deep <sec>` / `sleep light <sec>` — Enter sleep with all rails OFF for multimeter µA verification.
  - `exit` — Return to `SLEEP_POLL`.

---

## 4. Power Management & Sleep Strategy

Because the ESP32-C3 has **no ULP coprocessor**, sleep mode selection is split by operating mode:

1. **Active Proximity Polling (`SLEEP_POLL` & `UNLOCKED` grace monitoring) → Light Sleep (`esp_light_sleep_start`)**:
   - *Why light sleep instead of deep sleep for 250 ms polling?* Full ESP32-C3 deep-sleep cold boot takes ~150–300 ms at ~25–35 mA, which would average >10 mA if woken every 250 ms. Light sleep wakes in ~2–3 ms, samples IR in <0.5 ms, and returns to sleep (~130–240 µA floor), yielding an estimated **~0.4–0.6 mA** average polling draw (**~5–8 months** on a 2500 mAh cell).
   - Wake sources: Timer (`POLL_INTERVAL_MS = 250 ms`) + GPIO LOW on `GPIO 3` (`BTN_LEARN`) and `GPIO 4` (`BTN_OVERRIDE`).
   - Note: Disable Wi-Fi/BT radios completely (`WiFi.mode(WIFI_OFF)` / not linked) and keep CPU frequency at **80 MHz** (lowest Arduino-ESP32 frequency that keeps peripherals/UART/ADC crisp while cutting active draw).
2. **Manual Override (`MANUAL_OVERRIDE`) → Deep Sleep (`esp_deep_sleep_start`)**:
   - No periodic timer needed; wakes strictly on `BTN_OVERRIDE` (`GPIO 4` LOW) via `esp_deep_sleep_enable_gpio_wakeup`.
   - Persist override sub-state (`OVERRIDE_LOCKED` / `OVERRIDE_UNLOCKED`) in `RTC_DATA_ATTR` (and/or NVS) so wakeups immediately know which state to toggle without re-homing the servo on every wake.
   - Target idle draw: **~20–35 µA** (ESP32-C3 deep sleep + onboard LDO quiescent + 0 µA boost/servo leakage via `Q1B`/`Q2B`).
3. **USB Connected / Bench Debug**:
   - Light/deep sleep disconnects ESP32-C3 native USB-CDC. Provide a compile flag (`-DDISABLE_SLEEP_FOR_BENCH`) and automatic sleep suppression while in `BENCH_DIAG` so USB serial debugging remains seamless.

---

## 5. Firmware & Repository Architecture

Mirrors the structure and native testing discipline of `servo-skull-onboard-controller`:

### 5.1 Directory Layout
```text
RFID-Litter-Box/
├── docs/
│   ├── PROJECT_CONTEXT.md
│   ├── PRD.md
│   └── rfid_cat_litter_box_controller_rev_2_5v_boost_n_p_high_side_drivers.html
├── platformio.ini
├── src/
│   ├── main.cpp
│   ├── config/
│   │   ├── Pins.h                  # Single source of truth for Rev 2.0 + LED GPIOs
│   │   └── Config.h                # Default timings, thresholds, limits, version
│   ├── controllers/
│   │   ├── MainController.h/.cpp   # Top-level FSM & event routing
│   │   ├── PowerController.h/.cpp  # Stage 1 / Stage 2 rails + sleep abstraction
│   │   ├── IrSensorController.h/.cpp
│   │   ├── RfidController.h/.cpp   # EM4100/EM4200 frame parser & scan window
│   │   ├── LatchServoController.h/.cpp
│   │   ├── ButtonController.h/.cpp # Non-blocking debounce + short/long/wipe holds
│   │   ├── StatusLedController.h/.cpp
│   │   ├── TagStorage.h/.cpp       # Multi-tag + calibration NVS wrapper
│   │   ├── SerialCli.h/.cpp        # Bench diagnostic & calibration CLI
│   │   └── OledDisplay.h/.cpp      # Optional 0.42" OLED debug renderer
│   └── utilities/
│       └── Logger.h/.cpp
└── test/
    └── test_native/
        ├── unity_config.h
        ├── test_helpers.h
        ├── main_test.cpp
        ├── mocks/                  # Arduino, HardwareSerial, Preferences, ESP32Servo, U8g2, sleep mocks
        ├── rfid_controller_test.cpp
        ├── ir_sensor_test.cpp
        ├── power_controller_test.cpp
        ├── latch_servo_test.cpp
        ├── button_controller_test.cpp
        ├── status_led_test.cpp
        ├── tag_storage_test.cpp
        ├── serial_cli_test.cpp
        └── main_controller_test.cpp
```

### 5.2 PlatformIO Environments (`platformio.ini`)
- `[env:esp32c3_supermini]`: Production ESP32-C3 target (`espressif32`, `board = esp32-c3-devkitm-1`, `framework = arduino`, `-std=c++14`, `-D ARDUINO_USB_MODE=1`, `-D ARDUINO_USB_CDC_ON_BOOT=1`, `upload_port = /dev/ttyACM*`, `monitor_speed = 115200`, `ESP32Servo`, `test_ignore = test_native`).
- `[env:esp32c3_oled_debug]`: Extends `esp32c3_supermini`, adds `-DENABLE_OLED_DEBUG` and `olikraus/U8g2@^2.36.15` for the 0.42" OLED bench board.
- `[env:unity_base]` & `[env:test_native]`: Host `native` platform, `throwtheswitch/Unity@^2.6.0`, `-std=c++14 -Wall -I test/test_native/mocks -DUNITY_INCLUDE_CONFIG_H`, `test_build_src = yes`, `test_ignore = test_embedded`.

---

## 6. Verification & Acceptance Criteria

### 6.1 Automated Native Unit Tests (`pio test -e test_native`)
- **RFID Parser:** Valid EM4100 frames accepted; bad STX/ETX, invalid hex, truncated frames, garbage prefix bytes, and bad XOR checksums rejected; duplicate frames within a scan window handled cleanly.
- **IR Sensor:** Correctly computes `delta = ambient - pulsed`; rejects high ambient sunlight (when both values shift together); clamps negative deltas; respects configurable threshold and confirmation count.
- **Power & Servo Invariants:** Verifies `BOOST_RFID_EN` is raised before `SERVO_EN` on every servo move; verifies PWM is detached and `SERVO_PWM` is driven `LOW` *before* `SERVO_EN` is lowered; verifies all outputs are `LOW`/OFF prior to sleep.
- **Buttons:** Rejects bounce glitches (< 30 ms); ignores accidental `< 1.0 s` taps on `BTN_LEARN`; distinguishes `1.0–5.0 s` Learn vs `≥ 5.0 s` Wipe; distinguishes `< 1.0 s` Override toggle vs `≥ 1.0 s` Override exit.
- **Tag Storage:** Enrolls up to 8 unique tags; prevents duplicates; rejects 9th tag cleanly; wipes all tags; persists and reloads calibration parameters.
- **End-to-End FSM:** Verifies `SLEEP_POLL → RFID_SCAN → UNLOCKED → RELOCKING → SLEEP_POLL`, unauthorized tag cooldown, IR-extended unlock capped at `UNLOCK_MAX_MS`, Learn mode save/timeout/cancel, Wipe flow, Manual Override pause/toggle/exit, and Serial CLI entry/exit.

### 6.2 Bench Hardware Validation Checklist
1. **RFID Tag Compatibility:** Run `rfid scan` in CLI against the existing **Sure Petcare MPF001** collar tag; if unread (134.2 kHz FDX-B only), confirm fallback 125 kHz EM4100 collar tag reads reliably at 50–70 mm inside the tunnel.
2. **IR Threshold Tuning:** Run `ir stream on` with dark and light fur test objects under varied room/daylight conditions; confirm phototransistor polarity (`delta > 0` on reflection) and persist tuned `ir_thresh` (and adjust `R2` if needed).
3. **Servo Actuation & Brownout Check:** Run `servo move` / `servo lock` / `servo unlock` on battery power (without USB) to tune `lock_angle`/`unlock_angle` and verify no ESP32-C3 brownout without `C1` (populate 100–220 µF `C1` if rail dips).
4. **Green LED & Strapping Check:** Confirm board boots normally and flashes cleanly over USB with the active-LOW green LED attached to `GPIO 8` (or `GPIO 2` + 10 kΩ pull-up), and draws 0 µA in sleep.
5. **Sleep Current Measurement:** Run `sleep deep 60` and `sleep light 60` with multimeter in series on `VBAT`:
   - Deep sleep (`MANUAL_OVERRIDE`): target **~20–35 µA**.
   - Active polling (`SLEEP_POLL` at 250 ms interval): target **< 1 mA** average.

---

## 7. Phased Implementation Plan
1. **Phase 1 — Repo & Build Foundation:** Initialize git (if desired), update `platformio.ini` for ESP32-C3 + OLED debug + native Unity, create `Pins.h`, `Config.h`, `Logger`, and native mock harness; confirm `pio test -e test_native` and `pio run -e esp32c3_supermini` both pass.
2. **Phase 2 — Core Drivers & Unit Tests:** Implement `PowerController`, `IrSensorController`, `RfidController`, `LatchServoController`, `ButtonController`, `StatusLedController`, and `TagStorage` with full native unit tests.
3. **Phase 3 — FSM, Serial CLI & OLED Debug:** Implement `MainController`, `SerialCli`, and optional `OledDisplay` (`-DENABLE_OLED_DEBUG`), plus end-to-end FSM unit tests.
4. **Phase 4 — Bench Bring-Up & Calibration:** Flash hardware, run the 5-point bench validation checklist (§6.2), and lock in final calibration defaults.
