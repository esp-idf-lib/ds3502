# esp-idf-lib/ds3502

[![Build examples](https://github.com/esp-idf-lib/ds3502/actions/workflows/build.yml/badge.svg)](https://github.com/esp-idf-lib/ds3502/actions/workflows/build.yml)
[![Build docs](https://github.com/esp-idf-lib/ds3502/actions/workflows/build-docs.yml/badge.svg)](https://github.com/esp-idf-lib/ds3502/actions/workflows/build-docs.yml)
[![Validation](https://github.com/esp-idf-lib/ds3502/actions/workflows/validate-component.yml/badge.svg)](https://github.com/esp-idf-lib/ds3502/actions/workflows/validate-component.yml)

Driver for the DS3502 nonvolatile digital potentiometer.

* [Documentation](https://esp-idf-lib.github.io/ds3502/)
* [Repository](https://github.com/esp-idf-lib/ds3502)
* [Issues](https://github.com/esp-idf-lib/ds3502/issues)
* [Discussions and questions](https://github.com/esp-idf-lib/core/discussions)
* [Component page at the ESP Component Registry](https://components.espressif.com/components/esp-idf-lib/ds3502)

The DS3502 is a single 10 kOhm digital potentiometer with 127 resistors between
`RH` and `RL` and a wiper at `RW`. The wiper position is a 7-bit value: `0`
connects `RW` to `RL`, `127` connects it to `RH`, and in between the ratio is
`pos / 127`. It is a resistor, not an amplifier, so what comes out depends on
what you connect: in a voltage divider the output is

```
V_RW = V_RL + WR / 127 * (V_RH - V_RL)
```

The chip runs from 2.5 to 5.5 V, works up to 400 kHz on the bus, and the
potentiometer terminals themselves can sit anywhere between -0.3 and +15.5 V,
independently of the supply. The position can be stored in the EEPROM and is
loaded into the wiper register at power-up, so the resistance is right before
the firmware does anything.

## Installation

```sh
idf.py add-dependency esp-idf-lib/ds3502
```

## Hardware

The chip answers at `0x28`…`0x2b`, selected by the `A0` and `A1` pins:

| Address | `A1` | `A0` |
|---------|------|------|
| `0x28`  | GND  | GND  |
| `0x29`  | GND  | VCC  |
| `0x2a`  | VCC  | GND  |
| `0x2b`  | VCC  | VCC  |

`RH`, `RL` and `RW` are the potentiometer terminals and are not connected to
the logic supply in any way. The wiper can source or sink at most 1 mA, and the
wiper has about 5 kOhm of its own resistance at the top of the voltage range,
which matters when the load is not a high-impedance input.

The example uses `CONFIG_EXAMPLE_I2C_MASTER_SDA` and
`CONFIG_EXAMPLE_I2C_MASTER_SCL` from `menuconfig`; the defaults are `18`/`19`
on the ESP32, ESP32-S2 and ESP32-S3, `5`/`6` on the C-series chips. The address
is selected by `CONFIG_EXAMPLE_DS3502_ADDR_*`.

## Usage

```c
#include <ds3502.h>

i2c_dev_t dev = { 0 };
ESP_ERROR_CHECK(ds3502_init_desc(&dev, DS3502_ADDR_0, 0, 18, 19));
ESP_ERROR_CHECK(i2cdev_init());
ESP_ERROR_CHECK(ds3502_init(&dev));

// Move the wiper to the middle, SRAM only
ESP_ERROR_CHECK(ds3502_set(&dev, 64, false));

uint8_t pos;
ESP_ERROR_CHECK(ds3502_get(&dev, &pos));
```

`ds3502_init()` is not optional. The control register powers up as `0x00`, and
in that state a write to the wiper register programs the EEPROM as well; on
every call that costs about 20 ms and one of the limited write cycles.
`ds3502_init()` sets the MODE bit, so a plain `ds3502_set()` only touches the
SRAM.

## Saving the position

The control register has a single MODE bit. With MODE = 0 a write to register
`0x00` goes to both the wiper register and the initial value register, and the
latter is EEPROM: the value survives a power cycle and becomes the new
power-up position. With MODE = 1, which is what `ds3502_init()` selects, the
same write goes to the wiper register only.

`ds3502_set(&dev, pos, true)` switches to MODE = 0, writes the position,
waits for the EEPROM cycle and switches back. The chip does not acknowledge its
address while the cycle is running, so the driver waits 25 ms instead of
polling; that is the `tW` maximum of 20 ms plus margin. The EEPROM is rated for
50 000 writes at +70 °C and 200 000 at +25 °C, and writes in MODE = 1 do not
count, so save only when the value has to survive the power-off.

The EEPROM value is loaded into the wiper register at power-up, a few
milliseconds after the supply crosses the recall threshold. The factory default
is `0x40`, the middle of the range.

## Limitations

- The driver writes 25 ms after a save instead of polling for the acknowledge;
  a save blocks the calling task for that time.
- Only the wiper register is readable. The EEPROM value cannot be read back
  without changing the wiper position, so the driver does not expose a getter
  for it.
- There is no lock against the EEPROM wearing out: `save` is passed on every
  call as it is.
- The wiper position is the only thing the chip controls. The resistance is
  ratiometric and depends on the external circuit, so the driver does not offer
  any "voltage" helpers.
- Like the rest of the components, the descriptor is protected by a mutex, but
  two descriptors pointing to the same chip are not coordinated.

## Example

`examples/default` sweeps the wiper from `0` to `127` and back, printing the
position and the approximate resistance between `RW` and `RL` every 500 ms.

## Support

For questions and discussions about the component, please use
[Discussions](https://github.com/esp-idf-lib/core/discussions)
at [esp-idf-lib/core](https://github.com/esp-idf-lib/core).

## Contributing

Please read [CONTRIBUTING.md](https://github.com/esp-idf-lib/core/blob/main/CONTRIBUTING.md)
at [esp-idf-lib/core](https://github.com/esp-idf-lib/core).
