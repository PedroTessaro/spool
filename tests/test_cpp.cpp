/* Compiles spool.h as C++ to keep the extern "C" promise honest. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"
struct Model { int count; };
static spool_cmd update(Model *m, spool_msg msg) {
    if (msg.type == SPOOL_MSG_KEY && msg.key.code == 'q') return spool_quit();
    if (msg.type == SPOOL_MSG_INIT) m->count++;
    return SPOOL_NONE;
}
static void view(const Model *m, spool_frame *f) {
    spool_style s = SPOOL_STYLE_DEFAULT; s.fg = SPOOL_RGB(1,2,3);
    spool_printf(f, 0, 0, "%d", m->count); spool_print_styled(f, 0, 1, s, "x");
    spool_rect r = spool_frame_rect(f);
    spool_rect bottom = spool_cut_bottom(&r, 1);
    spool_rect inner = spool_box(f, bottom, SPOOL_BORDER_ROUNDED, s, "t");
    spool_text(f, inner, s, SPOOL_ALIGN_CENTER, "y");
}
SPOOL_DEFINE(Model, update, view)
int main() {
    Model m = {0};
    spool_program p = SPOOL_PROGRAM(&m, update, view);
    spool_headless *h = spool_headless_new(&p, 10, 2);
    char line[16];
    spool_frame_line(spool_headless_frame(h), 0, line, sizeof line);
    int ok = line[0] == '1'; /* INIT bumped the count once */
    spool_headless_free(h);
    return ok ? 0 : 1;
}
