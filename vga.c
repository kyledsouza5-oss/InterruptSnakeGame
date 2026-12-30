#include <stdint.h>
#include <unistd.h>
#include <stdio.h>

/*******************************************************************************
 * Snake for Nios V (DE10-Lite / CPUlator)
 *
 *  (1) KEY1 = turn LEFT, KEY0 = turn RIGHT; SW[9:0] sets the game speed live.
 *  (2) delay_ticks() polls mtime until the requested time has passed
 *      (used only for the win animation / gap between games).
 *  (3) The game step runs in an mtimecmp (machine timer) ISR. main() sits in an
 *      infinite "useless" loop and only reacts to events posted by the ISR
 *      (ate food / crashed): it updates the score and ends the game.
 *  (4) KEY presses are handled by a second ISR (edge-capture interrupts). It
 *      records one pending turn (shown on LEDR[1]=left, LEDR[0]=right) and a
 *      double-press of the same key cancels it. The timer ISR consumes the
 *      pending turn and clears it and the LEDs.
 ******************************************************************************/

#define DE10LITE 1 // change to 0 for CPUlator or DE1-SoC, 1 for DE10-Lite

/* HEX polarity: 0 = a 1 bit lights a segment (Nios V Computer System).
 * If the digits look inverted / all segments lit, set this to 1. */
#define HEX_ACTIVE_LOW 0

#if DE10LITE
 #define BOARD              "DE10-Lite"
 #define MAX_X              160
 #define MAX_Y              120
 #define YSHIFT             8
#else
 #define BOARD              "DE1-SoC"
 #define MAX_X              320
 #define MAX_Y              240
 #define YSHIFT             9
#endif

/* Memory / devices */
#define FPGA_PIXEL_BUF_BASE 0x08000000
#define LEDR_BASE           0xFF200000
#define HEX3_HEX0_BASE      0xFF200020
#define SW_BASE             0xFF200040
#define KEY_BASE            0xFF200050
#define MTIME_BASE          0xFF202100

/* Interrupt numbers (Nios V Computer System) */
#define MIE_MTIE            (1u << 7)    /* machine timer interrupt  */
#define MIE_KEY             (1u << 18)   /* KEY pushbutton IRQ 18    */
#define MSTATUS_MIE         (1u << 3)

typedef uint16_t pixel_t;

volatile pixel_t  *pVGA     = (volatile pixel_t *)FPGA_PIXEL_BUF_BASE;
volatile uint32_t *pLEDR    = (volatile uint32_t *)LEDR_BASE;
volatile uint32_t *pHEX3_0  = (volatile uint32_t *)HEX3_HEX0_BASE;
volatile uint32_t *pSW      = (volatile uint32_t *)SW_BASE;
volatile uint32_t *pKEY     = (volatile uint32_t *)KEY_BASE;   /* [2]=mask [3]=edgecapture */
volatile uint32_t *pMTIME   = (volatile uint32_t *)MTIME_BASE; /* [0]=lo [1]=hi [2]=cmp lo [3]=cmp hi */

const pixel_t blk       = 0x0000;
const pixel_t wht       = 0xffff;
const pixel_t grn       = 0x07e0;
const pixel_t snake_col = 0x07ff;

#define WIN_SCORE       9
#define BASE_TICKS      2500000u   /* initial timestep in mtime ticks (50 ms @ 50 MHz) */
#define MAX_PATH        16384
#define SW_NOMINAL      39         /* SW[9:0] value that gives the nominal speed */

enum Direction { DIR_RIGHT = 0, DIR_DOWN = 1, DIR_LEFT = 2, DIR_UP = 3 };
enum Event     { EV_NONE = 0, EV_FOOD = 1, EV_CRASH = 2 };

typedef struct { int x; int y; } Point;

