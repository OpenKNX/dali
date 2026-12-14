# DALI Libary for Arduino

This Arduino library facilitates communication with a DALI bus, a standard protocol used for controlling lighting systems. DALI (Digital Addressable Lighting Interface) provides a straightforward way to digitally address and control luminaires.

To meet the stringent demands of precise timing, the critical part of the signal processing is offloaded to specialized hardware modules. On the RP2xxx platform, this is achieved using Programmable I/O (PIO), while the ESP platform utilizes the Remote Control (RMT) module. This architecture ensures reliable and accurate data transmission within the DALI system.

Moreover, the library supports the simultaneous operation of multiple buses. However, on the RP2xxx platform, only two buses can be used because only one PIO is available, and its four state machines are fully occupied.

## DataLinkLayer

Inialize a datalinklayer

```
Dali::DataLinkLayer dll;

void setup() {
    dll.init(TX_PIN, RX_PIN);
}

void loop() {
    dll.process();
}
```

To send a frame, a `Dali::Frame` must be created and populated. The raw data is stored in the `data` field, and the `size` field specifies its length in bits (up to 32 bits). Since the frame type cannot be determined directly, additional information can be stored in the `flags` field.

For example, if you are implementing the gateway yourself, the `DALI_FRAME_FORWARD` flag should be set; only then will the response callback be invoked.

Additionally, a reference can be provided that will be carried over to the received frame, including any potential backward frame.

```
Dali::Frame frame;
frame.data = 0xFFFFFFFF;
frame.size = 16; // dali spec allow upto 32 bits
frame.flags = DALI_FRAME_FORWARD; // Only DALI_FRAME_FORWARD will wait for response an call callback
frame.ref = 1234 // A reference that is adopted upon receiving the telegram. It is also carried over to any potential backward frame.
dll1.addTransmitFrame(txFrame);
```

To receive a `Dali::Frame`, multiple callbacks can be registered using `registerMonitor()`. All registered callbacks are invoked when a frame arrives, and each receives the corresponding `Dali::Frame`. The frame’s actual data is stored in the `data` and `size` fields.

Additionally, a timestamp (obtained via `micros()`) is recorded in the `Dali::Frame`. If the frame was sent by the same device, the reference to the sent frame is also carried over, which applies similarly to any potential backward frame.

The `flags` field provides further information about the frame. For example, `DALI_FRAME_ECHO` indicates that the frame was self-transmitted, while `DALI_FRAME_ERROR` is set when the received frame is faulty. Another flag, `DALI_FRAME_COLLISION`, signals that a transmitted frame was not immediately received, indicating a collision.

Keep in mind that frames cannot always be reliably flagged as faulty because there is no CRC or equivalent mechanism to definitively verify their integrity. In such cases, a frame may simply be shorter than expected. Therefore, it is advisable to verify the frame length at the application layer.

```
dll.registerMonitor(onDaliFrame);

void onDaliFrame(Dali::Frame frame)
{
    printf("  Monitor: 0x%08X (S: %u - F: %u)\n", frame.data, frame.size, frame.flags);
}
```

### Notice & Todos

At present, only the RMT and PIO implementations are available. In theory, a software-based transmitter and an interrupt-based receiver could also be developed. However, since the existing solutions meet the current requirements, these alternatives have not been implemented. Pull requests are, however, very welcome.

 

## Slave (control gear)

A `Dali::Slave` is one logical DALI control gear unit (IEC 62386-102) with its own short address, groups,
DTRs and memory banks. It does not own the data link layer: all slaves of one bus share the same
`DataLinkLayer` object, and `dll.process()` is called once per bus, `slave.process()` once per slave.
What the gear actually switches or dims is defined by a device type (`DeviceTypes::Dt6Led`, `DeviceTypes::Dt7Switching`, ...)
that drives an output (`Outputs::Gpio`, `Outputs::Pwm`, ...).

All objects are created statically and must outlive the slave. Device types, memory banks, bus unit and
storage are attached **before** `slave.init()`; `dll.init()` comes first.

### One slave

```
#include "Dali/DataLinkLayer/Hardware.h"
#include "Dali/Slave.h"
#include "Dali/DeviceTypes/Dt6Led.h"
#include "Dali/MemoryBanks/Bank1.h"
#include "Dali/Outputs/Pwm.h"
#include "Dali/Storage/Nvs.h"           // Arduino/RP2040: Dali/Storage/LittleFs.h

static Dali::DataLinkLayer::Hardware dll;              // one per bus

static Dali::Outputs::Pwm ledOutput(LED_PIN, LEDC_CHANNEL_0, LEDC_TIMER_0);
static Dali::DeviceTypes::Dt6Led ledDt(ledOutput);     // DT6: dimmable LED
static Dali::MemoryBanks::Bank1 ledBank1;              // optional: OEM data
static Dali::BusUnitInfo unit;                         // GTIN, serial number, versions (memory bank 0)
static Dali::Storage::Nvs storage;                     // optional: keeps memory bank 1 over a power cycle
static Dali::Slave led(dll);

void setup()
{
    // nvs_flash_init();                // ESP-IDF, before the storage is used (Arduino/RP2040: LittleFS.begin())
    unit.setGtin(0);                    // fill in the device data (see below)
    unit.setId(serialNumber);
    unit.firmwareMajor = 1;
    unit.controlGearUnits = 1;

    dll.init(TX_PIN, RX_PIN);

    led.busUnit(unit, 0);               // index 0 of 1 logical unit
    led.storage(storage);
    led.addMemoryBank(ledBank1);
    led.addDeviceType(ledDt);
    led.init();                         // power on: power on level, new random address, load memory banks
}

void loop()                             // ESP-IDF: a task with a 1 ms period
{
    dll.process();                      // once per bus
    led.process();                      // fading of the outputs, deferred saving, initialisation timeout
}
```

