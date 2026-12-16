/* Compiles spool.h as C++ to keep the extern "C" promise honest. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"
struct Model { int count; };
static spool_msg job(void *) { return spool_user_int(1, spool_cancelled()); }
static spool_cmd update(Model *m, spool_msg msg) {
    if (msg.type == SPOOL_MSG_KEY && msg.key.code == 'q') return spool_quit();
    if (msg.type == SPOOL_MSG_MOUSE && spool_rect_contains(spool_rect(), msg.mouse.x, msg.mouse.y)) return SPOOL_NONE;
    if (msg.type == SPOOL_MSG_INIT) {
        m->count++;
        return spool_sequence(3, spool_cmd_fn(job, NULL, NULL), spool_batch(1, spool_cmd_fn(job, NULL, NULL)),
                              spool_mouse(SPOOL_MOUSE_DRAG));
    }
    return SPOOL_NONE;
}
static void view(const Model *m, spool_frame *f) {
    spool_style s = SPOOL_STYLE_DEFAULT; s.fg = SPOOL_RGB(1,2,3);
    spool_printf(f, 0, 0, "%d", m->count); spool_print_styled(f, 0, 1, s, "x");
    spool_rect r = spool_frame_rect(f);
    spool_rect bottom = spool_cut_bottom(&r, 1);
    spool_rect inner = spool_box(f, bottom, SPOOL_BORDER_ROUNDED, s, "t");
    spool_text(f, inner, s, SPOOL_ALIGN_CENTER, "y");
    static char buf[8] = "ab";
    static const char *const items[] = {"one", "two"};
    spool_input in = spool_input_make(buf, sizeof buf);
    spool_list l = spool_list_make(items, 2);
    spool_viewport v = spool_viewport_make("text");
    spool_spinner sp = spool_spinner_make(1, SPOOL_SPINNER_LINE);
    spool_input_update(&in, spool_key_msg('c', 0));
    spool_list_update(&l, spool_key_msg(SPOOL_KEY_DOWN, 0));
    spool_viewport_update(&v, spool_key_msg(SPOOL_KEY_DOWN, 0));
    spool_spinner_update(&sp, spool_key_msg('x', 0));
    spool_input_view(&in, f, bottom, s);
    spool_list_view(&l, f, bottom, s, s);
    spool_viewport_view(&v, f, bottom, s);
    spool_spinner_view(&sp, f, 0, 1, s);
    spool_progress(f, bottom, 0.5, s, s, SPOOL_PROGRESS_PERCENT);
    spool_msg click = spool_mouse_msg(0, 0, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_PRESS, 0);
    spool_input_mouse(&in, bottom, click);
    spool_list_mouse(&l, bottom, click);
    spool_viewport_mouse(&v, bottom, click);
}
SPOOL_DEFINE(Model, update, view)
int main() {
    Model m = {0};
    spool_program p = SPOOL_PROGRAM(&m, update, view);
    spool_headless *h = spool_headless_new(&p, 10, 2);
    char line[16];
    spool_frame_line(spool_headless_frame(h), 0, line, sizeof line);
    int ok = line[0] == '1' && spool_headless_mouse(h) == SPOOL_MOUSE_DRAG;
    spool_headless_free(h);
    return ok ? 0 : 1;
}
