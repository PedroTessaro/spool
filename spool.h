/* spool.h - build terminal user interfaces in C with the Elm Architecture.
 *
 * Single-header library. In exactly ONE .c file, before including any other
 * header, write:
 *
 *     #define SPOOL_IMPLEMENTATION
 *     #include "spool.h"
 *
 * Every other file just includes "spool.h".
 *
 * Commands run on worker threads, so on Linux link with -pthread. Define
 * SPOOL_NO_THREADS before the include to run them on the main thread.
 *
 * License: MIT (see the end of this file).
 */
/* Feature-test macros must come before ANY system header. With a strict
 * -std=c99 the C library hides POSIX extras (termios, SIGWINCH, ...), so the
 * implementation asks for them explicitly. This is why spool.h must be the
 * first include in the file that defines SPOOL_IMPLEMENTATION. */
#if defined(SPOOL_IMPLEMENTATION) && !defined(_WIN32)
#  ifndef _DEFAULT_SOURCE
#    define _DEFAULT_SOURCE      /* glibc/musl: POSIX + BSD extras */
#  endif
#  ifndef _DARWIN_C_SOURCE
#    define _DARWIN_C_SOURCE     /* macOS: same idea */
#  endif
#endif

#ifndef SPOOL_H
#define SPOOL_H

#include <stddef.h>
#include <stdint.h>

#define SPOOL_VERSION_MAJOR 0
#define SPOOL_VERSION_MINOR 5
#define SPOOL_VERSION_PATCH 0

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the library version as "MAJOR.MINOR.PATCH". */
const char *spool_version(void);

/* ---- Text --------------------------------------------------------------- */

/* Decodes one UTF-8 code point from s (len bytes). Returns the number of
 * bytes consumed (0 only when len == 0). Invalid, truncated, overlong or
 * surrogate sequences yield U+FFFD and consume exactly one byte, so a decoder
 * loop always makes progress. */
size_t spool_utf8_decode(const char *s, size_t len, uint32_t *cp);

/* Encodes cp as UTF-8 into out. Returns the byte count (1-4). Invalid code
 * points are encoded as U+FFFD. */
size_t spool_utf8_encode(uint32_t cp, char out[4]);

/* How many terminal columns cp occupies: 0 (combining marks, control
 * characters), 1 (most characters) or 2 (CJK, fullwidth, most emoji). */
int spool_char_width(uint32_t cp);

/* ---- Colors and styles --------------------------------------------------- */

/* A color is either the terminal's default, an index into the 256-color
 * palette (0-15 are the classic ANSI colors) or a 24-bit RGB value. Colors
 * the terminal cannot show are automatically downgraded when rendering. */
typedef struct {
    uint8_t kind;   /* SPOOL__COLOR_DEFAULT, SPOOL__COLOR_INDEX, SPOOL__COLOR_RGB */
    uint8_t index;  /* palette index, when kind == SPOOL__COLOR_INDEX */
    uint8_t r, g, b;
} spool_color;

enum { SPOOL__COLOR_DEFAULT = 0, SPOOL__COLOR_INDEX = 1, SPOOL__COLOR_RGB = 2 };

/* Text attributes, combined with |. */
enum {
    SPOOL_BOLD = 1,
    SPOOL_DIM = 2,
    SPOOL_ITALIC = 4,
    SPOOL_UNDERLINE = 8,
    SPOOL_REVERSE = 16
};

/* How a piece of text looks: foreground, background and attributes.
 * A zero-initialized style ({0}) is the terminal's default look. */
typedef struct {
    spool_color fg, bg;
    unsigned attrs;
} spool_style;

/* How many colors the terminal supports. Detected automatically. */
typedef enum {
    SPOOL_COLORS_NONE, /* no colors at all (NO_COLOR, dumb terminals) */
    SPOOL_COLORS_16,
    SPOOL_COLORS_256,
    SPOOL_COLORS_TRUE  /* 24-bit "truecolor" */
} spool_color_mode;

/* Values are built by small inline functions rather than compound
 * literals: those are C99-only (not C++) and MSVC warns about compound
 * literals with non-constant members (C4204). */
#if defined(_MSC_VER) && !defined(__cplusplus)
#  define SPOOL__INLINE static __inline
#else
#  define SPOOL__INLINE static inline
#endif

SPOOL__INLINE spool_color spool__mkcolor(uint8_t k, uint8_t i, uint8_t r, uint8_t g,
                                         uint8_t b) {
    spool_color c;
    c.kind = k; c.index = i; c.r = r; c.g = g; c.b = b;
    return c;
}
SPOOL__INLINE spool_style spool__mkstyle(void) {
    spool_style s = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0};
    return s;
}
#define SPOOL__COLOR(k, i, r, g, b) \
    spool__mkcolor((uint8_t)(k), (uint8_t)(i), (uint8_t)(r), (uint8_t)(g), (uint8_t)(b))
/* The default look: terminal colors, no attributes. */
#define SPOOL_STYLE_DEFAULT spool__mkstyle()

#define SPOOL_COLOR_DEFAULT SPOOL__COLOR(SPOOL__COLOR_DEFAULT, 0, 0, 0, 0)
#define SPOOL_INDEX(n)      SPOOL__COLOR(SPOOL__COLOR_INDEX, (n), 0, 0, 0)
#define SPOOL_RGB(r, g, b)  SPOOL__COLOR(SPOOL__COLOR_RGB, 0, (r), (g), (b))

#define SPOOL_BLACK          SPOOL_INDEX(0)
#define SPOOL_RED            SPOOL_INDEX(1)
#define SPOOL_GREEN          SPOOL_INDEX(2)
#define SPOOL_YELLOW         SPOOL_INDEX(3)
#define SPOOL_BLUE           SPOOL_INDEX(4)
#define SPOOL_MAGENTA        SPOOL_INDEX(5)
#define SPOOL_CYAN           SPOOL_INDEX(6)
#define SPOOL_WHITE          SPOOL_INDEX(7)
#define SPOOL_BRIGHT_BLACK   SPOOL_INDEX(8)
#define SPOOL_BRIGHT_RED     SPOOL_INDEX(9)
#define SPOOL_BRIGHT_GREEN   SPOOL_INDEX(10)
#define SPOOL_BRIGHT_YELLOW  SPOOL_INDEX(11)
#define SPOOL_BRIGHT_BLUE    SPOOL_INDEX(12)
#define SPOOL_BRIGHT_MAGENTA SPOOL_INDEX(13)
#define SPOOL_BRIGHT_CYAN    SPOOL_INDEX(14)
#define SPOOL_BRIGHT_WHITE   SPOOL_INDEX(15)

/* ---- Frames: drawing -------------------------------------------------------
 *
 * The screen is a grid of cells. Your view function draws into a spool_frame;
 * spool then compares it with the previous frame and sends only what changed.
 * Coordinates are (x = column, y = row), starting at (0, 0) in the top-left
 * corner of the frame. Anything drawn outside the frame is clipped. */

/* One screen cell. A wide character (CJK, emoji) uses two cells: the first
 * has width 2, the second is a "continuation" with width 0 and empty text. */
typedef struct {
    char text[16];      /* UTF-8: one character plus any combining marks */
    uint8_t width;      /* 1, 2, or 0 for a continuation cell */
    spool_style style;
} spool_cell;

typedef struct {
    int x, y, w, h;
} spool_rect;

typedef struct spool__grid spool__grid;

/* A drawable area: a clipping rectangle over the screen grid. Frames are
 * small values; copy them freely. */
typedef struct {
    spool__grid *grid;
    spool_rect clip; /* absolute position on the grid */
} spool_frame;

/* The frame's own area: always {0, 0, width, height}. */
spool_rect spool_frame_rect(const spool_frame *f);

/* r shrunk by n on every side (width/height never below zero). */
spool_rect spool_rect_inset(spool_rect r, int n);

/* A frame for the area r inside f (r relative to f, clipped to f). Drawing
 * into the result can never touch anything outside r. */
spool_frame spool_frame_sub(const spool_frame *f, spool_rect r);

/* Draws UTF-8 text at (x, y) and returns how many columns the last line
 * advanced. '\n' continues on the next row at the starting x; other control
 * characters (including ESC) are dropped, so text can never inject terminal
 * escape sequences. */
int spool_print(spool_frame *f, int x, int y, const char *text);
int spool_print_styled(spool_frame *f, int x, int y, spool_style s, const char *text);

/* Like spool_print with printf formatting (output truncated at 1023 bytes). */
int spool_printf(spool_frame *f, int x, int y, const char *fmt, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 4, 5)))
#endif
    ;

/* Fills r with blank cells in style s (handy for backgrounds). */
void spool_fill(spool_frame *f, spool_rect r, spool_style s);

/* The cell at (x, y), or NULL when outside the frame. */
const spool_cell *spool_frame_cell(const spool_frame *f, int x, int y);

/* Copies the text of row y into out (NUL-terminated, trailing spaces
 * removed) and returns its length. Mostly useful in tests. */
size_t spool_frame_line(const spool_frame *f, int y, char *out, size_t cap);

/* ---- Layout -----------------------------------------------------------------
 *
 * Layout works by cutting rectangles. Each spool_cut_* function takes a piece
 * off one side of *r, shrinks *r to what is left and returns the piece:
 *
 *     spool_rect r = spool_frame_rect(f);
 *     spool_rect header = spool_cut_top(&r, 1);
 *     spool_rect status = spool_cut_bottom(&r, 1);
 *     spool_rect side   = spool_cut_left(&r, spool_pct(r.w, 30));
 *     ... r is now the main area ...
 *
 * Sizes are clamped to what is available, so asking for too much returns all
 * of it (and leaves *r empty) instead of failing. Nothing here allocates. */

spool_rect spool_cut_top(spool_rect *r, int n);
spool_rect spool_cut_bottom(spool_rect *r, int n);
spool_rect spool_cut_left(spool_rect *r, int n);
spool_rect spool_cut_right(spool_rect *r, int n);

/* pct percent of total, rounded down (pct clamped to 0..100). */
int spool_pct(int total, int pct);

/* Splits r into n rows (or columns) of equal size and writes them to out,
 * which must have room for n rects. When the size does not divide evenly,
 * the first parts get one extra row/column each. */
void spool_split_rows(spool_rect r, int n, spool_rect *out);
void spool_split_cols(spool_rect r, int n, spool_rect *out);

/* r shrunk by a different amount on each side (CSS order). Negative values
 * count as zero. */
spool_rect spool_rect_pad(spool_rect r, int top, int right, int bottom, int left);

/* A w x h rect centered in r (w and h are clamped to r's size). */
spool_rect spool_rect_center(spool_rect r, int w, int h);

/* 1 if the cell (x, y) is inside r: for hit-testing mouse clicks. */
int spool_rect_contains(spool_rect r, int x, int y);

/* ---- Boxes ------------------------------------------------------------------ */

typedef enum {
    SPOOL_BORDER_SINGLE,  /* ┌─┐ */
    SPOOL_BORDER_ROUNDED, /* ╭─╮ */
    SPOOL_BORDER_DOUBLE,  /* ╔═╗ */
    SPOOL_BORDER_THICK,   /* ┏━┓ */
    SPOOL_BORDER_ASCII    /* +-+ for terminals or fonts without box drawing */
} spool_border;

/* Draws a border around the edge of r and returns the area inside it. The
 * inside is left untouched (call spool_fill first for a background). title
 * may be NULL; it sits on the top edge and is cut to fit. Boxes smaller than
 * 2x2 draw nothing. */
spool_rect spool_box(spool_frame *f, spool_rect r, spool_border b, spool_style s,
                     const char *title);

/* ---- Text -------------------------------------------------------------------
 *
 * spool_text draws a paragraph inside a rect: it wraps at spaces, honors
 * '\n', breaks words that are wider than the rect, and aligns every line.
 * Widths are in terminal columns, so CJK characters count as 2. */

typedef enum { SPOOL_ALIGN_LEFT, SPOOL_ALIGN_CENTER, SPOOL_ALIGN_RIGHT } spool_align;

/* Width in columns of the widest line of text. */
int spool_text_width(const char *text);

/* How many lines text needs when wrapped to width (0 if width <= 0). */
int spool_text_lines(const char *text, int width);

/* Draws text wrapped and aligned inside r. Lines that don't fit in r's height
 * are not drawn, but the return value counts them all, so you can tell how
 * much room was missing. */
int spool_text(spool_frame *f, spool_rect r, spool_style s, spool_align a, const char *text);

/* ---- Messages ---------------------------------------------------------------
 *
 * Everything that happens (a key press, a resize, a timer, the result of a
 * command) reaches your update function as a spool_msg. Check msg.type, then
 * read the matching field. */

typedef enum {
    SPOOL_MSG_NONE,   /* nothing (ignored input) */
    SPOOL_MSG_INIT,   /* always the first message: return your initial command */
    SPOOL_MSG_KEY,    /* msg.key */
    SPOOL_MSG_RESIZE, /* msg.size: sent at startup and on every resize */
    SPOOL_MSG_TICK,   /* msg.tick */
    SPOOL_MSG_USER,   /* msg.user: your own messages */
    SPOOL_MSG_MOUSE   /* msg.mouse: only after spool_mouse() turned it on */
} spool_msg_type;

/* Modifier keys, combined with |. */
enum { SPOOL_MOD_SHIFT = 1, SPOOL_MOD_ALT = 2, SPOOL_MOD_CTRL = 4 };

/* Special keys. Ordinary characters use their Unicode code point ('q', 0xE9),
 * so special keys start just past the last valid code point. */
enum {
    SPOOL_KEY_UP = 0x110000,
    SPOOL_KEY_DOWN,
    SPOOL_KEY_LEFT,
    SPOOL_KEY_RIGHT,
    SPOOL_KEY_ENTER,
    SPOOL_KEY_ESC,
    SPOOL_KEY_BACKSPACE,
    SPOOL_KEY_TAB,
    SPOOL_KEY_HOME,
    SPOOL_KEY_END,
    SPOOL_KEY_PAGE_UP,
    SPOOL_KEY_PAGE_DOWN,
    SPOOL_KEY_INSERT,
    SPOOL_KEY_DELETE,
    SPOOL_KEY_F1, SPOOL_KEY_F2, SPOOL_KEY_F3, SPOOL_KEY_F4,
    SPOOL_KEY_F5, SPOOL_KEY_F6, SPOOL_KEY_F7, SPOOL_KEY_F8,
    SPOOL_KEY_F9, SPOOL_KEY_F10, SPOOL_KEY_F11, SPOOL_KEY_F12
};

typedef struct {
    uint32_t code;  /* code point or SPOOL_KEY_*; Ctrl+C is 'c' + SPOOL_MOD_CTRL */
    unsigned mods;  /* SPOOL_MOD_* */
} spool_key;

typedef struct {
    int width, height;
} spool_size;

/* Mouse buttons and what happened to them. The wheel arrives as a PRESS of
 * WHEEL_UP or WHEEL_DOWN. MOTION carries the held button (NONE when just
 * hovering). Some terminals don't say which button was released: NONE. */
typedef enum {
    SPOOL_MOUSE_NONE,
    SPOOL_MOUSE_LEFT,
    SPOOL_MOUSE_MIDDLE,
    SPOOL_MOUSE_RIGHT,
    SPOOL_MOUSE_WHEEL_UP,
    SPOOL_MOUSE_WHEEL_DOWN
} spool_mouse_button;

typedef enum { SPOOL_MOUSE_PRESS, SPOOL_MOUSE_RELEASE, SPOOL_MOUSE_MOTION } spool_mouse_action;

/* What spool_mouse() asks the terminal to report. Each mode includes the
 * ones before it. */
typedef enum {
    SPOOL_MOUSE_OFF,     /* nothing (the default): the terminal selects text */
    SPOOL_MOUSE_CLICKS,  /* button presses, releases and the wheel */
    SPOOL_MOUSE_DRAG,    /* also motion while a button is held */
    SPOOL_MOUSE_ALL      /* also motion with no button (hover) */
} spool_mouse_mode;

typedef struct {
    int x, y;                  /* cell, 0-based, like spool_print */
    spool_mouse_button button;
    spool_mouse_action action;
    unsigned mods;             /* SPOOL_MOD_* */
} spool_mouse_event;

typedef struct {
    int kind;          /* the kind you gave spool_tick */
    uint64_t time_ms;  /* when it fired, in milliseconds (monotonic clock) */
} spool_tick_msg;

/* Your own message. Carry a small value inline (i or d) or a pointer.
 * Ownership rule: once this message reaches update, ptr is yours. If it is
 * never delivered (the program quit first), spool calls free_fn(ptr). */
typedef struct {
    int kind;
    int64_t i;
    double d;
    void *ptr;
    void (*free_fn)(void *ptr);
} spool_user_data;

/* A plain struct rather than a union: C99 has no anonymous unions, and this
 * keeps the friendly msg.key.code spelling. Only the field matching type is
 * meaningful. */
typedef struct {
    spool_msg_type type;
    spool_key key;
    spool_size size;
    spool_tick_msg tick;
    spool_user_data user;
    spool_mouse_event mouse;
} spool_msg;

/* Builds a key message (handy for tests). */
spool_msg spool_key_msg(uint32_t code, unsigned mods);

/* Builds a mouse message (handy for tests). */
spool_msg spool_mouse_msg(int x, int y, spool_mouse_button button, spool_mouse_action action,
                          unsigned mods);

/* ---- Commands -------------------------------------------------------------
 *
 * update returns a command: work for spool to do after the update. Use
 * SPOOL_NONE for "nothing", spool_quit() to exit, or the constructors below.
 * Treat spool_cmd as opaque: its fields are internal. */
typedef struct spool_cmd spool_cmd;
struct spool_cmd {
    int kind;
    spool_msg (*fn)(void *data);
    void *data;
    void (*free_fn)(void *data);
    uint64_t ms;
    int tick_kind;
    spool_cmd *batch;
    int batch_len;
};

/* Ends the program after this update. */
spool_cmd spool_quit(void);

/* Runs fn(data) on a worker thread and delivers the message it returns to
 * update, so slow work (files, network) never freezes the screen.
 *
 * fn runs on another thread, so it must not touch your model: give it
 * everything it needs through data. Ownership: after update returns the
 * command, data belongs to spool, which calls free_fn(data) (if not NULL)
 * once fn has run (possibly on the worker thread), or if it never runs
 * because the program quit first.
 *
 * Define SPOOL_NO_THREADS before including spool.h to run commands on the
 * main thread instead, before the next message is handled. */
spool_cmd spool_cmd_fn(spool_msg (*fn)(void *data), void *data, void (*free_fn)(void *data));

/* Delivers one SPOOL_MSG_TICK (with this kind) after ms milliseconds. Fires
 * once: to repeat, return spool_tick again when you handle the tick. */
spool_cmd spool_tick(uint64_t ms, int kind);

/* Turns mouse reporting on (or off, with SPOOL_MOUSE_OFF); clicks then
 * arrive as SPOOL_MSG_MOUSE. Off by default because while it is on the
 * terminal can't select text with the mouse (most let you hold Shift). The
 * last mode asked for wins, and it is always turned off on exit. */
spool_cmd spool_mouse(spool_mouse_mode mode);

/* Runs several commands at the same time: spool_batch(2, cmd_a, cmd_b).
 * Their messages arrive in whatever order they finish. */
spool_cmd spool_batch(int count, ...);

/* Runs several commands one after another: each function finishes and its
 * message is queued before the next one starts. */
spool_cmd spool_sequence(int count, ...);

/* Returns 1 once the program is quitting, so long work in a command
 * function can stop early. spool_run waits for running commands before it
 * returns. Safe to call from any thread; 0 outside a running program. */
int spool_cancelled(void);

/* User messages: kind is yours to define. spool_user_msg carries a pointer
 * (see spool_user_data for the ownership rule); the others carry a value. */
spool_msg spool_user_msg(int kind, void *ptr, void (*free_fn)(void *ptr));
spool_msg spool_user_int(int kind, int64_t i);
spool_msg spool_user_double(int kind, double d);

SPOOL__INLINE spool_cmd spool__mkcmd(void) {
    spool_cmd c = {0, 0, 0, 0, 0, 0, 0, 0};
    return c;
}
/* "Nothing to do." */
#define SPOOL_NONE spool__mkcmd()

/* ---- Components -------------------------------------------------------------
 *
 * Ready-made pieces in the same shape as your own program: keep the struct
 * in your model, pass messages to its _update function from your update, and
 * draw it with its _view function from your view. Nothing is registered
 * behind your back, so you decide which component gets the keys (focus).
 * None of them allocate memory. */

/* A single-line text field that edits a buffer you own.
 *
 *     char name[64] = "";
 *     spool_input in = spool_input_make(name, sizeof name);
 *     in.focused = 1;
 *
 * Keys: characters insert; Left/Right, Home/End (also Ctrl+A/Ctrl+E) move;
 * Backspace/Delete erase; Ctrl+U erases to the start, Ctrl+K to the end and
 * Ctrl+W the previous word. Text that would not fit in the buffer is
 * refused. */
typedef struct {
    char *buf;               /* your buffer, always NUL-terminated */
    size_t cap;              /* its size in bytes */
    size_t len;              /* bytes in use */
    size_t cursor;           /* cursor position in bytes, always at a character boundary */
    const char *placeholder; /* shown dimmed while the field is empty; may be NULL */
    uint32_t mask;           /* 0 shows the text; otherwise every character is drawn as this one */
    int focused;             /* unfocused fields ignore keys and hide the cursor */
    int width;               /* columns on screen (spool_input_set_width); 0 = not known yet */
    int scroll;              /* first text column shown; kept up to date for you */
} spool_input;

/* Wraps buf, keeping the text already in it (cut at cap - 1 bytes if it is
 * not terminated). The cursor starts at the end. */
spool_input spool_input_make(char *buf, size_t cap);

/* Replaces the text (cut to fit, never inside a character). */
void spool_input_set(spool_input *in, const char *text);

/* Returns 1 if msg changed the field, 0 if it was not for the field. */
int spool_input_update(spool_input *in, spool_msg msg);

/* Tells the field how many columns it gets on screen, so long text scrolls
 * only as far as the cursor needs. Without it the field keeps the cursor on
 * its last column. spool_input_mouse sets it too. */
void spool_input_set_width(spool_input *in, int width);

/* Draws the field on the first row of r. When the text is wider than r it
 * scrolls so the cursor stays visible. The cursor is a cell in reverse
 * video. */
void spool_input_view(const spool_input *in, spool_frame *f, spool_rect r, spool_style s);

/* A left click inside r (the rect you pass to spool_input_view) moves the
 * cursor there. Returns 1 if the click landed on the field, so you can give
 * it focus; focused itself is left alone. */
