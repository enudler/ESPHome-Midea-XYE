# CCM21-style XYE

Use protocol: ccm21 only with compatible equipment and a single active master. Disconnect the original gateway before enabling the transmitter. The default protocol stays standard. See [the three-zone example](ccm21-example.yaml) for ESPHome with Arduino, USB Wi-Fi provisioning, a local checkout, and separate secrets. Use fixed addresses and supported_modes as shown. Do not enable discovery, auxiliary commands or standard protocol sensors with this variant.

The shared UART must have only one request outstanding. The example disables individual pollers and schedules one address every 500 ms with 250 ms to receive the reply. Each address gets a slot every 1.5 s. A write replaces one poll; subsequent polls report the actual state. Commands before the first reading or after 15 s without valid status are ignored. Check physical controls if a command is not confirmed.

The observed wire format is 4800 8N1, FE prefix, AA frame marker, master direction 80, D0 status and C3 control. Do not assume C4 is read-only on this variant. C3 ACKs can carry stale state. D0 replies are 32 bytes starting at AA, ending at 55, summing to FF modulo 256. Byte 4 identifies the unit. Byte 6 indicates power, byte 21 the selected mode, byte 7 reports fan levels (1/4/7 for low/medium/high, bit 7 auto), byte 8 is target Celsius and byte 9 is estimated room Celsius times two plus 50. Verify temperature calibration for your installation.

Tested with three indoor units via an ATOM Lite RS485 base. This reports selected HVAC mode, not measured compressor operation. No swing, schedules, presets or fault telemetry are claimed.
