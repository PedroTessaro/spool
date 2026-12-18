# spool

A single-header C99 library for writing terminal UIs on Linux, macOS and Windows 10+, following the Elm architecture like Go's [Bubble Tea](https://github.com/charmbracelet/bubbletea).

<p align="center">
  <img src="assets/demo.gif" alt="A release dashboard built with spool: four services deploy side by side while the log, the spinners and the progress bars update" width="900">
</p>

<p align="center"><sub><code>examples/demo.c</code>, about 300 lines. Every step runs on a worker thread while the screen keeps going.</sub></p>

## Contents

- [Quick start](#quick-start)
- [Examples](#examples)
- [Features](#features)
- [Coming from Bubble Tea](#coming-from-bubble-tea)
- [Concepts](#concepts): [messages](#messages), [commands](#commands), [drawing](#drawing), [layout](#layout), [components](#components), [mouse](#mouse)
- [Testing your program](#testing-your-program)
- [Building the examples and tests](#building-the-examples-and-tests)
- [Notes](#notes)

## Quick start

A program is a model, an `update` function that reacts to messages, and a `view` function that draws the model. spool takes care of the terminal, the event loop and redrawing the screen. Copy `spool.h` next to your code and write:

```c
#define SPOOL_IMPLEMENTATION
#include "spool.h"

typedef struct { int count; } Model;

static spool_cmd update(Model *m, spool_msg msg) {
    if (msg.type == SPOOL_MSG_KEY) {
        if (msg.key.code == SPOOL_KEY_UP)   m->count++;
        if (msg.key.code == SPOOL_KEY_DOWN) m->count--;
        if (msg.key.code == 'q')            return spool_quit();
    }
    return SPOOL_NONE;
}

static void view(const Model *m, spool_frame *f) {
    spool_printf(f, 0, 0, "Count: %d", m->count);
    spool_print(f, 0, 2, "up/down to change, q to quit");
}

SPOOL_DEFINE(Model, update, view)

int main(void) {
    Model model = {0};
    return SPOOL_RUN(&model, update, view);
}
```

```sh
cc -std=c99 counter.c -o counter -pthread && ./counter
```

<img src="assets/counter.gif" alt="The counter program going up and down" width="460">

On macOS and Windows `-pthread` is optional. On Linux it is needed because commands run on threads (or define `SPOOL_NO_THREADS`, see below).

## Examples

All of them are in [`examples/`](examples) and build with the rest of the project (see [below](#building-the-examples-and-tests)).

<table>
<tr>
<td width="50%"><img src="assets/form.gif" alt="A sign-up form with text fields, a plan list, a scrolling help panel and a save job"></td>
<td width="50%"><img src="assets/layout.gif" alt="A layout with a header, a sidebar, a content panel, changing alignment and borders, and a help window on top"></td>
</tr>
<tr>
<td><a href="examples/form.c"><code>form.c</code></a>: every component on one screen. Text fields (one masked), a list, a scrolling panel, and a pretend save with a spinner. Works with the mouse too.</td>
<td><a href="examples/layout.c"><code>layout.c</code></a>: a screen built by cutting rectangles, with borders, wrapped text in three alignments and a window drawn on top.</td>
</tr>
<tr>
<td><img src="assets/jobs.gif" alt="Four background jobs, first all at once and then one after another"></td>
<td><img src="assets/showcase.gif" alt="Colors, text attributes, wide characters and a clipped sub-frame"></td>
</tr>
<tr>
<td><a href="examples/jobs.c"><code>jobs.c</code></a>: slow work on background threads, all at once with <code>spool_batch</code> or in order with <code>spool_sequence</code>.</td>
<td><a href="examples/showcase.c"><code>showcase.c</code></a>: colors, attributes, wide characters and clipping. Press keys to see what spool reads.</td>
</tr>
</table>

`stopwatch.c` shows timers, and `demo.c` is the dashboard at the top of this page.

## Features

- Just `spool.h`, no dependencies beyond libc and the OS. Works with POSIX terminals (Linux, macOS, BSD) and the Windows 10+ console.
- The renderer keeps the previous frame and only writes the cells that changed, inside a synchronized-output block to avoid flicker.
- `update` and `view` take your real model type. `SPOOL_DEFINE` generates the `void *` wrappers, so the compiler still checks the signatures.
- `view` draws into a frame that spool owns; there is nothing to allocate or free there.
- Commands run on a small pool of worker threads, so slow work never freezes the screen.
- Layout by cutting rectangles, boxes with borders and titles, and word-wrapped text with alignment.
- Components: text input, list, scrollable viewport, spinner and progress bar.
- Optional mouse support (clicks, wheel, drag), with the same messages on every platform.
- UTF-8 throughout, including wide characters (CJK, emoji) and combining marks.
- 16, 256 or 24-bit color, detected from the environment and downgraded when needed. `NO_COLOR` is respected.
- The terminal is restored on normal exit, on `SIGTERM`/`SIGINT`, on crashes (best effort), after suspend/resume, and when a Windows console is closed.
- A headless backend runs a program in memory, so `update` and `view` can be unit tested without a terminal.
- The header also compiles as C++.

## Coming from Bubble Tea

The shape of a program is the same: a model, `update` returning a command, `view` drawing the model. Most names map directly.

| Bubble Tea | spool |
|---|---|
| `tea.Model` with `Init`, `Update`, `View` | your own struct, plus `update` and `view` functions (`SPOOL_MSG_INIT` plays the part of `Init`) |
| `tea.Msg`, `tea.KeyMsg`, `tea.WindowSizeMsg` | `spool_msg` with `SPOOL_MSG_KEY`, `SPOOL_MSG_RESIZE`, ... |
| `tea.Cmd` | `spool_cmd`, usually `spool_cmd_fn(fn, data, free_fn)` |
| `tea.Batch`, `tea.Sequence`, `tea.Tick`, `tea.Quit` | `spool_batch`, `spool_sequence`, `spool_tick`, `spool_quit` |
| Bubbles: `textinput`, `list`, `viewport`, `spinner`, `progress` | built in, much smaller: `spool_input`, `spool_list`, `spool_viewport`, `spool_spinner`, `spool_progress` |
| Lip Gloss borders, padding and joins | `spool_box`, `spool_rect_pad` and the `spool_cut_*` functions |

The differences come from C. A view draws into a grid of cells instead of building a string, and spool compares that grid with the previous one to decide what to write. Commands run on a fixed pool of threads rather than goroutines, so a command can't touch the model; it gets its own `data` and hands results back as a message, and spool frees what it was given. Drawing a frame allocates nothing once the buffers have grown to the screen size, and components never own your text. In exchange spool has a much smaller toolbox than Charm's libraries: no styling language, no list filtering, no markdown.

## Concepts

### Messages

Everything reaches `update` as a `spool_msg`. Check `msg.type` and read the matching field:

| type | field | when |
|---|---|---|
| `SPOOL_MSG_INIT` | | first message, always: return your initial command |
| `SPOOL_MSG_RESIZE` | `msg.size.width/height` | at startup and whenever the terminal is resized |
| `SPOOL_MSG_KEY` | `msg.key.code`, `msg.key.mods` | a key press |
| `SPOOL_MSG_TICK` | `msg.tick.kind`, `msg.tick.time_ms` | a timer fired |
| `SPOOL_MSG_USER` | `msg.user` | your own messages |
| `SPOOL_MSG_MOUSE` | `msg.mouse` | a click, wheel or motion, once `spool_mouse` turned it on |

Ordinary keys arrive as their Unicode code point (`'q'`, `0xE9`). Special keys use constants (`SPOOL_KEY_UP`, `SPOOL_KEY_ENTER`, `SPOOL_KEY_F1`, ...). Modifiers come in `msg.key.mods` (`SPOOL_MOD_CTRL`, `SPOOL_MOD_ALT`, `SPOOL_MOD_SHIFT`). Ctrl+C is a key like any other (`'c'` + `SPOOL_MOD_CTRL`), so your program decides what it does.

### Commands

`update` returns a command, which is work for spool to do next:

```c
return SPOOL_NONE;                        /* nothing */
return spool_quit();                      /* exit the program */
return spool_tick(1000, MY_TIMER);        /* SPOOL_MSG_TICK in 1 s (fires once) */
return spool_cmd_fn(load_file, path, free); /* run a function, deliver its message */
return spool_batch(2, cmd_a, cmd_b);      /* several commands at the same time */
return spool_sequence(2, cmd_a, cmd_b);   /* several commands, one after another */
```

A command function returns a message, often one of your own:

```c
enum { MSG_FILE_LOADED = 1 };

static spool_msg load_file(void *path) {
    char *text = read_whole_file(path);
    return spool_user_msg(MSG_FILE_LOADED, text, free);
}
```

About ownership: once a user message reaches `update`, its pointer is yours. If it is never delivered (say the program quit first), spool calls the `free_fn` you passed. A command's `data` works the same way: spool frees it after the command runs, or if it never runs.

Command functions run on worker threads (4 by default; define `SPOOL_WORKERS` to change it, 0 runs them on the main thread), while the screen keeps updating and keys keep arriving. Because of that, a function must not read or change the model. Give it what it needs through `data` and send the result back as a message. `free_fn` may also be called on a worker thread.

With `spool_batch` the messages arrive in whatever order the functions finish. With `spool_sequence` each function finishes, and its message is queued, before the next one starts.

When the program quits, spool restores the terminal right away and then waits for the functions that are still running. Commands that had not started yet are dropped (their `data` is still freed). A long function can check `spool_cancelled()` now and then and return early:

```c
static spool_msg crunch(void *data) {
    long i;
    for (i = 0; i < 1000000000L; i++) {
        if (i % 100000 == 0 && spool_cancelled()) break;
        /* ... */
    }
    return spool_user_int(MSG_CRUNCHED, i);
}
```

Define `SPOOL_NO_THREADS` before including `spool.h` to run every command on the main thread instead, in order, before the next message is handled. The headless backend always works that way, so tests stay predictable.

### Drawing

`view` receives a `spool_frame`, a clipping rectangle over the screen:

```c
spool_style title = SPOOL_STYLE_DEFAULT;
title.fg = SPOOL_RGB(255, 175, 0);
title.attrs = SPOOL_BOLD | SPOOL_UNDERLINE;

spool_print_styled(f, 2, 1, title, "Hello");
spool_printf(f, 2, 3, "%d items", count);

spool_rect area = spool_rect_inset(spool_frame_rect(f), 1);
spool_frame inner = spool_frame_sub(f, area);  /* drawing here is clipped to area */
spool_fill(&inner, spool_frame_rect(&inner), background_style);
```

Control characters (ESC included) are dropped from printed text, so displayed data can't inject escape sequences.

### Layout

Screens are built by cutting rectangles. Each `spool_cut_*` call takes a piece off one side of an area and leaves the rest, `spool_box` draws a border and returns the space inside it, and `spool_text` wraps and aligns a paragraph:

```c
static void view(const Model *m, spool_frame *f) {
    spool_rect r = spool_frame_rect(f);
    spool_rect header = spool_cut_top(&r, 1);
    spool_rect side   = spool_cut_left(&r, spool_pct(r.w, 30));

    spool_text(f, header, title_style, SPOOL_ALIGN_CENTER, "My app");
    spool_rect list = spool_box(f, side, SPOOL_BORDER_ROUNDED, border_style, "Files");
    spool_rect body = spool_box(f, r, SPOOL_BORDER_SINGLE, border_style, m->name);
    spool_text(f, spool_rect_pad(body, 0, 1, 0, 1), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT, m->text);
    /* ... draw the file list into `list` ... */
}
```

Sizes that don't fit are clamped rather than treated as errors, so the same code works in a tiny terminal. `spool_split_rows`/`spool_split_cols` divide an area into equal parts, and `spool_rect_center` places a dialog. `examples/layout.c` puts all of it together.

### Components

spool ships a text input, a list, a scrollable viewport, a spinner and a progress bar. Each one is a struct that lives in your model. Your `update` forwards messages to the component that has the focus, and your `view` draws it wherever the layout says:

```c
typedef struct {
    char name[64];
    spool_input name_in;
    spool_list files;
    spool_spinner busy;
} Model;

static spool_cmd update(Model *m, spool_msg msg) {
    if (msg.type == SPOOL_MSG_KEY && msg.key.code == SPOOL_KEY_ESC) return spool_quit();
    if (spool_input_update(&m->name_in, msg)) return SPOOL_NONE; /* the field used it */
    spool_list_update(&m->files, msg);
    return spool_spinner_update(&m->busy, msg);
}

static void view(const Model *m, spool_frame *f) {
    spool_rect r = spool_frame_rect(f);
    spool_style highlight = SPOOL_STYLE_DEFAULT;
    highlight.attrs = SPOOL_REVERSE;
    spool_input_view(&m->name_in, f, spool_cut_top(&r, 1), SPOOL_STYLE_DEFAULT);
    spool_spinner_view(&m->busy, f, 0, r.y, SPOOL_STYLE_DEFAULT);
    spool_list_view(&m->files, f, spool_rect_pad(r, 0, 0, 0, 2), SPOOL_STYLE_DEFAULT, highlight);
}
```

None of them allocate. The input edits a buffer you pass in (`spool_input_make(m->name, sizeof m->name)`) and only takes keys while `focused` is set; the list and viewport point at strings you own. Tell each one its size when the layout changes (`spool_input_set_width`, `spool_list_set_height`, `spool_viewport_set_size`) so scrolling behaves. `spool_progress(f, r, 0.42, filled, empty, SPOOL_PROGRESS_PERCENT)` is a plain drawing call with no state. `examples/form.c` uses all of them together.

### Mouse

The mouse is off until you ask for it, because while a program reports clicks the terminal can't select text (most terminals let you hold Shift to select anyway). Turn it on with a command, usually from `SPOOL_MSG_INIT`:

```c
case SPOOL_MSG_INIT:
    return spool_mouse(SPOOL_MOUSE_CLICKS); /* or SPOOL_MOUSE_DRAG, SPOOL_MOUSE_ALL, SPOOL_MOUSE_OFF */
```

Mouse messages carry the cell (`msg.mouse.x`, `msg.mouse.y`, from 0 like everything else), the button (`SPOOL_MOUSE_LEFT`, `SPOOL_MOUSE_RIGHT`, `SPOOL_MOUSE_MIDDLE`, `SPOOL_MOUSE_WHEEL_UP`, `SPOOL_MOUSE_WHEEL_DOWN`), the action (`SPOOL_MOUSE_PRESS`, `SPOOL_MOUSE_RELEASE`, `SPOOL_MOUSE_MOTION`) and the modifiers. `spool_rect_contains(r, x, y)` tells you whether a click landed in an area.

The input, list and viewport each have a mouse helper. Since a component doesn't remember where it was drawn, pass the same rect you give its view function. The helper returns 1 when the event was meant for it, which is a good moment to move the focus:

```c
if (msg.type == SPOOL_MSG_MOUSE) {
    if (spool_input_mouse(&m->name_in, name_rect, msg)) m->name_in.focused = 1;
    spool_list_mouse(&m->files, files_rect, msg);  /* click selects, wheel moves */
}
```

Mouse reporting is always switched off when the program exits, crashes or is suspended, and switched back on when it resumes.

## Testing your program

```c
Model m = {0};
spool_program p = SPOOL_PROGRAM(&m, update, view);
spool_headless *h = spool_headless_new(&p, 40, 10);

spool_headless_send(h, spool_key_msg(SPOOL_KEY_UP, 0));
spool_headless_advance(h, 1000);               /* move the clock: timers fire */

char line[64];
spool_frame_line(spool_headless_frame(h), 0, line, sizeof line);
assert(strcmp(line, "Count: 1") == 0);
spool_headless_free(h);
```

## Building the examples and tests

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/demo        # also: counter, stopwatch, showcase, layout, form, jobs
```

On GCC and Clang the tests are built with AddressSanitizer and UndefinedBehaviorSanitizer. CI runs on Linux, macOS and Windows.

## Notes

- In the file that defines `SPOOL_IMPLEMENTATION`, include `spool.h` before any other header, since it enables the POSIX features it needs.
- Override the allocator by defining `SPOOL_MALLOC`, `SPOOL_REALLOC` and `SPOOL_FREE` before including.
- In raw mode Ctrl+Z arrives as a key (`'z'` + `SPOOL_MOD_CTRL`). A `SIGTSTP` sent from outside (`kill -TSTP`) suspends cleanly and the screen is repainted on resume.
- Requires Windows 10 or newer (virtual terminal sequences in the console).

## Roadmap

1. ~~Core: terminal, input, event loop, diff renderer, commands, timers~~ (0.1)
2. ~~Layout: cutting and splitting areas, borders, padding, wrapped and aligned text~~ (0.2)
3. ~~Components: text input, list, spinner, progress bar, scrollable viewport~~ (0.3)
4. ~~Asynchronous commands on background threads (same API)~~ (0.4)
5. ~~Mouse support~~ (0.5)

## License

MIT. See [LICENSE](LICENSE) or the end of `spool.h`.