int spool_input_mouse(spool_input *in, spool_rect r, spool_msg msg);

/* A vertical list of strings you own (the list never copies them).
 * Keys: Up/Down, PageUp/PageDown, Home/End. The list scrolls to keep the
 * selected item visible. */
typedef struct {
    const char *const *items;
    int count;
    int selected; /* -1 when the list is empty */
    int offset;   /* first visible item */
    int height;   /* rows the list is shown in; 0 means 10 */
} spool_list;

spool_list spool_list_make(const char *const *items, int count);

/* Points the list at new items, keeping the selection in range. */
void spool_list_set_items(spool_list *l, const char *const *items, int count);

/* Tells the list how many rows it is drawn in, so PageUp/PageDown move by a
 * page and scrolling feels right. Call it when your layout changes (usually
 * on SPOOL_MSG_RESIZE). The view is correct even if this is out of date. */
void spool_list_set_height(spool_list *l, int height);

/* Returns 1 if msg moved the selection. */
int spool_list_update(spool_list *l, spool_msg msg);

/* Draws one item per row; the selected row is filled with `selected`. */
void spool_list_view(const spool_list *l, spool_frame *f, spool_rect r,
                     spool_style normal, spool_style selected);

/* Mouse, given the rect you pass to spool_list_view: a left click selects
 * the item under it, the wheel moves the selection. Returns 1 if the event
 * was for the list (even if the selection didn't change). */
int spool_list_mouse(spool_list *l, spool_rect r, spool_msg msg);

/* A scrollable view of a long text you own, wrapped to the view's width.
 * Keys: Up/Down, PageUp/PageDown, Home/End. */
typedef struct {
    const char *text;
    int width, height; /* the size it is shown at, used to scroll (see set_size) */
    int offset;        /* first visible line, after wrapping */
} spool_viewport;

spool_viewport spool_viewport_make(const char *text);

/* Shows another text, back at the top. */
void spool_viewport_set_text(spool_viewport *v, const char *text);

/* Tells the viewport the size it is drawn at, so it knows how far it can
 * scroll. Call it when your layout changes (usually on SPOOL_MSG_RESIZE).
 * The view is correct even if this is out of date. */
void spool_viewport_set_size(spool_viewport *v, int width, int height);

/* Returns 1 if msg scrolled the view. */
int spool_viewport_update(spool_viewport *v, spool_msg msg);

void spool_viewport_view(const spool_viewport *v, spool_frame *f, spool_rect r, spool_style s);

/* The wheel over r (the rect you pass to spool_viewport_view) scrolls three
 * lines. Returns 1 if it was a wheel event over the viewport. */
int spool_viewport_mouse(spool_viewport *v, spool_rect r, spool_msg msg);

/* How far down it is scrolled: 0.0 at the top, 1.0 at the end (also 1.0
 * when everything fits). */
double spool_viewport_percent(const spool_viewport *v);

/* A spinner that animates with ticks. It uses its id as the tick kind, so
 * pick an id you don't use for your own timers:
 *
 *     case SPOOL_MSG_INIT: return spool_spinner_start(&m->spin);
 *     default:             return spool_spinner_update(&m->spin, msg);
 */
typedef enum { SPOOL_SPINNER_DOTS, SPOOL_SPINNER_LINE, SPOOL_SPINNER_CIRCLE } spool_spinner_kind;

typedef struct {
    int id;      /* tick kind used for the animation */
    int kind;    /* spool_spinner_kind */
    int frame;
    int running;
    int pending; /* a tick is already on its way */
} spool_spinner;

spool_spinner spool_spinner_make(int id, spool_spinner_kind kind);

/* Starts the animation; returns the first tick (or nothing if one is
 * already pending, so stopping and starting quickly never runs it twice as
 * fast). */
spool_cmd spool_spinner_start(spool_spinner *s);
void spool_spinner_stop(spool_spinner *s);

/* Advances on its own ticks and returns the next one while running. */
spool_cmd spool_spinner_update(spool_spinner *s, spool_msg msg);

void spool_spinner_view(const spool_spinner *s, spool_frame *f, int x, int y, spool_style st);

/* A progress bar on the first row of r. fraction is clamped to 0..1. The
 * filled part uses filled's colors; the boundary cell uses a partial block
 * (1/8 of a cell) with filled's foreground on empty's background. */
enum {
    SPOOL_PROGRESS_PERCENT = 1, /* show " 42%" at the right end */
    SPOOL_PROGRESS_ASCII = 2    /* '#' and '-' instead of blocks */
};
void spool_progress(spool_frame *f, spool_rect r, double fraction,
                    spool_style filled, spool_style empty, int flags);

/* ---- Programs -------------------------------------------------------------
 *
 * A program is your model plus two functions:
 *   update(model, msg) -> command   changes the model in response to msg
 *   view(model, frame)              draws the model (must not change it)
 *
 * The base API uses void pointers. The macros below let you write update and
 * view with your real model type instead:
 *
 *     static spool_cmd update(Model *m, spool_msg msg) { ... }
 *     static void view(const Model *m, spool_frame *f) { ... }
 *     SPOOL_DEFINE(Model, update, view)
 *     int main(void) { Model m = {0}; return SPOOL_RUN(&m, update, view); }
 */
typedef struct {
    void *model;
    spool_cmd (*update)(void *model, spool_msg msg);
    void (*view)(const void *model, spool_frame *f);
} spool_program;

#if defined(__GNUC__) || defined(__clang__)
#  define SPOOL__MAYBE_UNUSED __attribute__((unused))
#else
#  define SPOOL__MAYBE_UNUSED
#endif

/* Generates void* adapters ("thunks") for typed update/view functions. Put
 * it at file scope, after both functions, without a trailing semicolon. The
 * compiler checks that update and view have the right signatures for T. */
#define SPOOL_DEFINE(T, update, view)                                          \
    SPOOL__MAYBE_UNUSED static spool_cmd update##_spool__thunk(void *m,        \
                                                               spool_msg msg) { \
        return update((T *)m, msg);                                            \
    }                                                                          \
    SPOOL__MAYBE_UNUSED static void view##_spool__thunk(const void *m,         \
                                                        spool_frame *f) {      \
        view((const T *)m, f);                                                 \
    }

SPOOL__INLINE spool_program spool__mkprogram(void *m, spool_cmd (*u)(void *, spool_msg),
                                             void (*v)(const void *, spool_frame *)) {
    spool_program p;
    p.model = m; p.update = u; p.view = v;
    return p;
}
/* A spool_program value for a model and functions passed to SPOOL_DEFINE:
 *     spool_program p = SPOOL_PROGRAM(&model, update, view); */
#define SPOOL_PROGRAM(model, update, view) \
    spool__mkprogram((void *)(model), update##_spool__thunk, view##_spool__thunk)

/* Runs the program in the terminal until it quits. Returns SPOOL_OK or an
 * SPOOL_ERR_* code. */
int spool_run(const spool_program *p);

SPOOL__INLINE int spool__run_value(spool_program p) { return spool_run(&p); }
#define SPOOL_RUN(model, update, view) spool__run_value(SPOOL_PROGRAM(model, update, view))

enum { SPOOL_OK = 0, SPOOL_ERR_NOT_TTY = 1, SPOOL_ERR_IO = 2, SPOOL_ERR_NOMEM = 3 };

/* ---- Headless: test programs without a terminal ---------------------------
 *
 * Runs a program in memory: send it messages, advance its clock, and inspect
 * what view drew. Commands run on the calling thread, in order (spool_batch
 * included), and time only moves when you call spool_headless_advance. */
typedef struct spool_headless spool_headless;

/* Starts the program (it receives SPOOL_MSG_INIT) on a w x h screen. The
 * program struct is copied. Returns NULL when out of memory. */
spool_headless *spool_headless_new(const spool_program *p, int w, int h);
void spool_headless_send(spool_headless *h, spool_msg msg);
void spool_headless_resize(spool_headless *h, int w, int hgt);
void spool_headless_advance(spool_headless *h, uint64_t ms);
const spool_frame *spool_headless_frame(const spool_headless *h);
int spool_headless_quit_requested(const spool_headless *h);
/* The mouse mode the program asked for with spool_mouse. */
spool_mouse_mode spool_headless_mouse(const spool_headless *h);
void spool_headless_free(spool_headless *h);

#ifdef __cplusplus
}
#endif

#endif /* SPOOL_H */

/* ======================================================================== */
/*                              IMPLEMENTATION                              */
/* ======================================================================== */
#ifdef SPOOL_IMPLEMENTATION
#ifndef SPOOL__IMPLEMENTED
#define SPOOL__IMPLEMENTED

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Allocation hooks: define these before including spool.h to plug in your
 * own allocator. They follow the stb convention. */
#ifndef SPOOL_MALLOC
#  define SPOOL_MALLOC(size)       malloc(size)
#  define SPOOL_REALLOC(ptr, size) realloc(ptr, size)
#  define SPOOL_FREE(ptr)          free(ptr)
#endif

/* Internal functions are static (they never leak out of this file) and marked
 * "maybe unused": a program that only uses part of the API must not get
 * unused-function warnings from code it does not call. */
#if defined(__GNUC__) || defined(__clang__)
#  define SPOOL__FN static __attribute__((unused))
#else
#  define SPOOL__FN static
#endif
#ifdef _MSC_VER
/* C4505 ("unreferenced local function removed") is reported at the end of
 * the translation unit, so it cannot be scoped with push/pop. */
#  pragma warning(disable : 4505)
#endif

#define SPOOL__STR2(x) #x
#define SPOOL__STR(x) SPOOL__STR2(x)

const char *spool_version(void) {
    return SPOOL__STR(SPOOL_VERSION_MAJOR) "." SPOOL__STR(SPOOL_VERSION_MINOR)
           "." SPOOL__STR(SPOOL_VERSION_PATCH);
}

/* ======================================================================== */
/*  Text: UTF-8 and character width                                         */
/* ======================================================================== */

/* UTF-8 packs a code point into 1-4 bytes. The first byte says how many:
 *   0xxxxxxx                              1 byte,  U+0000..U+007F
 *   110xxxxx 10xxxxxx                     2 bytes, U+0080..U+07FF
 *   1110xxxx 10xxxxxx 10xxxxxx            3 bytes, U+0800..U+FFFF
 *   11110xxx 10xxxxxx 10xxxxxx 10xxxxxx   4 bytes, U+10000..U+10FFFF
 * "Overlong" forms (a small value in a long encoding) and UTF-16 surrogates
 * (U+D800..U+DFFF) are invalid and must be rejected. */
size_t spool_utf8_decode(const char *s, size_t len, uint32_t *cp) {
    const unsigned char *u = (const unsigned char *)s;
    size_t need, i;
    uint32_t c, min;

    if (len == 0) return 0;
    c = u[0];
    if (c < 0x80) { *cp = c; return 1; }
    else if ((c & 0xE0) == 0xC0) { need = 2; c &= 0x1F; min = 0x80; }
    else if ((c & 0xF0) == 0xE0) { need = 3; c &= 0x0F; min = 0x800; }
    else if ((c & 0xF8) == 0xF0) { need = 4; c &= 0x07; min = 0x10000; }
    else { *cp = 0xFFFD; return 1; } /* continuation byte or 0xF8..0xFF */

    if (len < need) { *cp = 0xFFFD; return 1; }
    for (i = 1; i < need; i++) {
        if ((u[i] & 0xC0) != 0x80) { *cp = 0xFFFD; return 1; }
        c = (c << 6) | (u[i] & 0x3F);
    }
    if (c < min || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) {
        *cp = 0xFFFD;
        return 1;
    }
    *cp = c;
    return need;
}

size_t spool_utf8_encode(uint32_t cp, char out[4]) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

/* Character width tables (Unicode 15, simplified). Terminals decide how many
 * columns a character takes mostly from the East Asian Width property: "Wide"
 * and "Fullwidth" characters (CJK ideographs, Hangul, fullwidth forms) and
 * emoji with emoji presentation take 2 columns. Combining marks, zero-width
 * joiners and variation selectors take 0: they attach to the previous
 * character. Each table is a sorted list of inclusive ranges, searched with
 * binary search. */
typedef struct { uint32_t lo, hi; } spool__range;

static const spool__range spool__zero_width[] = {
    {0x0300, 0x036F}, {0x0483, 0x0489}, {0x0591, 0x05BD}, {0x05BF, 0x05BF},
    {0x05C1, 0x05C2}, {0x05C4, 0x05C5}, {0x05C7, 0x05C7}, {0x0610, 0x061A},
    {0x064B, 0x065F}, {0x0670, 0x0670}, {0x06D6, 0x06DC}, {0x06DF, 0x06E4},
    {0x06E7, 0x06E8}, {0x06EA, 0x06ED}, {0x0711, 0x0711}, {0x0730, 0x074A},
    {0x07A6, 0x07B0}, {0x07EB, 0x07F3}, {0x0816, 0x0819}, {0x081B, 0x0823},
    {0x0825, 0x0827}, {0x0829, 0x082D}, {0x0859, 0x085B}, {0x0898, 0x089F},
    {0x08CA, 0x08E1}, {0x08E3, 0x0902}, {0x093A, 0x093A}, {0x093C, 0x093C},
    {0x0941, 0x0948}, {0x094D, 0x094D}, {0x0951, 0x0957}, {0x0962, 0x0963},
    {0x0981, 0x0981}, {0x09BC, 0x09BC}, {0x09C1, 0x09C4}, {0x09CD, 0x09CD},
    {0x09E2, 0x09E3}, {0x0A01, 0x0A02}, {0x0A3C, 0x0A3C}, {0x0A41, 0x0A51},
    {0x0A70, 0x0A71}, {0x0A75, 0x0A75}, {0x0A81, 0x0A82}, {0x0ABC, 0x0ABC},
    {0x0AC1, 0x0AC8}, {0x0ACD, 0x0ACD}, {0x0AE2, 0x0AE3}, {0x0B01, 0x0B01},
    {0x0B3C, 0x0B3C}, {0x0B3F, 0x0B3F}, {0x0B41, 0x0B44}, {0x0B4D, 0x0B4D},
    {0x0B82, 0x0B82}, {0x0BC0, 0x0BC0}, {0x0BCD, 0x0BCD}, {0x0C00, 0x0C00},
    {0x0C3E, 0x0C40}, {0x0C46, 0x0C56}, {0x0CBC, 0x0CBC}, {0x0CCC, 0x0CCD},
    {0x0D41, 0x0D44}, {0x0D4D, 0x0D4D}, {0x0DCA, 0x0DCA}, {0x0DD2, 0x0DD6},
    {0x0E31, 0x0E31}, {0x0E34, 0x0E3A}, {0x0E47, 0x0E4E}, {0x0EB1, 0x0EB1},
    {0x0EB4, 0x0EBC}, {0x0EC8, 0x0ECE}, {0x0F18, 0x0F19}, {0x0F35, 0x0F35},
    {0x0F37, 0x0F37}, {0x0F39, 0x0F39}, {0x0F71, 0x0F7E}, {0x0F80, 0x0F84},
    {0x0F86, 0x0F87}, {0x0F8D, 0x0FBC}, {0x102D, 0x1030}, {0x1032, 0x1037},
    {0x1039, 0x103A}, {0x1160, 0x11FF}, {0x135D, 0x135F}, {0x1712, 0x1714},
    {0x17B4, 0x17B5}, {0x17B7, 0x17BD}, {0x17C6, 0x17C6}, {0x17C9, 0x17D3},
    {0x180B, 0x180F}, {0x1AB0, 0x1AFF}, {0x1B00, 0x1B03}, {0x1DC0, 0x1DFF},
    {0x200B, 0x200F}, {0x202A, 0x202E}, {0x2060, 0x2064}, {0x20D0, 0x20F0},
    {0x2CEF, 0x2CF1}, {0x2DE0, 0x2DFF}, {0x302A, 0x302D}, {0x3099, 0x309A},
    {0xA66F, 0xA672}, {0xA674, 0xA67D}, {0xA69E, 0xA69F}, {0xA8E0, 0xA8F1},
    {0xFE00, 0xFE0F}, {0xFE20, 0xFE2F}, {0xFEFF, 0xFEFF}, {0x1D167, 0x1D169},
    {0x1D17B, 0x1D182}, {0xE0000, 0xE007F}, {0xE0100, 0xE01EF},
};

static const spool__range spool__wide[] = {
    {0x1100, 0x115F}, {0x231A, 0x231B}, {0x2329, 0x232A}, {0x23E9, 0x23EC},
    {0x23F0, 0x23F0}, {0x23F3, 0x23F3}, {0x25FD, 0x25FE}, {0x2614, 0x2615},
    {0x2648, 0x2653}, {0x267F, 0x267F}, {0x2693, 0x2693}, {0x26A1, 0x26A1},
    {0x26AA, 0x26AB}, {0x26BD, 0x26BE}, {0x26C4, 0x26C5}, {0x26CE, 0x26CE},
    {0x26D4, 0x26D4}, {0x26EA, 0x26EA}, {0x26F2, 0x26F3}, {0x26F5, 0x26F5},
    {0x26FA, 0x26FA}, {0x26FD, 0x26FD}, {0x2705, 0x2705}, {0x270A, 0x270B},
    {0x2728, 0x2728}, {0x274C, 0x274C}, {0x274E, 0x274E}, {0x2753, 0x2755},
    {0x2757, 0x2757}, {0x2795, 0x2797}, {0x27B0, 0x27B0}, {0x27BF, 0x27BF},
    {0x2B1B, 0x2B1C}, {0x2B50, 0x2B50}, {0x2B55, 0x2B55}, {0x2E80, 0x3029},
    {0x302E, 0x303E}, {0x3041, 0x3098}, {0x309B, 0x33FF}, {0x3400, 0x4DBF},
    {0x4E00, 0x9FFF}, {0xA000, 0xA4CF}, {0xA960, 0xA97F}, {0xAC00, 0xD7A3},
    {0xF900, 0xFAFF}, {0xFE10, 0xFE19}, {0xFE30, 0xFE6F}, {0xFF00, 0xFF60},
    {0xFFE0, 0xFFE6}, {0x16FE0, 0x16FE4}, {0x17000, 0x18CFF},
    {0x1AFF0, 0x1B2FF}, {0x1F004, 0x1F004}, {0x1F0CF, 0x1F0CF},
    {0x1F18E, 0x1F18E}, {0x1F191, 0x1F19A}, {0x1F200, 0x1F202},
    {0x1F210, 0x1F23B}, {0x1F240, 0x1F248}, {0x1F250, 0x1F251},
    {0x1F260, 0x1F265}, {0x1F300, 0x1F320}, {0x1F32D, 0x1F335},
    {0x1F337, 0x1F37C}, {0x1F37E, 0x1F393}, {0x1F3A0, 0x1F3CA},
    {0x1F3CF, 0x1F3D3}, {0x1F3E0, 0x1F3F0}, {0x1F3F4, 0x1F3F4},
    {0x1F3F8, 0x1F43E}, {0x1F440, 0x1F440}, {0x1F442, 0x1F4FC},
    {0x1F4FF, 0x1F53D}, {0x1F54B, 0x1F54E}, {0x1F550, 0x1F567},
    {0x1F57A, 0x1F57A}, {0x1F595, 0x1F596}, {0x1F5A4, 0x1F5A4},
    {0x1F5FB, 0x1F64F}, {0x1F680, 0x1F6C5}, {0x1F6CC, 0x1F6CC},
    {0x1F6D0, 0x1F6D2}, {0x1F6D5, 0x1F6D7}, {0x1F6DC, 0x1F6DF},
    {0x1F6EB, 0x1F6EC}, {0x1F6F4, 0x1F6FC}, {0x1F7E0, 0x1F7EB},
    {0x1F7F0, 0x1F7F0}, {0x1F90C, 0x1F93A}, {0x1F93C, 0x1F945},
    {0x1F947, 0x1F9FF}, {0x1FA70, 0x1FAFF}, {0x20000, 0x2FFFD},
    {0x30000, 0x3FFFD},
};

static int spool__in_ranges(uint32_t cp, const spool__range *r, size_t n) {
    size_t lo = 0, hi = n;
    if (n == 0 || cp < r[0].lo || cp > r[n - 1].hi) return 0;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (cp < r[mid].lo) hi = mid;
        else if (cp > r[mid].hi) lo = mid + 1;
        else return 1;
    }
    return 0;
}

#define SPOOL__COUNT(a) (sizeof(a) / sizeof((a)[0]))

int spool_char_width(uint32_t cp) {
    if (cp < 0x20 || (cp >= 0x7F && cp < 0xA0)) return 0; /* C0/C1 controls */
    if (cp < 0x300) return 1;                              /* fast path */
    if (spool__in_ranges(cp, spool__zero_width, SPOOL__COUNT(spool__zero_width)))
        return 0;
    if (spool__in_ranges(cp, spool__wide, SPOOL__COUNT(spool__wide)))
        return 2;
    return 1;
}

/* ======================================================================== */
/*  Output buffer                                                           */
/* ======================================================================== */

/* A growable byte buffer. The renderer builds a whole frame's worth of
 * escape sequences here and writes it with a single system call, which is
 * much faster and avoids the terminal showing half-drawn frames. */
typedef struct {
    char *data;
    size_t len, cap;
} spool__buf;

SPOOL__FN int spool__buf_reserve(spool__buf *b, size_t extra) {
    size_t need = b->len + extra, cap;
    char *p;
    if (need <= b->cap) return 0;
    cap = b->cap ? b->cap : 256;
    while (cap < need) cap *= 2;
    p = (char *)SPOOL_REALLOC(b->data, cap);
    if (!p) return -1;
    b->data = p;
    b->cap = cap;
    return 0;
}

SPOOL__FN void spool__buf_append(spool__buf *b, const char *s, size_t n) {
    if (n == 0 || spool__buf_reserve(b, n) != 0) return;
    memcpy(b->data + b->len, s, n);
    b->len += n;
}

SPOOL__FN void spool__buf_puts(spool__buf *b, const char *s) {
    spool__buf_append(b, s, strlen(s));
}

SPOOL__FN void spool__buf_printf(spool__buf *b, const char *fmt, ...) {
    va_list ap, ap2;
    int n;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    n = vsnprintf(NULL, 0, fmt, ap); /* first pass: measure */
    if (n > 0 && spool__buf_reserve(b, (size_t)n + 1) == 0) {
        vsnprintf(b->data + b->len, (size_t)n + 1, fmt, ap2);
        b->len += (size_t)n;
    }
    va_end(ap2);
    va_end(ap);
}

SPOOL__FN void spool__buf_free(spool__buf *b) {
    SPOOL_FREE(b->data);
    b->data = NULL;
    b->len = b->cap = 0;
}

