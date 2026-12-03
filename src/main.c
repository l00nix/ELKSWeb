/* ELKSWeb: an original C browser for 8088-class ELKS machines.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "../font/body_font.h"
#include "../font/font.h"
#include "elks_platform.h"
#include "elksweb.h"
#include "version.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#ifdef ELKSWEB_NANOX
#include <sys/stat.h>
#include <sys/wait.h>
#endif

static char current[EW_URL], address[EW_URL], status[96];
static const char *loading_url;
static char EW_FAR *history[EW_HISTORY];
static short scroll, hscroll, painted_scroll, painted_hscroll;
static int painted_focus = -1;
static int page_width, hovered = -1;
static int focused = -1, editing = 0, selectall = 0, inverse = 0, chrome = 1;
/* Independent damage regions: ordinary page painting never erases chrome. */
#define DRAW_PAGE 1
#define DRAW_ADDRESS 2
#define DRAW_STATUS 4
#define DRAW_TITLE 8
#define DRAW_FRAME 16
#define DRAW_ALL 31
#define DRAW_SCROLL 32
#define DRAW_FOCUS 64
#define DRAW_IMAGES 128
#define DRAW_DOWNLOAD 256
#define DRAW_IMAGE_MENU 512
static int hcount = 0, hpos = -1, dirty = DRAW_ALL;
static unsigned field_pos, address_pos;
static int mouse_active, mouse_x = 320, mouse_y = 100, scroll_drag, drag_offset;
static int load_images = 1;
static int select_open = -1, select_cursor, select_first;
static int select_x, select_y, select_width, select_rows;
static int download_edit, image_save;
static char download_name[128];
static unsigned download_pos;
static int download_button;
#ifdef ELKSWEB_NANOX
#define DOWNLOAD_CONTROLS 3
static pid_t picker_pid;
static int picker_fd;
static unsigned picker_used;
static char picker_result[128];
#else
#define DOWNLOAD_CONTROLS 2
#endif
/* Positive value is the page image run index plus one; -1 means viewer controls. */
static int image_menu, image_menu_x, image_menu_y;
#define IMAGE_MENU_W 116
#define IMAGE_MENU_H (EW_BODY_HEIGHT+6)
static unsigned view_width, view_height;   /* zero selects fit */
static int view_left, view_top, view_return = -1;
static const char * const standalone_menu[] =
  {"Fit Screen (0)", "Decoded Size (1)", "Zoom In (+)", "Zoom Out (-)",
   "Save Image As..."};
static const char viewer_keys[] = {'0', '1', '+', '-'};
#define VIEW_LIMIT 4096U
static volatile int stopping;
extern int ew_fetch_truncated;
#define NAV_Y (EW_BODY_HEIGHT+1)
static int top(void) { return chrome ? NAV_Y+EW_CONTROL_HEIGHT+1 : 0; }
static int bottom(void) { return EW_SCREEN_HEIGHT - (chrome ? EW_SMALL_HEIGHT+2 : 0); }
static int fg(void) { return inverse ? 1 : 0; }
static int bg(void) { return inverse ? 0 : 1; }
/* Scale chrome positions only for the 320-column Tandy/PCjr display. */
#define SW EW_SCREEN_WIDTH
#define PW EW_PAGE_WIDTH
static int hx(int v) { return SW == 320 ? v >> 1 : v; }
/* Every drawn element has a role. A monochrome display resolves each role to
 * its foreground or background exactly as before; the colour display uses a
 * light theme, a dark theme (F2), and the page's own <body> colours. */
enum { R_PAGE, R_TEXT, R_LINK, R_HEAD, R_RULE, R_EDGE, R_BAR, R_BAR_TEXT,
       R_FACE, R_FACE_TEXT, R_TITLE, R_TITLE_TEXT,
       /* Browser chrome never takes the page's colours. */
       R_FRAME, R_FIELD, R_FIELD_TEXT, R_FIELD_MARK, R_COUNT };
