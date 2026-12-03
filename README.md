# KAOS-RT demo for CH32V203C8T6

**English** · [Русский](README.ru.md)

This MounRiver Studio 2 project demonstrates nonblocking SDI output for `printf()` using
[KAOS-RT](https://github.com/kaos-rt/kaos-rt). The firmware targets the WCH
CH32V203C8T6 and uses the WCH RISC-V GCC 15 toolchain.

## Build

1. Clone the demo and its pinned KAOS-RT dependency.

   ```sh
   git clone --recurse-submodules https://github.com/kaos-rt/kaos-rt-demo-ch32v203c8.git
   ```

   If you already cloned the demo, run `git submodule update --init` from
   the project root after pulling. Git checks out the required KAOS-RT
   revision in `Third-party/kaos-rt`.

2. Open [kaos-rt-demo-ch32v203c8.wvproj](kaos-rt-demo-ch32v203c8.wvproj) in
   MounRiver Studio 2 and build the project. The flash image is
   `obj/kaos-rt-demo-ch32v203c8.hex`.

The default build (`rv32imac_xw`) uses hardware atomics for the event mask
because it targets the full RISC-V `A` extension. To use IRQ masking for
event operations, add `FSM_PORT_ATOMIC_EVENTS=0` under **Defined symbols (-D)**
in the MounRiver Studio C compiler settings and rebuild.

### Kernel footprint

With the full kernel API retained, KAOS-RT (`bdea0ba`) uses **1,120 bytes of
Flash** with hardware atomics or **1,182 bytes** with IRQ masking. Both use
**272 bytes of static RAM**. The numbers come from the linker map for `fsm.c`
on CH32V203 with WCH GCC 15, `-Os`, two state machines, ten timer slots, and
profiling disabled. They exclude demo code, stack, and shared `libgcc` routines.

Each additional state-machine slot (`FSM_LAST`) adds **12 bytes**, and each
additional timer slot (`FSM_TIMER_COUNT`) adds **24 bytes** of static RAM
with profiling disabled. Slots are allocated at build time. Starting a timer
uses an existing slot. This formula applies to RAM. Measure Flash after linking.

## Run with SDI

The firmware selects SDI by default through `SDI_PRINT` in
[Debug/debug.h](Debug/debug.h). **Enable SDI Printf** enables SDI on
WCH-LinkE. Set the virtual COM port speed separately in **Serial Terminal**.
Changing the terminal speed requires no rebuild or upload.

1. Flash the board through WCH-LinkE with **Enable SDI Printf** selected in
   **Flash → Download Configuration**. End any active debug session.
   [WCH-Link user manual](https://img.wch.cn/uploads/file/20240302/1709344347108943.pdf#page=13)
2. In MounRiver Studio 2, open the Command Palette with **⌘⇧P** on macOS or
   **Ctrl+Shift+P** on Windows and Linux. Run **Open Serial Terminal**.
3. Select the WCH-LinkE virtual serial port. On macOS it appears as
   `/dev/cu.usbmodem…`. The next list sets the speed and framing. Choose
   `115200n1`, `153600n1`, or `460800n1`. The suffix `n1` uses no parity,
   one stop bit, and the default of eight data bits (8N1).
4. With the serial terminal open, press **RESET** on the board. The output
   appears in the **Terminal** panel. The firmware starts at 96 MHz and prints
   uptime once a second.

To change the speed, close the current serial terminal and run **Open Serial
Terminal** again. For a speed missing from the list, choose **Adding a new
serial port configuration** in the speed picker. This opens the
`SerialTerminal.serial port.configurations` setting. Add an item such as
`230400n1`, then reopen the port and select it. SDI was tested at 115200,
153600, 230400, and 460800 baud.

```text
KAOS-RT: 96 MHz via SDI
uptime: 1 s
uptime: 2 s
```

In [main.c](User/main.c), a KAOS-RT timer sends `Sys_Timeout` to
`FSM_Uptime` every second. The state machine reads `port_uptime_usec()` and
prints the elapsed time in whole seconds. The [SDI backend](Debug/debug.c) queues
bytes into a 32-byte static buffer. A state machine checks the debugger mailbox
every 1 ms while data is queued and sends up to seven bytes per call. The timer
is released when the queue empties. An SDI write returns an error immediately if
the queue has insufficient space or the retry timer cannot be allocated.

## Run with USART

In the C compiler settings in MounRiver Studio, add `SDI_PRINT=0` under
**Defined symbols (-D)** and rebuild. Connect **PA9 (USART1 TX)** to **RX** on
a serial adapter and connect their grounds. Open the terminal at **115200 baud, 8N1**. The USART backend
prints the system clock and chip ID at startup, then reports uptime once a second.

## License

Original demo code and documentation are licensed under
[Apache License 2.0](LICENSE). The WCH SDK and files derived from it
retain the copyright notices and terms in their source headers. The KAOS-RT
submodule has its own license file.