/* ======================================================================== */
/*  Colors and styles                                                       */
/* ======================================================================== */

/* Guesses color support from the environment, following common conventions:
 * NO_COLOR (no-color.org) disables color; COLORTERM=truecolor/24bit means
 * 24-bit; a TERM ending in "256color" means 256 colors. Taking the values as
 * parameters (instead of calling getenv) keeps this testable. */
SPOOL__FN spool_color_mode spool__detect_color_mode(const char *no_color,
                                                    const char *colorterm,
                                                    const char *term) {
    if (no_color && no_color[0]) return SPOOL_COLORS_NONE;
    if (colorterm && (strcmp(colorterm, "truecolor") == 0 ||
                      strcmp(colorterm, "24bit") == 0))
        return SPOOL_COLORS_TRUE;
    if (!term || !term[0]) return SPOOL_COLORS_16;
    if (strstr(term, "256color")) return SPOOL_COLORS_256;
    if (strcmp(term, "dumb") == 0) return SPOOL_COLORS_NONE;
    return SPOOL_COLORS_16;
}

/* The 16 ANSI colors as xterm draws them by default. Real terminals use
 * their own theme, so this is only used to pick the "closest" one. */
static const uint8_t spool__ansi16[16][3] = {
    {0, 0, 0},       {205, 0, 0},     {0, 205, 0},     {205, 205, 0},
    {0, 0, 238},     {205, 0, 205},   {0, 205, 205},   {229, 229, 229},
    {127, 127, 127}, {255, 0, 0},     {0, 255, 0},     {255, 255, 0},
    {92, 92, 255},   {255, 0, 255},   {0, 255, 255},   {255, 255, 255},
};

/* The 256-color palette is: 0-15 ANSI, 16-231 a 6x6x6 RGB cube using these
 * levels, 232-255 a gray ramp (8, 18, ..., 238). */
static const uint8_t spool__cube_levels[6] = {0, 95, 135, 175, 215, 255};

static void spool__index_to_rgb(uint8_t i, uint8_t rgb[3]) {
    if (i < 16) {
        memcpy(rgb, spool__ansi16[i], 3);
    } else if (i < 232) {
        i = (uint8_t)(i - 16);
        rgb[0] = spool__cube_levels[i / 36];
        rgb[1] = spool__cube_levels[(i / 6) % 6];
        rgb[2] = spool__cube_levels[i % 6];
    } else {
        rgb[0] = rgb[1] = rgb[2] = (uint8_t)(8 + 10 * (i - 232));
    }
}

static long spool__dist2(int r1, int g1, int b1, int r2, int g2, int b2) {
    long dr = r1 - r2, dg = g1 - g2, db = b1 - b2;
    return dr * dr + dg * dg + db * db;
}

static int spool__nearest_level(int v) {
    int i, best = 0;
    for (i = 1; i < 6; i++)
        if (abs(v - spool__cube_levels[i]) < abs(v - spool__cube_levels[best]))
            best = i;
    return best;
}

/* Converts c into something the terminal can show in mode m. */
SPOOL__FN spool_color spool__color_downgrade(spool_color c, spool_color_mode m) {
    uint8_t rgb[3];
    if (c.kind == SPOOL__COLOR_DEFAULT || m == SPOOL_COLORS_TRUE) return c;
    if (m == SPOOL_COLORS_NONE) return SPOOL_COLOR_DEFAULT;

    if (c.kind == SPOOL__COLOR_INDEX) {
        if (c.index < 16 || m == SPOOL_COLORS_256) return c;
        spool__index_to_rgb(c.index, rgb);
    } else {
        rgb[0] = c.r; rgb[1] = c.g; rgb[2] = c.b;
    }

    if (m == SPOOL_COLORS_256) {
        /* Candidate 1: nearest point of the color cube. */
        int ri = spool__nearest_level(rgb[0]);
        int gi = spool__nearest_level(rgb[1]);
        int bi = spool__nearest_level(rgb[2]);
        long cube_d = spool__dist2(rgb[0], rgb[1], rgb[2], spool__cube_levels[ri],
                                   spool__cube_levels[gi], spool__cube_levels[bi]);
        /* Candidate 2: nearest gray of the ramp. */
        int avg = (rgb[0] + rgb[1] + rgb[2]) / 3;
        int gray = (avg - 8 + 5) / 10;
        long gray_d;
        if (gray < 0) gray = 0;
        if (gray > 23) gray = 23;
        gray_d = spool__dist2(rgb[0], rgb[1], rgb[2], 8 + 10 * gray,
                              8 + 10 * gray, 8 + 10 * gray);
        if (gray_d < cube_d) return SPOOL_INDEX(232 + gray);
        return SPOOL_INDEX(16 + 36 * ri + 6 * gi + bi);
    } else {
        int i, best = 0;
        long best_d = -1;
        for (i = 0; i < 16; i++) {
            long d = spool__dist2(rgb[0], rgb[1], rgb[2], spool__ansi16[i][0],
                                  spool__ansi16[i][1], spool__ansi16[i][2]);
            if (best_d < 0 || d < best_d) { best_d = d; best = i; }
        }
        return SPOOL_INDEX(best);
    }
}

static void spool__sgr_color(spool__buf *out, spool_color c, int background) {
    if (c.kind == SPOOL__COLOR_RGB) {
        spool__buf_printf(out, ";%d;2;%d;%d;%d", background ? 48 : 38, c.r, c.g, c.b);
    } else if (c.kind == SPOOL__COLOR_INDEX) {
        if (c.index < 8)
            spool__buf_printf(out, ";%d", (background ? 40 : 30) + c.index);
        else if (c.index < 16)
            spool__buf_printf(out, ";%d", (background ? 100 : 90) + c.index - 8);
        else
            spool__buf_printf(out, ";%d;5;%d", background ? 48 : 38, c.index);
    }
}

/* Writes an SGR ("Select Graphic Rendition") sequence: ESC [ params m.
 * It always starts with 0 (reset) so the result never depends on whatever
 * style was active before. */
SPOOL__FN void spool__sgr(spool__buf *out, spool_style s, spool_color_mode m) {
    spool__buf_puts(out, "\x1b[0");
    if (s.attrs & SPOOL_BOLD) spool__buf_puts(out, ";1");
    if (s.attrs & SPOOL_DIM) spool__buf_puts(out, ";2");
    if (s.attrs & SPOOL_ITALIC) spool__buf_puts(out, ";3");
    if (s.attrs & SPOOL_UNDERLINE) spool__buf_puts(out, ";4");
    if (s.attrs & SPOOL_REVERSE) spool__buf_puts(out, ";7");
    if (m != SPOOL_COLORS_NONE) {
        spool__sgr_color(out, spool__color_downgrade(s.fg, m), 0);
        spool__sgr_color(out, spool__color_downgrade(s.bg, m), 1);
    }
    spool__buf_puts(out, "m");
}

/* ======================================================================== */
/*  Grid and frames                                                         */
/* ======================================================================== */

struct spool__grid {
    int w, h;
    spool_cell *cells; /* w * h cells, row by row */
};

static const spool_cell spool__blank_cell = {" ", 1, {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0}};

SPOOL__FN void spool__grid_clear(spool__grid *g) {
    size_t i, n = (size_t)g->w * (size_t)g->h;
    for (i = 0; i < n; i++) g->cells[i] = spool__blank_cell;
}

/* Returns 0 on success, -1 when out of memory (the grid is then 0x0). */
SPOOL__FN int spool__grid_resize(spool__grid *g, int w, int h) {
    spool_cell *cells = NULL;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    /* Refuse sizes whose cell count overflows (int or size_t): they could
     * never be allocated anyway, and the multiplication would wrap. */
    if (w > 0 && h > 0 &&
        ((long long)w * (long long)h > 2147483647LL ||
         (size_t)w > (size_t)-1 / sizeof(spool_cell) / (size_t)h)) {
        SPOOL_FREE(g->cells);
        g->cells = NULL;
        g->w = g->h = 0;
        return -1;
    }
    if (w > 0 && h > 0) {
        cells = (spool_cell *)SPOOL_REALLOC(g->cells, sizeof(spool_cell) * (size_t)w * (size_t)h);
        if (!cells) {
            SPOOL_FREE(g->cells);
            g->cells = NULL;
            g->w = g->h = 0;
            return -1;
        }
    } else {
        SPOOL_FREE(g->cells);
    }
    g->cells = cells;
    g->w = w;
    g->h = h;
    spool__grid_clear(g);
    return 0;
}

SPOOL__FN int spool__grid_init(spool__grid *g, int w, int h) {
    g->w = g->h = 0;
    g->cells = NULL;
    return spool__grid_resize(g, w, h);
}

SPOOL__FN void spool__grid_free(spool__grid *g) {
    SPOOL_FREE(g->cells);
    g->cells = NULL;
    g->w = g->h = 0;
}

SPOOL__FN spool_frame spool__frame_of(spool__grid *g) {
    spool_frame f;
    f.grid = g;
    f.clip.x = f.clip.y = 0;
    f.clip.w = g->w;
    f.clip.h = g->h;
    return f;
}

static spool_cell *spool__cell_at(spool__grid *g, int x, int y) {
    return &g->cells[(size_t)y * (size_t)g->w + (size_t)x];
}

spool_rect spool_frame_rect(const spool_frame *f) {
    spool_rect r;
    r.x = r.y = 0;
    r.w = f->clip.w;
    r.h = f->clip.h;
    return r;
}

/* Clamps a long long into int range. */
static int spool__clamp_int(long long v) {
    if (v > 2147483647LL) return 2147483647;
    if (v < -2147483647LL - 1) return -2147483647 - 1;
    return (int)v;
}

spool_rect spool_rect_inset(spool_rect r, int n) {
    long long w = (long long)r.w - 2LL * n, h = (long long)r.h - 2LL * n;
    r.x = spool__clamp_int((long long)r.x + n);
    r.y = spool__clamp_int((long long)r.y + n);
    r.w = w < 0 ? 0 : spool__clamp_int(w);
    r.h = h < 0 ? 0 : spool__clamp_int(h);
    return r;
}

spool_frame spool_frame_sub(const spool_frame *f, spool_rect r) {
    spool_frame s;
    /* long long arithmetic: r comes from the user and may be anything. */
    long long x0 = (long long)f->clip.x + r.x, y0 = (long long)f->clip.y + r.y;
    long long x1 = x0 + (r.w > 0 ? r.w : 0), y1 = y0 + (r.h > 0 ? r.h : 0);
    long long cx1 = (long long)f->clip.x + f->clip.w, cy1 = (long long)f->clip.y + f->clip.h;
    if (x0 < f->clip.x) x0 = f->clip.x;
    if (y0 < f->clip.y) y0 = f->clip.y;
    if (x1 > cx1) x1 = cx1;
    if (y1 > cy1) y1 = cy1;
    s.grid = f->grid;
    if (x1 <= x0 || y1 <= y0) {
        /* Empty: keep the position inside the parent, with no area. */
        s.clip.x = f->clip.x;
        s.clip.y = f->clip.y;
        s.clip.w = s.clip.h = 0;
        return s;
    }
    s.clip.x = (int)x0;
    s.clip.y = (int)y0;
    s.clip.w = (int)(x1 - x0);
    s.clip.h = (int)(y1 - y0);
    return s;
}

/* Writes one character (width 1 or 2) at absolute grid position (ax, ay).
 * A wide character is drawn as a lead cell plus a continuation cell; if we
 * overwrite only half of an existing wide character, the other half would be
 * an orphan that terminals draw as garbage, so it becomes a blank. */
static void spool__put_cell(spool__grid *g, int ax, int ay, const char *bytes,
                            size_t n, int width, spool_style style) {
    spool_cell *c = spool__cell_at(g, ax, ay);
    int i;
    for (i = 0; i < width; i++) {
        spool_cell *t = spool__cell_at(g, ax + i, ay);
        if (t->width == 0 && ax + i > 0) {
            /* hitting a continuation: blank its lead (to the left) */
            spool_cell *lead = spool__cell_at(g, ax + i - 1, ay);
            if (i == 0) { lead->width = 1; lead->text[0] = ' '; lead->text[1] = '\0'; }
        }
        if (t->width == 2 && ax + i + 1 < g->w) {
            /* hitting a lead: blank its continuation (to the right) */
            spool_cell *cont = spool__cell_at(g, ax + i + 1, ay);
            if (i == width - 1) { cont->width = 1; cont->text[0] = ' '; cont->text[1] = '\0'; }
        }
    }
    memcpy(c->text, bytes, n);
    c->text[n] = '\0';
    c->width = (uint8_t)width;
    c->style = style;
    if (width == 2) {
        spool_cell *cont = spool__cell_at(g, ax + 1, ay);
        cont->text[0] = '\0';
        cont->width = 0;
        cont->style = style;
    }
}

static int spool__is_control(uint32_t cp) {
    return cp < 0x20 || (cp >= 0x7F && cp < 0xA0);
}

/* spool_print_styled for the first len bytes of text (which need not be
 * NUL-terminated), so wrapped text can be drawn without copying lines. */
static int spool__print_n(spool_frame *f, int x, int y, spool_style s,
                          const char *text, size_t len) {
    const spool_rect clip = f->clip;
    size_t i = 0;
    /* Positions are long long: x + width must not overflow even when the
     * caller passes something like INT_MAX. */
    long long cx = x, cy = y;
    int advanced = 0, line_full = 0;
    int last_ax = -1, last_ay = -1; /* last cell we drew, for combining marks */

    while (i < len) {
        uint32_t cp;
        char bytes[4];
        size_t n;
        int w;
        i += spool_utf8_decode(text + i, len - i, &cp);

        if (cp == '\n') {
            cy++;
            cx = x;
            advanced = 0;
            line_full = 0;
            last_ax = -1;
            continue;
        }
        if (spool__is_control(cp) || line_full) continue;

        /* Store the re-encoded code point, never the caller's raw bytes:
         * invalid input then becomes U+FFFD instead of reaching the
         * terminal (a stray 0x9B byte is a control sequence for some). */
        n = spool_utf8_encode(cp, bytes);
        w = spool_char_width(cp);
        if (w == 0) {
            /* Combining mark: attach to the character we just drew. */
            if (last_ax >= 0) {
                spool_cell *c = spool__cell_at(f->grid, last_ax, last_ay);
                size_t used = strlen(c->text);
                if (used + n < sizeof c->text) {
                    memcpy(c->text + used, bytes, n);
                    c->text[used + n] = '\0';
                }
            }
            continue;
        }
        if (cx + w > clip.w) {
            /* Doesn't fit on this row: stop drawing until the next '\n'. */
            line_full = 1;
            continue;
        }
        if (cx >= 0 && cy >= 0 && cy < clip.h) {
            last_ax = clip.x + (int)cx;
            last_ay = clip.y + (int)cy;
            spool__put_cell(f->grid, last_ax, last_ay, bytes, n, w, s);
            advanced += w;
        } else {
            last_ax = -1;
        }
        cx += w;
    }
    return advanced;
}

int spool_print_styled(spool_frame *f, int x, int y, spool_style s, const char *text) {
    return spool__print_n(f, x, y, s, text, strlen(text));
}

int spool_print(spool_frame *f, int x, int y, const char *text) {
    return spool_print_styled(f, x, y, SPOOL_STYLE_DEFAULT, text);
}

int spool_printf(spool_frame *f, int x, int y, const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return spool_print(f, x, y, buf);
}

void spool_fill(spool_frame *f, spool_rect r, spool_style s) {
    spool_frame area = spool_frame_sub(f, r);
    int x, y;
    for (y = 0; y < area.clip.h; y++)
        for (x = 0; x < area.clip.w; x++)
            spool__put_cell(f->grid, area.clip.x + x, area.clip.y + y, " ", 1, 1, s);
}

const spool_cell *spool_frame_cell(const spool_frame *f, int x, int y) {
    if (x < 0 || y < 0 || x >= f->clip.w || y >= f->clip.h) return NULL;
    return spool__cell_at(f->grid, f->clip.x + x, f->clip.y + y);
}

size_t spool_frame_line(const spool_frame *f, int y, char *out, size_t cap) {
    size_t len = 0;
    int x;
    if (cap == 0) return 0;
    out[0] = '\0';
    if (y < 0 || y >= f->clip.h) return 0;
    for (x = 0; x < f->clip.w; x++) {
        const spool_cell *c = spool_frame_cell(f, x, y);
        size_t n = strlen(c->text);
        if (len + n >= cap) break;
        memcpy(out + len, c->text, n);
        len += n;
    }
    while (len > 0 && out[len - 1] == ' ') len--;
    out[len] = '\0';
    return len;
}

/* ======================================================================== */
/*  Layout                                                                  */
/* ======================================================================== */

/* n limited to [0, avail]. avail itself may be negative in a hand-made rect,
 * which counts as zero. */
static int spool__nonneg(int v) { return v < 0 ? 0 : v; }

static int spool__clamp_size(int n, int avail) {
    if (avail < 0) avail = 0;
    if (n < 0) return 0;
    return n > avail ? avail : n;
}

spool_rect spool_cut_top(spool_rect *r, int n) {
    spool_rect piece = *r;
    n = spool__clamp_size(n, r->h);
    piece.h = n;
    r->y = spool__clamp_int((long long)r->y + n);
    r->h = spool__nonneg(r->h) - n;
    return piece;
}

spool_rect spool_cut_bottom(spool_rect *r, int n) {
    spool_rect piece = *r;
    n = spool__clamp_size(n, r->h);
    r->h = spool__nonneg(r->h) - n;
    piece.y = spool__clamp_int((long long)r->y + r->h);
    piece.h = n;
    return piece;
}

spool_rect spool_cut_left(spool_rect *r, int n) {
    spool_rect piece = *r;
    n = spool__clamp_size(n, r->w);
    piece.w = n;
    r->x = spool__clamp_int((long long)r->x + n);
    r->w = spool__nonneg(r->w) - n;
    return piece;
}

spool_rect spool_cut_right(spool_rect *r, int n) {
    spool_rect piece = *r;
    n = spool__clamp_size(n, r->w);
    r->w = spool__nonneg(r->w) - n;
    piece.x = spool__clamp_int((long long)r->x + r->w);
    piece.w = n;
    return piece;
}

int spool_pct(int total, int pct) {
    if (total <= 0 || pct <= 0) return 0;
    if (pct > 100) pct = 100;
    return (int)((long long)total * pct / 100);
}

/* Shared by split_rows/split_cols: pos/size are the axis being divided. */
static void spool__split(spool_rect r, int n, spool_rect *out, int rows) {
    int size = rows ? r.h : r.w, i, base, extra;
    long long pos = rows ? r.y : r.x;
    if (n <= 0) return;
    if (size < 0) size = 0;
    base = size / n;
    extra = size % n;
    for (i = 0; i < n; i++) {
        int part = base + (i < extra ? 1 : 0);
        out[i] = r;
        if (rows) {
            out[i].y = spool__clamp_int(pos);
            out[i].h = part;
        } else {
            out[i].x = spool__clamp_int(pos);
            out[i].w = part;
        }
        pos += part;
    }
}

void spool_split_rows(spool_rect r, int n, spool_rect *out) { spool__split(r, n, out, 1); }
void spool_split_cols(spool_rect r, int n, spool_rect *out) { spool__split(r, n, out, 0); }

spool_rect spool_rect_pad(spool_rect r, int top, int right, int bottom, int left) {
    long long w, h;
    if (top < 0) top = 0;
    if (right < 0) right = 0;
    if (bottom < 0) bottom = 0;
    if (left < 0) left = 0;
    w = (long long)r.w - left - right;
    h = (long long)r.h - top - bottom;
    r.x = spool__clamp_int((long long)r.x + left);
    r.y = spool__clamp_int((long long)r.y + top);
    r.w = w < 0 ? 0 : (int)w;
    r.h = h < 0 ? 0 : (int)h;
    return r;
}

int spool_rect_contains(spool_rect r, int x, int y) {
    return r.w > 0 && r.h > 0 && x >= r.x && y >= r.y && (long long)x < (long long)r.x + r.w &&
           (long long)y < (long long)r.y + r.h;
}

spool_rect spool_rect_center(spool_rect r, int w, int h) {
    spool_rect c;
    w = spool__clamp_size(w, r.w);
    h = spool__clamp_size(h, r.h);
    /* Odd slack goes right/bottom: the left offset rounds down. */
    c.x = spool__clamp_int((long long)r.x + (spool__nonneg(r.w) - w) / 2);
    c.y = spool__clamp_int((long long)r.y + (spool__nonneg(r.h) - h) / 2);
    c.w = w;
    c.h = h;
    return c;
}

/* Prints len bytes of text at (x, y) relative to r, clipped to r. When r
 * sticks out of the frame, its sub-frame starts where r becomes visible, so
 * positions are shifted to keep the text where r says it is. */
static void spool__print_in(spool_frame *f, spool_rect r, long long x, long long y,
                            spool_style s, const char *text, size_t len) {
    spool_frame area = spool_frame_sub(f, r);
    long long ox = (long long)f->clip.x + r.x - area.clip.x;
    long long oy = (long long)f->clip.y + r.y - area.clip.y;
    spool__print_n(&area, spool__clamp_int(ox + x), spool__clamp_int(oy + y), s, text, len);
}

/* ======================================================================== */
/*  Text: wrapping and alignment                                            */
/* ======================================================================== */

/* Called once per wrapped line with the bytes [start, start + len) of the
 * original text and their width in columns. */
typedef void (*spool__line_fn)(void *ctx, int index, const char *start, size_t len, int width);

typedef struct {
    const char *p;   /* paragraph being wrapped */
    int width;       /* available columns */
    spool__line_fn cb;
    void *ctx;
    int lines;       /* lines emitted so far, over the whole text */
    size_t start, end; /* current line: bytes [start, end) of p */
    int line_w;
    int has;         /* does the current line hold anything yet? */
} spool__wrapper;

static void spool__wrap_emit(spool__wrapper *w) {
    if (w->cb) w->cb(w->ctx, w->lines, w->p + w->start, w->end - w->start, w->line_w);
    w->lines++;
    w->has = 0;
    w->line_w = 0;
}

/* Width of the character at p[i] (control characters count as 0, since
 * drawing drops them); stores its byte length in *n. */
static int spool__char_at(const char *p, size_t i, size_t len, size_t *n) {
    uint32_t cp;
    *n = spool_utf8_decode(p + i, len - i, &cp);
    return spool_char_width(cp);
}

/* Wraps one paragraph (no '\n' inside). Words go on the current line while
 * they fit; the spaces where a line breaks are dropped. A word wider than the
 * whole width is broken between characters, and a wide character never
 * straddles the edge. Spaces at the very start of the paragraph are kept, so
 * indentation survives. */