static unsigned char pal[R_COUNT];
static void set_palette(void) {
  static const unsigned char themes[2][R_COUNT] = {
    {EW_WHITE, EW_BLACK, EW_BLUE, EW_RED, EW_GRAY, EW_GRAY, EW_SILVER, EW_BLACK,
     EW_SILVER, EW_BLACK, EW_BLUE, EW_WHITE, EW_GRAY, EW_WHITE, EW_BLACK, EW_BLUE},
    {EW_BLACK, EW_SILVER, 11, EW_YELLOW, EW_GRAY, EW_SILVER, EW_GRAY, EW_WHITE,
     EW_GRAY, EW_WHITE, EW_BLUE, EW_WHITE, EW_SILVER, EW_BLACK, EW_SILVER, 11}};
  /* R_PAGE, R_BAR, R_FACE, R_TITLE and R_FIELD are backgrounds. */
  unsigned i, light;
  for (i = 0; i < R_COUNT; i++)
    pal[i] = ew_color ? themes[inverse][i] : (0xdabeU >> i) & 1 ? fg() : bg();
  if (!ew_color || inverse) return;
  if (ew_doc.page_bg) {
    pal[R_PAGE] = ew_doc.page_bg & 15;
    /* Colours 7 and 10..15 are light: keep the default inks readable. */
    light = (0xfc80U >> pal[R_PAGE]) & 1;
    pal[R_TEXT] = light ? EW_BLACK : EW_WHITE;
    pal[R_LINK] = light ? EW_BLUE : pal[R_PAGE] == 11 ? EW_YELLOW : 11;
    pal[R_HEAD] = light ? EW_RED : EW_YELLOW;
    pal[R_RULE] = pal[R_EDGE] = light ? EW_GRAY : EW_SILVER;
    if (pal[R_PAGE] == pal[R_HEAD]) pal[R_HEAD] = pal[R_TEXT];
    if (pal[R_PAGE] == pal[R_EDGE]) pal[R_RULE] = pal[R_EDGE] = pal[R_TEXT];
  }
  if (ew_doc.page_fg && (ew_doc.page_fg & 15) != pal[R_PAGE])
    pal[R_TEXT] = ew_doc.page_fg & 15;
  if (ew_doc.page_link && (ew_doc.page_link & 15) != pal[R_PAGE])
    pal[R_LINK] = ew_doc.page_link & 15;
}
static int run_ink(const struct ew_run EW_FAR *r) {
  if (!ew_color) return pal[R_TEXT];
  if (r->link && ew_doc.links[r->link - 1].kind == 0) return pal[R_LINK];
  if (r->color && (r->color & 15) != pal[R_PAGE]) return r->color & 15;
  if ((r->style & (EW_LARGE | EW_BOLD)) == (EW_LARGE | EW_BOLD)) return pal[R_HEAD];
  return pal[R_TEXT];
}
static int download_x(void) { return hx(77); }
static int download_w(void) { return hx(468); }
static int download_button_x(void) {
#ifdef ELKSWEB_NANOX
  return (PW - 158) / 2;
#else
  return ew_color ? (PW - 75) / 2 : 273;
#endif
}
static int text_field(unsigned kind) {
  return kind == EW_RUN_FIELD || kind == EW_RUN_PASSWORD ||
         kind == EW_RUN_TEXTAREA;
}
static unsigned field_display(const struct ew_link *link, char *out) {
  return ew_display_text(link->value,out,3*EW_FIELD_VALUE,field_pos,
                         link->kind==EW_RUN_PASSWORD);
}
static unsigned field_start(const struct ew_link *link, const char *display,
                             unsigned caret, int width) {
  unsigned start=0, offset=0;
  char scratch[3*EW_FIELD_VALUE];
  while (start<field_pos && ew_body_width(display+offset,caret-offset,0)>width) {
    start=ew_text_step(link->value,start,1);
    offset=ew_display_text(link->value,scratch,sizeof(scratch),start,
                           link->kind==EW_RUN_PASSWORD);
  }
  return start;
}
static void select_geometry(void) {
  unsigned i;
  select_rows = ew_select_count(select_open);
  if (select_rows > 8) select_rows = 8;
  for (i = 0; i < ew_doc.run_count; i++) {
    struct ew_run EW_FAR *r = &ew_doc.runs[i];
    if ((int)r->link != select_open + 1) continue;
    select_x = r->x - hscroll;
    select_width = r->w;
    if (select_x + select_width > PW) select_x = PW - select_width;
    if (select_x < 0) select_x = 0;
    select_y = top() + r->y - scroll + EW_CONTROL_HEIGHT;
    if (select_y + select_rows * EW_SELECT_ROW + 2 > bottom())
      select_y = bottom() - select_rows * EW_SELECT_ROW - 2;
    if (select_y < top()) select_y = top();
    break;
  }
  if (select_cursor < select_first) select_first = select_cursor;
  if (select_cursor >= select_first + select_rows)
    select_first = select_cursor - select_rows + 1;
}
static void thumb(int *y, int *height) {
  int view = bottom() - top(), range = view - 2;
  *y = top() + 1;
  *height = range;
  if (ew_doc.height <= view)
    return;
  *height = (int)((long)range * view / ew_doc.height);
  if (*height < 8)
    *height = 8;
  *y += (int)((long)(range - *height) * scroll / (ew_doc.height - view));
}
static void draw(void);
static int text_width(const char EW_FAR *text, unsigned n, unsigned st) {
  if (st & EW_MONO)
    return ew_mono_width(text, n, !!(st & EW_BOLD),
                         st & EW_SMALL ? 0 : st & EW_LARGE ? 2 : 1);
  if (st & EW_SMALL)
    return ew_small_width(text, n, !!(st & EW_BOLD));
  return st & EW_LARGE ? ew_font_width(text, n, !!(st & EW_BOLD))
                       : ew_body_width(text, n, !!(st & EW_BOLD));
}
static int run_width(const struct ew_run EW_FAR *r) {
  if (r->kind == EW_RUN_TEXT) return text_width(ew_doc.text + r->off, r->n, r->style);
  if (r->kind == EW_RUN_IMAGE || r->kind == EW_RUN_BOX || r->kind == EW_RUN_RULE)
    return r->n;
  return r->w;
}
static int run_height(const struct ew_run EW_FAR *r) {
  if (r->kind == EW_RUN_BOX) return r->off ? r->off : r->w;
  if (r->kind == EW_RUN_IMAGE) return r->w;
  if (r->kind == EW_RUN_TEXT)
    return r->style & EW_SMALL ? EW_SMALL_HEIGHT : r->style & EW_LARGE ? EW_LARGE_HEIGHT : EW_BODY_HEIGHT;
  return EW_CONTROL_HEIGHT;
}
static void measure_page(void) {
  unsigned i;
  page_width = PW;
  for (i = 0; i < ew_doc.run_count; i++) {
    int right = ew_doc.runs[i].x + run_width(&ew_doc.runs[i]);
    if (right > page_width) page_width = right;
  }
}
static int hit_link(int x, int y) {
  unsigned i;
  if (x >= PW || y < top() || y >= bottom()) return -1;
  for (i = 0; i < ew_doc.run_count; i++) {
    struct ew_run EW_FAR *r = &ew_doc.runs[i];
    int left = r->x - hscroll, y0 = r->y + top() - scroll;
    if (r->link && ew_doc.links[r->link - 1].kind == 0 &&
        x >= left && x < left + run_width(r) &&
        y >= y0 && y < y0 + run_height(r)) return r->link - 1;
  }
  return -1;
}
static void stopped(int sig) {
  (void)sig;
  stopping = 1;
}
static void message(const char *s) {
  strncpy(status, s, sizeof(status) - 1);
  status[sizeof(status) - 1] = 0;
  dirty |= DRAW_STATUS;
}
#ifdef ELKSWEB_NANOX
/* Keep the current download and event loop alive while nxselect owns its UI. */
static void cancel_picker(void) {
  if (picker_pid > 0) {
    kill(picker_pid, SIGKILL);
    while (waitpid(picker_pid, NULL, 0) == (pid_t)-1 && errno == EINTR) {}
    close(picker_fd);
    picker_pid = 0;
  }
}
static void browse_download(void) {
  int fds[2];
  static char *args[] = {"nxselect", "--directory", NULL};
  if (picker_pid > 0) return;
  if (pipe(fds) < 0) {
    message("Cannot start folder picker; type a path");
    return;
  }
  if (fcntl(fds[0], F_SETFL, O_NONBLOCK) < 0)
    picker_pid = (pid_t)-1;
  else
    picker_pid = vfork();
  if (picker_pid == 0) {
    close(fds[0]);
    if (fds[1] == STDOUT_FILENO || dup2(fds[1], STDOUT_FILENO) >= 0) {
      if (fds[1] != STDOUT_FILENO) close(fds[1]);
#ifdef ELKS
      /* ELKS execvp grows the heap while searching PATH: not under vfork. */
      execv("/bin/nxselect", args);
#else
      execvp(args[0], args);
#endif
    }
    _exit(127);
  }
  close(fds[1]);
  if (picker_pid == (pid_t)-1) {
    picker_pid = 0;
    close(fds[0]);
    message("Cannot start folder picker; type a path");
    return;
  }
  picker_fd = fds[0];
  picker_used = 0;
  message("Choose a folder, or press Esc to cancel");
}
static int read_picker(void) {
  int n;
  do {
    n = read(picker_fd, picker_result + picker_used,
             sizeof(picker_result) - picker_used);
  } while (n < 0 && errno == EINTR);
  if (n > 0) picker_used += n;
  return picker_used < sizeof(picker_result) &&
         (n >= 0 || errno == EAGAIN || errno == EWOULDBLOCK);
}
static void poll_picker(void) {
  struct stat st;
  const char *leaf;
  unsigned n, len, slash;
  int status;
  pid_t got;
  if (picker_pid <= 0) return;
  if (!read_picker()) {
    cancel_picker();
    message("Invalid folder picker result; type a path");
    return;
  }
  got = waitpid(picker_pid, &status, WNOHANG);
  if (!got || (got == (pid_t)-1 && errno == EINTR)) return;
  /* Read once more after the worker stopped to catch its last write. */
  n = read_picker();
  close(picker_fd);
  picker_pid = 0;
  if (got == (pid_t)-1 || !WIFEXITED(status) || WEXITSTATUS(status)) {
    message("Folder picker unavailable; type a path");
    return;
  }
  if (!n || picker_used == 0 || picker_result[picker_used - 1] != '\n')
    goto invalid;
  picker_result[--picker_used] = 0;
  if (!strcmp(picker_result, "[]")) {
    message("Folder selection cancelled");
    return;
  }
  /* Never accept a file from an older picker that ignored --directory. */
  for (n = 0; n < picker_used; n++)
    if ((unsigned char)picker_result[n] < 32 || picker_result[n] == 127)
      goto invalid;
  if (picker_result[0] != '/' || stat(picker_result, &st) || !S_ISDIR(st.st_mode))
    goto invalid;
  leaf = strrchr(download_name, '/');
  leaf = leaf ? leaf + 1 : download_name;
  len = strlen(leaf);
  slash = picker_result[picker_used - 1] != '/';
  if (!len || !strcmp(leaf, ".") || !strcmp(leaf, "..") ||
      picker_used + slash + len >= sizeof(download_name))
    goto invalid;
  /* Move first: leaf may be inside download_name. */
  memmove(download_name + picker_used + slash, leaf, len + 1);
  memcpy(download_name, picker_result, picker_used);
  if (slash) download_name[picker_used] = '/';
  download_pos = picker_used + slash + len;
  download_button = 0;
  dirty |= DRAW_DOWNLOAD;
  message("Folder selected; review the filename, then save");
  return;
invalid:
  message("Need an nxselect folder picker; type a path");
}
#endif
static void textn(int x, int y, const char EW_FAR *s, unsigned n, int f, int b,
                  unsigned st) {
  unsigned i;
  int start = x, bold = !!(st & EW_BOLD), large = !!(st & EW_LARGE);
  int small = !!(st & EW_SMALL), height = small ? EW_SMALL_HEIGHT : large ? EW_LARGE_HEIGHT : EW_BODY_HEIGHT;
  if (b >= 0)
    ew_fillrect(x, y, text_width(s, n, st), height, b);
#ifdef ELKSWEB_NANOX
  ew_nanox_text_begin();
#endif
  for (i = 0; i < n; i++) {
    if (st & EW_MONO)
      ew_mono_draw(x, y, (unsigned char)s[i], f, -1, bold,
                   !!(st & EW_ITALIC), small ? 0 : large ? 2 : 1);
    else if (small)
      ew_small_draw(x, y, (unsigned char)s[i], f, -1, bold, !!(st & EW_ITALIC));
    else if (!large)
      ew_body_draw(x, y, (unsigned char)s[i], f, -1, bold, !!(st & EW_ITALIC));
    else if (st & EW_ITALIC)
      ew_font_draw_italic(x, y, (unsigned char)s[i], f, -1, bold);
    else
      ew_font_draw(x, y, (unsigned char)s[i], f, -1, bold);
    x += st & EW_MONO ? ew_mono_char_width((unsigned char)s[i], bold,
                                          small ? 0 : large ? 2 : 1)
         : small   ? ew_small_char_width((unsigned char)s[i], bold)
         : large ? ew_font_char_width((unsigned char)s[i], bold)
                 : ew_body_char_width((unsigned char)s[i], bold);
  }
#ifdef ELKSWEB_NANOX
  ew_nanox_text_end();
#endif
  if (st & EW_UNDERLINE)
    ew_hline(start, y + height - 1, x - start, f);
}
static void centered_text(int y, const char *s, unsigned style) {
  unsigned n = strlen(s);
  while (n && text_width(s, n, style) > PW - 16) n--;
  textn((PW - text_width(s, n, style)) / 2, y, s, n, pal[R_TEXT], pal[R_PAGE], style);
}
static int viewing_image(void) {
  return !chrome && !download_edit && ew_document_type == EW_CONTENT_IMAGE &&
         ew_doc.run_count == 1 && !ew_image_document_error()[0];
}
static int image_view_size(unsigned *w, unsigned *h) {
  if (view_width) { *w = view_width; *h = view_height; return 1; }
  if (ew_image_lookup(current, w, h) < 0 || !*w || !*h) return 0;
  ew_image_fit(*w, *h, SW, EW_SCREEN_HEIGHT, ew_pixel_aspect, w, h);
  return 1;
}
static int view_clamp(int pos, unsigned side, int screen) {
  int max = (int)side-screen;
  if (pos < 0 || max <= 0) return 0;
  return pos > max ? max : pos;
}
static void view_pan(int x, int y, unsigned w, unsigned h) {
  x = view_clamp(x, w, SW);
  y = view_clamp(y, h, EW_SCREEN_HEIGHT);
  if (x != view_left || y != view_top) dirty |= DRAW_FRAME;
  view_left = x; view_top = y;
}
static int view_recentering(int pos, unsigned old, unsigned now, unsigned screen) {
  unsigned center = pos + (old < screen ? old : screen)/2;
  return (int)((center*(unsigned long)now+old/2)/old) - (int)(screen/2);
}
static int image_view_scale(unsigned w, unsigned h, int zoom_in,
                            unsigned *nw, unsigned *nh) {
  unsigned ow, oh;
  if (ew_image_lookup(current, &ow, &oh) < 0 || !ow || !oh) return 0;
  /* Expand the longer physical axis, then derive the other from the
   * original ratio so repeated zooms cannot stretch a thin image. */
  if ((unsigned long)ow * ew_pixel_aspect >= oh) {
    unsigned long aspect = (unsigned long)ow * ew_pixel_aspect;
    *nw = zoom_in ? w+(w+3)/4 : w-(w+4)/5;
    if (*nw > VIEW_LIMIT) return 0;
    *nh = (unsigned)((*nw*(unsigned long)oh+aspect/2)/aspect);
  } else {
    *nh = zoom_in ? h+(h+3)/4 : h-(h+4)/5;
    if (*nh > VIEW_LIMIT) return 0;
    *nw = (unsigned)((*nh*(unsigned long)ow*ew_pixel_aspect+oh/2)/oh);
  }
  return 1;
}
static int image_view_key(int key) {
  unsigned w, h, nw, nh;
  if (!image_view_size(&w, &h)) return 0;
  switch (key) {
  case EW_KEY_LEFT:  view_pan(view_left-32, view_top, w, h); return 1;
  case EW_KEY_RIGHT: view_pan(view_left+32, view_top, w, h); return 1;
  case EW_KEY_UP:    view_pan(view_left, view_top-32, w, h); return 1;
  case EW_KEY_DOWN:  view_pan(view_left, view_top+32, w, h); return 1;
  case '0':
    view_width = view_height = 0;
    view_left = view_top = 0;
    dirty |= DRAW_FRAME;
    return 1;
  case '1':
    if (!ew_image_raster_size(current, &nw, &nh)) return 1;
    nh = (nh + ew_pixel_aspect/2)/ew_pixel_aspect;
    break;
  case '+': case '=': case '-':
    if (!image_view_scale(w, h, key!='-', &nw, &nh)) return 1;
    break;
  default: return 0;
  }
  if (nw > VIEW_LIMIT || nh > VIEW_LIMIT) return 1;
  if (!nw) nw = 1;
  if (!nh) nh = 1;
  view_pan(view_recentering(view_left, w, nw, SW),
           view_recentering(view_top, h, nh, EW_SCREEN_HEIGHT), nw, nh);
  view_width = nw; view_height = nh;
  dirty |= DRAW_FRAME;
  return 1;
}
static int image_menu_height(void) {
  return IMAGE_MENU_H * (image_menu < 0 ? sizeof(standalone_menu)/sizeof(*standalone_menu) : 1);
}
static void draw_image_menu(void) {
  unsigned i, n = image_menu < 0 ? sizeof(standalone_menu)/sizeof(*standalone_menu) : 1;
  ew_clip(SW, 0, EW_SCREEN_HEIGHT);
  ew_fillrect(image_menu_x, image_menu_y, IMAGE_MENU_W, image_menu_height(), pal[R_FACE]);
  ew_rect(image_menu_x, image_menu_y, IMAGE_MENU_W, image_menu_height(), pal[R_EDGE]);
  for (i=0; i<n; ++i) {
    const char *label = image_menu < 0 ? standalone_menu[i] : "View Image";
    textn(image_menu_x + 4, image_menu_y + i*IMAGE_MENU_H + 3, label, strlen(label),
          pal[R_FACE_TEXT], -1, 0);
  }
}
static void draw(void) {
  unsigned i;
  int x, y, f, b, c, t = top(), bot = bottom(), active;
  int paint_top = t, paint_bottom = bot, delta = scroll - painted_scroll;
  int images_only;
  struct ew_run EW_FAR *r;
  struct ew_link *l;
  char temp[81];
  ew_cursor_hide();
  set_palette();
  f = pal[R_TEXT];
  b = pal[R_PAGE];
  if (viewing_image()) {
    unsigned width, height;
    if (image_view_size(&width, &height)) {
      if (!(dirty & DRAW_FRAME)) {
        if (image_menu && (dirty & DRAW_IMAGE_MENU)) draw_image_menu();
        dirty = 0;
        if (mouse_active) ew_cursor_show(mouse_x, mouse_y);
        return;
      }
      ew_clip(SW, 0, EW_SCREEN_HEIGHT);
      ew_clear(b);
      x = width > (unsigned)SW ? -view_left : (SW-(int)width)/2;
      y = height > (unsigned)EW_SCREEN_HEIGHT ? -view_top : (EW_SCREEN_HEIGHT-(int)height)/2;
      ew_image_draw_box(ew_doc.runs, x, y,
                        0, EW_SCREEN_HEIGHT, ew_color ? f : inverse, width, height);
      if (image_menu) draw_image_menu();
      dirty = 0;
      if (mouse_active) ew_cursor_show(mouse_x, mouse_y);
      return;
    }
  }
  if (dirty & DRAW_FRAME) {
    ew_clear(b);
    dirty |= DRAW_ALL;
  }
  /* Focus changes repaint only the band occupied by the old/new controls.
   * Repaint all intersecting runs, so borders and overlapping content survive.
   * A simultaneous scroll or layout change needs the ordinary page path. */
  if (dirty & DRAW_FOCUS) {
    if (delta || hscroll != painted_hscroll || (dirty & DRAW_SCROLL))
      dirty |= DRAW_PAGE;
    if (!(dirty & DRAW_PAGE)) {
      paint_top = bot;
      paint_bottom = t;
      for (i = 0; i < ew_doc.run_count; i++) {
        r = &ew_doc.runs[i];
        if (!r->link || ((int)r->link != painted_focus + 1 &&
            (editing || (int)r->link != focused + 1))) continue;
        y = t + r->y - scroll;
        if (y < paint_top) paint_top = y;
        y += run_height(r);
        if (y > paint_bottom) paint_bottom = y;
      }
      if (paint_top < t) paint_top = t;
      if (paint_bottom > bot) paint_bottom = bot;
    }
  }
  if ((dirty & (DRAW_PAGE | DRAW_SCROLL)) == DRAW_SCROLL) {
    if (!delta) dirty &= ~DRAW_SCROLL;
#ifndef ELKSWEB_NANOX
    else if (select_open < 0 && !download_edit && delta < bot-t && delta > t-bot) {
      ew_scroll(t, bot, delta);
      if (delta > 0) paint_top = bot-delta;
      else paint_bottom = t-delta;
    }
#endif
    else dirty |= DRAW_PAGE;
  }
  if ((dirty & DRAW_IMAGES) && (delta || hscroll != painted_hscroll))
    dirty |= DRAW_PAGE;
  images_only = !(dirty & (DRAW_PAGE | DRAW_SCROLL | DRAW_FOCUS));
  if (dirty & (DRAW_PAGE | DRAW_SCROLL | DRAW_FOCUS | DRAW_IMAGES)) {
    ew_clip(PW, paint_top, paint_bottom);
    if (!images_only)
      ew_fillrect(0, paint_top, PW, paint_bottom - paint_top, b);
    for (i = 0; !download_edit && i < ew_doc.run_count; i++) {
      r = &ew_doc.runs[i];
      if (images_only && (r->kind != EW_RUN_IMAGE || r->style == 255)) continue;
      x = r->x - hscroll;
      y = t + r->y - scroll;
      if (r->kind == EW_RUN_IMAGE) {
        /* Remove the placeholder, including behind transparent GIF pixels. */
        if (images_only) ew_fillrect(x, y, r->n, r->w, b);
        ew_image_draw(r, x, y, paint_top, paint_bottom, ew_color ? f : inverse);
        continue;
      }
      if (y + run_height(r) <= paint_top || y >= paint_bottom)
        continue;
      active = !editing && r->link && (int)r->link == focused + 1;
      if (r->kind == EW_RUN_TEXT) {
        c = run_ink(r);
        textn(x, y, ew_doc.text + r->off, r->n, active ? b : c, active ? c : b,
              r->style);
        continue;
      }
      if (r->kind == EW_RUN_BOX) {
        ew_rect(x, y, r->n, run_height(r), pal[R_EDGE]);
        continue;
      }
      if (r->kind == EW_RUN_RULE) {
        ew_hline(x, y, r->n, pal[R_RULE]);
        continue;
      }
      if (r->kind == EW_RUN_BULLET) {
        c = pal[R_HEAD];
        ew_hline(x + 1, y + 2, 2, c);
        ew_hline(x, y + 3, 4, c);
        ew_hline(x + 1, y + 4, 2, c);
        continue;
      }
      if (!r->link)
        continue;
      l = &ew_doc.links[r->link - 1];
      /* Buttons get a raised grey face; every other control is page-coloured. */
      c = r->kind == EW_RUN_BUTTON ? pal[R_FACE] : b;
      if (ew_color && r->kind == EW_RUN_BUTTON) {
        ew_fillrect(x + 1, y + 1, r->w - 2, EW_CONTROL_HEIGHT - 2, c);
        ew_hline(x + 1, y + 1, r->w - 2, EW_WHITE);
        ew_vline(x + 1, y + 1, EW_CONTROL_HEIGHT - 2, EW_WHITE);
      }
      ew_rect(x, y, r->w, EW_CONTROL_HEIGHT, pal[R_EDGE]);
      if (active)
        ew_rect(x + 1, y + 1, r->w - 2, EW_CONTROL_HEIGHT-2, pal[R_LINK]);
      if (r->kind == EW_RUN_CHECK || r->kind == EW_RUN_RADIO) {
        if (r->kind == EW_RUN_RADIO) {
          ew_fillrect(x, y, 12, 12, b);
          ew_hline(x + 3, y + 1, 6, f);
          ew_hline(x + 3, y + 10, 6, f);
          ew_vline(x + 1, y + 3, 6, f);
          ew_vline(x + 10, y + 3, 6, f);
          ew_pixel(x + 2, y + 2, f);
          ew_pixel(x + 9, y + 2, f);
          ew_pixel(x + 2, y + 9, f);
          ew_pixel(x + 9, y + 9, f);
          if (active) ew_rect(x + 3, y + 3, 6, 6, f);
        }
        if (l->checked) {
          ew_hline(x + 3, y + 5, 6, f);
          ew_hline(x + 3, y + 6, 6, f);
        }
      } else {
        char display[3*EW_FIELD_VALUE];
        const char *value=display;
        unsigned start=0, caret, n;
        int available=r->w-(r->kind==EW_RUN_SELECT ? 15 : 6);
        caret=field_display(l,display);
        if (!l->value[0] && r->kind==EW_RUN_BUTTON) strcpy(display,"Submit");
        if (active && text_field(r->kind)) {
          start=field_start(l,display,caret,r->w-7);
          start=ew_display_text(l->value,display,sizeof(display),start,
                                r->kind==EW_RUN_PASSWORD);
        }
        n=strlen(display)-start;
        value+=start;
        while (n && ew_body_width(value,n,0)>available) --n;
        textn(x+3,y+2,value,n,r->kind==EW_RUN_BUTTON ? pal[R_FACE_TEXT] : f,c,0);
        if (active && text_field(r->kind) && caret-start<=n)
          ew_vline(x+3+ew_body_width(value,caret-start,0),y+2,EW_BODY_HEIGHT,f);
        if (r->kind == EW_RUN_SELECT) {
          if (ew_color)
            ew_fillrect(x + r->w - 12, y + 1, 11, EW_CONTROL_HEIGHT - 2, pal[R_FACE]);
          ew_vline(x + r->w - 13, y, EW_CONTROL_HEIGHT, pal[R_EDGE]);
          ew_hline(x + r->w - 10, y + 4, 7, f);
          ew_hline(x + r->w - 9, y + 5, 5, f);
          ew_hline(x + r->w - 8, y + 6, 3, f);
        }
      }
    }
    painted_scroll = scroll;
    painted_hscroll = hscroll;
    painted_focus = editing ? -1 : focused;
    ew_clip(SW, 0, EW_SCREEN_HEIGHT);
    if (ew_color && (dirty & (DRAW_PAGE | DRAW_SCROLL))) {
      /* Grey trough and dark thumb, sized to the selected display. */
      ew_fillrect(PW + 1, t, EW_BAR_WIDTH - 1, bot - t, pal[R_BAR]);
      ew_vline(PW, t, bot - t, pal[R_FRAME]);
      if (!download_edit && ew_doc.height > bot - t) {
        int h;
        thumb(&y, &h);
        ew_fillrect(PW + 2, y, EW_BAR_WIDTH - 3, h, pal[R_FRAME]);
        ew_hline(PW + 3, y + h / 2, EW_BAR_WIDTH - 5, pal[R_BAR]);
      }
    } else if (dirty & (DRAW_PAGE | DRAW_SCROLL)) {
      ew_fillrect(625, t + 1, 14, bot - t - 2, b);
      if (dirty & DRAW_FRAME) ew_rect(624, t, 16, bot - t, f);
      if (!download_edit && ew_doc.height > bot - t) {
        int h, center;
        thumb(&y, &h);
        ew_hline(627, y, 10, f);
        ew_hline(627, y + h - 1, 10, f);
        ew_vline(626, y + 1, h - 2, f);
        ew_vline(637, y + 1, h - 2, f);
        center = y + h / 2;
        ew_hline(628, center - 2, 8, f);
        ew_hline(628, center, 8, f);
        ew_hline(628, center + 2, 8, f);
      }
    }
  }
  if (chrome) {
    int edge = pal[R_FRAME], face = pal[R_FACE], field = hx(63);
    f = pal[R_FIELD_TEXT];
    b = pal[R_FIELD];
    if (dirty & DRAW_FRAME) {
      if (ew_color) {
        ew_fillrect(0, EW_BODY_HEIGHT, SW, top() - EW_BODY_HEIGHT, pal[R_BAR]);
        ew_hline(1, NAV_Y + 1, hx(30) - 2, EW_WHITE);
        ew_hline(hx(32) + 1, NAV_Y + 1, hx(29) - 2, EW_WHITE);
      }
      ew_hline(0, top()-1, SW, edge);
      ew_rect(0, NAV_Y, hx(30), EW_CONTROL_HEIGHT, edge);
      textn(hx(12), NAV_Y+2, "<", 1, pal[R_FACE_TEXT], face, 0);
      ew_rect(hx(32), NAV_Y, hx(29), EW_CONTROL_HEIGHT, edge);
      textn(hx(43), NAV_Y+2, ">", 1, pal[R_FACE_TEXT], face, 0);
      ew_rect(field, NAV_Y, SW - field, EW_CONTROL_HEIGHT, edge);
      ew_hline(0, bot, SW, edge);
    }
    if (dirty & DRAW_TITLE) {
      unsigned n;
      ew_fillrect(0, 0, SW, EW_BODY_HEIGHT, pal[R_TITLE]);
      strncpy(temp, download_edit ? "" : ew_doc.title, sizeof(temp) - 1);
      temp[80] = 0;
      n = strlen(temp);
      while (n && ew_body_width(temp, n, 0) > SW) n--;
      textn((SW - ew_body_width(temp, n, 0)) / 2, 0, temp, n,
            pal[R_TITLE_TEXT], pal[R_TITLE], 0);
    }
    if (dirty & DRAW_ADDRESS) {
      const char *s = editing || download_edit ? address : loading_url ? loading_url : current;
      unsigned len = strlen(s), start = 0;
      ew_fillrect(field + 1, NAV_Y+1, SW - field - 2, EW_CONTROL_HEIGHT-2, b);
      if (editing && !selectall) {
        while (start < address_pos &&
               ew_body_width(s + start, address_pos - start, 0) > SW - field - 10)
          start++;
      }
      len -= start;
      while (len && ew_body_width(s + start, len, 0) > SW - field - 9)
        len--;
      textn(field + 3, NAV_Y+2, s + start, len, editing && selectall ? b : f,
            editing && selectall ? pal[R_FIELD_MARK] : b, 0);
      if (editing && !selectall)
        ew_vline(field + 3 + ew_body_width(
                          s + start,
                          address_pos > start ? address_pos - start : 0, 0),
                 NAV_Y+2, EW_BODY_HEIGHT, f);
    }
    if (dirty & DRAW_STATUS) {
      const char EW_FAR *s = status;
      if (!status[0] && !editing && hovered >= 0)
        s = ew_doc.links[hovered].url;
      else if (!status[0] && !editing && focused >= 0 && ew_doc.links[focused].kind == 0)
        s = ew_doc.links[focused].url;
      ew_fillrect(0, bot + 1, SW, EW_SMALL_HEIGHT+1, pal[R_BAR]);
      ew_copy_from_far(temp, s, 80);
      textn(ew_color, EW_SCREEN_HEIGHT - EW_SMALL_HEIGHT-1, temp, strlen(temp),
            pal[R_BAR_TEXT], pal[R_BAR], EW_SMALL);
    }
  }
  if (dirty & DRAW_PAGE) {
    f = pal[R_TEXT];
    b = pal[R_PAGE];
    ew_clip(PW, t, bot);
    if (select_open >= 0) {
      int has_scroll = ew_select_count(select_open) > 8;
      select_geometry();
      ew_fillrect(select_x, select_y, select_width, select_rows * EW_SELECT_ROW + 2, b);
      ew_rect(select_x, select_y, select_width, select_rows * EW_SELECT_ROW + 2, pal[R_EDGE]);
      for (i = 0; i < (unsigned)select_rows; i++) {
        unsigned n;
        int chosen = select_first + (int)i == select_cursor;
        const char EW_FAR *label = ew_select_label(select_open, select_first + i);
        ew_display_text(label,temp,sizeof(temp),0,0);
        n = strlen(temp);
        while (n && ew_body_width(temp, n, 0) > select_width - (has_scroll ? 19 : 6)) n--;
        if (chosen) ew_fillrect(select_x + 1, select_y + 1 + i * EW_SELECT_ROW,
                               select_width - (has_scroll ? 15 : 2), EW_SELECT_ROW, pal[R_LINK]);
        textn(select_x + 3, select_y + 2 + i * EW_SELECT_ROW, temp, n,
              chosen ? b : f, chosen ? pal[R_LINK] : b, 0);
      }
      if (has_scroll) {
        int x = select_x + select_width - 13;
        int end = select_y + select_rows * EW_SELECT_ROW + 1;
        ew_vline(x, select_y, end - select_y, f);
        ew_hline(x + 4, select_y + 4, 3, f);
        ew_hline(x + 3, select_y + 5, 5, f);
        ew_hline(x + 2, select_y + 6, 7, f);
        ew_hline(x + 2, end - 6, 7, f);
        ew_hline(x + 3, end - 5, 5, f);
        ew_hline(x + 4, end - 4, 3, f);
      }
    }
    ew_clip(SW, 0, EW_SCREEN_HEIGHT);
  }
  if (download_edit && (dirty & (DRAW_PAGE | DRAW_DOWNLOAD))) {
    unsigned start = 0, n = strlen(download_name);
    f = pal[R_TEXT];
    b = pal[R_PAGE];
    ew_clip(PW, t, bot);
    if (dirty & DRAW_PAGE) {
      centered_text(38, image_save ? "Save original image" :
                    "Do you want to download this file?", EW_LARGE | EW_BOLD);
      ew_hline(8, 56, PW - 16, pal[R_RULE]);
      centered_text(60, address, EW_SMALL | EW_BOLD);
      snprintf(temp, sizeof(temp), "Content type: %s", ew_document_media);
      centered_text(72, temp, EW_SMALL | EW_BOLD);
      snprintf(temp, sizeof(temp), "Size: %lu KB", (unsigned long)ew_source_length / 1024);
      centered_text(84, temp, EW_SMALL | EW_BOLD);
      ew_hline(8, 98, PW - 16, pal[R_RULE]);
    }
    x = download_x();
    ew_fillrect(x + 1, 103, download_w() - 2, EW_CONTROL_HEIGHT - 2, b);
    ew_rect(x, 102, download_w(), EW_CONTROL_HEIGHT, pal[R_EDGE]);
    while (start < download_pos &&
           ew_body_width(download_name + start, download_pos - start, 0) > download_w() - 11)
      start++;
    n -= start;
    while (n && ew_body_width(download_name + start, n, 0) > download_w() - 8) n--;
    textn(x + 3, 104, download_name + start, n, f, b, 0);
    if (!download_button)
      ew_vline(x + 3 + ew_body_width(download_name + start, download_pos - start, 0),
               104, EW_BODY_HEIGHT, f);
    x = download_button_x();
    ew_fillrect(x + 1, 129, 73, EW_CONTROL_HEIGHT - 2, ew_color ? pal[R_FACE] : b);
    ew_rect(x, 128, 75, EW_CONTROL_HEIGHT, pal[R_EDGE]);
    if (download_button == 1) ew_rect(x + 1, 129, 73, EW_CONTROL_HEIGHT-2, pal[R_LINK]);
    textn(x + 8, 130, image_save ? "Save" : "Download", image_save ? 4 : 8,
          pal[R_FACE_TEXT], pal[R_FACE], 0);
#ifdef ELKSWEB_NANOX
    x += 83;
    ew_fillrect(x + 1, 129, 73, EW_CONTROL_HEIGHT - 2, ew_color ? pal[R_FACE] : b);
    ew_rect(x, 128, 75, EW_CONTROL_HEIGHT, pal[R_EDGE]);
    if (download_button == 2) ew_rect(x + 1, 129, 73, EW_CONTROL_HEIGHT-2, pal[R_LINK]);
    textn(x + 8, 130, "Browse", 6, pal[R_FACE_TEXT], pal[R_FACE], 0);
#endif
    ew_clip(SW, 0, EW_SCREEN_HEIGHT);
  }
  if (image_menu) draw_image_menu();
  dirty = 0;
  if (mouse_active)
    ew_cursor_show(mouse_x, mouse_y);
}
int ew_net_progress(const char *s) {
#ifdef ELKSWEB_NANOX
  int k = ew_nanox_progress_key();
  if (ew_platform_closed()) stopping = 1;
#else
  int k = ew_getkey();
#endif
  if (k == EW_KEY_ESC || stopping)
    return 1;
#ifdef ELKSWEB_NANOX
  if (ew_platform_exposed()) {
    dirty |= DRAW_FRAME;
    draw();
  }
#endif
  if (strcmp(status, s)) {
    message(s);
    draw();
  }
  return 0;
}
static int remember(const char *url) {
  int i, insert = hpos + 1;
  unsigned n = 0;
  char EW_FAR *slot;
  if (hpos >= 0 && hpos < hcount) {
    while (url[n] && url[n] == history[hpos][n]) n++;
    if (!url[n] && !history[hpos][n]) return 1;
  }
  if (insert > hcount) insert = hcount;
  slot = insert < hcount ? history[insert] :
         hcount == EW_HISTORY ? history[0] : ew_far_alloc(EW_URL);
  if (!slot) { hpos = hcount; return 0; }
  for (i = insert + 1; i < hcount; i++) {
    ew_far_free(history[i]); history[i] = NULL;
  }
  hcount = insert;
  if (hcount == EW_HISTORY) {
    memmove(history, history + 1, (EW_HISTORY - 1) * sizeof(history[0]));
    hcount--;
  }
  ew_copy_to_far(slot, url, strlen(url) + 1);
  history[hcount++] = slot;
  hpos = hcount - 1;
  return 1;
}
static int load(const char *url, const char *post, int add_history) {
  static char target[EW_URL], resolved[EW_URL], err[96];
  int32_t n;
  int history_limited = 0;
  /* History and reload already contain resolved identities. In particular,
   * a saved local /path must not inherit the current HTTP origin. */
  if (ew_resolve_url(add_history ? current : "", url, target, sizeof(target))) {
    message("Address is too long");
    return 0;
  }
  /* Keep the pending URL visible without changing the current page's base
   * or history before the request succeeds. target survives progress draws. */
  loading_url = target;
  dirty |= DRAW_ADDRESS;
  message("Loading...");
  draw();
  n = ew_fetch_document(target, resolved, err, sizeof(err), post);
  loading_url = NULL;
  dirty |= DRAW_ADDRESS;
  if (n < 0) {
    message(err);
    draw();
    return 0;
  }
  if (ew_document_type == EW_CONTENT_BINARY) {
    if (ew_fetch_truncated) { message("Download exceeds file size limit"); return 0; }
    strcpy(download_name, "/root/download.bin");
    strcpy(address, resolved);
    download_pos = strlen(download_name);
    download_edit = 1;
    image_save = 0;
    download_button = 0;
    editing = 0;
    hovered = -1;
    ew_cursor_shape(0);
    if (!chrome) dirty |= DRAW_ALL;
    chrome = 1;
    select_open = -1;
    dirty |= DRAW_PAGE | DRAW_TITLE | DRAW_ADDRESS;
    message("Choose a filename for the download");
    return 0;
  }
  strcpy(current, resolved);
  view_width = view_height = 0;
  view_left = view_top = 0;
  view_return = -1;
  strcpy(address, resolved);
  dirty |= DRAW_ADDRESS;
  ew_images_clear();
  message("Parsing...");
  draw();
  if (ew_document_type == EW_CONTENT_TEXT) ew_parse_text_source(current);
  else if (ew_document_type == EW_CONTENT_IMAGE) {
    ew_images_load_document(current);
    ew_parse_image_source(current);
    if (!chrome) dirty |= DRAW_FRAME;
  } else ew_parse_source(current);
  scroll = 0;
  hscroll = 0;
  hovered = -1;
  ew_cursor_shape(0);
  focused = -1;
  editing = 0;
  select_open = -1;
  if (add_history)
    history_limited = !remember(current);
  message("");
  dirty |= DRAW_PAGE | DRAW_TITLE | DRAW_ADDRESS;
  measure_page();
  {
    int html_truncated = ew_fetch_truncated;
    if (load_images && ew_document_type == EW_CONTENT_HTML) {
      unsigned image_run;
      for (image_run = 0; image_run < ew_doc.run_count; ++image_run)
        if (ew_doc.runs[image_run].kind == EW_RUN_IMAGE) break;
      if (image_run < ew_doc.run_count) {
        draw();
        ew_images_load();
        if (ew_image_reflow && ew_images_resized()) {
          ew_parse_source(current);
          dirty |= DRAW_PAGE | DRAW_TITLE;
        } else dirty |= DRAW_IMAGES;
      }
    }
    ew_fetch_truncated = html_truncated;
  }
  measure_page();
  {
    const char *fragment = strchr(current, '#');
    int max = ew_doc.height - (bottom() - top());
    if (fragment) {
      int y = ew_anchor_y(fragment + 1);
      if (y >= 0) scroll = y;
      if (max < 0) max = 0;
      if (scroll > max) scroll = max;
    }
  }
  if (ew_image_document_error()[0])
    message(ew_image_document_error());
  else if (ew_source_error()[0])
    message(ew_source_error());
  else if (ew_doc.truncated || ew_fetch_truncated)
    message("Page truncated: memory limit reached");
  else if (history_limited)
    message("History unavailable: not enough memory");
  else
    message("");
  dirty |= DRAW_STATUS;
  return 1;
}
static void history_go(int index) {
  if (index < 0 || index >= hcount) return;
  if (editing) {
    editing = 0;
    dirty |= DRAW_FOCUS | DRAW_ADDRESS | DRAW_STATUS;
  }
  ew_copy_from_far(address, history[index], sizeof(address));
  if (load(address, NULL, 0)) hpos = index;
}
static void image_map(const struct ew_run EW_FAR *r, int x, int y) {
  unsigned mx, my, length, at, extra;
  char suffix[24], *fragment;
  if (ew_image_map_point(r, x, y, &mx, &my)) return;
  ew_copy_from_far(address, ew_doc.links[r->link - 1].url, sizeof(address));
  length = strlen(address);
  fragment = strchr(address, '#');
  at = fragment ? (unsigned)(fragment - address) : length;
  snprintf(suffix, sizeof(suffix), "?%u,%u", mx, my);
  extra = strlen(suffix);
  if (length + extra >= sizeof(address)) { message("Image map URL is too long"); return; }
  memmove(address + at + extra, address + at, length - at + 1);
  memcpy(address + at, suffix, extra);
  load(address, NULL, 1);
}
static int same_radio(unsigned a, unsigned b) {
  struct ew_link *first = &ew_doc.links[a], *second = &ew_doc.links[b];
  return first->kind == EW_RUN_RADIO && second->kind == EW_RUN_RADIO &&
         first->name[0] && first->form == second->form && !strcmp(first->name, second->name);
}
static int radio_tabstop(unsigned index) {
  unsigned i, first = index;
  if (ew_doc.links[index].checked || !ew_doc.links[index].name[0]) return 1;
  for (i = 0; i < ew_doc.link_count; i++) if (same_radio(index, i)) {
    if (ew_doc.links[i].checked) return 0;
    if (i < first) first = i;
  }
  return first == index;
}
static void focus_visible(void) {
  unsigned i;
  for (i = 0; i < ew_doc.run_count; i++)
    if ((int)ew_doc.runs[i].link == focused + 1) {
      int y = ew_doc.runs[i].y;
      int x = ew_doc.runs[i].x;
      if (y < scroll)
        scroll = y;
      else if (y > scroll + bottom() - top() - 18)
        scroll = y - (bottom() - top()) + 18;
      if (x < hscroll) hscroll = x;
      else if (x >= hscroll + PW) hscroll = x - (PW - 16);
      break;
    }
  field_pos = ew_doc.links[focused].kind == EW_RUN_PASSWORD
                  ? strlen(ew_doc.links[focused].value) : 0;
  dirty |= DRAW_FOCUS | DRAW_STATUS;
}
static void focus_next(int delta) {
  int tries = ew_doc.link_count;
  if (!tries) return;
  do {
    focused += delta;
    if (focused < 0) focused = ew_doc.link_count - 1;
    if (focused >= (int)ew_doc.link_count) focused = 0;
  } while ((ew_doc.links[focused].kind == 6 ||
            (ew_doc.links[focused].kind == EW_RUN_RADIO && !radio_tabstop(focused))) && --tries);
  focus_visible();
}
static void radio_move(int delta) {
  int next = focused, tries = ew_doc.link_count;
  while (tries--) {
    next += delta;
    if (next < 0) next = ew_doc.link_count - 1;
    if (next >= (int)ew_doc.link_count) next = 0;
    if (same_radio(focused, next)) {
      ew_radio_choose(next);
      focused = next;
      focus_visible();
      return;
    }
  }
}
static void activate(void) {
  static char url[EW_URL], post[512];
  struct ew_link *l;
  if (focused < 0)
    return;
  l = &ew_doc.links[focused];
  if (l->kind == 0) {
    ew_copy_from_far(url, l->url, sizeof(url));
    load(url, NULL, 1);
  } else if (l->kind == EW_RUN_CHECK) {
    l->checked = !l->checked;
    dirty |= DRAW_PAGE | DRAW_STATUS;
  } else if (l->kind == EW_RUN_RADIO) {
    ew_radio_choose(focused);
    dirty |= DRAW_PAGE | DRAW_STATUS;
  } else if (l->kind == EW_RUN_SELECT) {
    if (ew_select_count(focused)) {
      select_open = focused;
      select_cursor = ew_select_index(focused);
      if (select_cursor < 0) select_cursor = 0;
      select_first = 0;
      dirty |= DRAW_PAGE | DRAW_STATUS;
    }
  } else if (l->kind == EW_RUN_BUTTON || text_field(l->kind)) {
    if (ew_form_url(focused, url, sizeof(url), post, sizeof(post)))
      message("Cannot submit form");
    else
      load(url, ew_doc.forms[l->form - 1].post ? post : NULL, 1);
  }
}
/* The source behind a standalone GIF is the encoded document, not the
 * resized raster. Reuse the download dialog and its exclusive writer. */
