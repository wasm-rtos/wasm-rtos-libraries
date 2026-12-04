/*
 * SPI: Arduino's SPI over the wasm-rtos spi interface, on bus "spi0". The
 * sketch drives chip select with digitalWrite, as Arduino libraries do, so
 * the program takes the whole bus while it uses it.
 */
#ifndef WASM_RTOS_ARDUINO_SPI_H
#define WASM_RTOS_ARDUINO_SPI_H

#include <Arduino.h>

#define SPI_MODE0 0x00
#define SPI_MODE1 0x01
#define SPI_MODE2 0x02
#define SPI_MODE3 0x03
#define SPI_HAS_TRANSACTION 1

/* Old-style clock dividers, from a 16 MHz clock. */
#define SPI_CLOCK_DIV2 2
#define SPI_CLOCK_DIV4 4
#define SPI_CLOCK_DIV8 8
#define SPI_CLOCK_DIV16 16
#define SPI_CLOCK_DIV32 32
#define SPI_CLOCK_DIV64 64
#define SPI_CLOCK_DIV128 128

class SPISettings
{
public:
    SPISettings() : clock_(4000000), bit_order_(MSBFIRST), data_mode_(SPI_MODE0) {}
    SPISettings(uint32_t clock, uint8_t bit_order, uint8_t data_mode)
        : clock_(clock), bit_order_(bit_order), data_mode_(data_mode)
    {
    }
    bool operator==(const SPISettings& other) const
    {
        return clock_ == other.clock_ && bit_order_ == other.bit_order_ && data_mode_ == other.data_mode_;
    }
    bool operator!=(const SPISettings& other) const { return !(*this == other); }

private:
    friend /* Bytes held back at most, sent in one transaction (decision 8): the program's RAM against the bus's calls. */
#ifndef WR_SPI_HELD_MAX
#define WR_SPI_HELD_MAX 512u
#endif

class SPIClass;
    uint32_t clock_;
    uint8_t bit_order_;
    uint8_t data_mode_;
};

class SPIClass;

/*
 * What transfer() received (decision 8): the byte, fetched when it is used.
 * A byte whose reply is never read waits in the bus's buffer and goes with
 * the next ones in one transaction; reading the reply sends them now.
 */
class SPIReply
{
public:
    operator uint8_t() const;

private:
    friend class SPIClass;
    SPIReply(SPIClass* spi, uint32_t at) : spi_(spi), at_(at) {}
    SPIClass* spi_;
    uint32_t at_;
};

/* transfer16()'s: two bytes, in the bit order they were sent in. */
class SPIReply16
{
public:
    operator uint16_t() const;

private:
    friend class SPIClass;
    SPIReply16(SPIClass* spi, uint32_t at, bool lsb_first) : spi_(spi), at_(at), lsb_first_(lsb_first) {}
    SPIClass* spi_;
    uint32_t at_;
    bool lsb_first_;
};

class SPIClass
{
public:
    explicit SPIClass(const char* bus) : bus_(bus) {}

    void begin() {}
    void end();
    void beginTransaction(SPISettings settings);
    void endTransaction();
    void usingInterrupt(int interrupt) { (void)interrupt; }
    void notUsingInterrupt(int interrupt) { (void)interrupt; }

    /* Inline: a byte joins the batch with one store when the batch is this bus's and has room. */
    SPIReply transfer(uint8_t data)
    {
        if (holding_ == this && count_ < HELD_MAX)
            batch_[count_++] = data;
        else
            hold(data);
        return SPIReply(this, first_ + count_ - 1u);
    }
    SPIReply16 transfer16(uint16_t data);
    void transfer(void* buffer, size_t count);
    /* Sends without keeping what comes back. */
    void writeBytes(const uint8_t* data, size_t count);
    void transferBytes(const uint8_t* out, uint8_t* in, size_t count);

    void setBitOrder(uint8_t bit_order);
    void setDataMode(uint8_t data_mode);
    void setClockDivider(uint8_t divider);
    void setFrequency(uint32_t frequency_hz);

    /* Send the bytes held back, as one transaction. */
    void flush();

private:
    friend class SPIReply;
    friend class SPIReply16;
    int32_t device();
    void change();
    void hold(uint8_t data);
    uint8_t reply(uint32_t at);
    static void flush_held();
    /* The one SPI whose bytes are held: the core sends them before any other I/O. */
    static SPIClass* holding_;

    static const uint32_t HELD_MAX = WR_SPI_HELD_MAX;

    const char* bus_;
    int32_t handle_ = 0;
    /* The settings changed since the bus was opened with them. */
    bool changed_ = true;
    SPISettings settings_;
    /* The bytes of the current batch, then their replies once it is sent; count_ of them, the first the at_-th. */
    uint8_t batch_[HELD_MAX];
    uint32_t count_ = 0;
    uint32_t first_ = 0;
    bool sent_ = true;
};

extern SPIClass SPI;

#endif