static void spool__wrap_paragraph(spool__wrapper *w, const char *p, size_t n) {
    size_t pos = 0;
    int first = 1; /* still on the paragraph's first line? */
    int emitted_before = w->lines;
    w->p = p;
    w->has = 0;
    w->line_w = 0;
    w->start = w->end = 0;
    while (pos < n) {
        size_t sp_start = pos, w_start, cn;
        int sp_w = 0, word_w = 0;
        while (pos < n && p[pos] == ' ') { pos++; sp_w++; }
        if (pos >= n) break; /* trailing spaces are dropped */
        w_start = pos;
        while (pos < n && p[pos] != ' ') {
            word_w += spool__char_at(p, pos, n, &cn);
            pos += cn;
        }
        if (w->has) {
            if ((long long)w->line_w + sp_w + word_w <= w->width) {
                w->end = pos;
                w->line_w += sp_w + word_w;
                continue;
            }
            spool__wrap_emit(w);
            first = 0;
        }
        /* The current line is empty here. */
        if (first && sp_w > 0 && (long long)sp_w + word_w <= w->width) {
            w->start = sp_start;
            w->end = pos;
            w->line_w = sp_w + word_w;
            w->has = 1;
        } else if (word_w <= w->width) {
            w->start = w_start;
            w->end = pos;
            w->line_w = word_w;
            w->has = 1;
        } else {
            /* Too long for any line: break it between characters. */
            size_t i = w_start;
            while (i < pos) {
                int cw = spool__char_at(p, i, n, &cn);
                if (w->has && w->line_w + cw > w->width) {
                    spool__wrap_emit(w);
                    first = 0;
                }
                if (!w->has) {
                    w->start = i;
                    w->has = 1;
                }
                w->end = i + cn;
                w->line_w += cw;
                i += cn;
            }
        }
        first = 0;
    }
    /* Flush the last line; an empty paragraph still takes one line. */
    if (w->has || w->lines == emitted_before) spool__wrap_emit(w);
}

/* Splits text into paragraphs at '\n' and wraps each one. A final '\n' does
 * not start an extra empty line. Returns the total line count. */
static int spool__wrap(const char *text, int width, spool__line_fn cb, void *ctx) {
    spool__wrapper w;
    size_t len = strlen(text), i = 0;
    if (width <= 0 || len == 0) return 0;
    memset(&w, 0, sizeof w);
    w.width = width;
    w.cb = cb;
    w.ctx = ctx;
    for (;;) {
        const char *nl = (const char *)memchr(text + i, '\n', len - i);
        size_t end = nl ? (size_t)(nl - text) : len;
        spool__wrap_paragraph(&w, text + i, end - i);
        if (!nl || end + 1 >= len) break;
        i = end + 1;
    }
    return w.lines;
}

int spool_text_width(const char *text) {
    size_t len = strlen(text), i = 0, n;
    int best = 0, cur = 0;
    while (i < len) {
        if (text[i] == '\n') {
            cur = 0;
            i++;
            continue;
        }
        cur += spool__char_at(text, i, len, &n);
        if (cur > best) best = cur;
        i += n;
    }
    return best;
}

int spool_text_lines(const char *text, int width) {
    return spool__wrap(text, width, NULL, NULL);
}

typedef struct {
    spool_frame *f;
    spool_rect r;
    spool_style style;
    spool_align align;
    int skip;         /* wrapped lines to skip before the first row (scrolling) */
} spool__text_ctx;

static void spool__text_line(void *ctx, int index, const char *start, size_t len, int width) {
    spool__text_ctx *t = (spool__text_ctx *)ctx;
    int x = 0, slack = t->r.w - width;
    index -= t->skip;
    if (index < 0 || index >= t->r.h) return;
    if (slack < 0) slack = 0;
    /* Centered text puts the odd column of slack on the right. */
    if (t->align == SPOOL_ALIGN_CENTER) x = slack / 2;
    else if (t->align == SPOOL_ALIGN_RIGHT) x = slack;
    spool__print_in(t->f, t->r, x, index, t->style, start, len);
}

int spool_text(spool_frame *f, spool_rect r, spool_style s, spool_align a, const char *text) {
    spool__text_ctx t;
    t.f = f;
    t.r = r;
    t.style = s;
    t.align = a;
    t.skip = 0;
    return spool__wrap(text, r.w, spool__text_line, &t);
}

/* ======================================================================== */
/*  Boxes                                                                   */
/* ======================================================================== */

/* Glyphs per border kind, as explicit UTF-8 bytes so the source encoding
 * the compiler assumes doesn't matter: top-left, top-right, bottom-left,
 * bottom-right, horizontal, vertical. */
static const char *const spool__borders[][6] = {
    /* SINGLE  ┌┐└┘─│ */ {"\xE2\x94\x8C", "\xE2\x94\x90", "\xE2\x94\x94", "\xE2\x94\x98", "\xE2\x94\x80", "\xE2\x94\x82"},
    /* ROUNDED ╭╮╰╯─│ */ {"\xE2\x95\xAD", "\xE2\x95\xAE", "\xE2\x95\xB0", "\xE2\x95\xAF", "\xE2\x94\x80", "\xE2\x94\x82"},
    /* DOUBLE  ╔╗╚╝═║ */ {"\xE2\x95\x94", "\xE2\x95\x97", "\xE2\x95\x9A", "\xE2\x95\x9D", "\xE2\x95\x90", "\xE2\x95\x91"},
    /* THICK   ┏┓┗┛━┃ */ {"\xE2\x94\x8F", "\xE2\x94\x93", "\xE2\x94\x97", "\xE2\x94\x9B", "\xE2\x94\x81", "\xE2\x94\x83"},
    /* ASCII   ++++-| */ {"\x2B", "\x2B", "\x2B", "\x2B", "\x2D", "\x7C"},
};

/* Width in columns of the longest prefix of text that fits in max columns,
 * and its length in bytes. Stops before a wide character that would not fit. */
static int spool__fit(const char *text, int max, size_t *bytes) {
    size_t len = strlen(text), i = 0, n;
    int w = 0;
    while (i < len) {
        int cw = spool__char_at(text, i, len, &n);
        if (text[i] == '\n' || (long long)w + cw > max) break;
        w += cw;
        i += n;
    }
    *bytes = i;
    return w;
}

spool_rect spool_box(spool_frame *f, spool_rect r, spool_border b, spool_style s,
                     const char *title) {
    const char *const *g;
    long long right = (long long)r.x + r.w - 1, bottom = (long long)r.y + r.h - 1;
    long long i, x0, x1, y0, y1;
    spool_rect inner = spool_rect_inset(r, 1);
    if (r.w < 2 || r.h < 2) return inner;
    if ((int)b < 0 || (int)b >= (int)(sizeof spool__borders / sizeof spool__borders[0]))
        b = SPOOL_BORDER_SINGLE;
    g = spool__borders[b];

    /* Edges, then corners. Positions are long long and only the visible
     * cells are drawn, so a huge or far-away rect costs nothing. */
    x0 = (long long)r.x + 1 > 0 ? (long long)r.x + 1 : 0;
    x1 = right < f->clip.w ? right : f->clip.w;
    for (i = x0; i < x1; i++) {
        spool_print_styled(f, (int)i, r.y, s, g[4]);
        if (bottom < f->clip.h) spool_print_styled(f, (int)i, (int)bottom, s, g[4]);
    }
    y0 = (long long)r.y + 1 > 0 ? (long long)r.y + 1 : 0;
    y1 = bottom < f->clip.h ? bottom : f->clip.h;
    for (i = y0; i < y1; i++) {
        spool_print_styled(f, r.x, (int)i, s, g[5]);
        if (right < f->clip.w) spool_print_styled(f, (int)right, (int)i, s, g[5]);
    }
    spool_print_styled(f, r.x, r.y, s, g[0]);
    if (right < f->clip.w) spool_print_styled(f, (int)right, r.y, s, g[1]);
    if (bottom < f->clip.h) {
        spool_print_styled(f, r.x, (int)bottom, s, g[2]);
        if (right < f->clip.w) spool_print_styled(f, (int)right, (int)bottom, s, g[3]);
    }

    /* Title: "─ title ─" needs at least one character, so 7 columns. */
    if (title && title[0] && r.w >= 7) {
        size_t n;
        int w = spool__fit(title, r.w - 6, &n);
        if (w > 0) {
            spool_rect top = r;
            top.h = 1;
            spool__print_in(f, top, 2, 0, s, " ", 1);
            spool__print_in(f, top, 3, 0, s, title, n);
            spool__print_in(f, top, 3 + w, 0, s, " ", 1);
        }
    }
    return inner;
}

/* ======================================================================== */
/*  Component: text input                                                   */
/* ======================================================================== */

/* Length of the longest prefix of text[0..len) that fits in max bytes and
 * ends on a whole character, so cutting text never leaves half a UTF-8
 * sequence behind. */
static size_t spool__utf8_fit(const char *text, size_t len, size_t max) {
    size_t i = 0;
    while (i < len) {
        uint32_t cp;
        size_t n = spool_utf8_decode(text + i, len - i, &cp);
        if (i + n > max) break;
        i += n;
    }
    return i;
}

/* The editing unit is a "cluster": one character plus the zero-width marks
 * that follow it (e + U+0301 is one cluster). Returns where the cluster
 * starting at i ends. */
static size_t spool__cluster_end(const char *buf, size_t len, size_t i) {
    uint32_t cp;
    if (i >= len) return len;
    i += spool_utf8_decode(buf + i, len - i, &cp);
    while (i < len) {
        size_t n = spool_utf8_decode(buf + i, len - i, &cp);
        if (spool_char_width(cp) != 0 || spool__is_control(cp)) break;
        i += n;
    }
    return i;
}

/* Start of the cluster that ends at (or contains) position i. */
static size_t spool__cluster_start(const char *buf, size_t len, size_t i) {
    size_t at = 0;
    for (;;) {
        size_t next = spool__cluster_end(buf, len, at);
        if (next >= i || next == at) return at;
        at = next;
    }
}

/* Columns used by the cluster at i (its first character decides). */
static int spool__cluster_width(const char *buf, size_t len, size_t i) {
    uint32_t cp;
    spool_utf8_decode(buf + i, len - i, &cp);
    return spool_char_width(cp);
}

/* The fields are public, so code may change them by hand (buf[0] = 0 to
 * clear a form, say). Work out a consistent length and cursor: len no longer
 * than the text really in buf, cursor inside it and at a cluster start. */
static void spool__input_sane(const spool_input *in, size_t *len_out, size_t *cursor_out) {
    size_t len = 0, at = 0, cursor;
    if (in->cap > 0 && in->buf) {
        const char *nul = (const char *)memchr(in->buf, '\0', in->cap);
        len = nul ? (size_t)(nul - in->buf) : in->cap - 1;
    }
    if (in->len < len) len = in->len;
    cursor = in->cursor < len ? in->cursor : len;
    for (;;) {
        size_t next = spool__cluster_end(in->buf, len, at);
        if (next > cursor || next == at) break;
        at = next;
    }
    *len_out = len;
    *cursor_out = at;
}

spool_input spool_input_make(char *buf, size_t cap) {
    spool_input in;
    memset(&in, 0, sizeof in);
    in.buf = buf;
    in.cap = cap;
    if (cap == 0) return in;
    {
        const char *nul = (const char *)memchr(buf, '\0', cap);
        size_t len = nul ? (size_t)(nul - buf) : cap - 1;
        in.len = spool__utf8_fit(buf, len, cap - 1);
        buf[in.len] = '\0';
    }
    in.cursor = in.len;
    return in;
}

static void spool__input_rescroll(spool_input *in);

void spool_input_set(spool_input *in, const char *text) {
    size_t n;
    if (in->cap == 0) return;
    n = spool__utf8_fit(text, strlen(text), in->cap - 1);
    memmove(in->buf, text, n);
    in->buf[n] = '\0';
    in->len = in->cursor = n;
    spool__input_rescroll(in);
}

/* Removes bytes [a, b) and keeps the cursor on the same text. */
static int spool__input_erase(spool_input *in, size_t a, size_t b) {
    if (b <= a) return 0;
    memmove(in->buf + a, in->buf + b, in->len - b + 1);
    in->len -= b - a;
    if (in->cursor >= b) in->cursor -= b - a;
    else if (in->cursor > a) in->cursor = a;
    return 1;
}

static int spool__input_insert(spool_input *in, uint32_t cp) {
    char bytes[4];
    size_t n;
    if (spool__is_control(cp) || cp >= 0x110000 || (cp >= 0xD800 && cp <= 0xDFFF)) return 0;
    n = spool_utf8_encode(cp, bytes);
    if (in->cap == 0 || in->len + n + 1 > in->cap) return 0;
    memmove(in->buf + in->cursor + n, in->buf + in->cursor, in->len - in->cursor + 1);
    memcpy(in->buf + in->cursor, bytes, n);
    in->len += n;
    in->cursor += n;
    return 1;
}

static int spool__input_move(spool_input *in, size_t to) {
    if (to == in->cursor) return 0;
    in->cursor = to;
    return 1;
}

static int spool__input_keys(spool_input *in, spool_msg msg) {
    uint32_t code = msg.key.code;
    if (!in->focused || msg.type != SPOOL_MSG_KEY || in->cap == 0 || !in->buf) return 0;
    if (msg.key.mods & SPOOL_MOD_ALT) return 0;
    {
        size_t len, cursor;
        spool__input_sane(in, &len, &cursor);
        in->len = len;
        in->cursor = cursor;
        in->buf[len] = '\0';
    }
    if (msg.key.mods & SPOOL_MOD_CTRL) {
        switch (code) {
        case 'a': return spool__input_move(in, 0);
        case 'e': return spool__input_move(in, in->len);
        case 'u': return spool__input_erase(in, 0, in->cursor);
        case 'k': return spool__input_erase(in, in->cursor, in->len);
        case 'w': {
            /* Back over spaces, then over the word. ' ' never appears
             * inside a UTF-8 sequence, so scanning bytes is safe. */
            size_t p = in->cursor;
            while (p > 0 && in->buf[p - 1] == ' ') p--;
            while (p > 0 && in->buf[p - 1] != ' ') p--;
            return spool__input_erase(in, p, in->cursor);
        }
        default: return 0;
        }
    }
    switch (code) {
    case SPOOL_KEY_LEFT:
        return spool__input_move(in, spool__cluster_start(in->buf, in->len, in->cursor));
    case SPOOL_KEY_RIGHT:
        return spool__input_move(in, spool__cluster_end(in->buf, in->len, in->cursor));
    case SPOOL_KEY_HOME: return spool__input_move(in, 0);
    case SPOOL_KEY_END: return spool__input_move(in, in->len);
    case SPOOL_KEY_BACKSPACE:
        return spool__input_erase(in, spool__cluster_start(in->buf, in->len, in->cursor), in->cursor);
    case SPOOL_KEY_DELETE:
        return spool__input_erase(in, in->cursor, spool__cluster_end(in->buf, in->len, in->cursor));
    default:
        return code < 0x110000 ? spool__input_insert(in, code) : 0;
    }
}

/* Display width of the cluster at i (the mask's width when masked). */
static int spool__input_cell_w(const spool_input *in, size_t len, size_t i, int mask_w) {
    return in->mask ? mask_w : spool__cluster_width(in->buf, len, i);
}

/* The text column shown at the left edge of a w-wide field. It starts from
 * the remembered scroll and moves only as much as needed: back if the text
 * got shorter than the field, then just enough to show the whole cursor
 * cell (both columns of a wide character). Never in the middle of a wide
 * character. */
static int spool__input_base(const spool_input *in, size_t len, size_t cursor, int w, int mask_w) {
    size_t i;
    long long cursor_col = 0, cursor_w = 1, total = 0, start;
    int col = 0;
    for (i = 0; i < len; i = spool__cluster_end(in->buf, len, i)) {
        if (i < cursor) cursor_col += spool__input_cell_w(in, len, i, mask_w);
        total += spool__input_cell_w(in, len, i, mask_w);
    }
    if (cursor < len) cursor_w = spool__input_cell_w(in, len, cursor, mask_w);
    if (cursor_w < 1) cursor_w = 1;
    start = in->scroll < 0 ? 0 : in->scroll;
    if (start > total + 1 - w) start = total + 1 - w; /* +1: the cursor cell at the end */
    if (start > cursor_col) start = cursor_col;
    if (cursor_col + cursor_w - start > w) start = cursor_col + cursor_w - w;
    if (start < 0) start = 0;
    for (i = 0; i < len; i = spool__cluster_end(in->buf, len, i)) {
        if (col >= start) return col;
        col += spool__input_cell_w(in, len, i, mask_w);
    }
    return col;
}

static int spool__input_mask_w(const spool_input *in) {
    int w = in->mask ? spool_char_width(in->mask) : 1;
    return w < 1 ? 1 : w;
}

int spool_input_mouse(spool_input *in, spool_rect r, spool_msg msg) {
    size_t len, cursor, i;
    int mask_w, col, target, shown;
    if (msg.type != SPOOL_MSG_MOUSE || msg.mouse.button != SPOOL_MOUSE_LEFT ||
        msg.mouse.action != SPOOL_MOUSE_PRESS)
        return 0;
    r.h = r.h > 0 ? 1 : 0; /* the field is one row */
    if (!spool_rect_contains(r, msg.mouse.x, msg.mouse.y)) return 0;
    spool__input_sane(in, &len, &cursor);
    in->len = len;
    mask_w = spool__input_mask_w(in);
    col = 0;
    shown = spool__input_base(in, len, cursor, r.w, mask_w); /* what is on screen now */
    target = shown + (msg.mouse.x - r.x);
    for (i = 0; i < len; i = spool__cluster_end(in->buf, len, i)) {
        int w = spool__input_cell_w(in, len, i, mask_w);
        if (target < col + (w > 0 ? w : 1)) break;
        col += w;
    }
    in->cursor = i;
    /* Keep the window where it was: the click was on visible text, so the
     * new cursor needs no scrolling and the text stays under the pointer. */
    in->width = r.w;
    in->scroll = shown;
    return 1;
}

/* Recomputes the scroll after the text or the cursor moved. */
static void spool__input_rescroll(spool_input *in) {
    size_t len, cursor;
    if (in->width <= 0) return;
    spool__input_sane(in, &len, &cursor);
    in->scroll = spool__input_base(in, len, cursor, in->width, spool__input_mask_w(in));
}

void spool_input_set_width(spool_input *in, int width) {
    in->width = width < 0 ? 0 : width;
    spool__input_rescroll(in);
}

int spool_input_update(spool_input *in, spool_msg msg) {
    int changed = spool__input_keys(in, msg);
    if (changed) spool__input_rescroll(in);
    return changed;
}

void spool_input_view(const spool_input *in, spool_frame *f, spool_rect r, spool_style s) {
    spool_style cur = s;
    char mask[4];
    size_t mask_n = 0, i;
    size_t len, cursor;
    int mask_w, col, base;
    cur.attrs ^= SPOOL_REVERSE;
    if (r.w <= 0 || r.h <= 0) return;
    r.h = 1;
    spool__input_sane(in, &len, &cursor);

    if (len == 0) {
        const char *ph = in->placeholder ? in->placeholder : "";
        spool_style dim = s;
        dim.attrs |= SPOOL_DIM;
        spool__print_in(f, r, 0, 0, dim, ph, strlen(ph));
        if (in->focused) {
            /* The cursor sits on the placeholder's first character. */
            size_t n = spool__cluster_end(ph, strlen(ph), 0);
            dim.attrs ^= SPOOL_REVERSE;
            spool__print_in(f, r, 0, 0, n ? dim : cur, n ? ph : " ", n ? n : 1);
        }
        return;
    }

    mask_w = spool__input_mask_w(in);
    if (in->mask) mask_n = spool_utf8_encode(in->mask, mask);
    base = spool__input_base(in, len, cursor, r.w, mask_w);

    col = 0;
    for (i = 0; i < len;) {
        size_t next = spool__cluster_end(in->buf, len, i);
        int w = spool__input_cell_w(in, len, i, mask_w);
        if (col >= base) {
            int x = col - base;
            spool_style st = (in->focused && i == cursor) ? cur : s;
            if (x >= r.w) break;
            if (in->mask) spool__print_in(f, r, x, 0, st, mask, mask_n);
            else spool__print_in(f, r, x, 0, st, in->buf + i, next - i);
        }
        col += w;
        i = next;
    }
    /* Only reached when the cursor is at the end, so col is its column. */
    if (in->focused && cursor == len && i == len) spool__print_in(f, r, col - base, 0, cur, " ", 1);
}

/* ======================================================================== */
/*  Component: list                                                         */
/* ======================================================================== */

/* Smallest change to offset that keeps selected inside a window of h rows,
 * also pulling offset back when the list got shorter. */
static int spool__scroll_to(int offset, int selected, int h, int count) {
    if (h < 1) h = 1;
    if (selected < offset) offset = selected;
    /* selected - offset can't overflow here (both in range, selected >= offset);
     * offset + h could. */
    if (selected - offset >= h) offset = selected - h + 1;
    if (offset > count - h) offset = count - h;
    return offset < 0 ? 0 : offset;
}

static int spool__list_page(const spool_list *l) { return l->height > 0 ? l->height : 10; }

static void spool__list_fix(spool_list *l) {
    if (!l->items || l->count < 0) l->count = 0;
    if (l->count == 0) {
        l->selected = -1;
        l->offset = 0;
        return;
    }
    if (l->selected < 0) l->selected = 0;
    if (l->selected >= l->count) l->selected = l->count - 1;
    l->offset = spool__scroll_to(l->offset, l->selected, spool__list_page(l), l->count);
}

spool_list spool_list_make(const char *const *items, int count) {
    spool_list l;
    memset(&l, 0, sizeof l);
    spool_list_set_items(&l, items, count);
    return l;
}

void spool_list_set_items(spool_list *l, const char *const *items, int count) {
    l->items = items;
    l->count = count;
    spool__list_fix(l);
}

void spool_list_set_height(spool_list *l, int height) {
    l->height = height;
    spool__list_fix(l);
}

int spool_list_update(spool_list *l, spool_msg msg) {
    long long to;
    int before = l->selected;
    if (msg.type != SPOOL_MSG_KEY || msg.key.mods != 0 || l->count <= 0) return 0;
    switch (msg.key.code) {
    case SPOOL_KEY_UP: to = (long long)l->selected - 1; break;
    case SPOOL_KEY_DOWN: to = (long long)l->selected + 1; break;
    case SPOOL_KEY_PAGE_UP: to = (long long)l->selected - spool__list_page(l); break;
    case SPOOL_KEY_PAGE_DOWN: to = (long long)l->selected + spool__list_page(l); break;
    case SPOOL_KEY_HOME: to = 0; break;
    case SPOOL_KEY_END: to = l->count - 1; break;
    default: return 0;
    }
    if (to < 0) to = 0;
    if (to >= l->count) to = l->count - 1;
    l->selected = (int)to;
    spool__list_fix(l);
    return l->selected != before;
}

