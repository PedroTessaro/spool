/* form.c - every component in one screen: two text fields, a list, a
 * scrollable help panel, and a fake "save" job shown with a spinner and a
 * progress bar.
 *
 *   Tab / Shift+Tab  move focus     Enter  save
 *   Esc / Ctrl+C     quit
 *
 * The mouse works too: click a field or a plan, scroll the help with the
 * wheel. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"

enum { TICK_SPINNER = 1, TICK_JOB = 2 };
enum { FOCUS_NAME, FOCUS_PASSWORD, FOCUS_PLAN, FOCUS_HELP, FOCUS_COUNT };

static const char *const plans[] = {"Free", "Pro", "Team", "Enterprise"};

static const char *const help_text =
    "This form is built only from spool components.\n\n"
    "The two fields are spool_input: they edit a buffer that lives in the "
    "model, so nothing is allocated. Try Left/Right, Home/End, Ctrl+W and "
    "Ctrl+U while typing.\n\n"
    "The plan picker is a spool_list and this panel is a spool_viewport. "
    "Neither copies its text; they point at strings owned by the program.\n\n"
    "With the mouse, click a field to type in it, click a plan to pick it, "
    "and use the wheel over the plans or over this panel.\n\n"
    "Pressing Enter starts a pretend job. Its progress arrives through "
    "spool_tick, the same way the spinner animates, so the interface never "
    "blocks while it runs.\n\n"
    "Resize the terminal: the layout is computed from the screen size, and "
    "this text wraps to fit.";

typedef struct {
    char name[48];
    char password[48];
    spool_input name_in, password_in;
    spool_list plan;
    spool_viewport help;
    spool_spinner spinner;
    int focus;
    int width, height;
    double progress; /* < 0 when no job is running */
    char status[96];
} Model;

/* Where everything goes. Both update (to size the list and the viewport) and
 * view (to draw) call this, so they always agree. */
typedef struct {
    spool_rect title, name, password, plan, help, status;
} Layout;

static Layout layout(int w, int h) {
    Layout l;
    spool_rect r = {0, 0, 0, 0}, left;
    r.w = w;
    r.h = h;
    l.title = spool_cut_top(&r, 1);
    l.status = spool_cut_bottom(&r, 1);
    r = spool_rect_pad(r, 1, 1, 0, 1);
    left = spool_cut_left(&r, spool_pct(r.w, 45));
    l.name = spool_cut_top(&left, 3);
    l.password = spool_cut_top(&left, 3);
    l.plan = left;
    l.help = spool_rect_pad(r, 0, 0, 0, 1);
    return l;
}

/* The area inside a panel: its border plus one column of padding on each
 * side. view draws there and update hit-tests clicks against the same rect. */
static spool_rect inside(spool_rect panel) { return spool_rect_pad(panel, 1, 2, 1, 2); }

/* Gives the focus to component `to`, keeping the text fields in sync. */
static void focus(Model *m, int to) {
    m->focus = (to + FOCUS_COUNT) % FOCUS_COUNT;
    m->name_in.focused = m->focus == FOCUS_NAME;
    m->password_in.focused = m->focus == FOCUS_PASSWORD;
}

static spool_cmd start_job(Model *m) {
    if (m->progress >= 0) return SPOOL_NONE; /* already running */
    if (m->name_in.len == 0) {
        snprintf(m->status, sizeof m->status, "Type a name first.");
        focus(m, FOCUS_NAME);
        return SPOOL_NONE;
    }
    m->progress = 0;
    snprintf(m->status, sizeof m->status, "Saving...");
    return spool_batch(2, spool_spinner_start(&m->spinner), spool_tick(60, TICK_JOB));
}