/* ---- State shared between ISRs and main (volatile where main touches it) -- */
static volatile int      game_running = 0;       /* ISR only steps when 1          */
static volatile int      event        = EV_NONE; /* ISR -> main                    */
static volatile int      pending_turn = 0;       /* KEY ISR -> timer ISR: -1 L, +1 R */
static volatile int      dir          = DIR_RIGHT;
static volatile uint32_t step_ticks   = BASE_TICKS; /* base timestep, shrinks per food */
static volatile int      boost_steps_remaining = 0;

/* State used by the timer ISR only (plus init while ISR is idle) */
static Point path_buf[MAX_PATH];
static int path_head = 0;
static int path_count = 0;
static int hx, hy;
static int target_length = 1;
static int slow_toggle = 0;

static uint32_t rng_state = 0x13579BDFu;

/* ------------------------- mtime helpers ----------------------------------- */
static uint64_t read_mtime(void) {
    uint32_t hi, lo, hi2;
    do {
        hi  = pMTIME[1];
        lo  = pMTIME[0];
        hi2 = pMTIME[1];
    } while (hi != hi2);
    return ((uint64_t)hi << 32) | lo;
}

static void set_mtimecmp(uint64_t v) {
    pMTIME[3] = 0xFFFFFFFFu;        /* avoid a spurious match while updating */
    pMTIME[2] = (uint32_t)v;
    pMTIME[3] = (uint32_t)(v >> 32);
}

/* (2) delay by polling mtime until the time period has passed */
static void delay_ticks(uint64_t ticks) {
    uint64_t end = read_mtime() + ticks;
    while (read_mtime() < end) { }
}

/* (1) speed from SW[9:0]: higher value = faster. SW_NOMINAL (39) = nominal,
 * 0 = 40x slower (about 2 s per step at the start of a game), 1023 = ~26x faster.
 * Read every step, so it works live. */
static uint64_t current_period(void) {
    uint32_t sw = *pSW & 0x3FFu;
    uint64_t p = (uint64_t)step_ticks * 40u / (sw + 1u);
    if (p < 20000u) p = 20000u;      /* keep ISR from starving main */
    return p;
}

/* ------------------------- interrupt control ------------------------------- */
static inline void irq_disable(void) {
    __asm__ volatile ("csrc mstatus, %0" :: "r"(MSTATUS_MIE));
}
static inline void irq_enable(void) {
    __asm__ volatile ("csrs mstatus, %0" :: "r"(MSTATUS_MIE));
}

/* ------------------------- drawing ----------------------------------------- */
static inline void drawPixel(int y, int x, pixel_t c) { *(pVGA + (y << YSHIFT) + x) = c; }
static inline pixel_t readPixel(int y, int x)         { return *(pVGA + (y << YSHIFT) + x); }

static void fillRect(int y1, int y2, int x1, int x2, pixel_t c) {
    for (int y = y1; y < y2; y++)
        for (int x = x1; x < x2; x++)
            drawPixel(y, x, c);
}

static void draw_arena(void) {
    fillRect(0, MAX_Y, 0, MAX_X, blk);
    fillRect(0, 1, 0, MAX_X, wht);
    fillRect(MAX_Y - 1, MAX_Y, 0, MAX_X, wht);
    fillRect(0, MAX_Y, 0, 1, wht);
    fillRect(0, MAX_Y, MAX_X - 1, MAX_X, wht);

    int cx = MAX_X / 2, cy = MAX_Y / 2;
    fillRect(cy - 25, cy - 20, cx - 30, cx + 30, wht);
    fillRect(cy + 20, cy + 25, cx - 30, cx + 30, wht);
    fillRect(cy - 12, cy + 12, cx - 55, cx - 50, wht);
    fillRect(cy - 12, cy + 12, cx + 50, cx + 55, wht);
}

/* ------------------------- HEX / random / food ----------------------------- */
/* Segment pattern for digit d (bits g f e d c b a). Polarity set by HEX_ACTIVE_LOW. */
static uint8_t hex7seg_digit(int d) {
    static const uint8_t table[10] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
    if (d < 0 || d > 9) d = 0;
    uint8_t seg = table[d];
#if HEX_ACTIVE_LOW
    seg = (uint8_t)(~seg & 0x7F);
#endif
    return seg;
}