int spool_list_mouse(spool_list *l, spool_rect r, spool_msg msg) {
    int count = l->items ? l->count : 0, sel = l->selected, offset;
    if (msg.type != SPOOL_MSG_MOUSE || msg.mouse.action != SPOOL_MOUSE_PRESS || count <= 0 ||
        !spool_rect_contains(r, msg.mouse.x, msg.mouse.y))
        return 0;
    if (sel < 0) sel = 0;
    if (sel >= count) sel = count - 1;
    offset = spool__scroll_to(l->offset, sel, r.h, count); /* what the view shows */
    switch (msg.mouse.button) {
    case SPOOL_MOUSE_LEFT: {
        long long i = (long long)offset + ((long long)msg.mouse.y - r.y);
        if (i >= count) return 0; /* empty row below the last item */
        sel = (int)i;
        break;
    }
    case SPOOL_MOUSE_WHEEL_UP: if (sel > 0) sel--; break;
    case SPOOL_MOUSE_WHEEL_DOWN: if (sel < count - 1) sel++; break;
    default: return 0;
    }
    /* Scroll against the rect on screen, so the clicked row stays put. */
    l->selected = sel;
    l->offset = spool__scroll_to(offset, sel, r.h, count);
    return 1;
}

void spool_list_view(const spool_list *l, spool_frame *f, spool_rect r,
                     spool_style normal, spool_style selected) {
    int count = l->items ? l->count : 0, sel = l->selected, offset, row;
    if (count <= 0 || r.w <= 0 || r.h <= 0) return;
    if (sel < 0) sel = 0;
    if (sel >= count) sel = count - 1;
    /* Recompute the scroll for the rect we really got: the stored offset
     * is only a hint, so stale sizes can never hide the selection. */
    offset = spool__scroll_to(l->offset, sel, r.h, count);
    for (row = 0; row < r.h && offset + row < count; row++) {
        int i = offset + row;
        spool_rect line = r;
        spool_style st = i == sel ? selected : normal;
        const char *text = l->items[i] ? l->items[i] : "";
        line.y = spool__clamp_int((long long)r.y + row);
        line.h = 1;
        if (i == sel) spool_fill(f, line, st);
        spool__print_in(f, line, 0, 0, st, text, strcspn(text, "\n"));
    }
}

/* ======================================================================== */
/*  Component: viewport                                                     */
/* ======================================================================== */

/* Last offset that still fills the view: the end of the text sits on the
 * bottom row, never higher. */
static int spool__viewport_max(const char *text, int w, int h) {
    int lines;
    if (!text || w <= 0 || h <= 0) return 0;
    lines = spool_text_lines(text, w);
    return lines > h ? lines - h : 0;
}

static void spool__viewport_fix(spool_viewport *v) {
    int max = spool__viewport_max(v->text, v->width, v->height);
    if (v->offset > max) v->offset = max;
    if (v->offset < 0) v->offset = 0;
}

spool_viewport spool_viewport_make(const char *text) {
    spool_viewport v;
    memset(&v, 0, sizeof v);
    v.text = text;
    return v;
}

void spool_viewport_set_text(spool_viewport *v, const char *text) {
    v->text = text;
    v->offset = 0;
}

void spool_viewport_set_size(spool_viewport *v, int width, int height) {
    v->width = width;
    v->height = height;
    spool__viewport_fix(v);
}

int spool_viewport_update(spool_viewport *v, spool_msg msg) {
    long long to;
    int before = v->offset, page = v->height > 0 ? v->height : 1;
    if (msg.type != SPOOL_MSG_KEY || msg.key.mods != 0) return 0;
    switch (msg.key.code) {
    case SPOOL_KEY_UP: to = (long long)v->offset - 1; break;
    case SPOOL_KEY_DOWN: to = (long long)v->offset + 1; break;
    case SPOOL_KEY_PAGE_UP: to = (long long)v->offset - page; break;
    case SPOOL_KEY_PAGE_DOWN: to = (long long)v->offset + page; break;
    case SPOOL_KEY_HOME: to = 0; break;
    case SPOOL_KEY_END: to = spool__viewport_max(v->text, v->width, v->height); break;
    default: return 0;
    }
    v->offset = spool__clamp_int(to);
    spool__viewport_fix(v);
    return v->offset != before;
}

int spool_viewport_mouse(spool_viewport *v, spool_rect r, spool_msg msg) {
    long long to;
    int max;
    if (msg.type != SPOOL_MSG_MOUSE || msg.mouse.action != SPOOL_MOUSE_PRESS ||
        (msg.mouse.button != SPOOL_MOUSE_WHEEL_UP && msg.mouse.button != SPOOL_MOUSE_WHEEL_DOWN) ||
        !spool_rect_contains(r, msg.mouse.x, msg.mouse.y))
        return 0;
    max = spool__viewport_max(v->text, r.w, r.h);
    to = (long long)v->offset + (msg.mouse.button == SPOOL_MOUSE_WHEEL_UP ? -3 : 3);
    v->offset = (int)(to < 0 ? 0 : (to > max ? max : to));
    return 1;
}

void spool_viewport_view(const spool_viewport *v, spool_frame *f, spool_rect r, spool_style s) {
    spool__text_ctx t;
    int max;
    if (!v->text || r.w <= 0 || r.h <= 0) return;
    /* Clamp against the rect we really got, not the remembered size. */
    max = spool__viewport_max(v->text, r.w, r.h);
    t.f = f;
    t.r = r;
    t.style = s;
    t.align = SPOOL_ALIGN_LEFT;
    t.skip = v->offset < 0 ? 0 : (v->offset > max ? max : v->offset);
    spool__wrap(v->text, r.w, spool__text_line, &t);
}

double spool_viewport_percent(const spool_viewport *v) {
    int max = spool__viewport_max(v->text, v->width, v->height);
    if (max == 0) return 1.0;
    if (v->offset <= 0) return 0.0;
    return v->offset >= max ? 1.0 : (double)v->offset / max;
}

/* ======================================================================== */
/*  Component: spinner                                                      */
/* ======================================================================== */

/* Frames as explicit UTF-8 bytes, plus the delay between frames. */
static const char *const spool__spin_dots[] = {"\xE2\xA0\x8B", "\xE2\xA0\x99", "\xE2\xA0\xB9", "\xE2\xA0\xB8", "\xE2\xA0\xBC", "\xE2\xA0\xB4", "\xE2\xA0\xA6", "\xE2\xA0\xA7", "\xE2\xA0\x87", "\xE2\xA0\x8F"};
static const char *const spool__spin_line[] = {"|", "/", "-", "\\"};
static const char *const spool__spin_circle[] = {"\xE2\x97\x90", "\xE2\x97\x93", "\xE2\x97\x91", "\xE2\x97\x92"};

static const struct {
    const char *const *frames;
    int count;
    int ms;
} spool__spinners[] = {
    {spool__spin_dots, 10, 80},
    {spool__spin_line, 4, 100},
    {spool__spin_circle, 4, 120},
};

/* The table entry for s, falling back to DOTS for an unknown kind. */
static int spool__spin_index(const spool_spinner *s) {
    int n = (int)(sizeof spool__spinners / sizeof spool__spinners[0]);
    return s->kind >= 0 && s->kind < n ? s->kind : 0;
}

spool_spinner spool_spinner_make(int id, spool_spinner_kind kind) {
    spool_spinner s;
    memset(&s, 0, sizeof s);
    s.id = id;
    s.kind = (int)kind;
    return s;
}

static spool_cmd spool__spin_schedule(spool_spinner *s) {
    s->pending = 1;
    return spool_tick((uint64_t)spool__spinners[spool__spin_index(s)].ms, s->id);
}

spool_cmd spool_spinner_start(spool_spinner *s) {
    s->running = 1;
    /* A tick from before a stop may still be on its way; it will keep the
     * animation going, so starting another chain would double the speed. */
    if (s->pending) return SPOOL_NONE;
    return spool__spin_schedule(s);
}

void spool_spinner_stop(spool_spinner *s) { s->running = 0; }

spool_cmd spool_spinner_update(spool_spinner *s, spool_msg msg) {
    int n;
    if (msg.type != SPOOL_MSG_TICK || msg.tick.kind != s->id) return SPOOL_NONE;
    s->pending = 0;
    if (!s->running) return SPOOL_NONE;
    n = spool__spinners[spool__spin_index(s)].count;
    s->frame = (s->frame >= 0 && s->frame < n - 1) ? s->frame + 1 : 0;
    return spool__spin_schedule(s);
}

void spool_spinner_view(const spool_spinner *s, spool_frame *f, int x, int y, spool_style st) {
    int k = spool__spin_index(s), n = spool__spinners[k].count;
    int frame = s->frame >= 0 && s->frame < n ? s->frame : 0;
    spool_print_styled(f, x, y, st, spool__spinners[k].frames[frame]);
}

/* ======================================================================== */
/*  Component: progress bar                                                 */
/* ======================================================================== */

/* Left-aligned partial blocks from 1/8 to 7/8 of a cell. */
static const char *const spool__eighths[] = {"\xE2\x96\x8F", "\xE2\x96\x8E", "\xE2\x96\x8D", "\xE2\x96\x8C", "\xE2\x96\x8B", "\xE2\x96\x8A", "\xE2\x96\x89"};

void spool_progress(spool_frame *f, spool_rect r, double fraction,
                    spool_style filled, spool_style empty, int flags) {
    int ascii = (flags & SPOOL_PROGRESS_ASCII) != 0;
    long long bar_w, eighths, c, c0, c1;
    spool_style edge = filled;
    if (r.w <= 0 || r.h <= 0) return;
    if (!(fraction > 0)) fraction = 0; /* also catches NaN */
    if (fraction > 1) fraction = 1;
    bar_w = r.w;
    if (flags & SPOOL_PROGRESS_PERCENT) {
        char text[8];
        int pct = (int)(fraction * 100 + 1e-9), len;
        long long tx;
        len = snprintf(text, sizeof text, "%d%%", pct);
        bar_w = r.w > 5 ? r.w - 5 : 0;
        /* Right-aligned in the last 5 columns (or the whole rect). */
        tx = (long long)r.x + r.w - len;
        if (tx >= (long long)r.x) spool_print(f, spool__clamp_int(tx), r.y, text);
    }
    /* Eighths of a cell that are filled; the epsilon keeps 0.55 * 80 from
     * landing a hair under 44 because of floating point. */
    eighths = (long long)(fraction * (double)bar_w * 8.0 + 1e-6);
    if (ascii) eighths -= eighths % 8;
    edge.bg = empty.bg;

    /* Visit only the columns that are on screen, so a huge rect is cheap. */
    c0 = r.x > 0 ? r.x : 0;
    c1 = (long long)r.x + bar_w;
    if (c1 > f->clip.w) c1 = f->clip.w;
    for (c = c0; c < c1; c++) {
        long long i = c - r.x;
        if ((i + 1) * 8 <= eighths)
            spool_print_styled(f, (int)c, r.y, filled, ascii ? "#" : "\xE2\x96\x88");
        else if (i * 8 < eighths)
            spool_print_styled(f, (int)c, r.y, edge, spool__eighths[eighths % 8 - 1]);
        else
            spool_print_styled(f, (int)c, r.y, empty, ascii ? "-" : " ");
    }
}

/* ======================================================================== */
/*  Renderer: diff two grids into escape sequences                          */
/* ======================================================================== */

static int spool__color_eq(spool_color a, spool_color b) {
    if (a.kind != b.kind) return 0;
    if (a.kind == SPOOL__COLOR_INDEX) return a.index == b.index;
    if (a.kind == SPOOL__COLOR_RGB) return a.r == b.r && a.g == b.g && a.b == b.b;
    return 1;
}

static int spool__style_eq(spool_style a, spool_style b) {
    return a.attrs == b.attrs && spool__color_eq(a.fg, b.fg) && spool__color_eq(a.bg, b.bg);
}

static int spool__cell_eq(const spool_cell *a, const spool_cell *b) {
    return a->width == b->width && strcmp(a->text, b->text) == 0 &&
           spool__style_eq(a->style, b->style);
}

/* Appends to out the bytes that turn the screen showing prev into next.
 *
 * Only changed cells are written. We track where the terminal's cursor is:
 * after printing a character it moves right by the character's width, so a
 * run of changed cells needs a single "move cursor" (ESC [ row ; col H, both
 * 1-based) at its start. Likewise the SGR style sequence is only sent when
 * the style differs from the last one sent.
 *
 * Everything is wrapped in "synchronized output" (ESC [ ? 2026 h ... l):
 * terminals that support it show the whole update at once, with no flicker;
 * terminals that don't simply ignore it.
 *
 * With full (or prev == NULL, or a size change) every cell is redrawn. */
SPOOL__FN void spool__render(const spool__grid *prev, const spool__grid *next,
                             int full, spool__buf *out, spool_color_mode mode) {
    int x, y, cur_x = -1, cur_y = -1, have_style = 0, started = 0;
    spool_style last_style = SPOOL_STYLE_DEFAULT;

    if (!prev || prev->w != next->w || prev->h != next->h) full = 1;
    if (full) {
        spool__buf_puts(out, "\x1b[?2026h\x1b[H");
        started = 1;
        cur_x = cur_y = 0;
    }

    for (y = 0; y < next->h; y++) {
        for (x = 0; x < next->w; x++) {
            const spool_cell *c = &next->cells[(size_t)y * (size_t)next->w + (size_t)x];
            if (!full && spool__cell_eq(c, &prev->cells[(size_t)y * (size_t)prev->w + (size_t)x]))
                continue;
            if (c->width == 0) continue; /* continuation: drawn with its lead */

            if (!started) {
                spool__buf_puts(out, "\x1b[?2026h");
                started = 1;
            }
            if (cur_x != x || cur_y != y) {
                spool__buf_printf(out, "\x1b[%d;%dH", y + 1, x + 1);
                cur_x = x;
                cur_y = y;
            }
            if (!have_style || !spool__style_eq(c->style, last_style)) {
                spool__sgr(out, c->style, mode);
                last_style = c->style;
                have_style = 1;
            }
            spool__buf_puts(out, c->text);
            cur_x += c->width;
        }
    }

    if (started) spool__buf_puts(out, "\x1b[0m\x1b[?2026l");
}

/* ======================================================================== */
/*  Messages and input parsing                                              */
/* ======================================================================== */

spool_msg spool_key_msg(uint32_t code, unsigned mods) {
    spool_msg m;
    memset(&m, 0, sizeof m);
    m.type = SPOOL_MSG_KEY;
    m.key.code = code;
    m.key.mods = mods;
    return m;
}

spool_msg spool_mouse_msg(int x, int y, spool_mouse_button button, spool_mouse_action action,
                          unsigned mods) {
    spool_msg m;
    memset(&m, 0, sizeof m);
    m.type = SPOOL_MSG_MOUSE;
    m.mouse.x = x;
    m.mouse.y = y;
    m.mouse.button = button;
    m.mouse.action = action;
    m.mouse.mods = mods;
    return m;
}

/* Turns xterm's button byte into a mouse message. The low two bits are the
 * button (3 = none), +4 shift, +8 alt, +16 ctrl, +32 motion, +64 wheel.
 * x and y arrive 1-based. Returns 0 for things we don't report
 * (horizontal wheel). */
static int spool__mouse_from_xterm(int cb, long x, long y, int release, spool_msg *out) {
    static const spool_mouse_button buttons[4] = {SPOOL_MOUSE_LEFT, SPOOL_MOUSE_MIDDLE,
                                                   SPOOL_MOUSE_RIGHT, SPOOL_MOUSE_NONE};
    spool_mouse_button button;
    spool_mouse_action action;
    unsigned mods = 0;
    if (cb & 128) return 0; /* extra buttons (back/forward): not reported */
    if (cb & 4) mods |= SPOOL_MOD_SHIFT;
    if (cb & 8) mods |= SPOOL_MOD_ALT;
    if (cb & 16) mods |= SPOOL_MOD_CTRL;
    if (cb & 64) {
        if ((cb & 3) > 1) return 0;
        button = (cb & 3) == 0 ? SPOOL_MOUSE_WHEEL_UP : SPOOL_MOUSE_WHEEL_DOWN;
        action = SPOOL_MOUSE_PRESS;
    } else {
        button = buttons[cb & 3];
        if (release) action = SPOOL_MOUSE_RELEASE;
        else if (cb & 32) action = SPOOL_MOUSE_MOTION;
        else if (button == SPOOL_MOUSE_NONE) action = SPOOL_MOUSE_RELEASE; /* X10 release */
        else action = SPOOL_MOUSE_PRESS;
    }
    *out = spool_mouse_msg(x > 1 ? (int)(x - 1) : 0, y > 1 ? (int)(y - 1) : 0, button, action, mods);
    return 1;
}

/* SGR mouse report: ESC [ < b ; x ; y (M = press/motion, m = release). */
static size_t spool__parse_sgr_mouse(const unsigned char *b, size_t len, int final,
                                     spool_msg *out) {
    long params[3] = {0, 0, 0};
    int n = 1, bad = 0;
    size_t i = 3;
    for (; i < len && b[i] >= 0x30 && b[i] <= 0x3F; i++) {
        if (b[i] >= '0' && b[i] <= '9') {
            if (n <= 3 && params[n - 1] < 100000) params[n - 1] = params[n - 1] * 10 + (b[i] - '0');
        } else if (b[i] == ';') {
            n++;
        } else {
            bad = 1;
        }
    }
    if (i >= len) {
        if (!final) return 0;
        out->type = SPOOL_MSG_NONE;
        return len;
    }
    out->type = SPOOL_MSG_NONE;
    if (b[i] != 'M' && b[i] != 'm') return b[i] >= 0x40 && b[i] <= 0x7E ? i + 1 : i;
    if (bad || n != 3) return i + 1;
    if (!spool__mouse_from_xterm((int)params[0], params[1], params[2], b[i] == 'm', out))
        out->type = SPOOL_MSG_NONE;
    return i + 1;
}

/* Old X10 report: ESC [ M then three bytes, each value + 32. */
static size_t spool__parse_x10_mouse(const unsigned char *b, size_t len, int final,
                                     spool_msg *out) {
    if (len < 6) {
        if (!final) return 0;
        out->type = SPOOL_MSG_NONE;
        return len;
    }
    if (!spool__mouse_from_xterm((b[3] - 32) & 0xFF, (long)b[4] - 32, (long)b[5] - 32, 0, out))
        out->type = SPOOL_MSG_NONE;
    return 6;
}

/* The Windows console reports the mouse as records, not bytes. This writes
 * the SGR sequence a terminal would have sent for one record, so the same
 * parser handles both. x, y: 0-based, relative to the visible window.
 * buttons, flags, ctrl: the record's dwButtonState, dwEventFlags and
 * dwControlKeyState. *held tracks the buttons down so far. out needs room
 * for 32 bytes. Returns how many were written, 0 if there is nothing to
 * report. */
SPOOL__FN size_t spool__win_mouse_sgr(int x, int y, unsigned long buttons, unsigned long flags,
                                      unsigned long ctrl, unsigned *held, int mode, char *out) {
    /* Windows button bits: 1 left, 2 right, 4 middle -> xterm 0, 2, 1. */
    static const int xterm_button[3] = {0, 2, 1};
    unsigned now = (unsigned)(buttons & 7u), changed = now ^ *held;
    int cb, i, release = 0, mods = 0;
    if (ctrl & 0x10u) mods |= 4;           /* SHIFT_PRESSED */
    if (ctrl & 0x03u) mods |= 8;           /* RIGHT_ALT / LEFT_ALT */
    if (ctrl & 0x0Cu) mods |= 16;          /* RIGHT_CTRL / LEFT_CTRL */
    if (mode <= SPOOL_MOUSE_OFF) return 0;
    if (flags & 8u) return 0;              /* horizontal wheel */
    if (flags & 4u) {                      /* wheel: direction in the high word */
        cb = 64 + ((buttons >> 16) & 0x8000u ? 1 : 0);
    } else if (changed) {                  /* press or release (also double click) */
        for (i = 0; i < 3 && !(changed & (1u << i)); i++) {}
        *held ^= 1u << i;
        release = !(now & (1u << i));
        cb = xterm_button[i];
    } else if (flags & 1u) {               /* motion */
        if (mode < SPOOL_MOUSE_ALL && !now) return 0;
        if (mode < SPOOL_MOUSE_DRAG) return 0;
        if (now & 1u) cb = 32;
        else if (now & 4u) cb = 33;
        else if (now & 2u) cb = 34;
        else cb = 35;
    } else {
        return 0;
    }
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    return (size_t)snprintf(out, 32, "\x1b[<%d;%d;%d%c", cb + mods, x + 1, y + 1, release ? 'm' : 'M');
}

/* Maps the number in "ESC [ n ~" to a key (0 if unknown). */
static uint32_t spool__tilde_key(int n) {
    switch (n) {
    case 1: case 7: return SPOOL_KEY_HOME;
    case 2: return SPOOL_KEY_INSERT;
    case 3: return SPOOL_KEY_DELETE;
    case 4: case 8: return SPOOL_KEY_END;
    case 5: return SPOOL_KEY_PAGE_UP;
    case 6: return SPOOL_KEY_PAGE_DOWN;
    case 11: return SPOOL_KEY_F1;
    case 12: return SPOOL_KEY_F2;
    case 13: return SPOOL_KEY_F3;
    case 14: return SPOOL_KEY_F4;
    case 15: return SPOOL_KEY_F5;
    case 17: return SPOOL_KEY_F6;
    case 18: return SPOOL_KEY_F7;
    case 19: return SPOOL_KEY_F8;
    case 20: return SPOOL_KEY_F9;
    case 21: return SPOOL_KEY_F10;
    case 23: return SPOOL_KEY_F11;
    case 24: return SPOOL_KEY_F12;
    default: return 0;
    }
}

/* Maps the final letter of "ESC [ ... X" or "ESC O X" to a key. */
static uint32_t spool__letter_key(unsigned char c) {
    switch (c) {
    case 'A': return SPOOL_KEY_UP;
    case 'B': return SPOOL_KEY_DOWN;
    case 'C': return SPOOL_KEY_RIGHT;
    case 'D': return SPOOL_KEY_LEFT;
    case 'H': return SPOOL_KEY_HOME;
    case 'F': return SPOOL_KEY_END;
    case 'P': return SPOOL_KEY_F1;
    case 'Q': return SPOOL_KEY_F2;
    case 'R': return SPOOL_KEY_F3;
    case 'S': return SPOOL_KEY_F4;
    default: return 0;
    }
}

