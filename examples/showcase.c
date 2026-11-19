/* showcase.c - a tour of what spool can draw: colors, attributes, wide
 * characters and clipped sub-frames. Resize the terminal to see it adapt.
 * q quits. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"

typedef struct {
    int width, height;
    int keys;            /* keys pressed so far */
    char last_key[32];
} Model;

static void describe_key(spool_key k, char *out, size_t cap) {
    const char *name = NULL;
    switch (k.code) {
    case SPOOL_KEY_UP: name = "Up"; break;
    case SPOOL_KEY_DOWN: name = "Down"; break;
    case SPOOL_KEY_LEFT: name = "Left"; break;
    case SPOOL_KEY_RIGHT: name = "Right"; break;
    case SPOOL_KEY_ENTER: name = "Enter"; break;
    case SPOOL_KEY_ESC: name = "Esc"; break;
    case SPOOL_KEY_TAB: name = "Tab"; break;
    case SPOOL_KEY_BACKSPACE: name = "Backspace"; break;
    default: break;
    }
    if (name) {
        snprintf(out, cap, "%s%s%s", (k.mods & SPOOL_MOD_CTRL) ? "Ctrl+" : "",
                 (k.mods & SPOOL_MOD_ALT) ? "Alt+" : "", name);
    } else if (k.code < 0x110000) {
        char utf8[5] = {0};
        spool_utf8_encode(k.code, utf8);
        snprintf(out, cap, "%s%s%s", (k.mods & SPOOL_MOD_CTRL) ? "Ctrl+" : "",
                 (k.mods & SPOOL_MOD_ALT) ? "Alt+" : "", utf8);
    } else {
        snprintf(out, cap, "key %lu", (unsigned long)k.code);
    }
}

static spool_cmd update(Model *m, spool_msg msg) {
    switch (msg.type) {
    case SPOOL_MSG_KEY:
        if (msg.key.code == 'q' || (msg.key.code == 'c' && (msg.key.mods & SPOOL_MOD_CTRL)))
            return spool_quit();
        m->keys++;
        describe_key(msg.key, m->last_key, sizeof m->last_key);
        break;
    case SPOOL_MSG_RESIZE:
        m->width = msg.size.width;
        m->height = msg.size.height;
        break;
    default:
        break;
    }
    return SPOOL_NONE;
}

/* A simple box border. (Phase 2 of spool will provide spool_box.) */
static void draw_box(spool_frame *f, spool_rect r, spool_style s) {
    int x, y;
    if (r.w < 2 || r.h < 2) return;
    for (x = 1; x < r.w - 1; x++) {
        spool_print_styled(f, r.x + x, r.y, s, "\xE2\x94\x80");           /* ─ */
        spool_print_styled(f, r.x + x, r.y + r.h - 1, s, "\xE2\x94\x80");
    }
    for (y = 1; y < r.h - 1; y++) {
        spool_print_styled(f, r.x, r.y + y, s, "\xE2\x94\x82");           /* │ */
        spool_print_styled(f, r.x + r.w - 1, r.y + y, s, "\xE2\x94\x82");
    }
    spool_print_styled(f, r.x, r.y, s, "\xE2\x95\xAD");                   /* ╭ */
    spool_print_styled(f, r.x + r.w - 1, r.y, s, "\xE2\x95\xAE");         /* ╮ */
    spool_print_styled(f, r.x, r.y + r.h - 1, s, "\xE2\x95\xB0");         /* ╰ */
    spool_print_styled(f, r.x + r.w - 1, r.y + r.h - 1, s, "\xE2\x95\xAF"); /* ╯ */
}

static void view(const Model *m, spool_frame *f) {
    spool_style s = SPOOL_STYLE_DEFAULT;
    spool_rect area = spool_frame_rect(f), box;
    spool_frame inner;
    int i, y = 1;

    s.attrs = SPOOL_BOLD;
    s.fg = SPOOL_RGB(255, 175, 0);
    spool_print_styled(f, 2, y, s, "spool showcase");
    spool_printf(f, 20, y, "%dx%d", m->width, m->height);
    y += 2;

    /* The 16 ANSI colors as backgrounds. */
    for (i = 0; i < 16; i++) {
        s = SPOOL_STYLE_DEFAULT;
        s.bg = SPOOL_INDEX(i);
        spool_print_styled(f, 2 + i * 3, y, s, "   ");
    }
    y++;
    /* A truecolor gradient (downgraded automatically on 256/16-color terminals). */
    for (i = 0; i < 48; i++) {
        s = SPOOL_STYLE_DEFAULT;
        s.bg = SPOOL_RGB(255 - i * 5, 80 + i * 3, 40 + i * 4);
        spool_print_styled(f, 2 + i, y, s, " ");
    }
    y += 2;

    /* Attributes. */
    s = SPOOL_STYLE_DEFAULT;
    s.attrs = SPOOL_BOLD;      spool_print_styled(f, 2, y, s, "bold");
    s.attrs = SPOOL_DIM;       spool_print_styled(f, 8, y, s, "dim");
    s.attrs = SPOOL_ITALIC;    spool_print_styled(f, 13, y, s, "italic");
    s.attrs = SPOOL_UNDERLINE; spool_print_styled(f, 21, y, s, "underline");
    s.attrs = SPOOL_REVERSE;   spool_print_styled(f, 32, y, s, "reverse");
    y += 2;

    /* Wide characters take two cells; combining marks take none. */
    spool_print(f, 2, y, "Wide: \xE4\xBD\xA0\xE5\xA5\xBD \xF0\x9F\x8E\x89  combining: e\xCC\x81");
    y += 2;

    /* A sub-frame: text drawn inside is clipped to the box. */
    box.x = 2;
    box.y = y;
    box.w = area.w - 4 < 40 ? area.w - 4 : 40;
    box.h = 5;
    s = SPOOL_STYLE_DEFAULT;
    s.fg = SPOOL_CYAN;
    draw_box(f, box, s);
    inner = spool_frame_sub(f, spool_rect_inset(box, 1));
    spool_print(&inner, 1, 0, "This text lives in a sub-frame and is clipped at the border, no matter how long it gets.");
    spool_printf(&inner, 1, 1, "Keys pressed: %d", m->keys);
    spool_printf(&inner, 1, 2, "Last key: %s", m->keys ? m->last_key : "-");

    s = SPOOL_STYLE_DEFAULT;
    s.attrs = SPOOL_DIM;
    spool_print_styled(f, 2, y + 6, s, "press keys to inspect them   q: quit");
}

SPOOL_DEFINE(Model, update, view)

int main(void) {
    Model model;
    memset(&model, 0, sizeof model);
    return SPOOL_RUN(&model, update, view);
}
