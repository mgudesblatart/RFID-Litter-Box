# Project Context: DIY RFID Cat Litter Box Latch

## 1. Objective & Constraints
Build a battery-powered, RFID-gated litter box latch to **block a resident cat from entering a new cat's litter box**.
* **Default state:** Locked (inward entry blocked). Unlocks only when an authorized collar tag is scanned.
* **Fail-safe mechanical exit:** The flap must be one-way (free-swinging outward, latched inward) so a cat can never be trapped inside if the battery dies or firmware hangs.
* **Authoritative wiring reference:** `rfid_cat_litter_box_controller_rev_2_5v_boost_n_p_high_side_drivers.html` (Rev 2.1) is the source of truth for exact net connections, resistor values, and GPIO assignments (including IR emitter/receiver and the active-LOW green status LED).

---

## 2. Hardware Stack
* **MCU:** **ESP32-C3 SuperMini** (production target for lowest sleep draw).
  * *Bench debug option:* **ESP32-C3 0.42" OLED** (pin-compatible 16-pin footprint). **GPIO 5 (SDA)** and **GPIO 6 (SCL)** are intentionally left unused so the OLED board can drop into the same headers for debugging without rewiring.
  * *Architecture note:* ESP32-C3 has **no ULP coprocessor** (do not generate ULP code). RTC deep-sleep wake pins are **GPIO 0–5**.
* **RFID Reader:** **Seeed Studio Grove 125 kHz RFID Reader** (UART mode, 9600 bps, 8N1, detachable external coil).
  * *Supply & logic:* Requires **5.0 V** (4.75–5.25 V) and outputs **5 V TTL** on TX.
  * *Tag fallback plan:* Currently assuming compatibility with an existing **Sure Petcare MPF001** collar tag. If bench testing shows the Sure Petcare tag is 134.2 kHz FDX-B only (unreadable by the 125 kHz Grove), a standard 125 kHz EM4100/EM4200 tag will be clipped onto the collar instead.
* **Actuator:** **SG90 micro-servo** (or MG90S drop-in) on the switched **+5.0 V** rail.
  * Chosen over a spring-return solenoid because the gearbox holds position mechanically with **0 mA** idle draw once power-gated, avoiding continuous 500–1000 mA hold current and thermal limits.
* **Proximity Wake Sensor:** Bulk **5 mm 940 nm IR LED** (1.2–1.5 V $V_f$) + **IR phototransistor** pair mounted in an overhead entrance tunnel (reflective mode, shrouded with black heat-shrink to prevent sideways optical bleed).
* **Power & Charging:** Single-cell Li-ion/LiPo + **TP4056** charger + **DC-DC 5.0 V Boost converter**.
* **Power Switching (SOT-23):** Dual high-side N/P MOSFET drivers using **AO3400** (N-channel) + **SI2301** (P-channel).
  * *Why N+P instead of P-FET alone:* A 3.3 V GPIO cannot turn off a P-FET whose source is on a 5 V rail ($3.3\text{ V} - 5\text{ V} = -1.7\text{ V}$ exceeds $V_{GS(th)}$). The AO3400 level-shifts the gate cleanly.
* **User Inputs:** 2 momentary tactile buttons (`BTN_LEARN`, `BTN_OVERRIDE`) with external **10 kΩ pull-ups** to 3.3 V. **Software-debounced** (74HC14 + RC hardware debounce was intentionally skipped to reduce BOM, solder joints, and sleep quirks).

---

## 3. Circuit & Pinout Contract (Rev 2.0)
*(Cross-check exact IR emitter/phototransistor GPIOs against `rfid_litter_box_schematic.html`.)*