/* Parses a CSI sequence: ESC [ <params 0x30-0x3F> <intermediates 0x20-0x2F>
 * <final byte 0x40-0x7E>. Parameters are numbers separated by ';'. For keys,
 * xterm sends modifiers as a second parameter equal to 1 + (shift=1 | alt=2 |
 * ctrl=4), so ESC [ 1 ; 5 C is Ctrl+Right. */
static size_t spool__parse_csi(const unsigned char *b, size_t len, int final,
                               spool_msg *out) {
    enum { MAX_PARAMS = 4 };
    int params[MAX_PARAMS] = {0, 0, 0, 0};
    int nparams = 0, overflow = 0;
    size_t i = 2;
    unsigned char fin;
    uint32_t key = 0;

    if (len > 2 && b[2] == '<') return spool__parse_sgr_mouse(b, len, final, out);
    if (len > 2 && b[2] == 'M') return spool__parse_x10_mouse(b, len, final, out);
    while (i < len && b[i] >= 0x30 && b[i] <= 0x3F) {
        if (b[i] >= '0' && b[i] <= '9') {
            if (nparams == 0) nparams = 1;
            if (nparams <= MAX_PARAMS && params[nparams - 1] < 10000)
                params[nparams - 1] = params[nparams - 1] * 10 + (b[i] - '0');
        } else if (b[i] == ';') {
            if (nparams == 0) nparams = 1;
            nparams++;
            if (nparams > MAX_PARAMS) overflow = 1;
        } else {
            overflow = 1; /* private markers like '<' '?': not keys */
        }
        i++;
    }
    while (i < len && b[i] >= 0x20 && b[i] <= 0x2F) { overflow = 1; i++; }
    if (i >= len) {
        if (!final) return 0; /* wait for the rest */
        if (len == 2) {       /* just "ESC [" : Alt+[ */
            *out = spool_key_msg('[', SPOOL_MOD_ALT);
            return 2;
        }
        out->type = SPOOL_MSG_NONE;
        return len;
    }
    fin = b[i];
    if (fin < 0x40 || fin > 0x7E) {
        /* Malformed: drop what we read, keep the unexpected byte. */
        out->type = SPOOL_MSG_NONE;
        return i;
    }
    i++;
    if (overflow) { out->type = SPOOL_MSG_NONE; return i; }

    if (fin == '~') key = spool__tilde_key(params[0]);
    else if (fin == 'Z') { *out = spool_key_msg(SPOOL_KEY_TAB, SPOOL_MOD_SHIFT); return i; }
    else key = spool__letter_key(fin);

    if (!key) { out->type = SPOOL_MSG_NONE; return i; }
    *out = spool_key_msg(key, nparams >= 2 && params[1] > 1 ? (unsigned)(params[1] - 1) & 7u : 0);
    return i;
}

/* How many bytes a UTF-8 sequence starting with lead should have. */
static size_t spool__utf8_need(unsigned char lead) {
    if (lead < 0x80) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    if ((lead & 0xF8) == 0xF0) return 4;
    return 1;
}

/* Turns raw terminal input into one message. Returns how many bytes were
 * used, or 0 when the bytes so far are an incomplete sequence and more may
 * still arrive (only when final == 0).
 *
 * The tricky part is ESC (0x1B): it is the Escape key AND the first byte of
 * every special-key sequence. Terminals send a whole sequence at once, so if
 * ESC arrives alone and nothing follows within a short time, the caller calls
 * again with final = 1 and we report the Escape key. */
SPOOL__FN size_t spool__parse_input(const char *buf, size_t len, int final,
                                    spool_msg *out) {
    const unsigned char *b = (const unsigned char *)buf;
    unsigned char c;

    memset(out, 0, sizeof *out);
    if (len == 0) return 0;
    c = b[0];

    if (c == 0x1B) {
        if (len == 1) {
            if (!final) return 0;
            *out = spool_key_msg(SPOOL_KEY_ESC, 0);
            return 1;
        }
        if (b[1] == '[') return spool__parse_csi(b, len, final, out);
        if (b[1] == 'O') { /* SS3: ESC O <letter>, used by some arrow/F keys */
            uint32_t key;
            if (len < 3) {
                if (!final) return 0;
                *out = spool_key_msg('O', SPOOL_MOD_ALT);
                return 2;
            }
            key = spool__letter_key(b[2]);
            if (key) *out = spool_key_msg(key, 0);
            else out->type = SPOOL_MSG_NONE;
            return 3;
        }
        if (b[1] == 0x1B) { /* ESC ESC: the first one is the Escape key */
            *out = spool_key_msg(SPOOL_KEY_ESC, 0);
            return 1;
        }
        {   /* ESC + key = Alt + key */
            size_t n = spool__parse_input(buf + 1, len - 1, final, out);
            if (n == 0) return 0;
            if (out->type == SPOOL_MSG_KEY) out->key.mods |= SPOOL_MOD_ALT;
            return n + 1;
        }
    }

    switch (c) {
    case '\r': case '\n': *out = spool_key_msg(SPOOL_KEY_ENTER, 0); return 1;
    case '\t': *out = spool_key_msg(SPOOL_KEY_TAB, 0); return 1;
    case 0x7F: case 0x08: *out = spool_key_msg(SPOOL_KEY_BACKSPACE, 0); return 1;
    case 0x00: *out = spool_key_msg(' ', SPOOL_MOD_CTRL); return 1;
    default: break;
    }
    if (c < 0x1B) { /* Ctrl+A .. Ctrl+Z arrive as bytes 1..26 */
        *out = spool_key_msg((uint32_t)('a' + c - 1), SPOOL_MOD_CTRL);
        return 1;
    }
    if (c < 0x20) { /* 0x1C..0x1F: Ctrl+\ ] ^ _ */
        *out = spool_key_msg((uint32_t)("\\]^_"[c - 0x1C]), SPOOL_MOD_CTRL);
        return 1;
    }

    {   /* A UTF-8 character; wait if it is split across reads. */
        uint32_t cp;
        size_t n;
        if (len < spool__utf8_need(c) && !final) return 0;
        n = spool_utf8_decode(buf, len, &cp);
        *out = spool_key_msg(cp, 0);
        return n;
    }
}

/* ======================================================================== */
/*  Commands                                                                */
/* ======================================================================== */

enum {
    SPOOL__CMD_NONE = 0,
    SPOOL__CMD_QUIT,
    SPOOL__CMD_FN,
    SPOOL__CMD_TICK,
    SPOOL__CMD_BATCH,
    SPOOL__CMD_SEQUENCE,
    SPOOL__CMD_MOUSE   /* mode in tick_kind */
};

spool_cmd spool_quit(void) {
    spool_cmd c = SPOOL_NONE;
    c.kind = SPOOL__CMD_QUIT;
    return c;
}

spool_cmd spool_cmd_fn(spool_msg (*fn)(void *data), void *data, void (*free_fn)(void *data)) {
    spool_cmd c = SPOOL_NONE;
    if (!fn) return c;
    c.kind = SPOOL__CMD_FN;
    c.fn = fn;
    c.data = data;
    c.free_fn = free_fn;
    return c;
}

spool_cmd spool_tick(uint64_t ms, int kind) {
    spool_cmd c = SPOOL_NONE;
    c.kind = SPOOL__CMD_TICK;
    c.ms = ms;
    c.tick_kind = kind;
    return c;
}

static void spool__cmd_discard(spool_cmd *c);

/* Shared by spool_batch and spool_sequence: copies the commands into a
 * heap array that the group owns. */
static spool_cmd spool__group(int kind, int count, va_list ap) {
    spool_cmd c = SPOOL_NONE;
    int i;
    if (count <= 0) return c;
    c.batch = (spool_cmd *)SPOOL_MALLOC(sizeof(spool_cmd) * (size_t)count);
    for (i = 0; i < count; i++) {
        spool_cmd item = va_arg(ap, spool_cmd);
        if (c.batch) c.batch[i] = item;
        else spool__cmd_discard(&item); /* out of memory: still free data */
    }
    if (!c.batch) return c;
    c.kind = kind;
    c.batch_len = count;
    return c;
}

spool_cmd spool_mouse(spool_mouse_mode mode) {
    spool_cmd c = SPOOL_NONE;
    int m = (int)mode;
    c.kind = SPOOL__CMD_MOUSE;
    c.tick_kind = m < SPOOL_MOUSE_OFF ? SPOOL_MOUSE_OFF : (m > SPOOL_MOUSE_ALL ? SPOOL_MOUSE_ALL : m);
    return c;
}

spool_cmd spool_batch(int count, ...) {
    spool_cmd c;
    va_list ap;
    va_start(ap, count);
    c = spool__group(SPOOL__CMD_BATCH, count, ap);
    va_end(ap);
    return c;
}

spool_cmd spool_sequence(int count, ...) {
    spool_cmd c;
    va_list ap;
    va_start(ap, count);
    c = spool__group(SPOOL__CMD_SEQUENCE, count, ap);
    va_end(ap);
    return c;
}

static spool_msg spool__user(int kind) {
    spool_msg m;
    memset(&m, 0, sizeof m);
    m.type = SPOOL_MSG_USER;
    m.user.kind = kind;
    return m;
}

spool_msg spool_user_msg(int kind, void *ptr, void (*free_fn)(void *ptr)) {
    spool_msg m = spool__user(kind);
    m.user.ptr = ptr;
    m.user.free_fn = free_fn;
    return m;
}

spool_msg spool_user_int(int kind, int64_t i) {
    spool_msg m = spool__user(kind);
    m.user.i = i;
    return m;
}

spool_msg spool_user_double(int kind, double d) {
    spool_msg m = spool__user(kind);
    m.user.d = d;
    return m;
}

/* ======================================================================== */
/*  Threads and the worker pool                                             */
/* ======================================================================== */

/* Sleeps the calling thread (used by tests and examples' helpers). */
#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
SPOOL__FN void spool__sleep_ms(int ms) { Sleep(ms > 0 ? (DWORD)ms : 0); }
#else
#  include <time.h>
SPOOL__FN void spool__sleep_ms(int ms) {
    struct timespec ts;
    if (ms <= 0) return;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) != 0) {} /* resume after signals */
}
#endif

/* Finished work travelling from a worker to the main loop: a message for
 * update, or a QUIT/TICK met inside a sequence (only the main thread may
 * touch the engine, so those are sent back to run there). */
typedef struct {
    int is_cmd;
    spool_msg msg;
    spool_cmd cmd;
} spool__result;

#ifdef SPOOL_NO_THREADS

int spool_cancelled(void) { return 0; }

#else

#ifndef SPOOL_WORKERS
#  define SPOOL_WORKERS 4
#endif

/* Minimal wrappers so the pool reads the same on both systems. */
#ifdef _WIN32
#  include <process.h>
typedef CRITICAL_SECTION spool__mutex;
typedef CONDITION_VARIABLE spool__cond;
typedef HANDLE spool__thread;
#  define SPOOL__THREAD_FN unsigned __stdcall
SPOOL__FN int spool__mutex_init(spool__mutex *m) { InitializeCriticalSection(m); return 0; }
SPOOL__FN void spool__mutex_destroy(spool__mutex *m) { DeleteCriticalSection(m); }
SPOOL__FN void spool__mutex_lock(spool__mutex *m) { EnterCriticalSection(m); }
SPOOL__FN void spool__mutex_unlock(spool__mutex *m) { LeaveCriticalSection(m); }
static int spool__cond_init(spool__cond *c) { InitializeConditionVariable(c); return 0; }
static void spool__cond_destroy(spool__cond *c) { (void)c; }
static void spool__cond_wait(spool__cond *c, spool__mutex *m) { SleepConditionVariableCS(c, m, INFINITE); }
static void spool__cond_wait_ms(spool__cond *c, spool__mutex *m, int ms) {
    SleepConditionVariableCS(c, m, ms > 0 ? (DWORD)ms : 0);
}
static void spool__cond_broadcast(spool__cond *c) { WakeAllConditionVariable(c); }
static int spool__thread_start(spool__thread *t, unsigned(__stdcall *fn)(void *), void *arg) {
    *t = (HANDLE)_beginthreadex(NULL, 0, fn, arg, 0, NULL);
    return *t ? 0 : -1;
}
static void spool__thread_join(spool__thread t) {
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
}
#else
#  include <pthread.h>
typedef pthread_mutex_t spool__mutex;
typedef pthread_cond_t spool__cond;
typedef pthread_t spool__thread;
#  define SPOOL__THREAD_FN void *
SPOOL__FN int spool__mutex_init(spool__mutex *m) { return pthread_mutex_init(m, NULL) == 0 ? 0 : -1; }
SPOOL__FN void spool__mutex_destroy(spool__mutex *m) { pthread_mutex_destroy(m); }
SPOOL__FN void spool__mutex_lock(spool__mutex *m) { pthread_mutex_lock(m); }
SPOOL__FN void spool__mutex_unlock(spool__mutex *m) { pthread_mutex_unlock(m); }
static int spool__cond_init(spool__cond *c) { return pthread_cond_init(c, NULL) == 0 ? 0 : -1; }
static void spool__cond_destroy(spool__cond *c) { pthread_cond_destroy(c); }
static void spool__cond_wait(spool__cond *c, spool__mutex *m) { pthread_cond_wait(c, m); }
static void spool__cond_wait_ms(spool__cond *c, spool__mutex *m, int ms) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += ms / 1000;
    ts.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec++;
        ts.tv_nsec -= 1000000000L;
    }
    pthread_cond_timedwait(c, m, &ts);
}
static void spool__cond_broadcast(spool__cond *c) { pthread_cond_broadcast(c); }
static int spool__thread_start(spool__thread *t, void *(*fn)(void *), void *arg) {
    return pthread_create(t, NULL, fn, arg) == 0 ? 0 : -1;
}
static void spool__thread_join(spool__thread t) { pthread_join(t, NULL); }
#endif

typedef struct spool__job {
    spool_cmd cmd;
    struct spool__job *next;
} spool__job;

typedef struct spool__done {
    spool__result r;
    struct spool__done *next;
} spool__done;

/* A fixed set of worker threads fed from a job queue. Threads start on the
 * first submit, so programs that never use spool_cmd_fn never create any.
 * Every field below `lock` is shared and only touched with lock held. */
typedef struct {
    int workers;                 /* threads to start */
    void (*wake)(void *ctx);     /* called (with lock held) after each result */
    void *wake_ctx;
    spool__mutex lock;
    spool__cond changed;         /* new job, new result, or stopping */
    int started;                 /* threads running */
    int stopping;                /* set by stop */
    int quitting;                /* a sequence reached spool_quit: start nothing new */
    spool__job *jobs, *jobs_tail;
    spool__done *done, *done_tail;
    spool__thread threads[SPOOL_WORKERS > 0 ? SPOOL_WORKERS : 1]; /* 0: never used */
} spool__pool;

/* What spool_cancelled reports. A global with its own statically
 * initialised lock, so any thread may ask at any time, even while a pool is
 * being created or torn down. */
#ifdef _WIN32
static SRWLOCK spool__cancel_lock = SRWLOCK_INIT;
#  define SPOOL__CANCEL_LOCK() AcquireSRWLockExclusive(&spool__cancel_lock)
#  define SPOOL__CANCEL_UNLOCK() ReleaseSRWLockExclusive(&spool__cancel_lock)
#else
static pthread_mutex_t spool__cancel_lock = PTHREAD_MUTEX_INITIALIZER;
#  define SPOOL__CANCEL_LOCK() pthread_mutex_lock(&spool__cancel_lock)
#  define SPOOL__CANCEL_UNLOCK() pthread_mutex_unlock(&spool__cancel_lock)
#endif
static int spool__cancel_flag;

static void spool__set_cancelled(int v) {
    SPOOL__CANCEL_LOCK();
    spool__cancel_flag = v;
    SPOOL__CANCEL_UNLOCK();
}

static void spool__result_discard(spool__result *r) {
    if (r->is_cmd) spool__cmd_discard(&r->cmd);
    else if (r->msg.type == SPOOL_MSG_USER && r->msg.user.free_fn) r->msg.user.free_fn(r->msg.user.ptr);
}

/* The pool is stopping, or a quit already went back to the main thread:
 * the rest of a sequence is dropped. */
static int spool__pool_stopping(spool__pool *p) {
    int v;
    spool__mutex_lock(&p->lock);
    v = p->stopping || p->quitting;
    spool__mutex_unlock(&p->lock);
    return v;
}

int spool_cancelled(void) {
    int v;
    SPOOL__CANCEL_LOCK();
    v = spool__cancel_flag;
    SPOOL__CANCEL_UNLOCK();
    return v;
}

/* Queues a result for the main loop and wakes it. */
static void spool__pool_post(spool__pool *p, spool__result *r) {
    spool__done *d = (spool__done *)SPOOL_MALLOC(sizeof *d);
    if (!d) {
        spool__result_discard(r); /* out of memory: at least free it */
        return;
    }
    d->r = *r;
    d->next = NULL;
    spool__mutex_lock(&p->lock);
    if (p->done_tail) p->done_tail->next = d;
    else p->done = d;
    p->done_tail = d;
    spool__cond_broadcast(&p->changed);
    /* Under the lock, so set_wake can guarantee no call is in flight. */
    if (p->wake) p->wake(p->wake_ctx);
    spool__mutex_unlock(&p->lock);
}

/* Changes (or, with NULL, removes) the wake callback. Once this returns, the
 * old callback is never called again. */
SPOOL__FN void spool__pool_set_wake(spool__pool *p, void (*wake)(void *), void *ctx) {
    spool__mutex_lock(&p->lock);
    p->wake = wake;
    p->wake_ctx = ctx;
    spool__mutex_unlock(&p->lock);
}

/* Runs one job on a worker thread. Functions run here; a sequence walks its
 * children in order (nested groups too) and stops early when the program is
 * quitting; QUIT and TICK go back to the main thread. */
static void spool__pool_run(spool__pool *p, spool_cmd *c) {
    spool__result r;
    int i;
    memset(&r, 0, sizeof r);
    switch (c->kind) {
    case SPOOL__CMD_FN:
        r.msg = c->fn(c->data);
        if (c->free_fn) c->free_fn(c->data);
        spool__pool_post(p, &r);
        break;
    case SPOOL__CMD_BATCH:
    case SPOOL__CMD_SEQUENCE:
        for (i = 0; i < c->batch_len; i++) {
            if (spool__pool_stopping(p)) spool__cmd_discard(&c->batch[i]);
            else spool__pool_run(p, &c->batch[i]);
        }
        SPOOL_FREE(c->batch);
        break;
    case SPOOL__CMD_QUIT:
        spool__mutex_lock(&p->lock);
        p->quitting = 1;
        spool__mutex_unlock(&p->lock);
        spool__set_cancelled(1);
        r.is_cmd = 1;
        r.cmd = *c;
        spool__pool_post(p, &r);
        break;
    case SPOOL__CMD_TICK:
    case SPOOL__CMD_MOUSE:
        r.is_cmd = 1;
        r.cmd = *c;
        spool__pool_post(p, &r);
        break;
    default:
        break;
    }
}

static SPOOL__THREAD_FN spool__worker(void *arg) {
    spool__pool *p = (spool__pool *)arg;
    spool__mutex_lock(&p->lock);
    for (;;) {
        spool__job *j;
        /* Once quitting, queued jobs wait here to be discarded by stop. */
        while ((!p->jobs || p->quitting) && !p->stopping) spool__cond_wait(&p->changed, &p->lock);
        if (p->stopping) break;
        j = p->jobs;
        p->jobs = j->next;
        if (!p->jobs) p->jobs_tail = NULL;
        spool__mutex_unlock(&p->lock);
        spool__pool_run(p, &j->cmd);
        SPOOL_FREE(j);
        spool__mutex_lock(&p->lock);
    }
    spool__mutex_unlock(&p->lock);
    return 0;
}

SPOOL__FN int spool__pool_init(spool__pool *p, int workers, void (*wake)(void *), void *ctx) {
    memset(p, 0, sizeof *p);
    p->workers = workers < 0 ? 0 : (workers > SPOOL_WORKERS ? SPOOL_WORKERS : workers);
    p->wake = wake;
    p->wake_ctx = ctx;
    if (spool__mutex_init(&p->lock) != 0) return -1;
    if (spool__cond_init(&p->changed) != 0) {
        spool__mutex_destroy(&p->lock);
        return -1;
    }
    return 0;
}

/* Hands a FN or group command to the workers. On success the pool owns it;
 * on failure (no threads, out of memory, stopping) the caller still does. */
SPOOL__FN int spool__pool_submit(spool__pool *p, spool_cmd *c) {
    spool__job *j;
    if (p->workers <= 0) return -1;
    j = (spool__job *)SPOOL_MALLOC(sizeof *j);
    if (!j) return -1;
    spool__mutex_lock(&p->lock);
    if (p->stopping) {
        spool__mutex_unlock(&p->lock);
        SPOOL_FREE(j);
        return -1;
    }
    if (p->started == 0) {
        while (p->started < p->workers &&
               spool__thread_start(&p->threads[p->started], spool__worker, p) == 0)
            p->started++;
        if (p->started == 0) {
            spool__mutex_unlock(&p->lock);
            SPOOL_FREE(j);
            return -1;
        }
    }
    j->cmd = *c;
    j->next = NULL;
    if (p->jobs_tail) p->jobs_tail->next = j;
    else p->jobs = j;
    p->jobs_tail = j;
    spool__cond_broadcast(&p->changed);
    spool__mutex_unlock(&p->lock);
    return 0;
}

static int spool__pool_pop(spool__pool *p, spool__result *out) {
    spool__done *d = p->done;
    if (!d) return 0;
    p->done = d->next;
    if (!p->done) p->done_tail = NULL;
    *out = d->r;
    SPOOL_FREE(d);
    return 1;
}

/* Takes one finished result without waiting: 1 if there was one. */
SPOOL__FN int spool__pool_take(spool__pool *p, spool__result *out) {
    int got;
    spool__mutex_lock(&p->lock);
    got = spool__pool_pop(p, out);
    spool__mutex_unlock(&p->lock);
    return got;
}

/* Like take, but waits up to ms milliseconds for a result. */
SPOOL__FN int spool__pool_wait(spool__pool *p, spool__result *out, int ms) {
    int got, step;
    spool__mutex_lock(&p->lock);
    /* Wait in short slices so a spurious or early wake-up never shortens
     * or stretches the total much. */
    for (step = 0; (got = spool__pool_pop(p, out)) == 0 && step < ms; step += 10)
        spool__cond_wait_ms(&p->changed, &p->lock, 10);
    spool__mutex_unlock(&p->lock);
    return got;
}

