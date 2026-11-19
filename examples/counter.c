/* counter.c - the smallest useful spool program.
 *
 * Up/Down (or k/j) change the number; q or Ctrl+C quits. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"

/* 1. The model: everything your program knows. */
typedef struct {
    int count;
} Model;

/* 2. update: react to a message by changing the model. Return a command
 *    (work for spool to do next) or SPOOL_NONE. */
static spool_cmd update(Model *m, spool_msg msg) {
    if (msg.type != SPOOL_MSG_KEY) return SPOOL_NONE;

    if (msg.key.code == 'c' && (msg.key.mods & SPOOL_MOD_CTRL)) return spool_quit();
    switch (msg.key.code) {
    case SPOOL_KEY_UP:
    case 'k':
        m->count++;
        break;
    case SPOOL_KEY_DOWN:
    case 'j':
        m->count--;
        break;
    case 'q':
        return spool_quit();
    }
    return SPOOL_NONE;
}

/* 3. view: draw the model. Called again whenever the model may have
 *    changed; spool only sends the cells that actually differ. */
static void view(const Model *m, spool_frame *f) {
    spool_style title = SPOOL_STYLE_DEFAULT, hint = SPOOL_STYLE_DEFAULT;
    title.fg = SPOOL_RGB(255, 175, 0);
    title.attrs = SPOOL_BOLD;
    hint.attrs = SPOOL_DIM;

    spool_print_styled(f, 2, 1, title, "spool counter");
    spool_printf(f, 2, 3, "Count: %d", m->count);
    spool_print_styled(f, 2, 5, hint, "up/down: change   q: quit");
}

SPOOL_DEFINE(Model, update, view)

int main(void) {
    Model model = {0};
    int rc = SPOOL_RUN(&model, update, view);
    if (rc != SPOOL_OK) fprintf(stderr, "spool_run failed (%d): is this a terminal?\n", rc);
    return rc;
}
