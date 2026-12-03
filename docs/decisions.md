# Decisions

The choices that shape these libraries: what was decided, why, and what
was considered instead. The kernel's own are in the wasm-rtos repository's
`docs/decisions.md`.

## 1. A library inside the program, not in the system

**Decided (2026-11-02).** The Arduino core is source that `build.sh`
compiles into the sketch's `.wasm`. The operating system has no Arduino
code; a program that does not use the core carries none of it. The core is
written here, under these libraries' license, against wasm-rtos's ABI.

**Why.** The kernel offers one interface to every language; what a language
or framework adds belongs to the programs that use it. A sketch is then an
ordinary program: it runs on every board and in the simulator, and the
core changes without touching any device.

**Instead.** The core in the kernel: every build would pay for it, and the
ABI would grow a second, Arduino-shaped interface. The official core's
API sources: under the LGPL, which these public-domain libraries do not
take in.

## 2. Pins and buses by their names

**Decided (2026-11-02).** Pin `N` is the device profile's pin `"gpioN"`;
`LED_BUILTIN` is `"led"`; `A0` is the analog channel `"a0"`; `Wire` is
`"i2c0"`, `Wire1` `"i2c1"`, `SPI` `"spi0"`, `Serial1` `"uart1"`. A sketch
may name other pins (`wr_arduino_pin_name`).

**Why.** Numbers mean one chip's pins; names mean what is wired. The same
sketch then runs on any board whose profile has the names, as programs do.

**Instead.** A table of numbers per board: a build per board, which the
system is meant to avoid.

## 3. Interrupts between loop() calls

**Decided (2026-11-02).** `attachInterrupt` watches the pin through the
kernel; the handler runs between two `loop()` calls and inside `delay()`,
never in the middle of other code.

**Why.** The kernel never calls into a program (ABI rule): a program runs
its own code, one call at a time. Between `loop()` calls and in `delay()` a
sketch is at a point where nothing of its own is half done, which is where
handlers can run without making every library interrupt-safe.

**Instead.** Real asynchronous handlers: callbacks into programs, which
the ABI leaves out for 1.x; and handlers in the middle of code, which most
libraries are not written for.

## 4. Serial is the program's output

**Decided (2026-11-02).** `Serial` writes to standard output, which the
system keeps per program or sends to a UART; reading it gives nothing.
`Serial1` and `Serial2` are the board's serial ports.

**Why.** What a sketch prints is its output; where it goes is the system's
business (the page's console, a board's cable). The ports for wires to
other devices are the numbered ones, as on boards with several.

**Instead.** `Serial` as the first UART: a sketch's prints would take a
port away from devices, and be lost on boards where that UART is wired to
something.

## 5. Buses as transactions

**Decided (2026-11-02, 1-Wire 2026-11-07).** `Wire` turns
`beginTransmission` … `endTransmission(false)` + `requestFrom` into one
transaction with a repeated start; `SPI` and `OneWire` take the whole bus,
each call one transaction (SPI's single bytes held and sent together,
decision 8); libraries drive chip select with `digitalWrite`; `OneWire.search()` runs in the kernel.

**Why.** The kernel moves bytes on a bus in transactions it can run in the
background and share between programs; a byte at a time from a program
would be slow and could not keep a protocol's timing.

**Instead.** Bit-banging from the program: the kernel's clock counts
milliseconds, and the program can be preempted between bits.

## 6. Own code with the same API, only where the hardware differs

**Decided (2026-11-07, LED strips 2026-11-08).** Libraries that only use
the Arduino API are built unmodified (displays, sensors, 1-Wire
thermometers were checked). Where a library writes a chip's registers, the
library here is our own code with the same API and header name, on a
kernel interface: `Encoder` on `counter`, the LED strip library on
`pulse`; even its brightness arithmetic follows the original, so fades give
the same colors.

**Why.** Sketches name these headers; with the same API they build as
they are. The hardware work (counting edges, timing bits) belongs to the
kernel's drivers, which the boards implement.

**Instead.** Patching each library's register code per board: one copy
per chip, and none on the page.

## 7. Time in milliseconds

**Decided (2026-11-02).** `millis`, `micros` and `delay` are WASI clocks and
sleep; `delayMicroseconds` waits at least as long by giving other
programs a turn. `pulseIn` and microsecond bit-banging are not offered.

**Why.** The kernel's clock counts milliseconds and programs share the
processor; a busy loop of microseconds would steal it and still not be
exact.