/* Stops the pool: running functions finish (spool_cancelled() now returns
 * 1 for them), queued jobs are discarded, and all threads are joined.
 * Results already produced stay queued for take or free. */
SPOOL__FN void spool__pool_stop(spool__pool *p) {
    spool__job *queued;
    int i, n;
    spool__mutex_lock(&p->lock);
    p->stopping = 1;
    queued = p->jobs;
    p->jobs = p->jobs_tail = NULL;
    n = p->started;
    spool__cond_broadcast(&p->changed);
    spool__mutex_unlock(&p->lock);
    if (n > 0) spool__set_cancelled(1);
    while (queued) {
        spool__job *next = queued->next;
        spool__cmd_discard(&queued->cmd);
        SPOOL_FREE(queued);
        queued = next;
    }
    for (i = 0; i < n; i++) spool__thread_join(p->threads[i]);
    p->started = 0;
    if (n > 0) spool__set_cancelled(0); /* the next program starts fresh */
}

/* Frees results nobody took and the pool's locks. Call after stop. */
SPOOL__FN void spool__pool_free(spool__pool *p) {
    spool__result r;
    while (spool__pool_pop(p, &r)) spool__result_discard(&r);
    spool__cond_destroy(&p->changed);
    spool__mutex_destroy(&p->lock);
}

#endif /* SPOOL_NO_THREADS */

/* ======================================================================== */
/*  Engine: the Elm loop, independent of any terminal                       */
/* ======================================================================== */

/* The engine runs the loop:
 *
 *     message queue -> update(model, msg) -> command -> (more messages)
 *                                     \-> view(model, frame) when changed
 *
 * It knows nothing about terminals or real time: the caller says what time
 * it is (now_ms) and decides what to do with the drawn frames. The real
 * runtime (spool_run) and the headless backend both drive it. */

typedef struct {
    uint64_t due;
    int kind;
} spool__timer;

typedef struct {
    spool_program prog;
    spool_msg *queue;          /* ring buffer */
    size_t qhead, qlen, qcap;
    spool__timer *timers;
    size_t ntimers, tcap;
    spool__grid front;         /* what the terminal shows */
    spool__grid back;          /* where view draws the next frame */
    uint64_t now;
    int quit;                  /* spool_quit() was returned */
    int dirty;                 /* the model may have changed: call view */
    int full_redraw;           /* next render must repaint everything */
    /* Where FN and SEQUENCE commands go to run elsewhere (spool_run's worker
     * pool). Returns 0 if it took the command; when it is NULL or refuses,
     * the command runs right here. */
    int (*submit)(void *ctx, spool_cmd *c);
    void *submit_ctx;
    int in_sequence;           /* running a sequence here: keep its children here too */
    int mouse_mode;            /* what spool_mouse asked for */
    int mouse_dirty;           /* changed: the terminal must be told */
} spool__engine;

/* Frees what an undelivered message owns (the ownership rule). */
static void spool__msg_discard(spool_msg *m) {
    if (m->type == SPOOL_MSG_USER && m->user.free_fn) m->user.free_fn(m->user.ptr);
}

SPOOL__FN void spool__engine_push(spool__engine *e, spool_msg msg) {
    if (msg.type == SPOOL_MSG_NONE) return;
    if (e->quit) { spool__msg_discard(&msg); return; }
    if (e->qlen == e->qcap) {
        size_t cap = e->qcap ? e->qcap * 2 : 16, i;
        spool_msg *q = (spool_msg *)SPOOL_MALLOC(sizeof(spool_msg) * cap);
        if (!q) { spool__msg_discard(&msg); return; }
        for (i = 0; i < e->qlen; i++) q[i] = e->queue[(e->qhead + i) % e->qcap];
        SPOOL_FREE(e->queue);
        e->queue = q;
        e->qhead = 0;
        e->qcap = cap;
    }
    e->queue[(e->qhead + e->qlen) % e->qcap] = msg;
    e->qlen++;
}

static int spool__engine_pop(spool__engine *e, spool_msg *out) {
    if (e->qlen == 0) return 0;
    *out = e->queue[e->qhead];
    e->qhead = (e->qhead + 1) % e->qcap;
    e->qlen--;
    return 1;
}

static void spool__engine_add_timer(spool__engine *e, uint64_t due, int kind) {
    if (e->ntimers == e->tcap) {
        size_t cap = e->tcap ? e->tcap * 2 : 8;
        spool__timer *t = (spool__timer *)SPOOL_REALLOC(e->timers, sizeof(spool__timer) * cap);
        if (!t) return;
        e->timers = t;
        e->tcap = cap;
    }
    e->timers[e->ntimers].due = due;
    e->timers[e->ntimers].kind = kind;
    e->ntimers++;
}

/* Releases a command without running it (its data is still freed). */
static void spool__cmd_discard(spool_cmd *c) {
    int i;
    if (c->kind == SPOOL__CMD_FN && c->free_fn) c->free_fn(c->data);
    if (c->kind == SPOOL__CMD_BATCH || c->kind == SPOOL__CMD_SEQUENCE) {
        for (i = 0; i < c->batch_len; i++) spool__cmd_discard(&c->batch[i]);
        SPOOL_FREE(c->batch);
    }
}

/* Runs a command. Functions and sequences go to the submit hook when there
 * is one (worker threads); otherwise they run right here, in order, which is
 * also what the headless backend wants for predictable tests. A batch is
 * taken apart so its functions can run at the same time. Once quit is
 * requested, remaining commands are discarded (their data still freed). */
static void spool__engine_run_cmd(spool__engine *e, spool_cmd *c) {
    int i;
    if (e->quit) { spool__cmd_discard(c); return; }
    if ((c->kind == SPOOL__CMD_FN || c->kind == SPOOL__CMD_SEQUENCE) && e->submit &&
        !e->in_sequence && e->submit(e->submit_ctx, c) == 0)
        return;
    switch (c->kind) {
    case SPOOL__CMD_QUIT:
        e->quit = 1;
        break;
    case SPOOL__CMD_FN: {
        spool_msg m = c->fn(c->data);
        if (c->free_fn) c->free_fn(c->data);
        spool__engine_push(e, m);
        break;
    }
    case SPOOL__CMD_TICK:
        spool__engine_add_timer(e, e->now + c->ms, c->tick_kind);
        break;
    case SPOOL__CMD_MOUSE:
        if (e->mouse_mode != c->tick_kind) {
            e->mouse_mode = c->tick_kind;
            e->mouse_dirty = 1;
        }
        break;
    case SPOOL__CMD_SEQUENCE:
        /* Refused by the hook (or no hook): run it all here, in order. */
        e->in_sequence++;
        for (i = 0; i < c->batch_len; i++) spool__engine_run_cmd(e, &c->batch[i]);
        e->in_sequence--;
        SPOOL_FREE(c->batch);
        break;
    case SPOOL__CMD_BATCH:
        for (i = 0; i < c->batch_len; i++) spool__engine_run_cmd(e, &c->batch[i]);
        SPOOL_FREE(c->batch);
        break;
    default:
        break;
    }
}

/* Hands the engine something a worker finished at time now_ms: a message
 * joins the queue, a command (QUIT or TICK from a sequence) runs now, so a
 * tick counts from when it was reached, not from the last step. */
SPOOL__FN void spool__engine_deliver(spool__engine *e, spool__result *r, uint64_t now_ms) {
    if (now_ms > e->now) e->now = now_ms;
    if (r->is_cmd) spool__engine_run_cmd(e, &r->cmd);
    else spool__engine_push(e, r->msg);
}

SPOOL__FN int spool__engine_init(spool__engine *e, const spool_program *p, int w, int h) {
    spool_msg init;
    memset(e, 0, sizeof *e);
    e->prog = *p;
    if (spool__grid_init(&e->front, w, h) != 0 || spool__grid_init(&e->back, w, h) != 0)
        return -1;
    memset(&init, 0, sizeof init);
    init.type = SPOOL_MSG_INIT;
    spool__engine_push(e, init);
    /* Then the screen size, so layouts can be computed from the start. */
    init.type = SPOOL_MSG_RESIZE;
    init.size.width = w;
    init.size.height = h;
    spool__engine_push(e, init);
    e->dirty = 1;
    e->full_redraw = 1;
    return 0;
}

/* Moves pending timers that are due into the queue, earliest first. */
static void spool__engine_fire_timers(spool__engine *e) {
    for (;;) {
        size_t i, best = (size_t)-1;
        spool_msg m;
        for (i = 0; i < e->ntimers; i++)
            if (e->timers[i].due <= e->now &&
                (best == (size_t)-1 || e->timers[i].due < e->timers[best].due))
                best = i;
        if (best == (size_t)-1) return;
        memset(&m, 0, sizeof m);
        m.type = SPOOL_MSG_TICK;
        m.tick.kind = e->timers[best].kind;
        m.tick.time_ms = e->timers[best].due;
        e->timers[best] = e->timers[--e->ntimers];
        spool__engine_push(e, m);
    }
}

/* Milliseconds until the next timer is due, or -1 if there is none. */
SPOOL__FN long spool__engine_next_timer(const spool__engine *e) {
    size_t i;
    long best = -1;
    for (i = 0; i < e->ntimers; i++) {
        long d = e->timers[i].due <= e->now ? 0 : (long)(e->timers[i].due - e->now);
        if (best < 0 || d < best) best = d;
    }
    return best;
}

/* Advances the engine to now_ms: fires timers and feeds queued messages to
 * update. At most a bounded number of messages per step, so a program whose
 * commands keep producing messages cannot freeze the screen. */
SPOOL__FN void spool__engine_step(spool__engine *e, uint64_t now_ms) {
    int budget = 1024;
    spool_msg msg;
    if (now_ms > e->now) e->now = now_ms;
    spool__engine_fire_timers(e);
    while (!e->quit && budget-- > 0 && spool__engine_pop(e, &msg)) {
        spool_cmd cmd = e->prog.update(e->prog.model, msg);
        e->dirty = 1;
        spool__engine_run_cmd(e, &cmd);
    }
}

/* Calls view if needed. Returns 1 when a new frame was drawn into back. */
SPOOL__FN int spool__engine_draw(spool__engine *e) {
    spool_frame f;
    if (!e->dirty) return 0;
    spool__grid_clear(&e->back);
    f = spool__frame_of(&e->back);
    e->prog.view(e->prog.model, &f);
    e->dirty = 0;
    return 1;
}

/* After rendering back to the terminal, back becomes the new front. */
SPOOL__FN void spool__engine_swap(spool__engine *e) {
    spool__grid t = e->front;
    e->front = e->back;
    e->back = t;
    e->full_redraw = 0;
}

SPOOL__FN void spool__engine_resize(spool__engine *e, int w, int h) {
    spool_msg m;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    spool__grid_resize(&e->front, w, h);
    spool__grid_resize(&e->back, w, h);
    memset(&m, 0, sizeof m);
    m.type = SPOOL_MSG_RESIZE;
    m.size.width = e->back.w;
    m.size.height = e->back.h;
    spool__engine_push(e, m);
    e->dirty = 1;
    e->full_redraw = 1;
}

SPOOL__FN void spool__engine_destroy(spool__engine *e) {
    spool_msg m;
    while (spool__engine_pop(e, &m)) spool__msg_discard(&m);
    SPOOL_FREE(e->queue);
    SPOOL_FREE(e->timers);
    spool__grid_free(&e->front);
    spool__grid_free(&e->back);
    memset(e, 0, sizeof *e);
}

/* ======================================================================== */
/*  Headless backend                                                        */
/* ======================================================================== */

struct spool_headless {
    spool__engine engine;
    spool_frame frame;
};

static void spool__headless_update(spool_headless *h) {
    spool__engine_step(&h->engine, h->engine.now);
    spool__engine_draw(&h->engine);
    h->frame = spool__frame_of(&h->engine.back);
}

spool_headless *spool_headless_new(const spool_program *p, int w, int h) {
    spool_headless *hl = (spool_headless *)SPOOL_MALLOC(sizeof *hl);
    if (!hl) return NULL;
    if (spool__engine_init(&hl->engine, p, w < 0 ? 0 : w, h < 0 ? 0 : h) != 0) {
        spool__engine_destroy(&hl->engine);
        SPOOL_FREE(hl);
        return NULL;
    }
    spool__headless_update(hl);
    return hl;
}

void spool_headless_send(spool_headless *h, spool_msg msg) {
    spool__engine_push(&h->engine, msg);
    spool__headless_update(h);
}

void spool_headless_resize(spool_headless *h, int w, int hgt) {
    spool__engine_resize(&h->engine, w, hgt);
    spool__headless_update(h);
}

void spool_headless_advance(spool_headless *h, uint64_t ms) {
    h->engine.now += ms;
    spool__headless_update(h);
}

const spool_frame *spool_headless_frame(const spool_headless *h) {
    return &h->frame;
}

spool_mouse_mode spool_headless_mouse(const spool_headless *h) {
    return (spool_mouse_mode)h->engine.mouse_mode;
}

int spool_headless_quit_requested(const spool_headless *h) {
    return h->engine.quit;
}

void spool_headless_free(spool_headless *h) {
    if (!h) return;
    spool__engine_destroy(&h->engine);
    SPOOL_FREE(h);
}

/* ======================================================================== */
/*  Terminal backend: POSIX (Linux, macOS, BSD)                             */
/* ======================================================================== */
/* Mouse reporting: ?1000 clicks, ?1002 drag, ?1003 all motion, ?1006 the
 * SGR format (no 223-column limit). Every mode first turns the others off. */
#define SPOOL__MOUSE_OFF_SEQ "\x1b[?1003l\x1b[?1002l\x1b[?1000l\x1b[?1006l"
static const char *const spool__mouse_seqs[4] = {
    SPOOL__MOUSE_OFF_SEQ,
    SPOOL__MOUSE_OFF_SEQ "\x1b[?1000h\x1b[?1006h",
    SPOOL__MOUSE_OFF_SEQ "\x1b[?1002h\x1b[?1006h",
    SPOOL__MOUSE_OFF_SEQ "\x1b[?1003h\x1b[?1006h",
};

#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

/* Escape sequences used when taking over and giving back the terminal:
 *   ESC[?1049h / l   switch to / from the "alternate screen", a separate
 *                    buffer, so the user's shell output reappears on exit
 *   ESC[?25l / h     hide / show the cursor
 *   ESC[2J ESC[H     clear the screen, move the cursor home */
#define SPOOL__ENTER_SEQ "\x1b[?1049h\x1b[?25l\x1b[2J\x1b[H"
/* ESC[?2026l first: if we are interrupted in the middle of a frame, the
 * terminal must not stay frozen in "synchronized output" mode. */
#define SPOOL__LEAVE_SEQ "\x1b[?2026l" SPOOL__MOUSE_OFF_SEQ "\x1b[0m\x1b[?25h\x1b[?1049l"

typedef struct spool__term {
    int in_fd, out_fd;
    struct termios saved;  /* settings to restore on exit */
    int active;
    int wake[2];           /* self-pipe: signal handlers write, poll wakes up */
    volatile sig_atomic_t mouse_mode; /* re-enabled after a suspend */
} spool__term;

/* Signal handlers can't receive arguments, so the active terminal is a
 * global. Only one spool program can own the terminal at a time. */
static spool__term *volatile spool__active_term = NULL;
static volatile sig_atomic_t spool__sig_resized = 0;
static volatile sig_atomic_t spool__sig_redraw = 0;

/* Signals that end the process: restore the terminal, then die as usual.
 * The crash signals (SEGV, BUS, ABRT, FPE, ILL) are best-effort. */
static const int spool__fatal_signals[] = {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGSEGV,
                                           SIGBUS, SIGABRT, SIGFPE, SIGILL};
#define SPOOL__NFATAL (sizeof spool__fatal_signals / sizeof spool__fatal_signals[0])
static struct sigaction spool__old_fatal[SPOOL__NFATAL];
static struct sigaction spool__old_winch, spool__old_tstp, spool__old_cont;
static int spool__atexit_registered = 0;

/* Writes all of data, retrying on partial writes and EINTR. Only uses
 * async-signal-safe calls, so it is usable from signal handlers. */
static int spool__write_all(int fd, const char *data, size_t len) {
    while (len > 0) {
        ssize_t n = write(fd, data, len);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN) { struct pollfd p; p.fd = fd; p.events = POLLOUT; poll(&p, 1, 100); continue; }
            return -1;
        }
        data += n;
        len -= (size_t)n;
    }
    return 0;
}

/* Raw mode: the terminal normally buffers input until Enter (ICANON), echoes
 * keys (ECHO), turns Ctrl+C into SIGINT (ISIG), translates CR/NL (ICRNL,
 * OPOST) and handles flow control (IXON). A TUI wants every key, unchanged,
 * as soon as it is pressed. Same flags as BSD's cfmakeraw(). */