| Signal / Net | ESP32-C3 Pin | Hardware Details & Purpose |
| :--- | :--- | :--- |
| **RFID / Boost Power Enable** | `GPIO 7` | Drives Stage 1 (`Q1A` AO3400 -> `Q1B` SI2301). Switches `VBAT` **upstream** of the 5 V boost converter to eliminate boost quiescent draw in sleep. Powers Boost + Grove RFID. |
| **Servo Power Enable** | `GPIO 10` | Drives Stage 2 (`Q2A` AO3400 -> `Q2B` SI2301). Switches regulated `+5.0 V` to SG90 servo independently so servo inrush doesn't brown out RFID reads. (`C1` 220 µF cap on servo rail is optional brownout insurance.) |
| **Grove RFID UART RX** | `GPIO 20` | Receives 9600 bps 8N1 ASCII tag frames via `R9 (2.2 kΩ)` / `R10 (3.3 kΩ)` voltage divider (5.0 V -> 3.0 V). `R10` to GND also prevents a floating RX pin when Stage 1 is off. |
| **SG90 Servo PWM** | `GPIO 1` | Connects through `R11 (1 kΩ)` series resistor to prevent phantom back-powering into an unpowered servo. |
| **Learn Tag Button** | `GPIO 3` | RTC wake-capable, active-LOW with external `10 kΩ` pull-up (`R7`). |
| **Manual Override Button** | `GPIO 4` | RTC wake-capable, active-LOW with external `10 kΩ` pull-up (`R8`). |
| **Green Status LED** | `GPIO 8` | Rev 2.1 addition: Active-LOW (`+3.3V -> R12 330–470 Ω -> Green LED -> GPIO 8`), strapping-safe and 0 µA in sleep. |
| **IR Phototransistor Sense** | `GPIO 0` | `ADC1_CH0` with `R2 (10 kΩ)` pull-up to `+3.3V`; reflected IR pulls voltage down. |
| **IR Emitter Pulse Drive** | `GPIO 21` | Via `R1 (100 Ω)` to 940 nm IR LED anode (~20 mA pulsed ~100 µs). |
| **Reserved (OLED I2C)** | `GPIO 5, 6` | Left unconnected for optional `esp32-c3 oled` drop-in debugging. |

---

## 4. Physical Tunnel Geometry
* **IR pair** sits at the **outer threshold** of the overhead tunnel roof (pointing down).
* **Grove 125 kHz coil** sits **3–4 inches deeper** inside the tunnel right in front of the flap.
* By the time the cat breaks/reflects the outer IR beam and steps forward, Stage 1 has energized the boost + RFID reader and the collar tag enters the coil's peak read zone (~50–70 mm).

---

## 5. Planned Firmware Architecture
1. **Sleep-First Polling Loop (SureFeed-style power budget):**
   * Keep Stage 1 (`GPIO 7`) and Stage 2 (`GPIO 10`) **OFF** 99.9% of the time.
   * Wake periodically (~200–250 ms timer in light sleep or deep sleep; benchmark wake latency vs. average current).
   * Take an **ambient IR ADC reading**, pulse the IR LED HIGH for **~100 µs**, take a **second ADC reading**, turn IR LED LOW, and compute the **delta** (rejects ambient sunlight/room lamps).
   * If delta < threshold -> return to sleep immediately.
2. **RFID Scan Window:**
   * On IR trigger -> enable Stage 1 (`GPIO 7`), allow brief boost/Grove stabilization delay, listen on UART (`GPIO 20`, 9600 bps) for ~1.5–2.0 s.
   * Parse and validate checksum of incoming EM4100/EM4200 packet.
3. **Authorized Entry Sequence:**
   * Compare tag ID against authorized ID(s) stored in **NVS** (`Preferences`).
   * If matched -> enable Stage 2 (`GPIO 10`), send servo PWM (`GPIO 1`) to unlock angle (~200–300 ms), **detach PWM and set `GPIO 1` LOW/input before disabling Stage 2** (anti-backfeed).
   * Wait for entry/clear timeout (or IR clear + grace period), then re-enable Stage 2 briefly to rotate servo back to locked position, detach/LOW `GPIO 1`, cut Stage 2 and Stage 1, return to sleep.
4. **Button State Machine (Software Debounced):**
   * Use consecutive-sample / timer-based debouncing (not blocking `delay()`).
   * **`BTN_LEARN` (`GPIO 3`):** Require deliberate **hold (e.g., >500 ms–1 s)** to enter enroll mode (prevents accidental enrollment if brushed). Energize Stage 1, wait for a valid tag scan, save ID to NVS, give feedback (e.g., double servo twitch or onboard LED blink), return to normal mode.
   * **`BTN_OVERRIDE` (`GPIO 4`):** Short press toggles manual **Locked / Unlocked** state; long press exits override and returns to automatic RFID mode.

---

## 6. Open Validation Items (First Bench Tests)
* Verify whether the existing Sure Petcare MPF001 collar tag reads on the Grove 125 kHz module; if not, switch to a standard 125 kHz EM4100 collar tag.
* Measure raw IR ambient-vs-reflected ADC deltas across different fur colors and tunnel lighting to tune the threshold and `R2` pull-up (default `10 kΩ`).
* Confirm ESP32-C3 doesn't brown out during SG90 actuation without `C1`; add 220 µF (or parallel ceramic/electrolytic caps) if needed.
* Verify Stage 1 (`Q1A`/`Q1B`) and Stage 2 (`Q2A`/`Q2B`) idle current in deep sleep with a multimeter (target: tens of µA).