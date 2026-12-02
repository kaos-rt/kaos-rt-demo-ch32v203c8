# KAOS-RT demo for CH32V203C8T6

**English** · [Русский](README.ru.md)

This MounRiver Studio 2 project demonstrates nonblocking SDI output for `printf()` using
[KAOS-RT](https://github.com/kaos-rt/kaos-rt). The firmware targets the WCH
CH32V203C8T6 and uses the WCH RISC-V GCC 15 toolchain.

## Build

1. From the project root, put KAOS-RT in `Third-party/kaos-rt`. The demo was built
   against KAOS-RT commit `e52ac5d`.

   ```sh
   git clone https://github.com/kaos-rt/kaos-rt.git Third-party/kaos-rt
   git -C Third-party/kaos-rt checkout --detach e52ac5de4e3fd2031e9ff9139d01003f277fe9fc
   ```

2. Open [kaos-rt-demo-ch32v203c8.wvproj](kaos-rt-demo-ch32v203c8.wvproj) in
   MounRiver Studio 2 and build the project. The flash image is
   `obj/kaos-rt-demo-ch32v203c8.hex`.

## Run with SDI

SDI is the default. Program the board with a WCH-LinkE and **Enable SDI Printf**
selected. End the debug session, open the WCH-LinkE virtual COM port, and
press the board's **RESET** button. The virtual port was tested with
**115200 baud, 8N1**. The firmware starts at 96 MHz and reports uptime once a second. [WCH-Link user manual](https://img.wch.cn/uploads/file/20240302/1709344347108943.pdf#page=13)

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
retain the copyright notices and terms in their source headers. The separately
checked-out KAOS-RT has its own license file.
