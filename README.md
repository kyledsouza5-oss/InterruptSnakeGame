# Embedded C Programming on RISC-V

This lab is done **INDIVIDUALLY**.

## Getting Started with Hardware

The following instructions are adapted from Lab 0 for use with C.

Connect your FPGA board to your laptop and a VGA monitor.  There are VGA
monitors in the lab with a BLUE connector on the end. If you do not have a VGA
monitor at home, you can use CPUlator to get started (see below), but to you
will be marked with things running on your FPGA board.

In Windows, go to **Start** --> **Nios V Command Shell** and run the following commands on your laptop:

    make DE10-Lite
    make GDB_SERVER

(alternatively, use `make DE1-SoC`)

The first command transmits a Nios V computer system to your DE10-Lite board.
The second command will start a program on your laptop that you need to leave running -- it
continuously communicates between your Nios V computer system and your laptop.
If you exit the GDB server by typing Q, the commands below will not longer work.
Sometimes things get confused and you need to stop everything, including the GDB server,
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
* select RISC-V RV32 DE1-SoC under System
* select Go
* in the Editor window, change Language from RV32 to C

All of your source code has to appear in the one edit window (as a single file).
For this lab, first paste the contents of `vga.c` into the Editor window. Then,
find the line that says `#include "address_map_niosv.h` and delete it; in its place,
paste the entire contents of the file `address_map_niosv.h`.

**WARNING** since CPUlator is a website, pressing REFRESH on the web page might
cause your program to disappear. Save if locally using the `File --> Save ...` feature.
Likewise, you can load it back again using `File --> Load...`.

## Lab 9 Requirements

### Snake Game

Modify vga.c into a C program that plays the Snake game on your FPGA
board.  Requirements for the game are described below.

The game is played with 1 player who controls a continuously advancing snake
by turning its head LEFT or RIGHT. The snake continuously advances by one
pixel per timestep in the direction of its head; after the snake grows to
LENGTH pixels, after which the tail also advances (by returning pixels to the
background colour). The goal is for the snake to eat 9 food pellets, appearing
one after the other at random locations, without eating itself or colliding
with the border or an obstacle.

The game starts with an all-black screen. A white border should be drawn around
the perimeter of the screen, forming the gameplay area. The game designer can
add fixed obstacles (WHITE). Obstacles may be single pixels, rectangles, lines,
or any other shape that you wish.  Collision with the border, an obstacle, or
itself results in death.

You can determine collision by reading the pixel colour from the VGA buffer at
the desired location, eg `pixel_t p = *pVGA;` will read the pixel colour at
location [0,0] into the variable p.

The player controls the snake head which starts at a fixed position roughly
halfway down the screen and one-third of the way from the left and right edges.
The snake starts as a single pixel that constantly moves across the screen and
leaves behind a coloured trail of pixels. The player controls whether the snake
is moving up, down, left, or right by turning its head, but the snake must\
always move by one pixel after every time delay. At first, the snake body grows
by 1 pixel per timestep until it reaches a LENGTH of 10 pixels. After it reaches
its determined length, it grows more slowly by 1 pixel every 2 timesteps.

When the game starts, a GREEN food pellet appears randomly on the screen, but
it must not appear on the border or within an obstacle! If it appears on the
snake, that is OK, but the player must not try to eat it right away or it will
die. Instead, the player must keep playing until the tail of the snake has fully
advanced past the food pellet before consuming it.

When the head of the snake reaches the food pellet, the player score immediately
goes up by one and the snake grows by another 10P pixels in LENGTH over the next
10P timesteps, where P is the current score. After 10P timesteps, the snake returns
to its slower growth rate of 1 pixel every 2 timesteps. As the game advances, the
snake will get very long!

The player wins by reaching a score of 9. The game must always display the current
score (0-9) using a 7-segment display. The player loses if the snake touches the
border, an obstacle, or eats itself. Display the highest score on another 7-segment
display. After winning the game (reaching 9), the screen must present a
celebratory animation -- this can be as simple as filling the entire screen green.
After a game ends, start over.

To make the game more exciting, have the timestep shorten by 1/10th of the original
timestep after eating each food pellet.

This game is deliberately open-ended to allow you to either simplify or be
creative as you see fit.


### Switching between CPUlator (DE1-SoC) and DE10-Lite

If you have a DE1-SoC, **or are running in CPUlator**, modify the beginning of
`address_map_niosv.h` so it reads `#define DE10LITE 0`. If you switch from
CPUlator back to DE10-Lite hardware, be sure to change the 0 back to a 1.


### Submission Requirements

Submit your entire program to Canvas as a single C source file. However, please
rename your source file to end in `.txt` so that Canvas can actually display its
contents instead of forcing a file download.
