# KAOS-RT demo for CH32V203C8T6

**English** · [Русский](README.ru.md)

This MounRiver Studio 2 project demonstrates nonblocking `printf()` output over SDI or USART with DMA using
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

WCH GCC 15.2, `-Os`, profiling off, two state machines. Both builds use
atomics by default. SDI needs a second timer for retries.

| Size in bytes | SDI · 2 timers | USART · 1 timer |
| --- | ---: | ---: |
| Kernel Flash in the demo | **1,032** | **946** |
| Kernel Flash with the full API | 1,522 | 1,364 |
| Kernel Flash with the full API and IRQ masking | 1,596 | 1,450 |
| Static kernel RAM | **88** | **64** |
| Complete demo image (`.bin`) | 8,092 | 9,204 |

Kernel size in the demo comes from the linker map for `fsm.c` after unused
functions are removed.
The full API rows retain all public functions. Static RAM excludes the stack
and application buffers.

Each additional state machine costs 12 bytes of RAM and each timer slot costs
24 bytes. The free-slot bitmap grows by 4 bytes at slots 33, 65, 97 and so on.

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
   uptime once a second. Enabling SDI through OpenOCD after startup shortened
   the interval to about 0.8 s on WCH-LinkE 2.22.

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
bytes into a 64-byte static buffer. A state machine checks the debugger mailbox
every 1 ms while data is queued and sends up to seven bytes per call. The timer
is released when the queue empties. An SDI write returns an error immediately if
the queue has insufficient space or the retry timer cannot be allocated.

The default build sets `FSM_TIMER_COUNT=2` for the uptime timer and SDI retries.

## Run with USART

In **Defined symbols (-D)** in the MounRiver Studio C compiler settings,
add `SDI_PRINT=0` and change `FSM_TIMER_COUNT` to `1` for the uptime timer.
Rebuild, connect **PA9 (USART1 TX)** to the **RX** pin of a 3.3 V serial
adapter, and connect the grounds. Open the terminal at **115200 baud, 8N1**.

`printf()` queues bytes in a 64-byte static buffer, and `FSM_Printf` starts DMA.
The DMA interrupt posts `Uart_TxReleased` so the state machine can reuse the
buffer and send any queued bytes. A full buffer makes the write fail
immediately. On a DMA error, the state machine discards the active batch
and can continue with queued bytes. USART TX needs no retry timer.

## License

Original demo code and documentation are licensed under
[Apache License 2.0](LICENSE). The WCH SDK and files derived from it
retain the copyright notices and terms in their source headers. The KAOS-RT
submodule has its own license file.