/* HEX0 = current score, HEX2 = best score, HEX1 and HEX3 blank */
static void update_hex_displays(int score, int best_score) {
    uint32_t hex0 = hex7seg_digit(score);
    uint32_t hex2 = hex7seg_digit(best_score);
#if HEX_ACTIVE_LOW
    uint32_t blank = 0x7F;
#else
    uint32_t blank = 0x00;
#endif
    *pHEX3_0 = (blank << 24) | (hex2 << 16) | (blank << 8) | hex0;
}

static uint32_t next_rand(void) {
    rng_state ^= (pMTIME[0] + 0x9E3779B9u);
    rng_state ^= (rng_state << 13);
    rng_state ^= (rng_state >> 17);
    rng_state ^= (rng_state << 5);
    return rng_state;
}

/* Food only goes on empty (black) pixels: not on walls, obstacles or the snake.
 * Called from main while the timer ISR is paused (event pending / not running). */
static void spawn_food(void) {
    while (1) {
        int x = 1 + (int)(next_rand() % (uint32_t)(MAX_X - 2));
        int y = 1 + (int)(next_rand() % (uint32_t)(MAX_Y - 2));
        if (readPixel(y, x) == blk) {
            drawPixel(y, x, grn);
            return;
        }
    }
}

/* ------------------------- (4) KEY ISR ------------------------------------- */
static void show_pending(void) {
    uint32_t leds = *pLEDR & ~0x3u;
    if (pending_turn < 0) leds |= 0x2u;   /* LEDR[1] = left  */
    if (pending_turn > 0) leds |= 0x1u;   /* LEDR[0] = right */
    *pLEDR = leds;
}

static void request_turn(int t) {
    if (pending_turn == t) pending_turn = 0;   /* double press: cancel */
    else                   pending_turn = t;   /* new / replacement request */
}

static void key_isr(void) {
    uint32_t edges = pKEY[3] & 0x3u;
    pKEY[3] = edges;                 /* clear the edge-capture bits we saw */

    if (edges & 0x2u) request_turn(-1);   /* KEY1 = left  */
    if (edges & 0x1u) request_turn(+1);   /* KEY0 = right */
    show_pending();
}

/* ------------------------- (3) timer ISR: one game step -------------------- */
static void timer_isr(void) {
    /* schedule next interrupt first; SW is sampled each time so speed is live */
    set_mtimecmp(read_mtime() + current_period());

    if (!game_running || event != EV_NONE) return;   /* main hasn't caught up */

    /* make the turn requested by the KEY ISR, then clear it and the LEDs */
    if (pending_turn != 0) {
        dir = (dir + pending_turn + 4) % 4;
        pending_turn = 0;
        show_pending();
    }

    int nx = hx, ny = hy;
    switch (dir) {
        case DIR_RIGHT: nx++; break;
        case DIR_LEFT:  nx--; break;
        case DIR_DOWN:  ny++; break;
        default:        ny--; break;
    }

    pixel_t dest = readPixel(ny, nx);
    if (dest == wht || dest == snake_col) {   /* border, obstacle or self */
        event = EV_CRASH;
        return;
    }
    int ate_food = (dest == grn);

    hx = nx; hy = ny;
    drawPixel(hy, hx, snake_col);
    path_buf[path_head] = (Point){hx, hy};
    path_head = (path_head + 1) % MAX_PATH;
    path_count++;

    if (ate_food) {
        event = EV_FOOD;          /* main does score/growth bookkeeping */
    } else {
        if (target_length < 10) {
            target_length++;
        } else if (boost_steps_remaining > 0) {
            target_length++;
            boost_steps_remaining--;
        } else {
            slow_toggle ^= 1;
            if (slow_toggle) target_length++;
        }
    }

    while (path_count > target_length) {
        int tail_idx = (path_head - path_count + MAX_PATH) % MAX_PATH;
        Point tail = path_buf[tail_idx];
        drawPixel(tail.y, tail.x, blk);
        path_count--;
    }
}