**Instead.** Spinning on a fine clock: exact only on a board running one
program, which is not what the system is.

## 8. SPI bytes held back until a reply is read

**Decided and built (2026-12-04).** Found running Adafruit's ST7735 and
GC9A01A libraries unmodified on an ESP32: a screen fill took seconds. The
user: «элегантное решение которое по стандартам», without changing the
libraries.

### Problem

Libraries for boards they do not know send each byte with
`SPI.transfer(b)` (Adafruit_SPITFT outside ESP32 and RP2040), and each
call was a transaction of the kernel (decision 5): a fill of a 128x128
screen, 32768 of them. On an ESP32 one costs 74.5 us in the kernel and
the board's port and as much again in the program (the kernel's profile,
wasm-rtos decision 22): 3 to 6 seconds a fill. Sending them together needs
to know that a byte's reply is not wanted, and `transfer()` returns it.

### Decision

**Writes are held back; reading a reply sends them**, as a bus posts its
writes and a read waits for them.

- `SPI.transfer(b)` puts the byte in the bus's batch (up to 512 bytes,
  `WR_SPI_HELD_MAX`: the program's RAM against the calls)
  and returns an `SPIReply`, which becomes the received byte when it is
  used as one (`uint8_t x = SPI.transfer(0)`): the batch is sent then, in
  place, as one transaction, and the replies are read from it. A reply
  never used costs nothing (`SPI.transfer(w >> 8);`). `transfer16` gives an
  `SPIReply16` alike, its two bytes in one batch.
- **Sent before anything else**: every other input and output of the
  core and its libraries (pins, analog, tone, `delay`, `yield`, `Serial`,
  `Wire`, `OneWire`, the LED strip) sends the held bytes first, through
  one pointer the core tests (`wr_arduino_held`), so the bytes reach the
  bus in order with chip select, data/command and everything else; so do
  `endTransaction`, a change of settings, the bulk calls and the end of
  `loop()`.
- **A reply read later** (`auto r = SPI.transfer(x); ... r`) is there
  while its batch is the last: the replies stay in the batch until the
  next byte starts another. Older ones read 0.
- `device()` opens the bus again only when the settings changed, instead
  of comparing them at every byte.
- **The same API**: sketches and libraries that use `transfer()` as
  `uint8_t` build unchanged; the kernel's interface is the one transaction
  it was. Only taking the method's address as `uint8_t (SPIClass::*)(uint8_t)`
  differs, which no library does.

### Why

- It is how buses keep order and speed: posted writes, reads that wait
  (PCI, a processor's write-combining buffer). The C++ library does the
  same for `std::vector<bool>`: its `operator[]` returns a proxy that
  becomes the bit.
- The only place that knows a reply was dropped is where it is dropped:
  the library. The kernel and its interface cannot tell, and the libraries
  stay as they are.

### Instead

- **A write-only bus in the device profile**: right for displays with no
  MISO, wrong for a bus a card shares, and an interface to add.
- **ESP32's `write()`, `write16()`, `writePixels()`**: Adafruit uses them
  only where `ESP32` is defined, with the rest of that chip's code.
- **A cheaper kernel call**: still wanted (decision 22's numbers), but a
  call per byte stays a call per byte.

### Checks

- wasm-rtos-tests `arduino_spi_batch`: a command, 1500 data bytes and
  three more sent one `transfer()` at a time make 4 transactions (1 byte
  with DC low, 512, 512 and 479 with DC high), a reply read at once and one
  read later are the device's; with the SPI before this, 1504
  transactions, and it fails. The other Arduino tests with replies
  (`arduino_core`: `transfer` 0xA5, `transfer16` 0xEDCB) pass as before.
- Adafruit ST7735's own `graphicstest` (the one line it asks to change for
  a 1.44" 128x128 display), unmodified otherwise, on an ESP32 with the
  display: a screen fill 2287 to 6549 ms before (one transaction a byte,
  where the code lies in flash moving it), 703 ms with the bytes held, 321
  ms with `transfer()`'s store inline; the bus's calls during a fill about
  32000 to about 100; the whole example 164 to 61 s (the rest is its own
  `delay`s). The kernel's profile then finds 90 percent of the samples in
  the library's own loop (`Adafruit_SPITFT::writeColor`): what is left is
  the interpreter's.
- Adafruit GC9A01A's own `graphicstest`, unmodified, on a computer: the
  fill 69 to 25 ms, its bus calls 716729 to 8432; filled rectangles 155
  to 58 ms.
