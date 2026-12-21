# Changelog

## v26.12.21.7
- **Plateau stop:** a run goes to overrun when RH is below both start thresholds and fell less than `plateauDrop` points (default 2) in the last `plateauMin` minutes (default 15). The event ends with `plateau`, and the current RH becomes the new baseline.
  On the 21/12 log this ends the run at 15:06 instead of the 60-min limit at 15:18.
- New settings `plateauDrop` (0 = off) and `plateauMin`; the UI, events table and logger know the `plateau` end reason.

## v26.12.21.6
- **Fix:** a reboot during a shower set the baseline to the shower humidity (seen at 95 %), so the fan ran on the absolute trigger only at reduced duty.
  The baseline is now kept in RTC memory across resets/crashes/OTA, and on a cold start it is capped at `absOn − riseOn`.
- Reset reason in the serial log, `/api/status` (`resetReason`), `bathfan_build_info{reset_reason=…}` and the logger CSV; the logger flags reboots.

## v26.12.21.5
- **Fix:** default Boost and Manual "On" duties were 0 (lost in v26.12.19.2); now 100 % and 50 %
- `tools/logger.py`: poll the device into daily CSV files + shower events CSV (stdlib only, backfill, survives drops)
- `tools/plot.py`: chart a CSV (humidity, baseline, temperature, duty, shaded runs)

## v26.12.21.4
- DHT detection diagnostics on serial and in `/api/status` (`sensor.diag`): idle level, response, bit timeouts, checksum + raw bytes
- Wider DHT timing windows (slow DHT11 clones)

## v26.12.21.3
- Sensor auto-detect now also supports DHT11 and DHT22/AM2302 (single-wire, OUT on D2); SHT3x/SHT4x still preferred
- `sht.*` renamed to `sensor.*` (`HumSensor`)
- README: Sensor options table

## v26.12.21.2
- `tools/flash.py`: build or use a CI .bin, auto-detect the CP2102/CH340 port, esptool v4/v5 syntax, optional erase and serial monitor
- README: Flashing section (venv on Ubuntu, troubleshooting)

## v26.12.21.1
- Perfboard layout (`docs/layout.svg`, `tools/layout.py`): hole-by-hole placement for 70×100 mm board, 2 jumper wires
- README: placement table, build order, test points
- J3 pin order is now SCL, SDA, n/c, 3V3, GND (no crossing traces); connection diagram and schematic updated

## v26.12.20.4
- U2 is now the 7805-pinout switching 5 V module (5.5–32 V in, 1 A); added C1 100 µF input capacitor
- Schematic, connection diagram, parts and connection lists updated

## v26.12.20.3
- Docs: NodeMCU v1.0 (Amica) as the primary board: VIN for 5 V, 1×15 headers, pin table, boot-pin notes
- Schematic and connection diagram updated (U1 = NodeMCU, VIN)

## v26.12.20.2
- README: connection diagram (`docs/wiring.svg`) showing PSU, board, fan and sensor wiring with wire colours
- `tools/wiring.py` regenerates it (no dependencies)

## v26.12.20.1
- README: full schematic (`docs/schematic.svg`), parts list with reference designators, transistor pinouts, connection list, relay alternative
- `tools/schematic.py` regenerates the schematic (schemdraw)
- Parts updated to Grobotronics stock: FQP27P06, BC547, BS170, 1N5822, MP1584 5 V

## v26.12.19.2
- Default `FAN_PWM_INVERT=1`: PWM through a 2N7000/BSS138 (Delta fans pull PWM to 5 V)
- Default duties tuned for Delta PFC1212DE: min 20 %, max 55 %, overrun 20 %
- README: PFC1212DE notes, blue/yellow identification test, PWM driver wiring

## v26.12.19.1 — first release
- SHT3x / SHT4x auto-detect (0x44 / 0x45), EMA smoothing, offsets, hot-plug recovery
- Baseline-relative control (rolling idle minimum) with absolute backstop
- States: idle → running (proportional duty) → overrun → idle; max runtime → cooldown
- Modes: Auto / On / Off / Boost (timed)
- 4-pin fan: 25 kHz PWM, high-side power switch, tach RPM, fan-fault detection, optional kick-start
- Web dashboard (no CDN), 24 h chart, shower event log (last 50, in flash), settings page
- `/api/status`, `/api/history`, `/api/events`, `/metrics` (Prometheus) for Fudo
- Wi-Fi captive portal (non-blocking: control runs without Wi-Fi), mDNS, NTP, ArduinoOTA + web OTA
- GitHub Actions build for d1_mini and nodemcuv2, release on tag