/* ------------------------- trap handler ------------------------------------ */
void __attribute__((interrupt("machine"), aligned(4))) trap_handler(void) {
    uint32_t mcause;
    __asm__ volatile ("csrr %0, mcause" : "=r"(mcause));

    if (mcause & 0x80000000u) {
        uint32_t code = mcause & 0x7FFFFFFFu;
        if (code == 7)       timer_isr();
        else if (code == 18) key_isr();
    }
}

static void interrupts_init(void) {
    irq_disable();
    __asm__ volatile ("csrw mtvec, %0" :: "r"((uint32_t)&trap_handler));

    pKEY[3] = 0xF;                    /* clear stale edges            */
    pKEY[2] = 0x3;                    /* enable KEY1, KEY0 interrupts */

    set_mtimecmp(read_mtime() + current_period());

    uint32_t mask = MIE_MTIE | MIE_KEY;
    __asm__ volatile ("csrs mie, %0" :: "r"(mask));
    irq_enable();
}

/* ------------------------- win screen -------------------------------------- */
static void celebratory_win_animation(void) {
    /* game_running is already 0, so the ISR won't touch the screen */
    for (int step = 0; step < 4; step++) {
        fillRect(0, MAX_Y, 0, MAX_X, grn);
        delay_ticks(BASE_TICKS * 8);
        fillRect(0, MAX_Y, 0, MAX_X, blk);
        delay_ticks(BASE_TICKS * 4);
    }
    fillRect(0, MAX_Y, 0, MAX_X, grn);
    delay_ticks(BASE_TICKS * 12);
}

/* ------------------------- start of a game --------------------------------- */
static void start_game(void) {
    game_running = 0;
    irq_disable();                       /* keep ISRs out while we reset state */

    draw_arena();

    hx = MAX_X / 3;
    hy = MAX_Y / 2;
    dir = DIR_RIGHT;
    target_length = 1;
    slow_toggle = 0;
    boost_steps_remaining = 0;
    step_ticks = BASE_TICKS;
    path_head = 0;
    path_count = 0;

    drawPixel(hy, hx, snake_col);
    path_buf[path_head] = (Point){hx, hy};
    path_head = (path_head + 1) % MAX_PATH;
    path_count = 1;

    spawn_food();

    pKEY[3] = 0xF;                       /* forget any old key edges */
    pending_turn = 0;
    show_pending();
    event = EV_NONE;
    game_running = 1;

    irq_enable();
}

/* ------------------------- main program ------------------------------------ */
int main(void) {
    int best_score = 0;
    volatile uint32_t useless = 0;

    printf("Snake game started on %s (%dx%d)\n", BOARD, MAX_X, MAX_Y);
    interrupts_init();

    while (1) {
        int score = 0;
        update_hex_displays(score, best_score);
        start_game();

        int playing = 1;
        while (playing) {
            /* the "almost useless" loop: just wait for the ISR to post an event */
            useless++;

            int ev = event;
            if (ev == EV_FOOD) {
                score++;
                if (score > best_score) best_score = score;
                update_hex_displays(score, best_score);

                if (score >= WIN_SCORE) {
                    game_running = 0;
                    celebratory_win_animation();
                    playing = 0;
                } else {
                    /* grow by 10*score pixels over the next steps */
                    boost_steps_remaining = 10 * score;

                    /* shorten timestep by 1/10 of the initial one per food */
                    uint32_t cut = BASE_TICKS / 10;
                    uint32_t t = step_ticks;
                    t = (t > 2 * cut) ? t - cut : cut;
                    step_ticks = t;

                    spawn_food();
                    event = EV_NONE;   /* last: lets the ISR resume stepping */
                }
            } else if (ev == EV_CRASH) {
                game_running = 0;
                playing = 0;
            }
        }

        delay_ticks(BASE_TICKS * 8);   /* short pause before the next game */
    }
}