# Replacing a CCM21-i gateway with ESPHome

We wanted the wall controls, Home Assistant dashboards and Apple Home to remain useful without depending on a vendor cloud account. We reused the gateway's low-voltage bus and replaced only the gateway. No modifications to the indoor units were needed on this installation.


~~~text
Apple Home ↔ HomeKit Bridge ↔ Home Assistant ↔ ESPHome on ATOM Lite
                                                   ↕ GPIO19/22
                                              ATOMIC RS485 Base
                                                   ↕ X/Y/E
                                            Three indoor units
~~~

## Wiring

We used the original [ATOM Lite (C008)](https://docs.m5stack.com/en/core/Atom-Lite) stacked on the [ATOMIC RS485 Base (A131)](https://docs.m5stack.com/en/atom/Atomic_RS485_Base). The Tail485 and other ATOM models can use different pins. Check the model and terminal markings, not wire colors.

Power down and isolate the equipment before moving wires. Use only an identified low-voltage XYE connection. If the terminals are unclear or near mains wiring, have an HVAC technician make the connection. **Do not run the active firmware alongside the gateway.**

| Existing gateway wire | A131 terminal |
| --- | --- |
| X | A |
| Y | B |
| E (signal reference) | G |
| None | DC — leave empty; power the ATOM via USB‑C |

The base is labeled **B, A, DC, G**. Our original E terminal had two conductors; both stayed together on G. Do not connect HA/HB, mains, or a supply wire to the data terminals. The UART is **4800 baud, 8N1**, TX GPIO19 and RX GPIO22. The base handles direction automatically.

## Installation

Tested with ESPHome 2026.12.3, the Arduino framework and Home Assistant 2026.12.4. Start with [the ESPHome CLI](https://esphome.io/guides/getting_started_command_line/) and a USB data cable. Keep the RS‑485 plug disconnected for the initial USB flash.

~~~sh
git clone --branch ccm21 https://github.com/enudler/ESPHome-Midea-XYE.git
cd ESPHome-Midea-XYE
~~~

1. Create a private `secrets.yaml` next to [ccm21-example.yaml](ccm21-example.yaml). Use three different values. Generate the API key with `openssl rand -base64 32`. Never commit this file.

   ~~~yaml
   api_key: "REPLACE_WITH_BASE64_OF_32_RANDOM_BYTES"
   ota_password: "REPLACE_WITH_A_LONG_RANDOM_PASSWORD"
   fallback_password: "REPLACE_WITH_A_DIFFERENT_RANDOM_PASSWORD"
   ~~~

2. Edit the example's zone names and addresses **before pairing**. The example uses 0, 1 and 2; these are not universal. If changing the unit count, also adjust the boot list, polling switch and modulo. Keep discovery disabled. The local component path points into this checkout.
3. Validate and flash over USB. Select the USB serial port when prompted.

   ~~~sh
   esphome config ccm21-example.yaml
   esphome run ccm21-example.yaml
   ~~~

4. Provision Wi‑Fi with [Improv Serial](https://esphome.io/components/improv_serial/) or join the protected **Midea XYE** fallback network and open [the captive portal](http://192.168.4.1/). Wi‑Fi credentials are not compiled into the example. If the saved network becomes unavailable, the fallback portal lets you change them.
5. Power down, disconnect the gateway, wire the base as above, then restore power. Confirm each unit reports a plausible room temperature and target before sending commands. Subsequent updates can use ESPHome OTA.
6. In **Home Assistant → Settings → Devices & services**, add [ESPHome](https://www.home-assistant.io/integrations/esphome/) using the discovered device or `midea-xye.local` and the API encryption key. Test one zone at a time and restore its settings.
7. For Apple Home, include the new climate entities in [HomeKit Bridge](https://www.home-assistant.io/integrations/homekit/). We reassigned the old Home Assistant entity IDs to the new entities so dashboard cards and automations kept working. Back up first. HomeKit accessory identities are separate; verify rooms, scenes and names after migration.

## Optional local dashboard

[ccm21-dashboard.yaml](ccm21-dashboard.yaml) includes the standard three-zone example above and adds a web page served by the ATOM. Configure addresses in the base example first. Edit the labels in [dashboard/page.h](dashboard/page.h) to match the three units in ac0, ac1, ac2 order. If you change the unit count, adapt both the dashboard sampler and the page before flashing.

Generate a dedicated random restart key once, in the checkout directory. Keep it private and separate from the OTA password. The following command refuses to overwrite an existing key:

~~~sh
(umask 077; set -C; printf 'ac-%s\n' "$(openssl rand -hex 16)" > dashboard-key.yaml)
esphome run ccm21-dashboard.yaml
~~~

Open **http://midea-xye.local/** or the controller's IP address. The page polls `/status.json` every three seconds. Anyone on the LAN can read the status. Restarting the controller requires confirmation and the key from `dashboard-key.yaml`. This is **plain HTTP**: use only on a trusted private network, never forward port 80, and don't reuse the key. The dashboard does not send AC commands. Use the base example alone to omit it.

## How we found the protocol

The original gateway worked, but the standard component saw no replies even after address and polarity checks. A receive-only capture of the operating bus showed that the gateway scanned with C0 but used D0/D1 for the three known addresses. With the gateway disconnected, the ATOM reproduced those requests and received **18 valid replies out of 18** across three rounds. The production component only needs D0 for its current features.

Example: a status request for address 1 and its response, with wire framing included:

~~~text
TX FE AA D0 01 00 80 00 00 00 00 00 00 00 00 2F 80 55
RX FE AA D0 80 00 01 00 00 80 1B 60 6B 69 14 00 00 00 25 00 00 FF 1B 04 00 00 00 00 00 00 00 00 89 55 FE
~~~

Count from AA at offset 0, excluding FE. The 32-byte reply ends in 55 and sums to FF modulo 256. In this frame, unit 1 is off with auto fan, a 27°C target and an estimated 23°C room temperature.

| D0 offset | Interpretation on this installation |
| --- | --- |
| 4 | Indoor unit address |
| 6, 21 | Power and selected mode; the selection can persist after power-off |
| 7 | Fan levels 1 / 4 / 7 for low / medium / high; bit 7 indicates auto |
| 8 | Target in °C |
| 9 | Estimated room °C = (raw − 50) / 2; check calibration locally |
| 13 | Upper nibble used as an airflow estimate, not a verified compressor flag |

C3 commands use a different fan encoding (4 / 2 / 1). Their acknowledgements can still contain the previous state. [The implementation](esphome/components/midea_xye/ccm21.cpp) waits for fresh D0 status instead of publishing the requested value as confirmed.

**Avoid C4 probes on this variant.** After a C0/C4 compatibility test, all three units reported 17°C and fan off. We restored their prior settings. The cause was not isolated, so do not assume that a command described as a query on another variant is harmless here.

## What we verified

- **All three zones:** independent status, power, setpoint and fan-only control through Home Assistant. We exercised low, medium and high across the three zones, then restored auto fan.
- **One zone:** cooling, heating and dry mode readback. At 23°C room temperature, lowering the cooling target to 20°C changed the reported action to cooling; restoring 23°C returned it to idle. Apple Home was subsequently confirmed to display blue.
- **Limits:** action is an estimate. With apparent airflow, cooling above the target and heating below it report active; at target or without airflow they report idle. Dry and fan-only use the same airflow check. This is not proof of compressor operation. Native Auto, swing, schedules, presets and fault telemetry have not been validated. The example therefore leaves Auto/`HEAT_COOL` disabled. Do not enable upstream auxiliary commands or standard-protocol sensors for this variant.

## Reliability and HomeKit diagnostics

The CCM21 component checks each control request against fresh D0 reports. After 12 seconds, it can resend once if at least three reports still show the exact original settings. It does not retry after silence, a partial change or a conflicting report. New requests replace older ones. After 15 seconds without a usable D0 reading, the zone drops pending writes and continues polling for recovery. Command confirmation means the reported state matched, not that a compressor started.

To add Home Assistant diagnostics, add the following entry under the existing top-level `packages:` in [ccm21-dashboard.yaml](ccm21-dashboard.yaml):

~~~yaml
  diagnostics: !include ccm21-diagnostics.yaml
~~~

[The optional package](ccm21-diagnostics.yaml) adds independent room temperature sensors, per-zone link and estimated activity, reset reason, boot count, uptime, Wi-Fi signal, command confirmations, retries, failures, missed polls and outages. Boot count is stored locally; other counters reset on boot. Home Assistant records their history. The dashboard JSON and controller panel expose the same per-zone counters.

- **HomeKit mode colors** defaults off in this example. When enabled, the climate entity reports cooling or heating whenever that mode is selected, including at the setpoint. This affects **both** HomeKit and Home Assistant. Use the separate estimated activity sensors for automations, or disable the switch for normal climate action reporting. This is a display preference, not an AC command.
- **Capture XYE diagnostics** requests one D1 per reachable zone and logs the corresponding D0 and D1 frames at DEBUG. It never uses C4. D1 is not interpreted as compressor or error telemetry. Only use this on equipment known to accept D1 queries.
- HomeKit Bridge must include the temperature sensors. Check the entity filter and reload the bridge if necessary. Retain existing climate entity IDs.

## Troubleshooting and rollback

- **No replies:** check the terminal labels, common reference, base model, UART pins and unit addresses. Wi‑Fi connectivity alone does not verify the bus.
- **Intermittent replies:** keep one outstanding request per UART. The example disables individual pollers and gives each unit a 500 ms slot with a 250 ms reply window. Each unit is polled every 1.5 seconds unless a write takes its slot. Commands are ignored before the first valid reading or after 15 seconds without valid status.
- **Rollback:** power down, remove the ATOM from X/Y/E, reconnect the original gateway using the recorded terminal assignments, then power up. Never leave two active masters on the bus.

Thanks to [HomeOps/ESPHome-Midea-XYE](https://github.com/HomeOps/ESPHome-Midea-XYE) for the climate component and [xye/xye](https://codeberg.org/xye/xye) for the protocol notes. Related discussions: [passive listening #109](https://github.com/HomeOps/ESPHome-Midea-XYE/issues/109) and [silent bus #176](https://github.com/HomeOps/ESPHome-Midea-XYE/issues/176). These are context, not confirmation that other installations use this variant.
