/* layout.c - a small "app" built from spool's layout pieces: a header, a
 * sidebar with a list, a content panel with wrapped text, a status bar and a
 * help window drawn on top.
 *
 *   up/down  pick a section      a  cycle text alignment
 *   b        cycle border style  ?  toggle help
 *   q        quit */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"

typedef struct {
    const char *title;
    const char *body;
} Section;

static const Section sections[] = {
    {"Model", "The model is a plain C struct that holds the whole state of your "
              "program. spool never looks inside it; it only passes a pointer to "
              "your update and view functions."},
    {"Update", "update receives every message (keys, resizes, timers, your own "
               "messages) and changes the model. It can return a command: work "
               "for spool to do next, such as quitting or starting a timer."},
    {"View", "view draws the model into a frame. It runs after every change, "
             "and spool sends only the cells that differ from the last frame, "
             "so redrawing everything each time is cheap."},
    {"Layout", "Areas are cut from rectangles: take a row off the top for a "
               "header, a column off the left for a sidebar, and whatever is "
               "left is the content. Boxes draw a border and return the space "
               "inside it.\n\nResize the terminal to watch the text reflow."},
};
#define SECTION_COUNT ((int)(sizeof sections / sizeof sections[0]))

static const char *const align_names[] = {"left", "center", "right"};
static const char *const border_names[] = {"single", "rounded", "double", "thick", "ascii"};

typedef struct {
    int selected;
    int align;  /* spool_align */
    int border; /* spool_border */
    int help;
} Model;

static spool_cmd update(Model *m, spool_msg msg) {
    if (msg.type != SPOOL_MSG_KEY) return SPOOL_NONE;
    if (msg.key.code == 'q' || (msg.key.code == 'c' && (msg.key.mods & SPOOL_MOD_CTRL)))
        return spool_quit();
    if (m->help) {
        /* Any key closes the help window. */
        m->help = 0;
        return SPOOL_NONE;
    }
    switch (msg.key.code) {
    case SPOOL_KEY_UP: if (m->selected > 0) m->selected--; break;
    case SPOOL_KEY_DOWN: if (m->selected < SECTION_COUNT - 1) m->selected++; break;
    case 'a': m->align = (m->align + 1) % 3; break;
    case 'b': m->border = (m->border + 1) % 5; break;
    case '?': m->help = 1; break;
    default: break;
    }
    return SPOOL_NONE;
}

static void draw_sidebar(const Model *m, spool_frame *f, spool_rect r, spool_border b) {
    spool_style frame_style = SPOOL_STYLE_DEFAULT;
    spool_rect list;
    int i;
    frame_style.fg = SPOOL_INDEX(8);
    list = spool_rect_pad(spool_box(f, r, b, frame_style, "Sections"), 0, 1, 0, 1);
    for (i = 0; i < SECTION_COUNT; i++) {
        spool_rect row = spool_cut_top(&list, 1);
        spool_style s = SPOOL_STYLE_DEFAULT;
        if (i == m->selected) {
            s.attrs = SPOOL_REVERSE;
            spool_fill(f, row, s);
        }
        /* spool_text clips to the row, so long titles never hit the border. */
        spool_text(f, spool_rect_pad(row, 0, 0, 0, 1), s, SPOOL_ALIGN_LEFT, sections[i].title);
    }
}

static void draw_content(const Model *m, spool_frame *f, spool_rect r, spool_border b) {
    spool_style frame_style = SPOOL_STYLE_DEFAULT, text_style = SPOOL_STYLE_DEFAULT;
    const Section *sec = &sections[m->selected];
    spool_rect inner;
    int needed;
    frame_style.fg = SPOOL_CYAN;
    inner = spool_rect_pad(spool_box(f, r, b, frame_style, sec->title), 1, 2, 0, 2);
    needed = spool_text(f, inner, text_style, (spool_align)m->align, sec->body);
    if (needed > inner.h && inner.h > 0) {
        /* Tell the reader the panel is too small instead of cutting silently. */
        spool_style dim = SPOOL_STYLE_DEFAULT;
        dim.attrs = SPOOL_DIM;
        spool_print_styled(f, inner.x, inner.y + inner.h - 1, dim, "(more...)");
    }
}

static void draw_help(spool_frame *f, spool_rect screen) {
    static const char *const text =
        "up/down  pick a section\n"
        "a        cycle alignment\n"
        "b        cycle border\n"
        "q        quit\n"
        "\n"
        "Press any key to close.";
    spool_style s = SPOOL_STYLE_DEFAULT;
    spool_rect win = spool_rect_center(screen, spool_text_width(text) + 6, 10);
    s.fg = SPOOL_YELLOW;
    spool_fill(f, win, SPOOL_STYLE_DEFAULT); /* clear what is underneath */
    spool_text(f, spool_rect_pad(spool_box(f, win, SPOOL_BORDER_DOUBLE, s, "Help"), 1, 2, 0, 2),
               SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT, text);
}

static void view(const Model *m, spool_frame *f) {
    spool_rect screen = spool_frame_rect(f), r = screen;
    spool_rect header = spool_cut_top(&r, 1);
    spool_rect status = spool_cut_bottom(&r, 1);
    spool_rect side = spool_cut_left(&r, spool_pct(r.w, 30));
    spool_border b = (spool_border)m->border;
    spool_style bar = SPOOL_STYLE_DEFAULT;
    char info[96];

    /* Exact colors, so the bar reads the same whatever the terminal's
     * palette makes of "blue" and "white". */
    bar.bg = SPOOL_RGB(40, 70, 140);
    bar.fg = SPOOL_RGB(235, 240, 250);
    bar.attrs = SPOOL_BOLD;
    spool_fill(f, header, bar);
    spool_text(f, header, bar, SPOOL_ALIGN_CENTER, "spool layout demo");

    draw_sidebar(m, f, side, b);
    draw_content(m, f, r, b);

    bar.attrs = 0;
    spool_fill(f, status, bar);
    snprintf(info, sizeof info, " align: %s   border: %s   ?: help   q: quit",
             align_names[m->align], border_names[m->border]);
    spool_print_styled(f, status.x, status.y, bar, info);

    if (m->help) draw_help(f, screen);
}

SPOOL_DEFINE(Model, update, view)

int main(void) {
    Model model = {0, SPOOL_ALIGN_LEFT, SPOOL_BORDER_ROUNDED, 0};
    return SPOOL_RUN(&model, update, view);
}