static spool_cmd update(Model *m, spool_msg msg) {
    switch (msg.type) {
    case SPOOL_MSG_INIT:
        return spool_mouse(SPOOL_MOUSE_CLICKS);
    case SPOOL_MSG_MOUSE: {
        /* Each helper says whether the event was for it; the first one that
         * takes it also gets the focus. */
        Layout l = layout(m->width, m->height);
        if (spool_input_mouse(&m->name_in, inside(l.name), msg)) focus(m, FOCUS_NAME);
        else if (spool_input_mouse(&m->password_in, inside(l.password), msg)) focus(m, FOCUS_PASSWORD);
        else if (spool_list_mouse(&m->plan, inside(l.plan), msg)) focus(m, FOCUS_PLAN);
        else if (spool_viewport_mouse(&m->help, inside(l.help), msg)) focus(m, FOCUS_HELP);
        else if (msg.mouse.action == SPOOL_MOUSE_PRESS && spool_rect_contains(l.help, msg.mouse.x, msg.mouse.y))
            focus(m, FOCUS_HELP);
        return SPOOL_NONE;
    }
    case SPOOL_MSG_RESIZE: {
        Layout l;
        m->width = msg.size.width;
        m->height = msg.size.height;
        l = layout(m->width, m->height);
        spool_input_set_width(&m->name_in, inside(l.name).w);
        spool_input_set_width(&m->password_in, inside(l.password).w);
        spool_list_set_height(&m->plan, inside(l.plan).h);
        spool_viewport_set_size(&m->help, inside(l.help).w, inside(l.help).h);
        return SPOOL_NONE;
    }
    case SPOOL_MSG_TICK:
        if (msg.tick.kind == TICK_JOB && m->progress >= 0) {
            m->progress += 0.04;
            if (m->progress < 1.0) return spool_tick(60, TICK_JOB);
            m->progress = -1;
            spool_spinner_stop(&m->spinner);
            snprintf(m->status, sizeof m->status, "Saved %s on the %s plan.", m->name,
                     plans[m->plan.selected]);
            return SPOOL_NONE;
        }
        return spool_spinner_update(&m->spinner, msg);
    case SPOOL_MSG_KEY:
        if (msg.key.code == SPOOL_KEY_ESC || (msg.key.code == 'c' && (msg.key.mods & SPOOL_MOD_CTRL)))
            return spool_quit();
        if (msg.key.code == SPOOL_KEY_TAB) {
            focus(m, m->focus + ((msg.key.mods & SPOOL_MOD_SHIFT) ? -1 : 1));
            return SPOOL_NONE;
        }
        if (msg.key.code == SPOOL_KEY_ENTER) return start_job(m);
        /* Everything else goes to whichever component has the focus. */
        switch (m->focus) {
        case FOCUS_NAME: spool_input_update(&m->name_in, msg); break;
        case FOCUS_PASSWORD: spool_input_update(&m->password_in, msg); break;
        case FOCUS_PLAN: spool_list_update(&m->plan, msg); break;
        case FOCUS_HELP: spool_viewport_update(&m->help, msg); break;
        }
        return SPOOL_NONE;
    default:
        return SPOOL_NONE;
    }
}

/* A box whose border lights up when the component inside has the focus. */
static spool_rect panel(spool_frame *f, spool_rect r, const char *title, int focused) {
    spool_style s = SPOOL_STYLE_DEFAULT;
    s.fg = focused ? SPOOL_CYAN : SPOOL_INDEX(8);
    return spool_box(f, r, focused ? SPOOL_BORDER_ROUNDED : SPOOL_BORDER_SINGLE, s, title);
}

static void view(const Model *m, spool_frame *f) {
    Layout l = layout(m->width, m->height);
    spool_style title = SPOOL_STYLE_DEFAULT, selected = SPOOL_STYLE_DEFAULT;
    spool_style dim = SPOOL_STYLE_DEFAULT, bar = SPOOL_STYLE_DEFAULT, track = SPOOL_STYLE_DEFAULT;
    spool_rect status = l.status;
    char pct[32];

    title.attrs = SPOOL_BOLD;
    spool_text(f, l.title, title, SPOOL_ALIGN_CENTER, "Create account");

    panel(f, l.name, "Name", m->focus == FOCUS_NAME);
    spool_input_view(&m->name_in, f, inside(l.name), SPOOL_STYLE_DEFAULT);
    panel(f, l.password, "Password", m->focus == FOCUS_PASSWORD);
    spool_input_view(&m->password_in, f, inside(l.password), SPOOL_STYLE_DEFAULT);

    selected.attrs = SPOOL_REVERSE;
    if (m->focus == FOCUS_PLAN) selected.fg = SPOOL_CYAN;
    panel(f, l.plan, "Plan", m->focus == FOCUS_PLAN);
    spool_list_view(&m->plan, f, inside(l.plan), SPOOL_STYLE_DEFAULT, selected);

    snprintf(pct, sizeof pct, "Help %d%%", (int)(spool_viewport_percent(&m->help) * 100));
    panel(f, l.help, pct, m->focus == FOCUS_HELP);
    spool_viewport_view(&m->help, f, inside(l.help), SPOOL_STYLE_DEFAULT);

    /* Status line: spinner and progress while saving, a message otherwise. */
    dim.attrs = SPOOL_DIM;
    if (m->progress >= 0) {
        spool_rect spin = spool_cut_left(&status, 2);
        spool_spinner_view(&m->spinner, f, spin.x, spin.y, title);
        bar.fg = SPOOL_GREEN;
        track.bg = SPOOL_INDEX(8);
        spool_progress(f, spool_cut_left(&status, spool_pct(status.w, 50)), m->progress, bar, track,
                       SPOOL_PROGRESS_PERCENT);
        spool_print_styled(f, status.x + 1, status.y, dim, m->status);
    } else {
        spool_print_styled(f, status.x + 1, status.y, dim, m->status);
    }
}

SPOOL_DEFINE(Model, update, view)

int main(void) {
    Model m;
    memset(&m, 0, sizeof m);
    m.name_in = spool_input_make(m.name, sizeof m.name);
    m.name_in.placeholder = "your name";
    m.password_in = spool_input_make(m.password, sizeof m.password);
    m.password_in.placeholder = "at least 8 characters";
    m.password_in.mask = '*';
    m.plan = spool_list_make(plans, 4);
    m.help = spool_viewport_make(help_text);
    m.spinner = spool_spinner_make(TICK_SPINNER, SPOOL_SPINNER_DOTS);
    m.progress = -1;
    snprintf(m.status, sizeof m.status, "Tab or a click moves between fields. Enter saves. Esc quits.");
    focus(&m, FOCUS_NAME);
    return SPOOL_RUN(&m, update, view);
}
