# Embedded C Programming on RISC-V

## Getting Started with Hardware

Connect your FPGA board to your laptop and a VGA monitor.  There are VGA
monitors in the lab with a BLUE connector on the end. If you do not have a VGA
monitor at home, you can use CPUlator to get started (see below), but to you
will be marked with things running on your FPGA board.

In Windows, go to **Start** --> **Nios V Command Shell** and run the following commands on your laptop:

    make DE10-Lite
    make GDB_SERVER

The first command transmits a Nios V computer system to your DE10-Lite board.
The second command will start a program on your laptop that you need to leave running -- it
continuously communicates between your Nios V computer system and your laptop.
If you exit the GDB server by typing Q, the commands below will no longer work.
Sometimes things get confused, and you need to stop everything, including the GDB server,
and start over. Sometimes the GDB server can't find the JTAG server to start -- try starting Quartus
and then re-run the command.

Again, go to **Start** --> **Nios V Command Shell** and run the following commands on your laptop:

    make TERMINAL

This launches a program to listen and display any characters sent by your Nios V computer over the JTAG UART.
Leave this program running to capture everything printed by your program. Control-C will exit.

You can merge windows by dragging the tab for the Nios V Command Shell window over the tab from the first window.

Again, go to **Start** --> **Nios V Command Shell** and run the following commands on your laptop:

    make COMPILE
    make RUN

The first command compiles your program, `vga.c` into an object file,
`vga.c.o`, and then linking it into an executable, `vga.elf`.  The second
command transfers the `vga.elf` executable to your Nios V computer and runs it.

This Nios V program will print the message "start" to the TERMINAL window you started earlier, then it will
fill the VGA screen with colour bar pattern, then it will print the message "done".

You can edit your vga.c program, save it, then run `make COMPILE` and `make RUN` again.
Hint: the easiest way to edit is with `notepad vga.c`, but you can also right-click the
file and use notepad++ or launch WSL and run vim.


### Using GDB

After `make COMPILE`, you can also launch gdb to debug your program:

    make GDB_CLIENT

Note: for some reason, GDB is not working with C code. Use CPUlator instead.


### Using CPUlator

Instead of using GDB and using your FPGA board, you can run things on CPUlator.
This tool, written by a former UBC Master's student / UofT PhD student Henry Wong,
perfectly emulates the DE1-SoC Computer System with RISC-V as well as several
other computers and processors. Henry runs this website on his own.

http://cpulator.01xz.net

To get started:
* select RISC-V RV32 under Architecture
* select RISC-V RV32 DE10-Lite under System
* select Go
* in the Editor window, change Language from RV32 to C

All of your source code has to appear in the one edit window (as a single file).
For this lab, first paste the contents of `vga.c` into the Editor window. Then,
find the line that says `#include "address_map_niosv.h` and delete it; in its place,
paste the entire contents of the file `address_map_niosv.h`.

**WARNING** since CPUlator is a website, pressing REFRESH on the web page might
cause your program to disappear. Save if locally using the `File --> Save ...` feature.
Likewise, you can load it back again using `File --> Load...`.




### Submission Requirements

Submit your entire program to Canvas as a single C source file. However, please
rename your source file to end in `.txt` so that Canvas can actually display its
contents instead of forcing a file download.