static void spool__make_raw(struct termios *t) {
    t->c_iflag &= ~(tcflag_t)(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
    t->c_oflag &= ~(tcflag_t)OPOST;
    t->c_lflag &= ~(tcflag_t)(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    t->c_cflag &= ~(tcflag_t)(CSIZE | PARENB);
    t->c_cflag |= CS8;
    t->c_cc[VMIN] = 1;
    t->c_cc[VTIME] = 0;
}

/* The part of entering/leaving that is safe inside a signal handler. */
static void spool__tty_raw_on(spool__term *t) {
    struct termios raw = t->saved;
    int mouse = (int)t->mouse_mode;
    spool__make_raw(&raw);
    tcsetattr(t->in_fd, TCSANOW, &raw);
    spool__write_all(t->out_fd, SPOOL__ENTER_SEQ, sizeof SPOOL__ENTER_SEQ - 1);
    if (mouse > 0 && mouse < 4)
        spool__write_all(t->out_fd, spool__mouse_seqs[mouse], strlen(spool__mouse_seqs[mouse]));
}

SPOOL__FN void spool__term_set_mouse(spool__term *t, int mode) {
    if (mode < 0 || mode > 3) mode = 0;
    t->mouse_mode = mode;
    spool__write_all(t->out_fd, spool__mouse_seqs[mode], strlen(spool__mouse_seqs[mode]));
}

static void spool__tty_restore(spool__term *t) {
    spool__write_all(t->out_fd, SPOOL__LEAVE_SEQ, sizeof SPOOL__LEAVE_SEQ - 1);
    tcsetattr(t->in_fd, TCSANOW, &t->saved);
}

static void spool__wake(void) {
    spool__term *t = spool__active_term;
    if (t) {
        char c = 1;
        ssize_t r = write(t->wake[1], &c, 1);
        (void)r; /* a full pipe already means "wake up" */
    }
}

static void spool__on_fatal(int sig) {
    spool__term *t = spool__active_term;
    struct sigaction mine;
    sigset_t set;
    size_t i;
    int idx = -1;
    if (t) {
        spool__active_term = NULL;
        spool__tty_restore(t);
    }
    /* Put back the previous handler and re-raise, so the process ends the
     * way it would have without us (exit status, core dump...). The signal
     * is blocked while we run, so unblock it to have it delivered now. */
    for (i = 0; i < SPOOL__NFATAL; i++)
        if (spool__fatal_signals[i] == sig) idx = (int)i;
    if (idx >= 0) sigaction(sig, &spool__old_fatal[idx], &mine);
    sigemptyset(&set);
    sigaddset(&set, sig);
    sigprocmask(SIG_UNBLOCK, &set, NULL);
    raise(sig);
    /* Still alive: the program had its own handler and chose to continue.
     * Take the terminal back so it isn't left in a broken state. */
    if (idx >= 0) sigaction(sig, &mine, NULL);
    if (t) {
        spool__active_term = t;
        spool__tty_raw_on(t);
        spool__sig_redraw = 1;
        spool__sig_resized = 1;
        spool__wake();
    }
}

static void spool__on_winch(int sig) {
    (void)sig;
    spool__sig_resized = 1;
    spool__wake();
}

/* Suspend (SIGTSTP, e.g. `kill -TSTP`): give the terminal back, stop for
 * real, and when the shell resumes us take it over again and repaint. */
static void spool__on_tstp(int sig) {
    spool__term *t = spool__active_term;
    struct sigaction self, dfl;
    sigset_t set;
    (void)sig;
    if (t) spool__tty_restore(t);
    memset(&dfl, 0, sizeof dfl);
    dfl.sa_handler = SIG_DFL;
    sigaction(SIGTSTP, &dfl, &self);
    sigemptyset(&set);
    sigaddset(&set, SIGTSTP);
    sigprocmask(SIG_UNBLOCK, &set, NULL);
    raise(SIGTSTP);                    /* stops here until SIGCONT */
    sigaction(SIGTSTP, &self, NULL);   /* resumed */
    if (t && spool__active_term == t) {
        spool__tty_raw_on(t);
        spool__sig_redraw = 1;
        spool__sig_resized = 1;
        spool__wake();
    }
}

static void spool__on_cont(int sig) {
    (void)sig;
    spool__sig_redraw = 1;
    spool__wake();
}

static void spool__atexit_handler(void) {
    spool__term *t = spool__active_term;
    if (t) {
        spool__active_term = NULL;
        spool__tty_restore(t);
    }
}

static void spool__install(int sig, void (*fn)(int), struct sigaction *old) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = fn;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(sig, &sa, old);
    /* A signal the program ignores (e.g. SIGHUP under nohup) stays ignored. */
    if (!(old->sa_flags & SA_SIGINFO) && old->sa_handler == SIG_IGN) sigaction(sig, old, NULL);
}

static void spool__restore_handlers(void) {
    size_t i;
    for (i = 0; i < SPOOL__NFATAL; i++) sigaction(spool__fatal_signals[i], &spool__old_fatal[i], NULL);
    sigaction(SIGWINCH, &spool__old_winch, NULL);
    sigaction(SIGTSTP, &spool__old_tstp, NULL);
    sigaction(SIGCONT, &spool__old_cont, NULL);
}

/* Takes over the terminal: raw mode, alternate screen, hidden cursor, and
 * signal handlers that always give it back. */
SPOOL__FN int spool__term_enter(spool__term *t, int in_fd, int out_fd) {
    size_t i;
    memset(t, 0, sizeof *t);
    t->in_fd = in_fd;
    t->out_fd = out_fd;
    t->wake[0] = t->wake[1] = -1;
    if (!isatty(in_fd) || !isatty(out_fd)) return SPOOL_ERR_NOT_TTY;
    if (tcgetattr(in_fd, &t->saved) != 0) return SPOOL_ERR_NOT_TTY;
    if (pipe(t->wake) != 0) return SPOOL_ERR_IO;
    for (i = 0; i < 2; i++) {
        fcntl(t->wake[i], F_SETFL, fcntl(t->wake[i], F_GETFL) | O_NONBLOCK);
        fcntl(t->wake[i], F_SETFD, FD_CLOEXEC);
    }

    spool__sig_resized = spool__sig_redraw = 0;
    spool__active_term = t;
    t->active = 1;
    for (i = 0; i < SPOOL__NFATAL; i++)
        spool__install(spool__fatal_signals[i], spool__on_fatal, &spool__old_fatal[i]);
    spool__install(SIGWINCH, spool__on_winch, &spool__old_winch);
    spool__install(SIGTSTP, spool__on_tstp, &spool__old_tstp);
    spool__install(SIGCONT, spool__on_cont, &spool__old_cont);
    if (!spool__atexit_registered) {
        atexit(spool__atexit_handler);
        spool__atexit_registered = 1;
    }
    spool__tty_raw_on(t);
    return SPOOL_OK;
}

/* Gives the terminal back exactly as we found it. Safe to call twice. */
SPOOL__FN void spool__term_leave(spool__term *t) {
    if (!t->active) return;
    t->active = 0;
    if (spool__active_term == t) spool__active_term = NULL;
    spool__tty_restore(t);
    spool__restore_handlers();
    close(t->wake[0]);
    close(t->wake[1]);
    t->wake[0] = t->wake[1] = -1;
}

SPOOL__FN int spool__term_size(spool__term *t, int *w, int *h) {
    struct winsize ws;
    if (ioctl(t->out_fd, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        *w = ws.ws_col;
        *h = ws.ws_row;
        return 0;
    }
    *w = 80;
    *h = 24;
    return -1;
}

/* Waits up to timeout_ms (-1 = forever) for input. Returns the number of
 * bytes read, 0 on timeout or interruption (check *resized), -1 on error or
 * end of input. */
SPOOL__FN int spool__term_read(spool__term *t, char *buf, size_t cap, int timeout_ms,
                               int *resized) {
    struct pollfd fds[2];
    int r;
    fds[0].fd = t->in_fd;
    fds[0].events = POLLIN;
    fds[0].revents = 0;
    fds[1].fd = t->wake[0];
    fds[1].events = POLLIN;
    fds[1].revents = 0;
    if (spool__sig_resized) { spool__sig_resized = 0; *resized = 1; }
    r = poll(fds, 2, timeout_ms);
    if (r < 0) return errno == EINTR ? 0 : -1;
    if (fds[1].revents & POLLIN) {
        char drain[64];
        while (read(t->wake[0], drain, sizeof drain) > 0) {}
    }
    if (spool__sig_resized) { spool__sig_resized = 0; *resized = 1; }
    if (fds[0].revents & (POLLIN | POLLHUP | POLLERR)) {
        ssize_t n = read(t->in_fd, buf, cap);
        if (n < 0) return (errno == EINTR || errno == EAGAIN) ? 0 : -1;
        if (n == 0) return -1; /* end of input: the terminal went away */
        return (int)n;
    }
    return 0;
}

SPOOL__FN int spool__term_write(spool__term *t, const char *data, size_t len) {
    return spool__write_all(t->out_fd, data, len);
}

/* 1 when we were suspended/resumed and the whole screen must be repainted. */
SPOOL__FN int spool__term_take_redraw(spool__term *t) {
    (void)t;
    if (!spool__sig_redraw) return 0;
    spool__sig_redraw = 0;
    return 1;
}

SPOOL__FN uint64_t spool__now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

#endif /* !_WIN32 */

/* ======================================================================== */
/*  Terminal backend: Windows 10+ console                                   */
/* ======================================================================== */

/* The Windows console hands us text as UTF-16 code units. Characters outside
 * the Basic Multilingual Plane (most emoji) arrive as two units, a "surrogate
 * pair", possibly in separate events, so the high half is kept in
 * *pending_high until its partner arrives. Unpaired halves become U+FFFD.
 * Writes at most 8 bytes to out and returns how many. */
SPOOL__FN size_t spool__utf16_to_utf8(uint16_t unit, uint16_t *pending_high, char out[8]) {
    size_t n = 0;
    if (unit >= 0xD800 && unit <= 0xDBFF) {           /* high surrogate */
        if (*pending_high) n += spool_utf8_encode(0xFFFD, out);
        *pending_high = unit;
        return n;
    }
    if (unit >= 0xDC00 && unit <= 0xDFFF) {           /* low surrogate */
        if (*pending_high) {
            uint32_t cp = 0x10000u + (((uint32_t)*pending_high - 0xD800u) << 10) +
                          ((uint32_t)unit - 0xDC00u);
            *pending_high = 0;
            return spool_utf8_encode(cp, out);
        }
        return spool_utf8_encode(0xFFFD, out);
    }
    if (*pending_high) {
        n += spool_utf8_encode(0xFFFD, out);
        *pending_high = 0;
    }
    return n + spool_utf8_encode(unit, out + n);
}

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* Older SDKs may lack these (they exist since Windows 10). */
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#  define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef DISABLE_NEWLINE_AUTO_RETURN
#  define DISABLE_NEWLINE_AUTO_RETURN 0x0008
#endif
#ifndef ENABLE_VIRTUAL_TERMINAL_INPUT
#  define ENABLE_VIRTUAL_TERMINAL_INPUT 0x0200
#endif

#define SPOOL__ENTER_SEQ "\x1b[?1049h\x1b[?25l\x1b[2J\x1b[H"
/* ESC[?2026l first: if we are interrupted in the middle of a frame, the
 * terminal must not stay frozen in "synchronized output" mode. */
#define SPOOL__LEAVE_SEQ "\x1b[?2026l" SPOOL__MOUSE_OFF_SEQ "\x1b[0m\x1b[?25h\x1b[?1049l"

/* Since Windows 10 the console understands the same escape sequences as
 * Unix terminals (ENABLE_VIRTUAL_TERMINAL_PROCESSING), and with
 * ENABLE_VIRTUAL_TERMINAL_INPUT it reports special keys as the same
 * sequences too, so the POSIX input parser is reused as is. What differs:
 * input arrives as INPUT_RECORDs with UTF-16 characters, and window size
 * changes arrive as WINDOW_BUFFER_SIZE_EVENT records instead of SIGWINCH. */
typedef struct spool__term {
    HANDLE in, out;
    DWORD old_in_mode, old_out_mode;
    UINT old_in_cp, old_out_cp;
    int active;
    uint16_t pending_high;
    HANDLE wake;           /* set by worker threads to wake the loop */
    DWORD in_mode;         /* our input mode, without the mouse bits */
    int mouse_mode;        /* SPOOL_MOUSE_* */
    unsigned mouse_held;   /* buttons down, to tell presses from releases */
} spool__term;

static spool__term *volatile spool__active_term = NULL;
static int spool__atexit_registered = 0;

static void spool__win_write(HANDLE h, const char *data, size_t len) {
    while (len > 0) {
        DWORD wrote = 0;
        DWORD chunk = len > 0x10000 ? 0x10000 : (DWORD)len;
        if (!WriteFile(h, data, chunk, &wrote, NULL) || wrote == 0) return;
        data += wrote;
        len -= wrote;
    }
}

static void spool__win_restore(spool__term *t) {
    spool__win_write(t->out, SPOOL__LEAVE_SEQ, sizeof SPOOL__LEAVE_SEQ - 1);
    SetConsoleMode(t->in, t->old_in_mode);
    SetConsoleMode(t->out, t->old_out_mode);
    SetConsoleCP(t->old_in_cp);
    SetConsoleOutputCP(t->old_out_cp);
}

/* Called on its own thread when the console window is closed, the user logs
 * off, etc. Restore the console, then let the default handler end us. */
static BOOL WINAPI spool__ctrl_handler(DWORD type) {
    spool__term *t = spool__active_term;
    (void)type;
    if (t) {
        spool__active_term = NULL;
        spool__win_restore(t);
    }
    return FALSE;
}

static void spool__atexit_handler(void) {
    spool__term *t = spool__active_term;
    if (t) {
        spool__active_term = NULL;
        spool__win_restore(t);
    }
}

/* in_fd/out_fd are ignored on Windows: the standard handles are used. */
SPOOL__FN int spool__term_enter(spool__term *t, int in_fd, int out_fd) {
    DWORD out_mode, in_mode;
    (void)in_fd;
    (void)out_fd;
    memset(t, 0, sizeof *t);
    t->in = GetStdHandle(STD_INPUT_HANDLE);
    t->out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!GetConsoleMode(t->in, &t->old_in_mode) || !GetConsoleMode(t->out, &t->old_out_mode))
        return SPOOL_ERR_NOT_TTY;
    t->old_in_cp = GetConsoleCP();
    t->old_out_cp = GetConsoleOutputCP();

    out_mode = t->old_out_mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING |
               DISABLE_NEWLINE_AUTO_RETURN;
    if (!SetConsoleMode(t->out, out_mode)) {
        out_mode &= ~(DWORD)DISABLE_NEWLINE_AUTO_RETURN;
        if (!SetConsoleMode(t->out, out_mode)) return SPOOL_ERR_NOT_TTY; /* pre-Windows 10 */
    }
    /* No line buffering, no echo, no Ctrl+C processing (it arrives as a
     * key, like in raw mode on Unix). */
    in_mode = ENABLE_VIRTUAL_TERMINAL_INPUT | ENABLE_WINDOW_INPUT;
    t->in_mode = in_mode;
    if (!SetConsoleMode(t->in, in_mode)) {
        SetConsoleMode(t->out, t->old_out_mode);
        return SPOOL_ERR_NOT_TTY;
    }
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
    t->wake = CreateEventW(NULL, FALSE, FALSE, NULL); /* auto-reset */
    if (!t->wake) { /* worker results could never wake the loop */
        SetConsoleMode(t->in, t->old_in_mode);
        SetConsoleMode(t->out, t->old_out_mode);
        SetConsoleCP(t->old_in_cp);
        SetConsoleOutputCP(t->old_out_cp);
        return SPOOL_ERR_IO;
    }

    t->active = 1;
    spool__active_term = t;
    SetConsoleCtrlHandler(spool__ctrl_handler, TRUE);
    if (!spool__atexit_registered) {
        atexit(spool__atexit_handler);
        spool__atexit_registered = 1;
    }
    spool__win_write(t->out, SPOOL__ENTER_SEQ, sizeof SPOOL__ENTER_SEQ - 1);
    return SPOOL_OK;
}

SPOOL__FN void spool__term_leave(spool__term *t) {
    if (!t->active) return;
    t->active = 0;
    if (spool__active_term == t) spool__active_term = NULL;
    spool__win_restore(t);
    SetConsoleCtrlHandler(spool__ctrl_handler, FALSE);
    if (t->wake) CloseHandle(t->wake);
    t->wake = NULL;
}

SPOOL__FN int spool__term_size(spool__term *t, int *w, int *h) {
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(t->out, &info)) {
        *w = info.srWindow.Right - info.srWindow.Left + 1;
        *h = info.srWindow.Bottom - info.srWindow.Top + 1;
        return 0;
    }
    *w = 80;
    *h = 24;
    return -1;
}

SPOOL__FN int spool__term_read(spool__term *t, char *buf, size_t cap, int timeout_ms,
                               int *resized) {
    INPUT_RECORD recs[32];
    DWORD count = 0, i, max;
    size_t len = 0;
    HANDLE handles[2];
    DWORD wait;
    handles[0] = t->in;
    handles[1] = t->wake;
    wait = WaitForMultipleObjects(t->wake ? 2 : 1, handles, FALSE,
                                  timeout_ms < 0 ? INFINITE : (DWORD)timeout_ms);
    if (wait == WAIT_TIMEOUT || wait == WAIT_OBJECT_0 + 1) return 0; /* timeout or worker */
    if (wait != WAIT_OBJECT_0) return -1;
    /* Never read more records than can fit: a key produces up to 8 bytes
     * and a mouse report (spool__win_mouse_sgr) up to 32, so budget every
     * record at 32. */
    max = (DWORD)(cap / 32);
    if (max == 0) return 0;
    if (max > 32) max = 32;
    if (!ReadConsoleInputW(t->in, recs, max, &count)) return -1;
    for (i = 0; i < count; i++) {
        if (recs[i].EventType == WINDOW_BUFFER_SIZE_EVENT) {
            *resized = 1;
        } else if (recs[i].EventType == KEY_EVENT && recs[i].Event.KeyEvent.bKeyDown) {
            uint16_t unit = (uint16_t)recs[i].Event.KeyEvent.uChar.UnicodeChar;
            if (unit != 0)
                len += spool__utf16_to_utf8(unit, &t->pending_high, buf + len);
        } else if (recs[i].EventType == MOUSE_EVENT) {
            /* Same bytes a terminal would send, so the parser handles it.
             * Positions count from the buffer's top, not the window's. */
            const MOUSE_EVENT_RECORD *me = &recs[i].Event.MouseEvent;
            CONSOLE_SCREEN_BUFFER_INFO info;
            char seq[32];
            size_t n;
            int left = 0, top = 0;
            if (GetConsoleScreenBufferInfo(t->out, &info)) {
                left = info.srWindow.Left;
                top = info.srWindow.Top;
            }
            n = spool__win_mouse_sgr(me->dwMousePosition.X - left, me->dwMousePosition.Y - top,
                                     me->dwButtonState, me->dwEventFlags, me->dwControlKeyState,
                                     &t->mouse_held, t->mouse_mode, seq);
            if (n > 0 && len + n <= cap) { /* no room: drop this one event */
                memcpy(buf + len, seq, n);
                len += n;
            }
        }
    }
    return (int)len;
}

/* Windows Terminal reports the mouse as escape sequences once asked to;
 * the classic console sends MOUSE_EVENT records, which need
 * ENABLE_MOUSE_INPUT and Quick Edit off (it would grab the clicks). */
SPOOL__FN void spool__term_set_mouse(spool__term *t, int mode) {
    DWORD in_mode = t->in_mode;
    if (mode < 0 || mode > 3) mode = 0;
    t->mouse_mode = mode;
    t->mouse_held = 0;
    if (mode != SPOOL_MOUSE_OFF) in_mode |= ENABLE_MOUSE_INPUT | ENABLE_EXTENDED_FLAGS;
    else in_mode |= ENABLE_EXTENDED_FLAGS | (t->old_in_mode & ENABLE_QUICK_EDIT_MODE);
    SetConsoleMode(t->in, in_mode);
    spool__win_write(t->out, spool__mouse_seqs[mode], strlen(spool__mouse_seqs[mode]));
}

SPOOL__FN int spool__term_write(spool__term *t, const char *data, size_t len) {
    spool__win_write(t->out, data, len);
    return 0;
}

SPOOL__FN int spool__term_take_redraw(spool__term *t) {
    (void)t;
    return 0;
}

SPOOL__FN uint64_t spool__now_ms(void) {
    return (uint64_t)GetTickCount64();
}

#endif /* _WIN32 */

#ifndef SPOOL_NO_THREADS
/* Called by the worker pool (from a worker thread) when a result is ready:
 * makes spool__term_read return so the loop picks it up. */
static void spool__term_wake(void *ctx) {
    spool__term *t = (spool__term *)ctx;
#ifdef _WIN32
    SetEvent(t->wake);
#else
    char c = 1;
    ssize_t r = write(t->wake[1], &c, 1); /* non-blocking: a full pipe is awake anyway */
    (void)r;
#endif
}

/* The engine's submit hook: hand the command to the pool. */
static int spool__submit_to_pool(void *ctx, spool_cmd *c) {
    return spool__pool_submit((spool__pool *)ctx, c);
}
#endif

/* ======================================================================== */
/*  spool_run: the real event loop                                          */
/* ======================================================================== */

#define SPOOL__ESC_TIMEOUT_MS 50 /* how long a lone ESC waits for the rest */
#define SPOOL__FRAME_MS 16       /* at most ~60 renders per second */

/* getenv without MSVC's "unsafe function" warning (C4996): we only read. */
static const char *spool__getenv(const char *name) {
#ifdef _MSC_VER
#  pragma warning(push)
#  pragma warning(disable : 4996)
#endif
    return getenv(name);
#ifdef _MSC_VER
#  pragma warning(pop)
#endif
}

static long spool__min_timeout(long a, long b) {
    if (a < 0) return b;
    if (b < 0) return a;
    return a < b ? a : b;
}

/* Feeds buffered input bytes to the parser and queues the resulting
 * messages. Returns how many bytes are left (an incomplete sequence). */
static size_t spool__feed_input(spool__engine *e, char *buf, size_t len, int final) {
    size_t off = 0;
    while (off < len) {
        spool_msg msg;
        size_t n = spool__parse_input(buf + off, len - off, final, &msg);
        if (n == 0) break;
        spool__engine_push(e, msg);
        off += n;
    }
    memmove(buf, buf + off, len - off);
    return len - off;
}

/* One iteration of the loop:
 *   1. let the engine catch up (timers, queued messages -> update)
 *   2. if the model changed, call view and write the diff (rate-limited)
 *   3. sleep until input arrives or something is due
 *   4. turn the input into messages */
int spool_run(const spool_program *p) {
    spool__term term;
    spool__engine engine;
    spool__buf out = {NULL, 0, 0};
    char input[512];
    size_t input_len = 0;
    uint64_t last_render = 0, pending_since = 0;
    spool_color_mode mode;
    int w, h, rc;
#ifndef SPOOL_NO_THREADS
    spool__pool pool;
    int have_pool = 0;
#endif
#ifdef _WIN32
    const int in_fd = 0, out_fd = 1;
#else
    const int in_fd = STDIN_FILENO, out_fd = STDOUT_FILENO;
#endif

    rc = spool__term_enter(&term, in_fd, out_fd);
    if (rc != SPOOL_OK) return rc;
    spool__term_size(&term, &w, &h);
#ifdef _WIN32
    mode = spool__detect_color_mode(spool__getenv("NO_COLOR"), "truecolor", NULL);
#else
    mode = spool__detect_color_mode(spool__getenv("NO_COLOR"), spool__getenv("COLORTERM"), spool__getenv("TERM"));
#endif
#ifndef SPOOL_NO_THREADS
    /* Before engine init: INIT's command may already want a worker. If the
     * pool can't be set up, commands simply run on this thread. */
    if (spool__pool_init(&pool, SPOOL_WORKERS, spool__term_wake, &term) == 0) have_pool = 1;
#endif
    if (spool__engine_init(&engine, p, w, h) != 0) {
        spool__term_leave(&term);
        spool__engine_destroy(&engine);
#ifndef SPOOL_NO_THREADS
        if (have_pool) spool__pool_free(&pool);
#endif
        return SPOOL_ERR_NOMEM;
    }
#ifndef SPOOL_NO_THREADS
    if (have_pool) {
        engine.submit = spool__submit_to_pool;
        engine.submit_ctx = &pool;
    }
#endif

    for (;;) {
        uint64_t now = spool__now_ms();
        long timeout;
        int resized = 0, n, final;

#ifndef SPOOL_NO_THREADS
        if (have_pool) {
            spool__result r;
            while (spool__pool_take(&pool, &r)) spool__engine_deliver(&engine, &r, now);
        }
#endif
        spool__engine_step(&engine, now);
        if (engine.quit) break;
        if (engine.mouse_dirty) {
            spool__term_set_mouse(&term, engine.mouse_mode);
            engine.mouse_dirty = 0;
        }

        if (engine.dirty && (last_render == 0 || now - last_render >= SPOOL__FRAME_MS)) {
            spool__engine_draw(&engine);
            out.len = 0;
            spool__render(engine.full_redraw ? NULL : &engine.front, &engine.back,
                          engine.full_redraw, &out, mode);
            if (out.len && spool__term_write(&term, out.data, out.len) != 0) {
                rc = SPOOL_ERR_IO;
                break;
            }
            spool__engine_swap(&engine);
            last_render = now ? now : 1;
        }

        /* How long may we sleep? Until the next timer, the ESC deadline, or
         * the next allowed frame; forever if nothing is pending. */
        timeout = spool__engine_next_timer(&engine);
        if (input_len > 0) {
            long left = SPOOL__ESC_TIMEOUT_MS - (long)(now - pending_since);
            timeout = spool__min_timeout(timeout, left < 0 ? 0 : left);
        }
        if (engine.dirty) {
            long left = SPOOL__FRAME_MS - (long)(now - last_render);
            timeout = spool__min_timeout(timeout, left < 0 ? 0 : left);
        }
        if (engine.qlen > 0) timeout = 0;

        n = spool__term_read(&term, input + input_len, sizeof input - input_len,
                             (int)timeout, &resized);
        if (n < 0) {
            rc = SPOOL_ERR_IO;
            break;
        }
        if (resized) {
            spool__term_size(&term, &w, &h);
            spool__engine_resize(&engine, w, h);
        }
        if (spool__term_take_redraw(&term)) {
            engine.full_redraw = 1;
            engine.dirty = 1;
        }
        if (n > 0 && input_len == 0) pending_since = spool__now_ms();
        input_len += (size_t)n;

        /* Bytes that still look incomplete are given up on (a lone ESC is
         * the Escape key) only after a wait in which nothing more arrived:
         * if this read brought bytes, the rest may be right behind them,
         * however long update kept us busy. */
        final = n == 0 && input_len > 0 && spool__now_ms() - pending_since >= SPOOL__ESC_TIMEOUT_MS;
        input_len = spool__feed_input(&engine, input, input_len, final);
        /* Still full: the leftover can't be a sequence waiting for more
         * bytes. Only then force it out, so a long burst (mouse motion)
         * never cuts a report in half and types its tail as keys. */
        if (input_len == sizeof input) input_len = spool__feed_input(&engine, input, input_len, 1);
        if (input_len > 0 && n > 0) pending_since = spool__now_ms();
    }

    /* Give the terminal back first, so the user isn't left looking at a
     * frozen screen while running commands finish. */
#ifndef SPOOL_NO_THREADS
    if (have_pool) spool__pool_set_wake(&pool, NULL, NULL); /* the wake pipe closes now */
#endif
    spool__term_leave(&term);
#ifndef SPOOL_NO_THREADS
    if (have_pool) {
        spool__pool_stop(&pool);  /* waits for running functions */
        spool__pool_free(&pool);  /* frees results nobody will see */
    }
#endif
    spool__engine_destroy(&engine);
    spool__buf_free(&out);
    return rc;
}

#endif /* SPOOL__IMPLEMENTED */
#endif /* SPOOL_IMPLEMENTATION */

/*
MIT License

Copyright (c) 2026 Pedro Tessaro

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/
