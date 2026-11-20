# spool

**Terminal user interfaces in C, the Elm way.** spool is a single-header C99 library for building TUIs on Linux, macOS and Windows 10+, inspired by Go's [Bubble Tea](https://github.com/charmbracelet/bubbletea).

You describe your program as a **model**, an **update** function that reacts to messages, and a **view** function that draws the model. spool owns the terminal, the event loop and an efficient cell-based renderer.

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
cc -std=c99 counter.c -o counter && ./counter
```

## Features

- **One file, no dependencies.** Drop `spool.h` into your project. It needs only libc and the OS.
- **Portable.** POSIX terminals (Linux, macOS, BSD) and the Windows 10+ console, from the same code.
- **Cell-based diff renderer.** Only the cells that changed are sent to the terminal, wrapped in synchronized output so frames never flicker.
- **Type-safe callbacks.** Write `update` and `view` with your real model type. `SPOOL_DEFINE` generates the `void *` glue, and the compiler checks the signatures.
- **No memory juggling.** `view` draws into a frame owned by spool, so there is nothing to free.
- **Unicode-aware.** UTF-8 everywhere, wide characters (CJK, emoji) and combining marks.
- **Colors that adapt.** 16, 256 or 24-bit colors, detected from the environment and downgraded automatically. `NO_COLOR` is respected.
- **Safe terminal handling.** The terminal is restored on normal exit, on signals (`SIGTERM`, `SIGINT`, crashes, best effort), after suspend/resume, and when a Windows console is closed.
- **Testable.** A headless backend runs your program in memory, so you can unit-test `update` and `view` without a terminal.
- **C++ friendly.** The header compiles as C++ too.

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

Ordinary keys arrive as their Unicode code point (`'q'`, `0xE9`). Special keys use constants (`SPOOL_KEY_UP`, `SPOOL_KEY_ENTER`, `SPOOL_KEY_F1`, ...). Modifiers come in `msg.key.mods` (`SPOOL_MOD_CTRL`, `SPOOL_MOD_ALT`, `SPOOL_MOD_SHIFT`). Ctrl+C is a key like any other (`'c'` + `SPOOL_MOD_CTRL`), so your program decides what it does.

### Commands

`update` returns a command, which is work for spool to do next:

```c
return SPOOL_NONE;                        /* nothing */
return spool_quit();                      /* exit the program */
return spool_tick(1000, MY_TIMER);        /* SPOOL_MSG_TICK in 1 s (fires once) */
return spool_cmd_fn(load_file, path, free); /* run a function, deliver its message */
return spool_batch(2, cmd_a, cmd_b);      /* several commands, in order */
```

A command function returns a message, often one of your own:

```c
enum { MSG_FILE_LOADED = 1 };

static spool_msg load_file(void *path) {
    char *text = read_whole_file(path);
    return spool_user_msg(MSG_FILE_LOADED, text, free);
}
```

**Ownership rule.** Once a user message reaches `update`, its pointer is yours. If it is never delivered (for example, the program quit first), spool calls the `free_fn` you passed. The same applies to a command's `data`: spool frees it after the command runs, or if it never runs. Nothing leaks silently.

> In this version commands run synchronously in the event loop. The API is designed so that a future version can run them on a background thread without changing your code.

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

Control characters (including ESC) in printed text are dropped, so data you display can never inject escape sequences into the terminal.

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
./build/counter     # also: ./build/stopwatch, ./build/showcase
```

On GCC and Clang the tests are built with AddressSanitizer and UndefinedBehaviorSanitizer. CI runs on Linux, macOS and Windows.

## Notes

- In the file that defines `SPOOL_IMPLEMENTATION`, include `spool.h` **before any other header**: it enables the POSIX features it needs.
- Override the allocator by defining `SPOOL_MALLOC`, `SPOOL_REALLOC` and `SPOOL_FREE` before including.
- In raw mode Ctrl+Z arrives as a key (`'z'` + `SPOOL_MOD_CTRL`). A `SIGTSTP` sent from outside (`kill -TSTP`) suspends cleanly and the screen is repainted on resume.
- Requires Windows 10 or newer (virtual terminal sequences in the console).

## Roadmap

1. ~~Core: terminal, input, event loop, diff renderer, commands, timers~~ (this release)
2. Styles and layout: borders, padding, alignment, splitting areas
3. Components: text input, list, spinner, progress bar, scrollable viewport
4. Asynchronous commands on background threads (same API)
5. Mouse support

## License

MIT. See [LICENSE](LICENSE) or the end of `spool.h`.