static void start_image_save(void) {
  if (ew_document_type != EW_CONTENT_IMAGE || ew_image_document_error()[0] ||
      ew_image_lookup(current, NULL, NULL) < 0) return;
  chrome = 1;
  dirty |= DRAW_ALL;
  if (ew_fetch_truncated || !ew_source_length || ew_source_error()[0]) {
    message(ew_fetch_truncated ? "Cannot save a truncated image" :
             ew_source_error()[0] ? ew_source_error() :
             "Original image unavailable; reload to save");
    return;
  }
  strcpy(download_name, "/root/image.gif");
  strcpy(address, current);
  download_pos = strlen(download_name);
  download_edit = image_save = 1;
  download_button = editing = 0;
  hovered = -1;
  ew_cursor_shape(0);
  message("Choose a filename for the image");
}
static void choose_image_menu(unsigned row) {
  int choice = image_menu;
  image_menu = 0;
  dirty |= DRAW_ALL;
  if (choice < 0) {
    if (row < sizeof(viewer_keys)) {
      chrome = 0;
      image_view_key(viewer_keys[row]);
    } else if (row == sizeof(viewer_keys)) start_image_save();
  }
  else if (choice > 0 && (unsigned)choice <= ew_doc.run_count) {
    static char url[EW_URL];
    int from = hpos;
    int shifts = hcount == EW_HISTORY && hpos == hcount - 1;
    const struct ew_run EW_FAR *r = &ew_doc.runs[choice - 1];
    if (r->kind != EW_RUN_IMAGE || !ew_doc.text || r->off >= ew_doc.text_len) return;
    ew_copy_from_far(url, ew_doc.text + r->off, sizeof(url));
    if (url[0] && load(url, NULL, 1) && ew_document_type == EW_CONTENT_IMAGE &&
        !ew_image_document_error()[0]) {
      view_return = from - shifts;
      chrome = 0;
      dirty |= DRAW_ALL;
    }
  }
}
static void key(int k) {
  int max = ew_doc.height - (bottom() - top());
  unsigned n;
  /* Do not use Ctrl-I/H: they are indistinguishable from Tab/Backspace.
   * Aliases take the existing paths, including modal editing behaviour. */
  if (k == EW_CTRL('L')) k = EW_KEY_F6;
  else if (k == EW_CTRL('R')) k = EW_KEY_F5;
  else if (k == EW_CTRL('V')) k = EW_KEY_F2;
  else if (k == EW_CTRL('T')) k = EW_KEY_F3;
  else if (k == EW_CTRL('N')) k = EW_KEY_TAB;
  else if (k == EW_CTRL('W')) k = EW_KEY_BACKTAB;
  else if (k == EW_CTRL('D')) {
    /* Repaint only: keep the URL, history, forms and decoded images intact. */
    dirty |= DRAW_ALL;
    return;
  }
  if (image_menu) {
    if (k == EW_KEY_ENTER) choose_image_menu(0);
    else if (k != EW_KEY_NONE) { image_menu = 0; dirty |= DRAW_ALL; }
    return;
  }
  if (k == EW_CTRL('S') && !download_edit && !editing && select_open < 0 &&
      ew_document_type == EW_CONTENT_IMAGE) {
    start_image_save();
    return;
  }
  if (download_edit) {
#ifdef ELKSWEB_NANOX
    if (picker_pid > 0) {
      if (k == EW_KEY_ESC) {
        cancel_picker();
        message("Folder selection cancelled");
      }
      return;
    }
    if (download_button == 2 && (k == EW_KEY_ENTER || k == ' ')) {
      browse_download();
      return;
    }
#endif
    n = strlen(download_name);
    if (k == EW_KEY_ESC) { download_edit = 0; dirty |= DRAW_PAGE | DRAW_TITLE | DRAW_ADDRESS; message(image_save ? "Image save cancelled" : "Download cancelled"); }
    else if (k == EW_KEY_TAB)
      download_button = (download_button + 1) % DOWNLOAD_CONTROLS;
    else if (k == EW_KEY_BACKTAB)
      download_button = (download_button + DOWNLOAD_CONTROLS - 1) % DOWNLOAD_CONTROLS;
    else if (k == EW_KEY_F6 || k == 12) { download_edit = 0; dirty |= DRAW_PAGE | DRAW_TITLE; key(k); }
    else if (k == EW_KEY_ENTER || (download_button && k == ' ')) {
      static unsigned char buffer[512];
      uint32_t offset = 0;
      int out = open(download_name, O_WRONLY | O_CREAT | O_EXCL, 0600);
      int failed = 0, full = 0;
      if (out < 0) { message(errno == EEXIST ? "File exists: choose another name" :
                             errno == ENOSPC ? "Destination full: choose another location" :
                             "Cannot create output file"); return; }
      while (offset < ew_source_length && !failed) {
        unsigned i, count = ew_source_length - offset > sizeof(buffer) ?
                             sizeof(buffer) : (unsigned)(ew_source_length - offset);
        unsigned done = 0;
        for (i = 0; i < count; i++) buffer[i] = ew_source_byte(offset + i);
        if (ew_source_error()[0] || ew_net_progress("Saving file...")) {
          failed = 1; break;
        }
        while (done < count) {
          int wrote = write(out, buffer + done, count - done);
          if (wrote < 0 && errno == EINTR) continue;
          if (wrote <= 0) {
            full = wrote < 0 && errno == ENOSPC;
            failed = 1;
            break;
          }
          done += wrote;
        }
        offset += count;
      }
      if (close(out) && !failed) { full = errno == ENOSPC; failed = 1; }
      if (failed) {
        if (unlink(download_name))
          message(full ? "Destination full; incomplete file remains" :
                         "Save failed; incomplete file remains");
        else
          message(full ? "Destination full; incomplete file removed" :
                         "Save failed or cancelled; incomplete file removed");
      } else {
        /* DOS FAT may still hold the directory entry and data in ELKS buffers. */
        sync();
        download_edit = 0;
        dirty |= DRAW_TITLE | DRAW_ADDRESS;
        message("File saved");
      }
    } else if (download_button) { /* Typing does not edit an unfocused field. */ }
    else if (k == EW_KEY_HOME) download_pos = 0;
    else if (k == EW_KEY_END) download_pos = n;
    else if (k == EW_KEY_LEFT && download_pos) download_pos--;
    else if (k == EW_KEY_RIGHT && download_pos < n) download_pos++;
    else if (k == EW_KEY_BACKSPACE && download_pos) {
      download_pos--;
      memmove(download_name + download_pos, download_name + download_pos + 1,
               n - download_pos);
    } else if (k == EW_KEY_DELETE && download_pos < n)
      memmove(download_name + download_pos, download_name + download_pos + 1,
               n - download_pos);
    else if (k >= 32 && k < 127 && n + 1 < sizeof(download_name)) {
      memmove(download_name + download_pos + 1, download_name + download_pos,
               n - download_pos + 1);
      download_name[download_pos++] = k;
    }
    dirty |= download_edit ? DRAW_DOWNLOAD : DRAW_PAGE;
    return;
  }
  if (select_open >= 0) {
    int count = ew_select_count(select_open);
    if (k == EW_KEY_UP && select_cursor > 0) select_cursor--;
    else if (k == EW_KEY_DOWN && select_cursor + 1 < count) select_cursor++;
    else if (k == EW_KEY_HOME) select_cursor = 0;
    else if (k == EW_KEY_END) select_cursor = count - 1;
    else if (k == EW_KEY_ENTER || k == ' ') {
      ew_select_choose(select_open, select_cursor);
      select_open = -1;
    } else if (k == EW_KEY_ESC) select_open = -1;
    else if (k == EW_KEY_TAB || k == EW_KEY_BACKTAB || k == EW_KEY_F6) {
      select_open = -1;
      key(k);
    }
    dirty |= DRAW_PAGE | DRAW_STATUS;
    return;
  }
  /* Saving exposes the status bar; Escape must still leave a page-opened image. */
  if (k == EW_KEY_ESC && !editing && view_return >= 0) {
    chrome = 1;
    dirty |= DRAW_ALL;
    history_go(view_return);
    return;
  }
  if (viewing_image() && (k == EW_KEY_ESC || k == EW_CTRL('B') ||
                          k == EW_CTRL('F') || k == EW_KEY_F6)) {
    chrome = 1;
    dirty |= DRAW_ALL;
    if (k == EW_KEY_ESC) return;
  }
  if (viewing_image() && image_view_key(k)) return;
  if (k == EW_KEY_F6 || k == 12) {
    if (!chrome) dirty |= DRAW_ALL;
    dirty |= DRAW_ADDRESS;
    editing = 1;
    chrome = 1;
    selectall = 1;
    address_pos = 0;
    strcpy(address, current);
    dirty |= DRAW_FOCUS | DRAW_STATUS;
    return;
  }
  if (k == EW_KEY_F2) {
    inverse = !inverse;
    dirty |= DRAW_ALL;
    return;
  }
  if (k == EW_KEY_F3) {
    chrome = !chrome;
    dirty |= DRAW_ALL;
    return;
  }
  if (editing) {
    n = strlen(address);
    if (k == EW_KEY_ESC) {
      editing = 0;
      dirty |= DRAW_ADDRESS | DRAW_FOCUS | DRAW_STATUS;
      return;
    }
    if (k == EW_KEY_ENTER) {
      const char *scheme = strchr(address, ':');
      /* Only typed addresses default to HTTP. Keep explicit file: paths and
       * schemes; a hostname:port is still a bare Internet address. */
      if (n && address[0] != '/' &&
          !(scheme && scheme[1] == '/' && scheme[2] == '/') &&
          strncmp(address, "file:", 5)) {
        if (n + 7 >= sizeof(address)) {
          message("Address is too long");
          return;
        }
        memmove(address + 7, address, n + 1);
        memcpy(address, "http://", 7);
      }
      editing = 0;
      dirty |= DRAW_ADDRESS | DRAW_FOCUS | DRAW_STATUS;
      load(address, NULL, 1);
      return;
    }
    if (address_pos > n)
      address_pos = n;
    if (k == EW_KEY_LEFT) {
      if (selectall) {
        address_pos = 0;
        selectall = 0;
      } else if (address_pos)
        address_pos--;
      dirty |= DRAW_ADDRESS;
      return;
    }
    if (k == EW_KEY_RIGHT) {
      if (selectall) {
        address_pos = n;
        selectall = 0;
      } else if (address_pos < n)
        address_pos++;
      dirty |= DRAW_ADDRESS;
      return;
    }
    if (k == EW_KEY_HOME) {
      address_pos = 0;
      selectall = 0;
      dirty |= DRAW_ADDRESS;
      return;
    }
    if (k == EW_KEY_END) {
      address_pos = n;
      selectall = 0;
      dirty |= DRAW_ADDRESS;
      return;
    }
    if (k == EW_KEY_BACKSPACE || k == EW_KEY_DELETE) {
      if (selectall) {
        address[0] = 0;
        address_pos = 0;
      } else if (k == EW_KEY_BACKSPACE && address_pos) {
        address_pos--;
        memmove(address + address_pos, address + address_pos + 1,
                n - address_pos);
      } else if (k == EW_KEY_DELETE && address_pos < n)
        memmove(address + address_pos, address + address_pos + 1,
                n - address_pos);
      selectall = 0;
      dirty |= DRAW_ADDRESS;
      return;
    }
    if (k >= 32 && k < 127) {
      if (selectall) {
        address[0] = 0;
        n = address_pos = 0;
      }
      selectall = 0;
      if (n + 1 < sizeof(address)) {
        memmove(address + address_pos + 1, address + address_pos,
                n - address_pos + 1);
        address[address_pos++] = k;
      }
      dirty |= DRAW_ADDRESS;
    }
    return;
  }
  if (k == EW_KEY_ESC) {
    stopping = 1;
    return;
  }
  if (k == EW_KEY_F5) {
    load(current, NULL, 0);
    return;
  }
  if (k == EW_CTRL('G')) {
#ifndef EW_HELP_PAGE
#define EW_HELP_PAGE "/lib/web/keys.htm"
#endif
    /* An incomplete installation must not replace the current document. */
    if (access(EW_HELP_PAGE, R_OK)) message("Keyboard help missing: reinstall elksweb");
    else load("file:" EW_HELP_PAGE, NULL, 1);
    return;
  }
  if (k == EW_CTRL('B') || k == EW_CTRL('F')) {
    int next = hpos + (k == EW_CTRL('B') ? -1 : 1);
    if (next >= 0 && next < hcount) history_go(next);
    return;
  }
  if (k == EW_KEY_TAB) {
    focus_next(1);
    return;
  }
  if (k == EW_KEY_BACKTAB) {
    focus_next(-1);
    return;
  }
  if (k == EW_KEY_ENTER) {
    activate();
    return;
  }
  if (k == ' ' && focused >= 0 &&
      (ew_doc.links[focused].kind == EW_RUN_CHECK ||
       ew_doc.links[focused].kind == EW_RUN_RADIO ||
       ew_doc.links[focused].kind == EW_RUN_SELECT)) {
    activate();
    return;
  }
  if (focused >= 0 && ew_doc.links[focused].kind == EW_RUN_SELECT &&
      (k == EW_KEY_UP || k == EW_KEY_DOWN)) {
    int index = ew_select_index(focused) + (k == EW_KEY_UP ? -1 : 1);
    if (index >= 0 && index < (int)ew_select_count(focused))
      ew_select_choose(focused, index);
    dirty |= DRAW_PAGE | DRAW_STATUS;
    return;
  }
  if (focused >= 0 && ew_doc.links[focused].kind == EW_RUN_RADIO &&
      (k == EW_KEY_UP || k == EW_KEY_DOWN || k == EW_KEY_LEFT || k == EW_KEY_RIGHT)) {
    radio_move(k == EW_KEY_UP || k == EW_KEY_LEFT ? -1 : 1);
    return;
  }
  if (focused >= 0 && text_field(ew_doc.links[focused].kind)) {
    struct ew_link *l = &ew_doc.links[focused];
    n = strlen(l->value);
    if (field_pos > n)
      field_pos = n;
    if (k == EW_KEY_LEFT) {
      field_pos=ew_text_step(l->value,field_pos,-1);
      dirty |= DRAW_FOCUS;
      return;
    }
    if (k == EW_KEY_RIGHT) {
      field_pos=ew_text_step(l->value,field_pos,1);
      dirty |= DRAW_FOCUS;
      return;
    }
    if (k == EW_KEY_HOME) {
      field_pos = 0;
      dirty |= DRAW_FOCUS;
      return;
    }
    if (k == EW_KEY_END) {
      field_pos = n;
      dirty |= DRAW_FOCUS;
      return;
    }
    if (k == EW_KEY_BACKSPACE || k == EW_KEY_DELETE) {
      unsigned end=field_pos;
      if (k==EW_KEY_BACKSPACE && field_pos)
        field_pos=ew_text_step(l->value,field_pos,-1);
      else if (k==EW_KEY_DELETE && field_pos<n)
        end=ew_text_step(l->value,field_pos,1);
      memmove(l->value+field_pos,l->value+end,n-end+1);
      dirty |= DRAW_FOCUS;
      return;
    }
    if (k >= 32 && k < 127) {
      if (n + 1 < EW_FIELD_VALUE) {
        memmove(l->value + field_pos + 1, l->value + field_pos,
                n - field_pos + 1);
        l->value[field_pos++] = k;
      }
      dirty |= DRAW_FOCUS;
      return;
    }
  }
  if (k == EW_KEY_BACKSPACE) {
    if (hpos > 0)
      history_go(hpos - 1);
    return;
  }
  if (k == EW_KEY_RIGHT) {
    hscroll += 8;
    if (hscroll > page_width - PW) hscroll = page_width - PW;
    dirty |= DRAW_PAGE | DRAW_STATUS;
    return;
  }
  if (k == EW_KEY_LEFT) {
    hscroll -= 8;
    if (hscroll < 0) hscroll = 0;
    dirty |= DRAW_PAGE | DRAW_STATUS;
    return;
  }
  if (k == EW_KEY_UP)
    scroll -= EW_BODY_HEIGHT+1;
  else if (k == EW_KEY_DOWN)
    scroll += EW_BODY_HEIGHT+1;
  else if (k == EW_KEY_PGUP)
    scroll -= bottom() - top() - EW_BODY_HEIGHT-1;
  else if (k == EW_KEY_PGDN)
    scroll += bottom() - top() - EW_BODY_HEIGHT-1;
  else if (k == EW_KEY_HOME)
    scroll = 0;
  else if (k == EW_KEY_END)
    scroll = max;
  else
    return;
  if (scroll < 0)
    scroll = 0;
  if (max < 0)
    max = 0;
  if (scroll > max)
    scroll = max;
  dirty |= DRAW_SCROLL;
}
static int image_context(int x, int y) {
  int i;
  if (viewing_image()) return -1;
  if (ew_document_type == EW_CONTENT_IMAGE || editing ||
      x < 0 || x >= PW || y < top() || y >= bottom()) return 0;
  for (i = (int)ew_doc.run_count - 1; i >= 0; --i) {
    const struct ew_run EW_FAR *r = &ew_doc.runs[i];
    int left = r->x - hscroll, base = top() + r->y - scroll;
    if (r->kind == EW_RUN_IMAGE && x >= left && x < left + r->n &&
        y >= base && y < base + r->w) return i + 1;
  }
  return 0;
}
static void mouse_event(const struct ew_mouse_event *event) {
  unsigned i;
  int y, width, height;
  mouse_x = event->x;
  mouse_y = event->y;
  mouse_active = 1;
  if (image_menu && (event->pressed & EW_MOUSE_LEFT)) {
    if (mouse_x >= image_menu_x && mouse_x < image_menu_x + IMAGE_MENU_W &&
        mouse_y >= image_menu_y && mouse_y < image_menu_y + image_menu_height())
      choose_image_menu((mouse_y-image_menu_y)/IMAGE_MENU_H);
    else { image_menu = 0; dirty |= DRAW_ALL; }
    return;
  }
  if (!download_edit && select_open < 0 && (event->pressed & EW_MOUSE_RIGHT)) {
    if (image_menu) dirty |= DRAW_ALL;
    image_menu = image_context(mouse_x, mouse_y);
    if (image_menu) {
      image_menu_x = mouse_x;
      image_menu_y = mouse_y;
      if (image_menu_x > SW - IMAGE_MENU_W) image_menu_x = SW - IMAGE_MENU_W;
      if (image_menu_y > EW_SCREEN_HEIGHT - image_menu_height())
        image_menu_y = EW_SCREEN_HEIGHT - image_menu_height();
      scroll_drag = 0;
      dirty |= DRAW_IMAGE_MENU;
      return;
    }
  }
  if (image_menu) {
    ew_cursor_show(mouse_x, mouse_y);
    return;
  }
  if (viewing_image()) {
    ew_cursor_show(mouse_x, mouse_y);
    return;
  }
  if (download_edit) {
#ifdef ELKSWEB_NANOX
    if (picker_pid > 0) return;
#endif
    if (event->pressed & EW_MOUSE_LEFT) {
      if (mouse_y >= 128 && mouse_y < 128+EW_CONTROL_HEIGHT &&
          mouse_x >= download_button_x() && mouse_x < download_button_x() + 75) {
        download_button = 1;
        key(EW_KEY_ENTER);
      }
#ifdef ELKSWEB_NANOX
      else if (mouse_y >= 128 && mouse_y < 128+EW_CONTROL_HEIGHT &&
               mouse_x >= download_button_x()+83 && mouse_x < download_button_x()+158) {
        download_button = 2;
        dirty |= DRAW_DOWNLOAD;
        browse_download();
      }
#endif
      else if (mouse_y >= 102 && mouse_y < 102+EW_CONTROL_HEIGHT &&
               mouse_x >= download_x() && mouse_x < download_x() + download_w()) {
        unsigned start = 0;
        while (start < download_pos &&
               ew_body_width(download_name + start, download_pos - start, 0) > download_w() - 11)
          start++;
        download_pos = start;
        while (download_name[download_pos] && download_x() + 3 +
               ew_body_width(download_name + start, download_pos - start + 1, 0) < mouse_x)
          download_pos++;
        download_button = 0;
        dirty |= DRAW_DOWNLOAD;
      } else if (mouse_y >= NAV_Y && mouse_y < NAV_Y+EW_CONTROL_HEIGHT) {
        download_edit = 0;
        dirty |= DRAW_PAGE | DRAW_TITLE | DRAW_ADDRESS;
        if (mouse_x >= hx(63)) key(EW_KEY_F6);
        else message(image_save ? "Image save cancelled" : "Download cancelled");
      }
    }
    ew_cursor_show(mouse_x, mouse_y);
    return;
  }
  if (select_open >= 0 && (event->pressed & EW_MOUSE_LEFT)) {
    select_geometry();
    if (ew_select_count(select_open) > 8 &&
        mouse_x >= select_x + select_width - 13 && mouse_x < select_x + select_width &&
        mouse_y > select_y && mouse_y < select_y + select_rows * EW_SELECT_ROW + 1) {
      if (mouse_y < select_y + EW_SELECT_ROW && select_first > 0) select_first--;
      else if (mouse_y >= select_y + select_rows * EW_SELECT_ROW - EW_SELECT_ROW &&
               select_first + select_rows < (int)ew_select_count(select_open))
        select_first++;
      if (select_cursor < select_first) select_cursor = select_first;
      if (select_cursor >= select_first + select_rows)
        select_cursor = select_first + select_rows - 1;
      dirty |= DRAW_PAGE | DRAW_STATUS;
      return;
    }
    if (mouse_x >= select_x && mouse_x < select_x + select_width &&
        mouse_y > select_y && mouse_y < select_y + 1 + select_rows * EW_SELECT_ROW)
      ew_select_choose(select_open, select_first + (mouse_y - select_y - 1) / EW_SELECT_ROW);
    select_open = -1;
    dirty |= DRAW_PAGE | DRAW_STATUS;
    return;
  }
  if (!(event->buttons & EW_MOUSE_LEFT))
    scroll_drag = 0;
  if ((event->pressed & EW_MOUSE_LEFT) && mouse_x >= PW && mouse_y >= top() &&
      mouse_y < bottom()) {
    int thumb_y, thumb_h;
    thumb(&thumb_y, &thumb_h);
    drag_offset = mouse_y >= thumb_y && mouse_y < thumb_y + thumb_h
                      ? mouse_y - thumb_y
                      : thumb_h / 2;
    scroll_drag = 1;
  }
  if (scroll_drag) {
    int thumb_y, thumb_h, range;
    int max = ew_doc.height - (bottom() - top());
    thumb(&thumb_y, &thumb_h);
    range = bottom() - top() - 2 - thumb_h;
    if (max < 0)
      max = 0;
    scroll =
        range > 0
            ? (int)((long)(mouse_y - top() - 1 - drag_offset) * max / range)
            : 0;
    if (scroll < 0)
      scroll = 0;
    if (scroll > max)
      scroll = max;
    dirty |= DRAW_SCROLL;
    return;
  }
  if (!(event->pressed & EW_MOUSE_LEFT)) {
    int over = select_open >= 0 ? -1 : hit_link(mouse_x, mouse_y);
    if (over != hovered) { hovered = over; dirty |= DRAW_STATUS; }
    ew_cursor_shape(over >= 0);
    ew_cursor_show(mouse_x, mouse_y);
    return;
  }
  if (chrome && mouse_y >= NAV_Y && mouse_y < NAV_Y+EW_CONTROL_HEIGHT) {
    if (mouse_x < hx(31)) {
      if (hpos > 0)
        history_go(hpos - 1);
    } else if (mouse_x < hx(62)) {
      if (hpos + 1 < hcount)
        history_go(hpos + 1);
    } else
      key(EW_KEY_F6);
    return;
  }
  if (mouse_y < top() || mouse_y >= bottom())
    return;
  if (editing) dirty |= DRAW_ADDRESS | DRAW_STATUS;
  editing = 0;
  for (i = 0; i < ew_doc.run_count; i++) {
    struct ew_run EW_FAR *r = &ew_doc.runs[i];
    if (!r->link)
      continue;
    y = top() + r->y - scroll;
    height = run_height(r);
    width = run_width(r);
    if (mouse_x >= r->x - hscroll && mouse_x < r->x - hscroll + width && mouse_y >= y &&
        mouse_y < y + height) {
      unsigned start=0, offset=0, caret, next;
      char display[3*EW_FIELD_VALUE];
      struct ew_link *link=&ew_doc.links[r->link-1];
      if (text_field(link->kind)) {
        caret=field_display(link,display);
        if (focused==(int)r->link-1)
          start=field_start(link,display,caret,r->w-7);
        offset=ew_display_text(link->value,display,sizeof(display),start,
                                link->kind==EW_RUN_PASSWORD);
      }
      focused=r->link-1;
      field_pos=start;
      /* Loading is drawn before the fetch. Defer focus painting until after
       * activation, so navigation starts without repainting the old page. */
      dirty |= DRAW_STATUS;
      if (text_field(link->kind)) {
        while (link->value[field_pos]) {
          next=ew_text_step(link->value,field_pos,1);
          caret=ew_display_text(link->value,display,sizeof(display),next,
                                 link->kind==EW_RUN_PASSWORD);
          if (r->x-hscroll+3+ew_body_width(display+offset,caret-offset,0)>=mouse_x)
            break;
          field_pos=next;
        }
      } else if (r->kind == EW_RUN_IMAGE && ew_image_is_map(r) &&
                 ew_doc.links[focused].kind == 0)
        image_map(r, mouse_x - (r->x - hscroll), mouse_y - y);
      else
        activate();
      /* Successful navigation clears focus and queues the new page's image
       * update. A focus-only clip here would suppress those images, leaving
       * placeholders until another repaint. Failed navigation and controls
       * retain focus and still need their highlight/caret painted. */
      if (focused >= 0) dirty |= DRAW_FOCUS;
      return;
    }
  }
  focused = -1;
  dirty |= DRAW_FOCUS | DRAW_STATUS;
}
/* Both browsers and shared samples belong to elksweb. Keep old explicit
 * launch scripts working, and fall back for manually installed older assets. */
