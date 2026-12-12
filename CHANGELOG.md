# Changelog

## Unreleased

- **Sketches without debug information**: the Arduino build links with
  `--strip-debug`, as the C library of a WASI SDK brings its DWARF along;
  function names stay, for traces. The simulator's sketch: 226 KB to 30 KB.

- Programs' headers from `program/`: the kernel and the devices keep
  `wasm-rtos.h` and `wasm-rtos-hw.h` there (was `include/`); the Arduino
  build adds `<wasm-rtos>/program`.

- **`digitalWrite` and `digitalRead` twice as fast**: a pin already open
  goes straight to its call; closing its PWM or analog output and opening
  it happen only the first time (an open pin has neither: opening them
  closes it). On a computer 36 to 18 ns a call.

- **SPI bytes held back until a reply is read** (decision 8):
  `SPI.transfer()` returns an `SPIReply` that becomes the byte when used;
  bytes whose replies nobody reads go to the bus together, up to 512 at a
  time, before any other input or output. Adafruit's GC9A01A example,
  unmodified: a screen fill 69 to 25 ms on a computer.

- **Device helpers** (`devices/wasm-rtos-devices.h`), moved from
  wasm-rtos's and wasm-rtos-hw's headers: the usual I2C and SPI
  transactions, `wr_uart_write_all`, WS2812 LEDs, NEC infrared, 1-Wire's
  CRC and DS18B20 sensors. The Arduino core and its OneWire and SPI include
  them.

## 1.0.0 — 2026-11-13

The first release, for wasm-rtos's guest ABI 1.8.

- **The Arduino core**, built into a program's `.wasm` by
  `arduino/build.sh`: `pinMode`, `digitalRead`/`Write`, interrupts (between
  `loop()` calls and in `delay()`), `millis`/`delay`, `analogRead`,
  `analogWrite` (PWM or an analog output), `tone`, `Serial` as the program's
  output, `Serial1`/`Serial2` on the board's ports, `String`, `Print`,
  `Stream`. Pins and buses by the device's names.
- **Libraries**: `Wire` (repeated starts as one transaction), `SPI`,
  `OneWire` (search in the kernel), `Encoder` on the counter interface, and
  the LED strip API on the pulse interface.
- Libraries that use only the Arduino API build unmodified.

Decisions: [`docs/decisions.md`](docs/decisions.md).
