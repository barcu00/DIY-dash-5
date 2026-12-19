# BMW CAN and receive ID settings

## Combining a chassis and an engine controller

In Settings → Data & CAN, set the source to CAN and open Sources. Web
Config has the same choices under Engine data. The selection describes
**one physical CAN interface**. It does not change the vehicle wiring.
Never connect separate CAN networks together.

| Connection | Selections |
| --- | --- |
| Direct PT-CAN | Optional BMW chassis and optional passive ECU stream, including standalone ECUs |
| Direct ECU CAN | A single passive ECU stream |
| OBD / Diagnostics | Active requests to the selected ECU, without chassis |
| Custom CAN | Your custom stream with optional chassis |

A migrated single profile remains available as Single (legacy). Changing
connection clears both choices, ACK and ECU remapping. New setups start
in passive PT-CAN mode with no selected profiles. Chassis requires 500 kbit/s.
For an ECU with a different default, configure its transmitter separately.
Changing the dash cannot change the ECU bitrate.

Automatic prefers chassis RPM, road speed and wheel speeds, and ECU for
other parameters. Chassis first and ECU first change this order. A stale
value falls back to the other valid source. Logger, odometer and shift
light use the combined stream. A tile can pin one source for its value
and warning, including when both sources report the same parameter.
Pinned tiles do not fall back. The logger keeps one column per parameter.

Open Monitor after saving to see the running setup, frame format, DLC,
estimated frequency, receive counts and decoded source. Channels lists
active signals by source. The first 96 distinct ID/format pairs are
tracked, with subsequent untracked frames counted separately. Frequency
is estimated from received batches and is not a hardware timestamp.
Web Config refreshes its expanded monitor once per second.

ECU receive offsets leave the chassis untouched. Conflicting IDs block
saving. E46/E39 CAN11h with MS43 Stock may intentionally decode the
same original frames from **one** ECU. This exception only applies to
matching original IDs. Check clutch and running flags against the car.

## Receive IDs

The dash keeps its built-in signal definitions intact. An offset of +0x100
moves EMU Black from 0x600 to 0x700 and 0x602 to 0x702. Gaps remain intact.
Entering a new base in Web Config sets the same offset. Reference IDs are
EMU Black 0x600, rusEFI 0x200, MaxxECU 0x520, Haltech and Speeduino 0x360,
and Link 0x3E8. These are receiver settings. Configure the transmitter separately.

Up to 16 exceptions can pin an absolute receive ID or disable reception.
Follow offset removes an exception. All multiplexed records on one ID move
together. IDs must fit their original format (11 or 29 bits) and different
sources in one format cannot share a target. Diagnostic addressing is fixed.
Edit custom profile IDs in the custom profile editor.

The current selection and mapping are stored together on exit and in JSON
backups. Switching ECU profiles clears the mapping. Export a backup before
switching if you want to reuse it. Schema 15 keeps the schema 14 mapping and migrates 12 and 13 with zero
offset. The JSON fields are can.offset (signed decimal) and can.rules
(source and target integers, source bit 31 marks extended, target 4294967295
means disabled).

## Source audit

[Gauge.S definitions at 8b4dd16](https://github.com/handmade0octopus/gauge.s-sorek.uk/tree/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions)
supply community data. All new profiles are experimental, 500 kbit/s.
No vehicle capture has been validated here. The exact implemented channels
and scaling are in [the new tables](../src/ecu/profiles/bmw_gauges.cpp),
[the F chassis tables](../src/ecu/profiles/bmw_f30_ptcan.cpp) and
[the DDE7 and MEVD tables](../src/ecu/profiles/bmw_uds_obd.cpp).

### Passive chassis frames

Use the relevant vehicle bus. A gateway may hide broadcasts at the OBD port.
The decoder expects standard 8-byte frames, little-endian. Verify DLC on the car.

| Gauge.S chassis definition | Data and limits |
| --- | --- |
| E46-E39-CAN11h | 0x316 RPM ×0.15625, 0x329 coolant, throttle, baro and flags, 0x545 oil and warnings. Clutch is inverted and running uses bit 28 in this definition. The separate MS43 Stock mapping retains its MS4X interpretation. Raw 0x153 speed lacks a km/h conversion. |
| E9X-E8X-bn2000 | 0x0AA pedal and RPM ×0.25, 0x1D0 temperatures, running and baro, 0x1A0 low 12 bits ×0.1 km/h, 0x0CE four signed wheel speeds ×0.0625. Selector states are not numeric gears. |
| F-series-BN2020 | F30 Petrol/Diesel retain indicated RPM (0x0F3 bytes 1–2 shifted right four, ×10). The A5 option uses 0x0A5 bytes 5–6 ×0.25 for actual RPM. Both retain 0x0F3 shift advice, 0x0D9 pedal, 0x1A1 speed, 0x281 voltage, 0x3F9 gear, temperatures and flags, 0x3FB baro and overtemperature. Wheel scaling on 0x254 remains disputed. |

### Active diagnostic profiles

Use only with the correct ECU on a stationary test setup. Do not run a
second diagnostic client simultaneously. BMW addressing assumes request
0x6F1 to 0x12, response 0x612 to 0xF1. Confirm with a capture before use.
The profiles include a subset of signals supported by the dash.

| Gauge.S file | RPM identifier and scale | Request strategy |
| --- | --- | --- |
| EDC17-DDE7 | 0x5955 ×0.5 | Existing F303 dynamic DID, 11 signals |
| mevd17.2-X35i-M2 | 0x4807 ×0.25 | Existing F300 dynamic DID, 14 signals, no coolant DID |
| MG1-B58 | 0x4807 signed ×0.5 | F300 dynamic DID, 16 signals including coolant and oil. Rail pressure comes from 0x5658 ×0.02. |
| DDE6-D62M57A0-can | 0x009E ×0.125002 | Trial individual read |
| DDE73-N57-E90 | 0x1881 ×0.5 | Trial individual read |
| MSD80, MSV70, MSV80 | 0x4807 ×1 | Three distinct trial profiles |
| MSS60_S65_M3 | 0x5800 ×1 | Trial individual read |

Dynamic profiles start session 10 03, clear and define a dynamic identifier
with service 2C and poll it with service 22. Individual profiles try one
service 22 read every 50 ms, check the echoed DID and length, and skip
unsupported identifiers on NRC 31. They do not change diagnostic sessions.
Gauge.S lists kwpCan identifiers but does not establish that each ECU accepts
this individual request sequence. Both E diesel files specify kwpMode 0x10.
That mode is not emulated. Some ECUs may not respond. Multi-byte diagnostic
values assume big-endian, including fields without explicit endianness.
Check raw values against a reference scanner before relying on warnings.

Excluded ambiguous entries include DDE6 duplicate intake temperatures,
DDE73 ambient pressure with a +600 bar offset, and MSS60 air flow sharing
a load identifier. K-line and DS2 files require a separate physical interface
and are outside this CAN implementation.