The minimum is `Slave slave(dll); slave.addDeviceType(dt); slave.init();`. Without `busUnit()` memory bank 0 shows
zeros (GTIN, serial number, versions) and one logical unit; without `storage()` memory bank 1 is lost at power off.

After `init()` the slave has no short address. It gets one from the master via the random address search
(INITIALISE, RANDOMISE, COMPARE, ...) or with DTR0 + SET SHORT ADDRESS (`DTR_AS_SHORT`) to `unaddressed()` gear.

### Two (or more) slaves on one chip

Several slaves on one chip and one bus form **one bus unit with several logical control gear units**
(IEC 62386-102 9.10.7). Each slave has its own short address, groups, DTRs, write enable and memory bank 1;
they share the data link layer, the `BusUnitInfo` and the storage:

```
static Dali::DataLinkLayer::Hardware dll;              // shared bus
static Dali::BusUnitInfo unit;                         // shared: equal memory bank 0 locations 0x03-0x19
static Dali::Storage::Nvs storage;                     // shared: keys "g<index>mb<bank>", e.g. g0mb1, g1mb1

// gear 0: relay (DT7)
static Dali::Outputs::Gpio relayOutput(RELAY_PIN);
static Dali::DeviceTypes::Dt7Switching relayDt(relayOutput);
static Dali::MemoryBanks::Bank1 relayBank1;
static Dali::Slave relay(dll);

// gear 1: dimmable LED (DT6)
static Dali::Outputs::Pwm ledOutput(LED_PIN, LEDC_CHANNEL_0, LEDC_TIMER_0);
static Dali::DeviceTypes::Dt6Led ledDt(ledOutput);
static Dali::MemoryBanks::Bank1 ledBank1;
static Dali::Slave led(dll);

void setup()
{
    unit.controlGearUnits = 2;          // number of slaves (memory bank 0, location 0x19)
    dll.init(TX_PIN, RX_PIN);

    relay.busUnit(unit, 0);             // index 0 (memory bank 0, location 0x1A)
    relay.storage(storage);
    relay.addMemoryBank(relayBank1);
    relay.addDeviceType(relayDt);
    relay.init();

    led.busUnit(unit, 1);               // index 1
    led.storage(storage);
    led.addMemoryBank(ledBank1);
    led.addDeviceType(ledDt);
    led.init();
}

void loop()
{
    dll.process();                      // once for the bus, not per slave
    relay.process();
    led.process();
}
```

Rules:
- every slave needs its **own** device type, output and memory bank objects; only `dll`, `unit` and `storage` are shared,
- the index passed to `busUnit()` must be unique (0 to `controlGearUnits - 1`), it also separates the storage keys,
- one slave can carry several device types (`addDeviceType()` up to `DALI_MAX_DEVICE_TYPES`), several slaves are
  needed when the outputs shall be addressed separately.

When several slaves of one chip answer the same broadcast or group query, the data link layer merges their
answers into one backward frame (IEC 62386-101 9.6.2): identical answers are sent once, different answers as a
corrupted frame (active for 1.6 ms), which the master sees as a collision. A slave answering NO does not count.

## Slave: memory banks and storage

Memory banks follow IEC 62386-102 9.10. Bank 0 is built into every `Dali::Slave`, further banks
(e.g. `Dali::MemoryBanks::Bank1` for OEM data) are attached before `init()`. Own banks derive from
`Dali::MemoryBanks::Base`, which already handles location 0x00, the lock byte 0x02 and 0xFF.

```
static Dali::BusUnitInfo unit;          // GTIN, serial number, versions; shared by all slaves of the device
static Dali::Storage::Nvs storage;      // ESP32 (nvs_flash_init() first); Arduino/RP2040: Dali::Storage::LittleFs (LittleFS.begin() first)
static Dali::MemoryBanks::Bank1 bank1;

slave.busUnit(unit, 0);                 // index of the slave in the device (memory bank 0, location 0x1A)
slave.storage(storage);
slave.addMemoryBank(bank1);
slave.init();
```

Changed non-volatile content is saved by `slave.process()` after `DALI_NVM_SAVE_DELAY_US` (2 s) without further
changes and while the bus is idle. `slave.flush()` saves immediately. Every record carries a layout version and a
CRC32; missing or damaged records give the factory values.

The master helpers `selectMemoryLocation()`, `sendReadMemoryLocation()`, `sendEnableWriteMemory()` and
`sendWriteMemoryLocation()` build the read and write sequences.
