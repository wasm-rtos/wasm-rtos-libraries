# wasm-rtos-libraries

Libraries for programs that run on [wasm-rtos](https://github.com/wasm-rtos/wasm-rtos).
They become part of a program's `.wasm`; the operating system carries none
of them.

| Directory | What it is |
|---|---|
| [`devices/`](#devices) | Helpers for chips and buses on the devices' calls: register reads and writes, addressable LEDs, NEC infrared, 1-Wire, DS18B20 |
| [`arduino/`](arduino/README.md) | Arduino core and ports of Arduino libraries (Wire, SPI, OneWire, Encoder, NeoPixel): sketches built into wasm-rtos programs |

Why they are made the way they are: [`docs/decisions.md`](docs/decisions.md).

Each library builds against `include/wasm-rtos.h` from a wasm-rtos checkout,
found through `WASM_RTOS` (by default `wasm-rtos` next to this repository).

## Devices

`devices/wasm-rtos-devices.h`: helpers, all in the header, on the device
calls of wasm-rtos-hw (`include/wasm-rtos-hw.h`, which `wasm-rtos.h`
includes). Add `-I<wasm-rtos-libraries>/devices` and include
`wasm-rtos-devices.h`. Examples: [`i2c.c`](https://github.com/wasm-rtos/wasm-rtos-examples/blob/main/programs/i2c.c), [`spi.c`](https://github.com/wasm-rtos/wasm-rtos-examples/blob/main/programs/spi.c),
[`uart.c`](https://github.com/wasm-rtos/wasm-rtos-examples/blob/main/programs/uart.c), [`pulse.c`](https://github.com/wasm-rtos/wasm-rtos-examples/blob/main/programs/pulse.c), [`onewire.c`](https://github.com/wasm-rtos/wasm-rtos-examples/blob/main/programs/onewire.c).

```c
/* The usual bus transactions. */
int32_t wr_i2c_write(int32_t device, const void* data, uint32_t length);
int32_t wr_i2c_read(int32_t device, void* data, uint32_t length);
int32_t wr_i2c_write_read(int32_t device, const void* out, uint32_t out_length, void* in, uint32_t in_length);   /* a register read */
int32_t wr_spi_write(int32_t device, const void* data, uint32_t length);
int32_t wr_spi_transfer(int32_t device, const void* out, void* in, uint32_t length);

/* All of data out of a serial port, waiting for room: the count sent. */
int32_t wr_uart_write_all(int32_t port, const void* data, uint32_t length, uint32_t timeout_ms);

/* WS2812 and alike: 3 bytes per LED in green, red, blue order, then the latch. */
int32_t wr_ws2812_show(int32_t channel, const uint8_t* grb, uint32_t length);

/* Infrared, NEC: a frame of WR_NEC_ITEMS items, sent at WR_NEC_CARRIER_HZ; decode gives 0, or -1 when it is not one. */
void    wr_nec_encode(uint8_t address, uint8_t command, uint32_t items[WR_NEC_ITEMS]);
int32_t wr_nec_decode(const uint32_t* items, uint32_t count, uint8_t* address, uint8_t* command);

/* 1-Wire, and DS18B20 temperature sensors (family WR_DS18B20_FAMILY). */
uint8_t wr_onewire_crc8(const void* data, uint32_t length);
int32_t wr_onewire_write_read(int32_t device, const void* out, uint32_t out_length, void* in, uint32_t in_length);
int32_t wr_ds18b20_convert(int32_t device);                       /* a measurement: powers it where it can, waits 750 ms */
int32_t wr_ds18b20_read(int32_t device, int32_t* millicelsius);   /* its result in thousandths of a degree */
```

