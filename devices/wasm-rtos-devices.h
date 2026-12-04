#ifndef WASM_RTOS_DEVICES_H
#define WASM_RTOS_DEVICES_H

/*
 * Helpers for programs that use wasm-rtos devices: the usual bus
 * transactions, addressable LEDs, NEC infrared frames, 1-Wire's CRC and
 * DS18B20 temperature sensors. Built into the program from this header,
 * on the device calls of wasm-rtos-hw's program/wasm-rtos-hw.h; the
 * operating system carries none of it (decision 1).
 */

#include "wasm-rtos.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The usual I2C and SPI transactions. */
static inline int32_t wr_i2c_write(int32_t device, const void* data, uint32_t length)
{
    wr_i2c_op op = { WR_I2C_WRITE, (void*)data, length };
    return wr_i2c_transaction(device, &op, 1);
}

static inline int32_t wr_i2c_read(int32_t device, void* data, uint32_t length)
{
    wr_i2c_op op = { WR_I2C_READ, data, length };
    return wr_i2c_transaction(device, &op, 1);
}

/* Write (a register address, usually), then read with a repeated start. */
static inline int32_t wr_i2c_write_read(int32_t device, const void* out, uint32_t out_length, void* in,
                                        uint32_t in_length)
{
    wr_i2c_op ops[2] = { { WR_I2C_WRITE, (void*)out, out_length }, { WR_I2C_READ, in, in_length } };
    return wr_i2c_transaction(device, ops, 2);
}

static inline int32_t wr_spi_write(int32_t device, const void* data, uint32_t length)
{
    wr_spi_op op = { WR_SPI_WRITE, data, 0, length };
    return wr_spi_transaction(device, &op, 1);
}

static inline int32_t wr_spi_transfer(int32_t device, const void* out, void* in, uint32_t length)
{
    wr_spi_op op = { WR_SPI_TRANSFER, out, in, length };
    return wr_spi_transaction(device, &op, 1);
}

/* Addressable LEDs (WS2812 and alike): 3 bytes per LED in green, red, blue
 * order, then the low reset time that latches the colors. */
static inline int32_t wr_ws2812_show(int32_t channel, const uint8_t* grb, uint32_t length)
{
    static const uint32_t latch = 80000u; /* 80 us low */
    int32_t result = wr_pulse_send_bits(channel, grb, length, 400u, 850u, 800u, 450u);
    return result < 0 ? result : wr_pulse_send(channel, &latch, 1u, 0u);
}

/* Infrared, NEC protocol: 38 kHz carrier, a 9 ms mark and 4.5 ms space, 32
 * bits least significant first (address, its inverse, command, its
 * inverse), each a 562 us mark and a 562 us (0) or 1687 us (1) space, a
 * final mark. Fills 67 items. */
static inline void wr_nec_encode(uint8_t address, uint8_t command, uint32_t items[WR_NEC_ITEMS])
{
    uint32_t code = (uint32_t)address | ((uint32_t)(uint8_t)~address << 8) | ((uint32_t)command << 16) |
                    ((uint32_t)(uint8_t)~command << 24);
    uint32_t n = 0;
    items[n++] = WR_PULSE_ITEM(1, 9000000u);
    items[n++] = WR_PULSE_ITEM(0, 4500000u);
    for (uint32_t bit = 0; bit < 32u; ++bit)
    {
        items[n++] = WR_PULSE_ITEM(1, 562500u);
        items[n++] = WR_PULSE_ITEM(0, (code >> bit) & 1u ? 1687500u : 562500u);
    }
    items[n] = WR_PULSE_ITEM(1, 562500u);
}

/* Whether t is within a quarter of expected. */
static inline int wr_pulse_near_(uint32_t t, uint32_t expected)
{
    return t > expected - expected / 4u && t < expected + expected / 4u;
}

/* Decode captured items as NEC; receivers often invert, so only times count.
 * 0 and the address and command, or -1 when it is not a valid NEC frame. */
