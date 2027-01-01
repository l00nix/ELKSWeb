/* Exercise the real Nano-X event adapter with deterministic server events.
 * Link elks_nanox.c with unused-section elimination and Nano-X headers. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <nano-X.h>
#include "../elks_platform.h"

static GR_EVENT events[16];
static unsigned count, next, polls;

static GR_WINDOW_ID active, previous, painted;
static GR_WM_PROPS props;
static int last_width, last_height, deny_create;
static int cga_colors, ega, queried, frame_ready, bitmap_count, map_calls, destroy_calls, gc_ready;
static unsigned char bitmap_pixels[16];

int GrOpen(void) { return 0; }
void GrClose(void) {}
void GrGetScreenInfo(GR_SCREEN_INFO *info)
{
    memset(info, 0, sizeof(*info));
    info->cols = cga_colors ? 320 : 640;
    info->rows = cga_colors ? 200 : ega ? 350 : 480;
    info->ncolors = cga_colors ? cga_colors : 16;
    info->pixtype = MWPF_PALETTE;
}
GR_GC_ID GrNewGC(void) { return 1; }
void GrSetGCUseBackground(GR_GC_ID gc, GR_BOOL use) { (void)gc; assert(!use); gc_ready = 1; }
GR_WINDOW_ID GrNewWindowEx(GR_WM_PROPS flags, const char *title, GR_WINDOW_ID parent,
                          GR_COORD x, GR_COORD y, GR_SIZE w, GR_SIZE h, GR_COLOR bg)
{
    (void)title; (void)parent; (void)x; (void)y; (void)bg;
    if (deny_create) return 0;
    props = flags; last_width = w; last_height = h;
    previous = active;
    return ++active;
}
void GrDestroyWindow(GR_WINDOW_ID w)
{
    assert(w == previous && painted == active);
    ++destroy_calls;
}
void GrMapWindow(GR_WINDOW_ID w) {
    assert(w == active && gc_ready && (props & GR_WM_PROPS_NOBACKGROUND));
    queried = frame_ready = 0;
    ++map_calls;
}
void GrGetWindowInfo(GR_WINDOW_ID w, GR_WINDOW_INFO *info)
{
    memset(info, 0, sizeof(*info));
    if (w == 42) {
        info->realized = ++frame_ready == 2;
        return;
    }
    assert(w == active);
    info->parent = ++queried == 1 ? GR_ROOT_WINDOW_ID : 42;
    info->realized = 1;
}
static GR_COLOR ink;
void GrSetGCForeground(GR_GC_ID gc, GR_COLOR color)
{ (void)gc; ink = color; }
void GrFillRect(GR_DRAW_ID w, GR_GC_ID gc, GR_COORD x, GR_COORD y,
                GR_SIZE width, GR_SIZE height)
{
    (void)gc; (void)x; (void)y; (void)width; (void)height;
    assert(w == active);
    painted = w;
}
void GrBitmap(GR_DRAW_ID w, GR_GC_ID gc, GR_COORD x, GR_COORD y,
              GR_SIZE width, GR_SIZE height, GR_BITMAP *bits)
{
    int i;
    (void)gc;
    assert(w == active && y == 10 && height == 1);
    assert(x >= 0 && x + width <= (int)sizeof(bitmap_pixels));
    for (i = 0; i < width; ++i)
        if (bits[i>>4] & (0x8000U >> (i&15)))
            bitmap_pixels[x+i] = ink == GR_RGB(0,0,0) ? 0 : 7;
    ++bitmap_count;
}
void GrSetFocus(GR_WINDOW_ID w) { assert(w == active); }
void GrSelectEvents(GR_WINDOW_ID w, GR_EVENT_MASK mask)
{
    assert(w == active);
    assert(mask & GR_EVENT_MASK_CLOSE_REQ);
    assert(!!(mask & GR_EVENT_MASK_UPDATE) == !(props & GR_WM_PROPS_NODECORATE));
    if (!(props & GR_WM_PROPS_NODECORATE)) assert(queried == 3 && frame_ready == 2);
    else assert(!queried && !frame_ready);
}
void GrResizeWindow(GR_WINDOW_ID w, GR_SIZE width, GR_SIZE height)
{
    assert(w == active);
    last_width = width; last_height = height;
}

void GrCheckNextEvent(GR_EVENT *event)
{
    ++polls;
    if (next < count) *event = events[next++];
    else {
        memset(event, 0, sizeof(*event));
        event->type = GR_EVENT_TYPE_NONE;
    }
}

static GR_EVENT *push(GR_EVENT_TYPE type)
{
    GR_EVENT *event;
    assert(count < sizeof(events) / sizeof(events[0]));
    event = &events[count++];
    memset(event, 0, sizeof(*event));
    event->type = type;
    return event;
}

static void queue_reset(void)
{
    assert(next == count);
    count = next = polls = 0;
}

int main(void)
{
    GR_EVENT *event;
    struct ew_mouse_event mouse;
    const char *controls = "lrdvtgbfnwih";
    unsigned i;

    /* Cooked PC-98/ELKS bytes and modifier-bearing server events must agree.
     * Ordinary letters, Tab and Backspace must retain their meanings. */
    for (i = 0; controls[i]; ++i) {
        event = push(GR_EVENT_TYPE_KEY_DOWN);
        event->keystroke.ch = controls[i];
        event->keystroke.modifiers = MWKMOD_CTRL;
        assert(ew_getkey() == EW_CTRL(controls[i]));
        event = push(GR_EVENT_TYPE_KEY_DOWN);
        event->keystroke.ch = controls[i] - 'a' + 'A';
        event->keystroke.modifiers = MWKMOD_CTRL | MWKMOD_SHIFT;
        assert(ew_getkey() == EW_CTRL(controls[i]));
        event = push(GR_EVENT_TYPE_KEY_DOWN);
        event->keystroke.ch = EW_CTRL(controls[i]);
        assert(ew_getkey() == EW_CTRL(controls[i]));
        event = push(GR_EVENT_TYPE_KEY_DOWN);
        event->keystroke.ch = controls[i];
        assert(ew_getkey() == controls[i]);
        queue_reset();
    }

    /* Normal dispatch preserves down/up order and never overwrites an unread
     * click with a later event. */
    event = push(GR_EVENT_TYPE_BUTTON_DOWN);
    event->button.buttons = MWBUTTON_L;
    event->button.x = 12;
    event->button.y = 34;
    push(GR_EVENT_TYPE_BUTTON_UP);
    assert(ew_getkey() == EW_KEY_NONE && polls == 1);
    assert(ew_getkey() == EW_KEY_NONE && polls == 1);
    assert(ew_mouse_read(&mouse));
    assert(mouse.x == 12 && mouse.y == 34);
    assert(mouse.buttons == EW_MOUSE_LEFT && mouse.pressed == EW_MOUSE_LEFT);
    assert(!mouse.released);
    assert(ew_getkey() == EW_KEY_NONE && polls == 2);
    assert(ew_mouse_read(&mouse));
    assert(!mouse.buttons && !mouse.pressed && mouse.released == EW_MOUSE_LEFT);
    assert(!ew_mouse_read(&mouse));
    queue_reset();

    /* Entering a transfer with a pending event must not latch out Escape.
     * Both queued motion and button events are discarded, not replayed. */
    event = push(GR_EVENT_TYPE_MOUSE_POSITION);
    event->mouse.x = 45;
    assert(ew_getkey() == EW_KEY_NONE);
    event = push(GR_EVENT_TYPE_BUTTON_DOWN);
    event->button.buttons = MWBUTTON_L;
    event = push(GR_EVENT_TYPE_MOUSE_POSITION);
    event->mouse.buttons = MWBUTTON_L;
    push(GR_EVENT_TYPE_BUTTON_UP);
    event = push(GR_EVENT_TYPE_KEY_DOWN);
    event->keystroke.ch = 27;
    assert(ew_nanox_progress_key() == EW_KEY_ESC);
    assert(next == count && !ew_mouse_read(&mouse));
    assert(!ew_platform_closed());
    queue_reset();

    /* Exposure survives transfer polling and is acknowledged once. */
    push(GR_EVENT_TYPE_MOUSE_POSITION);
    push(GR_EVENT_TYPE_EXPOSURE);
    assert(ew_nanox_progress_key() == EW_KEY_NONE);
    assert(ew_platform_exposed());
    assert(!ew_platform_exposed());
    assert(!ew_mouse_read(&mouse));
    queue_reset();

    /* A held button remains held after discarded transfer input; the first
     * normal motion cannot synthesize another button press. */
    event = push(GR_EVENT_TYPE_BUTTON_DOWN);
    event->button.buttons = MWBUTTON_L;
    assert(ew_nanox_progress_key() == EW_KEY_NONE);
    event = push(GR_EVENT_TYPE_MOUSE_POSITION);
    event->mouse.buttons = MWBUTTON_L;
    assert(ew_getkey() == EW_KEY_NONE);
    assert(ew_mouse_read(&mouse));
    assert(mouse.buttons == EW_MOUSE_LEFT && !mouse.pressed && !mouse.released);
    queue_reset();

    /* A realized child inside an unrealized frame must keep waiting. */
    assert(ew_platform_init(NULL) == 0);
    assert(map_calls == 0 && queried == 0 && gc_ready);
    ew_nanox_show_window();
    ew_nanox_show_window();
    assert(map_calls == 1 && queried == 3 && frame_ready == 2);
    assert((props & GR_WM_PROPS_CLOSEBOX) &&
           ew_screen_width == 480 && ew_screen_height == 360);
    event = push(GR_EVENT_TYPE_KEY_DOWN);
    event->keystroke.wid = active;
    event->keystroke.ch = MWKEY_ENTER;
    event->keystroke.modifiers = MWKMOD_LALT;
    assert(ew_getkey() == EW_KEY_WINDOW_MODE);
    event = push(GR_EVENT_TYPE_KEY_DOWN);
    event->keystroke.wid = active;
    event->keystroke.ch = MWKEY_ENTER;
    assert(ew_getkey() == EW_KEY_ENTER);
    event = push(GR_EVENT_TYPE_KEY_DOWN);
    event->keystroke.wid = active;
    event->keystroke.ch = 0x8d;
    assert(ew_getkey() == EW_KEY_WINDOW_MODE);
    assert(ew_nanox_toggle_window());
    assert(map_calls == 1 && destroy_calls == 0);
    assert(!ew_nanox_toggle_window());             /* cannot leak an outgoing window */
    ew_nanox_finish_frame();                      /* no retirement before map */
    assert(destroy_calls == 0);
    ew_nanox_show_window();
    assert(map_calls == 2 && destroy_calls == 0);
    assert((props & GR_WM_PROPS_NODECORATE) && ew_screen_width == 640);
    ew_clear(0);
    ew_nanox_finish_frame();
    assert(destroy_calls == 1);
    assert(ew_nanox_toggle_window());
    assert(map_calls == 2 && destroy_calls == 1);
    ew_nanox_show_window();
    assert(map_calls == 3 && destroy_calls == 1);
    assert(queried == 3 && frame_ready == 2);      /* settle again on fullscreen exit */
    ew_clear(0);
    ew_nanox_finish_frame();
    ew_nanox_finish_frame();
    assert(destroy_calls == 2);
    assert((props & GR_WM_PROPS_CLOSEBOX) && ew_screen_width == 480);
    event = push(GR_EVENT_TYPE_UPDATE);
    event->update.wid = active;
    event->update.utype = GR_UPDATE_SIZE;
    event->update.width = 320; event->update.height = 200;
    assert(ew_getkey() == EW_KEY_NONE);
    assert(ew_screen_width == 480 && ew_nanox_apply_resize());
    assert(ew_screen_width == 320 && ew_screen_height == 200);
    assert(!ew_nanox_apply_resize());
    deny_create = 1;
    assert(!ew_nanox_toggle_window() && ew_screen_width == 320);
    deny_create = 0;
    assert(ew_nanox_toggle_window() && ew_screen_width == 640);
    ew_nanox_show_window();
    ew_clear(0);
    ew_nanox_finish_frame();
    assert(ew_nanox_toggle_window() && ew_screen_width == 320);
    ew_nanox_show_window();
    ew_clear(0);
    ew_nanox_finish_frame();
    assert(map_calls == 5 && destroy_calls == 4);
    event = push(GR_EVENT_TYPE_CLOSE_REQ);
    event->general.wid = previous;
    assert(ew_getkey() == EW_KEY_NONE && !ew_platform_closed());
    queue_reset();

    /* A close request cannot be mistaken for a modal Escape cancellation:
     * the application can inspect the latched flag independently. */
    event = push(GR_EVENT_TYPE_MOUSE_POSITION);
    event->mouse.wid = active;
    event = push(GR_EVENT_TYPE_CLOSE_REQ);
    event->general.wid = active;
    assert(ew_nanox_progress_key() == EW_KEY_ESC);
    assert(ew_platform_closed() && ew_platform_closed());
    assert(!ew_mouse_read(&mouse));
    assert(ew_getkey() == EW_KEY_NONE);
    assert(ew_platform_closed());
    ew_platform_shutdown();
    ega = 1;
    assert(ew_platform_init(NULL) == 0);
    ew_nanox_show_window();
    {
        /* At an odd x the first source pixel is in the low nibble. */
        static const unsigned char row[] = {0xf0, 0x10, 0x10, 0x10, 0x10};
        static const unsigned char mask[] = {0xbf};
        memset(bitmap_pixels, 0xff, sizeof(bitmap_pixels));
        ew_row4(1, 10, row, mask, 8);
        assert(bitmap_count == 2);
        assert(bitmap_pixels[1] == 0 && bitmap_pixels[2] == 0xff);
        for (i = 2; i < 8; ++i)
            assert(bitmap_pixels[1+i] == (i & 1 ? 7 : 0));
    }
    ew_platform_shutdown();
    cga_colors = 4;
    assert(!ew_platform_init(NULL) && ew_color == EW_COLOR_CGA4);
    assert(ew_screen_width == 240 && ew_screen_height == 150);
    ew_pixel(0, 0, EW_BLUE);
    assert(ink == GR_RGB(255,85,255));
    ew_pixel(0, 0, EW_YELLOW);
    assert(ink == GR_RGB(85,255,255));
    ew_platform_shutdown();
    cga_colors = 5;
    assert(!ew_platform_init(NULL) && ew_color == EW_COLOR_CGA_GRAY);
    ew_pixel(0, 0, EW_BLUE);
    assert(ink == GR_RGB(0,0,170));
    ew_pixel(0, 0, EW_WHITE);
    assert(ink == GR_RGB(85,85,85));
    ew_pixel(0, 0, EW_YELLOW);
    assert(ink == GR_RGB(255,255,85));
    ew_platform_shutdown();
    cga_colors = 2;
    assert(!ew_platform_init(NULL) && !ew_color);
    ew_platform_shutdown();
    puts("Nano-X event tests passed");
    return 0;
}
