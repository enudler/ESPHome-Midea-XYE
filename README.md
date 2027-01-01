# Local Midea AC control with ESPHome and a CCM21-style XYE bus

We replaced a Midea CCM21‑i gateway with an ESP32 and an RS‑485 base. One USB-powered
controller now runs three indoor units over the existing X/Y/E wires. Home Assistant
talks directly to ESPHome over Wi‑Fi, and Apple Home uses Home Assistant's HomeKit
Bridge. The original gateway and its cloud service are no longer in the control path.

**Start here:** [Wiring, installation and test results](CCM21.md) · [Three-zone ESPHome YAML](ccm21-example.yaml) · [Reliability and HomeKit diagnostics](CCM21.md#reliability-and-homekit-diagnostics) · [Upstream project](https://github.com/HomeOps/ESPHome-Midea-XYE)

## Why a fork?

The standard `C0` status polls got no response on this installation. We tried both
polarities and all 64 unit addresses. The breakthrough came from listening to the
working gateway with transmission disabled: it sent an `FE` prefix, used `80` in
the master direction field and polled known units with `D0` and `D1`.

The fork adds **`protocol: ccm21`** to the existing `midea_xye` climate component.
It uses `D0` for status and reuses the upstream `C3` control format. We kept the
standard protocol as the default. A CCM21 label alone doesn't guarantee compatibility.

## Hardware we used

| [ATOM Lite · C008](https://docs.m5stack.com/en/core/Atom-Lite) | [ATOMIC RS485 Base · A131](https://docs.m5stack.com/en/atom/Atomic_RS485_Base) |
| :---: | :---: |
| <img src="https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/673/C008.webp" alt="M5Stack ATOM Lite ESP32 controller" width="260"> | <img src="https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/922/Atomic_RS485_Base_main_pictures_01.webp" alt="M5Stack ATOMIC RS485 Base with screw terminals" width="260"> |
| ESP32 running ESPHome and Wi‑Fi | RS‑485 interface for the existing X/Y/E bus |

Product photos: M5Stack. We also used a USB‑C data cable for the initial flash and a 5 V USB supply for continuous power.

**One active controller only.** Disconnect the CCM21 from X/Y/E before running the
example. The A131's DC input stays empty. [Read the wiring notes first.](CCM21.md#wiring)

## Optional local dashboard

[Build the dashboard version](CCM21.md#optional-local-dashboard) to see live zone temperatures, fan settings, estimated activity, Wi-Fi signal, uptime, bus reply counts and command confirmations in a browser. The ATOM serves the page itself. Viewing is open on the LAN; restarting requires a separate key.

We verified three independent climate entities, temperature changes, fan speeds,
power control and mode readback. The [test log and limitations](CCM21.md#what-we-verified)
explain what was measured and what is estimated.

## Reliability and HomeKit

Each control request is checked against later `D0` reports. If the unit still
shows the original settings after 12 seconds, the firmware can resend the same
command once. It does not retry after silence, a partial change or a conflicting
wall-controller report. After 15 seconds without a usable `D0` reading, that zone
stops accepting writes and keeps polling until replies return.

[ccm21-diagnostics.yaml](ccm21-diagnostics.yaml) is an optional Home Assistant
package. It adds room-temperature sensors, per-zone link and estimated activity,
reset reason, boot count, command confirmations, retries, failures, missed polls
and outages. The dashboard JSON and controller panel expose the same per-zone counters.

HomeKit reads the same `hvac_action` field as Home Assistant. With **HomeKit mode
colors** enabled, the climate entity reports cooling or heating whenever that
mode is selected, including at the setpoint. That is a display preference for
both HomeKit and Home Assistant. Leave the switch off, or use the estimated
activity sensors, when automations need the airflow-based estimate.

The indoor units on this installation have not shown a verified native Auto
mode, compressor bit or fault code. The example therefore exposes Cool, Heat,
Dry and Fan only. `D1` replies can be captured for later decoding; they are not
interpreted as compressor or error telemetry. Avoid `C4` probes on this variant.

HomeKit Bridge must include the temperature sensors if you want them in Apple
Home. Keep the existing climate entity IDs so accessory identities stay intact.

---

## Upstream README — standard protocol

The documentation below describes the original component. For the CCM21 variant,
use the [fork-specific configuration](ccm21-example.yaml), not the upstream Git source below.

ESPHome external component for controlling Midea HVAC systems over the XYE/CCM RS-485 bus. Provides a native Home Assistant climate entity with full mode, fan, and setpoint support.

## Overview

This component communicates with Midea-like air conditioners (heat pumps) via the XYE protocol over RS-485.

For detailed protocol documentation, see [PROTOCOL.md](esphome/components/midea_xye/PROTOCOL.md).

### Acknowledgments

Kudos to these projects and people:
- Reverse engineering of the protocol: https://codeberg.org/xye/xye
- Working implementation using ESP32 by @Bunicutz: https://github.com/Bunicutz/ESP32_Midea_RS485
- Working implementation by @wtahler: https://github.com/wtahler/esphome-mideaXYE-rs485
- Fully integrated Midea Climate component: https://github.com/esphome/esphome/tree/dev/esphome/components/midea
- ESPHome external component foundation by @exciton: https://github.com/exciton/esphome
- Key contributions and inspiration by @mdrobnak: https://github.com/mdrobnak/esphome/tree/units_switch
- Static pressure protocol analysis by @rmounce
- C&H "Sophia Hyper" concealed-duct raw-temperature/C0-setpoint research by @larsonm-personal
- Home Assistant community discussion and contributions: https://community.home-assistant.io/t/midea-a-c-via-local-xye/857679
- S1/S2 bus (IDU ↔ outdoor inverter) reverse-engineering by MidATRIX:
  https://github.com/MidATRIX/midea-s1s2-rs485-monitor — a sibling Midea RS-485
  protocol on a different bus, useful as a cross-reference for the sensor fields and
  encoding patterns Midea reuses across its internal protocols. See
  [PROTOCOL.md → Related Protocols](esphome/components/midea_xye/PROTOCOL.md#related-protocols--s1s2-bus-iduodu)
  for the side-by-side comparison and which XYE unknowns it helps narrow.

## Hardware Requirements

- ESP8266 or ESP32 board (e.g., D1 Mini)
- RS-485 to TTL converter dongle
- Connection to your Midea HVAC unit's XYE/CCM RS-485 bus

## Installation

Add this external component to your ESPHome configuration.

**Recommended: pin to a specific release tag for stability:**

```yaml
external_components:
  - source: 
      type: git
      url: https://github.com/HomeOps/ESPHome-Midea-XYE
      ref: vX.Y.Z  # replace with the latest release tag
    components: [midea_xye]
```

Or use the latest development version from the `main` branch:

```yaml
external_components:
  - source: 
      type: git
      url: https://github.com/HomeOps/ESPHome-Midea-XYE
      ref: main
    components: [midea_xye]
```

See the [Releases page](https://github.com/HomeOps/ESPHome-Midea-XYE/releases) for available versions and changelogs.

## Configuration

### Basic Example

```yaml
esphome:
  name: heatpump
  friendly_name: Heatpump

esp8266:  # also works with esp32
  board: d1_mini

# Enable logging (but not via UART)
logger:
  baud_rate: 0
  # Optional: Enable debug logging for XYE protocol messages
  # logs:
  #   midea_xye: DEBUG

external_components:
  - source: 
      type: git
      url: https://github.com/HomeOps/ESPHome-Midea-XYE
      ref: v1.0.0  # replace with the latest release tag
    components: [midea_xye]

# UART settings for RS-485 converter dongle (required)
uart:
  tx_pin: TX
  rx_pin: RX
  baud_rate: 4800
  debug:  # If you want to help reverse engineer
    direction: BOTH

# Main settings
climate:
  - platform: midea_xye
    name: Heatpump
    period: 1s                  # Optional. Defaults to 1s
    timeout: 100ms              # Optional. Defaults to 100ms
    use_fahrenheit: false       # Optional. Defaults to false
```

### Follow-Me Example

The Follow-Me feature allows the AC unit to use a remote temperature sensor (like one in your living room) instead of its built-in sensor. This provides better temperature control for the entire room.

```yaml
# Temperature sensor (example using Home Assistant)
sensor:
  - platform: homeassistant
    id: living_room_temp
    entity_id: sensor.living_room_temperature

climate:
  - platform: midea_xye
    name: Heatpump
    follow_me_sensor: living_room_temp  # AC uses this sensor for temperature readings
```

The component will automatically:
- Send temperature updates when the sensor value changes
- Send periodic updates every 30 seconds to keep the AC informed
- No lambda or automation needed!


### Advanced Configuration

```yaml
climate:
  - platform: midea_xye
    name: Heatpump
    address: 0x00               # Optional. Defaults to 0x00. Destination unit ID =
                                # the indoor unit's centralised-control / network
                                # address (its rotary "address" dial, 0x00..0x3F).
                                # Set this to match the dial when one ESP drives one
                                # indoor unit whose dial is not 0 (e.g. a multi-unit
                                # system where each unit has a unique dial).
    auto_discover: false        # Optional. Defaults to false. When the configured
                                # address is unresponsive for `discovery_after` cycles,
                                # sweep 0x00..0x3F with read-only C0 probes and adopt the
                                # first unit that answers. Intended for an isolated
                                # one-ESP-per-unit bus; do not enable on a bus shared with
                                # a CCM/other controller.
    discovery_after: 10         # Optional. Defaults to 10. Consecutive unanswered polls
                                # before an address sweep starts.
    discovered_address:         # Optional. Diagnostic sensor reporting the active unit
      name: XYE Address         # address (the dial value). Published whenever a unit
                                # answers, so it reflects both the configured address and
                                # any address auto-discovery locks onto.
    period: 1s                  # Optional. Defaults to 1s
    timeout: 100ms              # Optional. Defaults to 100ms
    use_fahrenheit: false       # Optional. Defaults to false
    #beeper: true               # Optional. Beep on commands
    visual:                     # Optional. Example of visual settings override
      min_temperature: 17 °C    # min: 17
      max_temperature: 30 °C    # max: 30
      temperature_step: 1.0 °C  # min: 0.5
    supported_modes:            # Optional
      - FAN_ONLY
      - HEAT_COOL
      - COOL
      - HEAT
      - DRY
    # NOTE: Experimental / not yet fully implemented:
    #   - SILENT and TURBO fan modes are defined but currently not used in the
    #     device control logic and may have no effect.
    custom_fan_modes:           # Optional
      - SILENT
      - TURBO
    # NOTE: Experimental / not yet fully implemented:
    #   - Presets such as BOOST and SLEEP are defined but currently not used in
    #     the device control logic and may have no effect.
    supported_presets:          # Optional
      - BOOST
      - SLEEP
    supported_swing_modes:      # Optional
      - VERTICAL
    follow_me_sensor: room_temp_sensor  # Optional. Automatically sends room temperature to AC for better temperature control
                                        # The sensor is updated on state change and every 30 seconds
    outdoor_temperature:        # Optional. Outdoor temperature sensor
      name: Outside Temp
    temperature_2a:             # Optional. T2 indoor coil temperature
      name: Indoor Coil Temp
    temperature_2b:             # Optional. T2B indoor coil exhaust temperature (normally located in the outdoor unit, if installed)
      name: Indoor Coil Exhaust Temp
    temperature_3:              # Optional. T3 outdoor coil temperature
      name: Outside Coil Temp
    current:                    # Optional. Current measurement
      name: Current
    timer_start:                # Optional. On timer duration
      name: Timer Start
    timer_stop:                 # Optional. Off timer duration
      name: Timer Stop
    error_flags:                # Optional
      name: Error Flags
    protect_flags:              # Optional
      name: Protect Flags
    fan_speed:                  # Optional. Physical fan speed (0=off, 1=low, 2=medium, 3=high)
      name: Fan Speed
    defrost:                    # Optional. True while the indoor unit is running a defrost cycle
      name: Defrost Active
    compressor_active:          # Optional. True while the compressor is running
      name: Compressor Active
    compressor_aware_action: false  # Optional. Opt-in: derive heating/cooling/idle action
                                    # from the compressor + defrost state. Default false
                                    # (legacy: fan running implies heating/cooling).
    sync_fan_mode_from_device: false  # Optional. Opt-in: update the HA fan mode from the
                                      # physical thermostat's commanded speed (C4 packet).
                                      # Default false (HA fan mode only changes on HA commands).
```

## Debugging

### Enabling Protocol Debug Logging

To see detailed XYE protocol messages (useful for troubleshooting or protocol reverse engineering), enable debug logging for the component:

```yaml
logger:
  baud_rate: 0  # Required: Disable UART logging to avoid conflicts with RS-485
  logs:
    midea_xye: DEBUG  # Enable debug-level logging for XYE protocol
```

With debug logging enabled, you'll see:
- **TX Messages**: Outgoing messages sent to the HVAC unit (operation mode, fan mode, target temperature, etc.)
- **RX Messages**: Incoming messages from the HVAC unit (current state, temperatures, flags, etc.)
- All field values are shown in hex format (e.g., `0x50 (20.0°C)`)
- Enum values show both name and hex (e.g., `0x88 (COOL)` or `0x99 (UNKNOWN)`)
- Bounds checking prevents displaying garbage data from truncated messages

Example debug output:
```
[D][midea_xye:186] TX Message:
[D][midea_xye:186]   Frame Header:
[D][midea_xye:186]     command: 0xC0 (QUERY)
[D][midea_xye:186]   TransmitMessageData:
[D][midea_xye:186]     operation_mode: 0x88 (COOL)
[D][midea_xye:186]     fan_mode: 0x80 (FAN_AUTO)
[D][midea_xye:186]     target_temperature: 0x50 (20.0°C)
```

## Features

### What Works
- Setting mode (off, fan, cool, heat, dry, auto/HEAT_COOL; see note below — this does not make the indoor unit switch modes on its own)
- Setting temperature (can send in Celsius or Fahrenheit; handles AC results in both; must manually set in YAML)
- Setting fan mode (auto, low, medium, high)
- Reading inside and outside air temperatures
- Reading inside coil temperature and outside coil temperature
- Reading timer start/stop times (set by remote)
- Follow-Me temperature - automatically sends room temperature from a configured sensor to the AC unit. Updates on sensor state changes and every 30 seconds.
- Reading current mode (HEAT or COOL) as commanded by the Midea proprietary thermostat when one is connected to the XYE bus

> **Note on AUTO mode:** The **indoor unit itself has no AUTO mode** — it can only ever be
> in HEAT or COOL. The apparent "AUTO" behaviour comes entirely from the **Midea proprietary
> thermostat (tstat)**, which contains its own internal temperature sensor and runs the
> switching logic on-device: it periodically sends HEAT or COOL commands to the indoor unit
> based on that sensor reading.  When the Midea tstat is disconnected from the bus the indoor
> unit stays in whichever mode it was last commanded — it will **never** switch on its own.
> This component can read the current HEAT/COOL state that the tstat commanded, but has no
> access to the tstat's internal sensor and cannot replicate its logic.  See the
> [Smart Thermostat](#smart-thermostat) section below for a Home Assistant–level replacement.

### Known Issues
- Current reading always shows 255
- Setting swing mode not working

### Not Yet Implemented
- Setting timers directly to unit (not a high priority since automations can handle this)
- Forcing display to show Celsius or Fahrenheit (setting temp in Celsius doesn't force display to Celsius)
- Freeze protection
- Silent mode
- Lock/Unlock

### Not Tested
- IR integration (however, not needed for Follow-Me functionality)

## Smart Thermostat

### Why AUTO mode requires a smart thermostat component

The **Midea indoor unit has no AUTO mode of its own** — it can only operate in HEAT or COOL
(or FAN, DRY, OFF). The switching logic that makes it feel like "auto" lives entirely inside
the **Midea proprietary thermostat (tstat)**, a separate device connected to the same XYE/CCM
RS-485 bus. The tstat carries its own internal temperature sensor and runs a simple control
loop on-device: when the room is too cold it sends a HEAT command to the indoor unit; when the
room is too warm it sends a COOL command. The indoor unit just obeys.

**If you remove the Midea tstat from the bus, the indoor unit will never switch between HEAT
and COOL on its own** — it stays in whichever mode it received last.

This ESP component cannot replicate the tstat's role because:

1. The tstat's internal sensor is proprietary and inaccessible over the XYE bus.
2. The component does not currently implement the built-in smart thermostat control loop that
   periodically decides when to send the HEAT/COOL switching commands the tstat normally provides.

A software replacement that replicates exactly what the Midea tstat does — but using
Home Assistant sensors instead of the proprietary hardware sensor, and adding configurable
comfort bands, named presets (Home / Sleep / Away), and outside-temperature awareness — is the
companion HACS component:

👉 **[HomeOps/HASS-Smart-Climate](https://github.com/HomeOps/HASS-Smart-Climate)**

Install it via HACS, point it at the climate entity created by this component (for example,
`climate.<your_name>`), and configure your comfort temperature ranges for each preset. The
smart thermostat then drives the real device, sending HEAT or COOL commands exactly as the
Midea tstat would, while keeping its setpoint at the midpoint of the active range.

## Community

For additional guidance and community support, visit the Home Assistant Community discussion:
https://community.home-assistant.io/t/midea-a-c-via-local-xye/857679

## License

See [LICENSE](LICENSE) file for details.