static inline int32_t wr_nec_decode(const uint32_t* items, uint32_t count, uint8_t* address, uint8_t* command)
{
    uint32_t code = 0;
    if (count < 66u || !wr_pulse_near_(items[0] & WR_PULSE_TIME_MASK, 9000000u) ||
        !wr_pulse_near_(items[1] & WR_PULSE_TIME_MASK, 4500000u))
        return -1;
    for (uint32_t bit = 0; bit < 32u; ++bit)
    {
        uint32_t space = items[3u + bit * 2u] & WR_PULSE_TIME_MASK;
        if (!wr_pulse_near_(items[2u + bit * 2u] & WR_PULSE_TIME_MASK, 562500u))
            return -1;
        if (wr_pulse_near_(space, 1687500u))
            code |= 1u << bit;
        else if (!wr_pulse_near_(space, 562500u))
            return -1;
    }
    if (((code ^ (code >> 8)) & 0xFFu) != 0xFFu || (((code >> 16) ^ (code >> 24)) & 0xFFu) != 0xFFu)
        return -1;
    *address = (uint8_t)code;
    *command = (uint8_t)(code >> 16);
    return 0;
}

/* The 1-Wire CRC-8 of ROM codes and scratchpads (x^8 + x^5 + x^4 + 1). */
static inline uint8_t wr_onewire_crc8(const void* data, uint32_t length)
{
    const uint8_t* bytes = (const uint8_t*)data;
    uint8_t crc = 0;
    for (uint32_t index = 0; index < length; ++index)
    {
        crc ^= bytes[index];
        for (int bit = 0; bit < 8; ++bit)
            crc = (uint8_t)(crc & 1u ? (crc >> 1) ^ 0x8Cu : crc >> 1);
    }
    return crc;
}

static inline int32_t wr_onewire_write_read(int32_t device, const void* out, uint32_t out_length, void* in,
                                            uint32_t in_length)
{
    wr_onewire_op ops[2] = { { WR_ONEWIRE_WRITE, (void*)out, out_length }, { WR_ONEWIRE_READ, in, in_length } };
    return wr_onewire_transaction(device, ops, in_length > 0u ? 2u : 1u);
}

/* The temperature of the last conversion in thousandths of a degree
 * Celsius; -WR_EBUS when the scratchpad fails its CRC or is not one (a
 * shorted line reads zeros: the configuration's low 5 bits are always 1). */
static inline int32_t wr_ds18b20_read(int32_t device, int32_t* millicelsius)
{
    static const uint8_t read = 0xBE;
    uint8_t scratchpad[9];
    int32_t result = wr_onewire_write_read(device, &read, 1u, scratchpad, 9u);
    if (result < 0)
        return result;
    if (wr_onewire_crc8(scratchpad, 8u) != scratchpad[8] || (scratchpad[4] & 0x1Fu) != 0x1Fu)
        return -WR_EBUS;
    *millicelsius = (int32_t)(int16_t)(scratchpad[0] | (scratchpad[1] << 8)) * 125 / 2;
    return 0;
}

/* Send all of data, waiting for room as needed: the count sent, or an error. */
static inline int32_t wr_uart_write_all(int32_t port, const void* data, uint32_t length, uint32_t timeout_ms)
{
    uint32_t sent = 0;
    while (sent < length)
    {
        int32_t written = wr_uart_write(port, (const uint8_t*)data + sent, length - sent);
        if (written < 0)
            return written;
        sent += (uint32_t)written;
        if (sent < length)
        {
            int32_t ready = wr_uart_wait_writable(port, timeout_ms);
            if (ready < 0)
                return ready == -WR_ETIMEOUT || ready == -WR_EFULL ? (int32_t)sent : ready;
        }
    }
    return (int32_t)sent;
}

/* DS18B20 and alike (family 0x28): start a 12-bit conversion and wait the
 * 750 ms it takes, powering parasite-powered sensors through the strong
 * pull-up where the bus has one. */
static inline int32_t wr_ds18b20_convert(int32_t device)
{
    static const uint8_t convert = 0x44;
    wr_onewire_op ops[2] = { { WR_ONEWIRE_WRITE, (void*)&convert, 1u }, { WR_ONEWIRE_POWER, 0, 750u } };
    int32_t result = wr_onewire_transaction(device, ops, 2u);
    if (result != -WR_EUNSUPPORTED)
        return result;
    result = wr_onewire_transaction(device, ops, 1u);
    if (result == 0)
        wr_sleep_ms(750u);
    return result;
}

#ifdef __cplusplus
}
#endif

#endif
