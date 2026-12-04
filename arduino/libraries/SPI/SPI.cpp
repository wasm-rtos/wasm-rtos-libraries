#include "SPI.h"

#include <wasm-rtos-devices.h>

SPIClass SPI("spi0");

SPIClass* SPIClass::holding_;

void SPIClass::flush_held()
{
    if (holding_)
        holding_->flush();
}

void SPIClass::flush()
{
    int32_t handle;
    if (sent_ || count_ == 0)
        return;
    sent_ = true;
    if (holding_ == this)
    {
        holding_ = nullptr;
        wr_arduino_held = nullptr;
    }
    /* In place: the batch becomes its replies, kept until the next byte is held. */
    handle = device();
    if (handle > 0)
        wr_spi_transfer(handle, batch_, batch_, count_);
}

/* A byte to send: into the batch, a new one once the last was sent, sent first when full. */
void SPIClass::hold(uint8_t data)
{
    if (holding_ != this)
        wr_arduino_send_held();
    if (sent_ || count_ == HELD_MAX)
    {
        flush();
        first_ += count_;
        count_ = 0;
        sent_ = false;
    }
    batch_[count_++] = data;
    holding_ = this;
    wr_arduino_held = flush_held;
}

/* The reply of the at-th byte: sent first if it is still held; 0 for one older than the last batch. */
uint8_t SPIClass::reply(uint32_t at)
{
    if (at - first_ >= count_)
        return 0;
    flush();
    return batch_[at - first_];
}

SPIReply::operator uint8_t() const { return spi_->reply(at_); }

SPIReply16::operator uint16_t() const
{
    uint8_t first = spi_->reply(at_), second = spi_->reply(at_ + 1u);
    return lsb_first_ ? (uint16_t)(first | (second << 8)) : (uint16_t)((first << 8) | second);
}

void SPIClass::end()
{
    flush();
    if (handle_ > 0)
        wr_close(handle_);
    handle_ = 0;
    changed_ = true;
}

/* The bus with the current settings; opened again only after they changed. */
int32_t SPIClass::device()
{
    if (handle_ > 0 && !changed_)
        return handle_;
    if (handle_ > 0)
        wr_close(handle_);
    uint32_t mode = settings_.data_mode_ & 0x03u;
    /* SPI_MODE1 is CPHA, SPI_MODE2 is CPOL: the same bits as the ABI. */
    if (settings_.bit_order_ == LSBFIRST)
        mode |= WR_SPI_LSB_FIRST;
    handle_ = wr_spi_open_cstr(bus_, "", mode, settings_.clock_);
    changed_ = false;
    return handle_;
}

/* Settings about to change: the bytes held go out with the old ones. */
void SPIClass::change()
{
    flush();
    changed_ = true;
}

void SPIClass::beginTransaction(SPISettings settings)
{
    if (settings != settings_)
    {
        change();
        settings_ = settings;
    }
}

void SPIClass::endTransaction() { flush(); }

SPIReply16 SPIClass::transfer16(uint16_t data)
{
    bool lsb_first = settings_.bit_order_ == LSBFIRST;
    /* Both bytes in one batch, so both replies are there together. */
    if (!sent_ && count_ + 2u > HELD_MAX)
        flush();
    hold(lsb_first ? (uint8_t)data : (uint8_t)(data >> 8));
    hold(lsb_first ? (uint8_t)(data >> 8) : (uint8_t)data);
    return SPIReply16(this, first_ + count_ - 2u, lsb_first);
}

void SPIClass::transfer(void* buffer, size_t count) { transferBytes((uint8_t*)buffer, (uint8_t*)buffer, count); }

void SPIClass::writeBytes(const uint8_t* data, size_t count)
{
    flush();
    int32_t handle = device();
    if (handle > 0 && count > 0)
        wr_spi_write(handle, data, (uint32_t)count);
}

void SPIClass::transferBytes(const uint8_t* out, uint8_t* in, size_t count)
{
    flush();
    int32_t handle = device();
    if (handle > 0 && count > 0)
        wr_spi_transfer(handle, out, in, (uint32_t)count);
}

void SPIClass::setBitOrder(uint8_t bit_order)
{
    change();
    settings_.bit_order_ = bit_order;
}
void SPIClass::setDataMode(uint8_t data_mode)
{
    change();
    settings_.data_mode_ = data_mode;
}
void SPIClass::setClockDivider(uint8_t divider)
{
    change();
    settings_.clock_ = divider != 0 ? 16000000u / divider : 4000000u;
}
void SPIClass::setFrequency(uint32_t frequency_hz)
{
    change();
    settings_.clock_ = frequency_hz;
}