static const char *default_page(int colour)
{
  if (access("/lib/web/welcome.htm", R_OK) == 0)
    return "/lib/web/welcome.htm";
#ifdef ELKSWEB_NANOX
  (void)colour;
  if (access("/lib/web/welcnx.htm", R_OK) == 0)
    return "/lib/web/welcnx.htm";
  if (access("/lib/webnx/welcome.htm", R_OK) == 0)
    return "/lib/webnx/welcome.htm";
#else
  if (colour && access("/lib/web/color.htm", R_OK) == 0)
    return "/lib/web/color.htm";
  if (colour && access("/lib/elksweb/color.htm", R_OK) == 0)
    return "/lib/elksweb/color.htm";
  if (access("/lib/elksweb/welcome.htm", R_OK) == 0)
    return "/lib/elksweb/welcome.htm";
  if (access("/root/welcome.htm", R_OK) == 0)
    return "/root/welcome.htm";
  /* A manually installed colour-only page is also usable in monochrome. */
  if (access("/lib/web/color.htm", R_OK) == 0)
    return "/lib/web/color.htm";
  if (access("/lib/elksweb/color.htm", R_OK) == 0)
    return "/lib/elksweb/color.htm";
#endif
  return NULL;
}
int main(int argc, char **argv) {
  const char *url = NULL, *video_mode=NULL;
  int k, i;
  struct ew_mouse_event event;
  for (i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--version")) {
      puts(EW_APP_NAME " " EW_VERSION);
      return 0;
    } else if (!strcmp(argv[i], "-invert"))
      inverse = 1;
    else if (!strcmp(argv[i], "-video") && i+1<argc)
      video_mode=argv[++i];
    else if (!strcmp(argv[i], "-noimages"))
      load_images = 0;
    else if (!strcmp(argv[i], "-help") || !strcmp(argv[i], "--help")) {
      puts(EW_APP_NAME " " EW_VERSION "\n"
#ifdef ELKSWEB_NANOX
           "Usage: webnx [-video nanox|pc98] [-invert] [-noimages] [http://URL or file]\n"
#else
           "Usage: elksweb [-video cga|ega|vga|vga-mono|tandy|pcjr] [-invert] [-noimages] [http://URL or file]\n"
#endif
           "Ctrl-L address  Ctrl-R reload  Ctrl-D redraw  Ctrl-G help\n"
           "Ctrl-V invert/dark  Ctrl-T bars  Ctrl-B/F back/forward\n"
           "Tab/Ctrl-N next  Shift-Tab/Ctrl-W previous  Enter activate\n"
           "Arrows/PgUp/PgDn scroll  Esc exit  F2/F3/F5/F6 also supported");
      return 0;
    } else if (argv[i][0] == '-') {
      fprintf(stderr, EW_APP_NAME ": unknown option %s\n", argv[i]);
      return 2;
    } else
      url = argv[i];
  }
  if (!url && !default_page(0)) {
    fputs(EW_APP_NAME ": no welcome page. Install shared assets with\n"
          "  ept install -n elksweb\n"
          "or supply a URL or local file.\n", stderr);
    return 1;
  }
  k=ew_platform_init(video_mode);
  if (k) {
    if (k<0) fprintf(stderr, EW_APP_NAME ": %s\n", ew_platform_error());
    ew_source_free();
    return k<0 ? 1 : 0;
  }
  if (!url) url = default_page(ew_color);
  if (!url) { /* Assets may disappear between the preflight and video setup. */
    ew_platform_shutdown();
    ew_source_free();
    return 1;
  }
  signal(SIGINT, stopped);
  signal(SIGTERM, stopped);
  strcpy(ew_doc.title, EW_APP_NAME " " EW_VERSION);
  strcpy(status, "Starting...");
#ifndef ELKSWEB_NANOX
  draw();
#endif
  load(url, NULL, 1);
  while (!stopping) {
#ifdef ELKSWEB_NANOX
    poll_picker();
    if (ew_platform_exposed()) dirty |= DRAW_FRAME;
#endif
    if (dirty)
      draw();
    k = ew_getkey();
#ifdef ELKSWEB_NANOX
    if (ew_platform_closed()) { stopping = 1; break; }
#endif
    if (k) {
      if (hovered >= 0) { hovered = -1; dirty |= DRAW_STATUS; }
      ew_cursor_shape(0);
      mouse_active = 0;
      ew_cursor_hide();
      key(k);
    } else if (ew_mouse_read(&event))
      mouse_event(&event);
    else
      usleep(10000);
  }
#ifdef ELKSWEB_NANOX
  cancel_picker();
#endif
  ew_images_clear();
  for (i = 0; i < hcount; i++) ew_far_free(history[i]);
  ew_platform_shutdown();
  ew_source_free();
  printf(EW_APP_NAME " closed.\n");
  return 0;
}
