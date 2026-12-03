#include "qa_row1.h"
/* Actual browser renderer with a recording host framebuffer. Every write,
 * including same-color writes, is counted. Cursor sprite is intentionally off;
 * driver cursor/physical framebuffer behavior is covered separately. */
#include <errno.h>
#include <unistd.h>
/* Force ENOSPC after an actual short write to exercise partial-file cleanup. */
static int save_short_then_full;
static ssize_t qa_save_write(int fd, const void *data, size_t size) {
  if (save_short_then_full == 1) {
    save_short_then_full++;
    return write(fd, data, size > 7 ? 7 : size);
  }
  if (save_short_then_full == 2) { errno = ENOSPC; return -1; }
  return write(fd, data, size);
}
#define write qa_save_write
#define main qa_unused_repaint_main
#include "../src/main.c"
#undef main
#undef write

int ew_screen_height=200,ew_pixel_aspect=2,ew_screen_width=640,ew_color;
void ew_row4(int x,int y,const unsigned char *l,const unsigned char *m,int w){(void)x;(void)y;(void)l;(void)m;(void)w;}
static unsigned writes[480][640];
static unsigned char pixels[480][640];
static int clip_right=640, clip_top, clip_bottom=200;
static unsigned clears, scroll_copies;
static int last_scroll_top, last_scroll_bottom, last_scroll_delta;
void ew_clip(int right,int top_y,int bottom_y) {
  clip_right=right;clip_top=top_y;clip_bottom=bottom_y;
}
/* Independent logical-pixel implementation. The separate driver test verifies
 * that the real CGA/planar byte copies implement this same operation. */
void ew_scroll(int first,int last,int delta) {
  int y,x,step=delta>0?1:-1;
  ++scroll_copies;last_scroll_top=first;last_scroll_bottom=last;
  last_scroll_delta=delta;
  for(y=delta>0?first:last-1;y>=first && y<last;y+=step)
    if(y+delta>=first && y+delta<last)
      for(x=0;x<624;x++)pixels[y][x]=pixels[y+delta][x];
}
void ew_pixel(int x,int y,int color) {
  if(x<0 || x>=640 || y<0 || y>=ew_screen_height ||
     x>=clip_right || y<clip_top || y>=clip_bottom)return;
  ++writes[y][x];pixels[y][x]=(unsigned char)color;
}
void ew_hline(int x,int y,int width,int color) {
  int i;for(i=0;i<width;i++)ew_pixel(x+i,y,color);
}
void ew_vline(int x,int y,int height,int color) {
  int i;for(i=0;i<height;i++)ew_pixel(x,y+i,color);
}
void ew_fillrect(int x,int y,int width,int height,int color) {
  int i;for(i=0;i<height;i++)ew_hline(x,y+i,width,color);
}
void ew_rect(int x,int y,int width,int height,int color) {
  if(width<=0 || height<=0)return;
  ew_hline(x,y,width,color);ew_hline(x,y+height-1,width,color);
  ew_vline(x,y,height,color);ew_vline(x+width-1,y,height,color);
}
void ew_clear(int color) {
  int x,y;++clears;
  /* Real clear writes the entire framebuffer; it does not obey clipping. */
  for(y=0;y<ew_screen_height;y++)for(x=0;x<640;x++) {
    ++writes[y][x];pixels[y][x]=(unsigned char)color;
  }
}
void ew_cursor_show(int x,int y) {(void)x;(void)y;}
void ew_cursor_hide(void) {}
void ew_cursor_shape(int hand) {(void)hand;}
int ew_platform_init(const char *mode) {(void)mode;return 0;}
void ew_platform_shutdown(void) {}
const char *ew_platform_error(void) {return "";}
int ew_getkey(void) {return 0;}
int ew_mouse_present(void) {return 0;}
int ew_mouse_read(struct ew_mouse_event *event) {(void)event;return 0;}
void qa_repaint_writes_reset(void) {memset(writes,0,sizeof(writes));clears=scroll_copies=0;}
unsigned long qa_repaint_writes(int x0,int y0,int x1,int y1) {
  unsigned long n=0;int x,y;
  for(y=y0;y<y1;y++)for(x=x0;x<x1;x++)n+=writes[y][x];
  return n;
}
unsigned qa_repaint_clears(void) {return clears;}
void qa_repaint_prepare(const char *html,int height) {
  int hi;
  for(hi=0;hi<hcount;hi++)ew_far_free(history[hi]);
  memset(history,0,sizeof(history));hcount=0;hpos=-1;
  ew_images_clear();ew_source_free();
  ew_screen_height=height;ew_pixel_aspect=height==200?2:1;ew_color=0;
  ew_clip(640,0,height);
  focused=hovered=select_open=-1;
  scroll=hscroll=editing=download_edit=stopping=mouse_active=inverse=0;
  image_menu=image_save=view_width=view_height=view_left=view_top=0;view_return=-1;
  chrome=1;field_pos=address_pos=selectall=0;
  strcpy(current,"http://fixture.invalid/page.htm");strcpy(address,current);
  status[0]=0;
  ew_parse(html,current);measure_page();
  dirty=31;draw();qa_repaint_writes_reset();
}
void qa_repaint_key(int which) {
  static const int codes[]={EW_KEY_DOWN,EW_KEY_PGDN,EW_KEY_TAB,EW_KEY_F6,
    EW_KEY_LEFT,EW_KEY_ESC,EW_KEY_F2,EW_KEY_F3,EW_KEY_RIGHT};
  key(which>=0 && which<9 ? codes[which] : which);
  if(dirty)draw();
}
void qa_shortcut(int code) {key(code);if(dirty)draw();}
int qa_shortcut_inverse(void) {return inverse;}
int qa_shortcut_chrome(void) {return chrome;}
int qa_shortcut_focus(void) {return focused;}
int qa_shortcut_history(void) {return hcount;}
void qa_shortcut_stale_pixel(void) {pixels[0][0] ^= 1;}
void qa_repaint_status(const char *s) {message(s);if(dirty)draw();}
void qa_repaint_progress(const char *s) {ew_net_progress(s);}
void qa_repaint_hover(int x,int y) {
  struct ew_mouse_event e;memset(&e,0,sizeof(e));e.x=x;e.y=y;
  mouse_event(&e);if(dirty)draw();
}
void qa_repaint_edges(void) {
  unsigned i;
  /* Place alternating real glyph/box/rule runs across the viewport edges.
   * DOWN moves10px; top and bottom examples therefore straddle by4px. */
  for(i=0;i<ew_doc.run_count;i++) {
    struct ew_run *r=&ew_doc.runs[i];
    r->x=i%2 ? 620 : -4;
    r->y=i%2 ? bottom()-top()+6 : 6;
  }
  ew_doc.height=2000;key(EW_KEY_DOWN);
  /* Isolate the page pass to distinguish leaked glyph/control writes from
   * legitimate footer updates. The page bit is1 in both old/new main.c. */
  dirty=1;draw();
}
void qa_repaint_cleanup(void) {ew_images_clear();ew_source_free();}
static unsigned char snapshot[480][640];
void qa_repaint_snapshot(void) {memcpy(snapshot,pixels,sizeof(snapshot));}
unsigned qa_repaint_difference(int x0,int y0,int x1,int y1) {
  unsigned n=0;int x,y;
  for(y=y0;y<y1;y++)for(x=x0;x<x1;x++)n+=pixels[y][x]!=snapshot[y][x];
  return n;
}
int qa_repaint_load(const char *url) {int r=load(url,NULL,1);if(dirty)draw();return r;}
void qa_image_mouse(int x,int y,unsigned button) {
  struct ew_mouse_event e;
  memset(&e,0,sizeof(e));e.x=x;e.y=y;e.buttons=e.pressed=button;
  mouse_event(&e);if(dirty)draw();
}
int qa_context_first_image(void) {
  unsigned i;
  for(i=0;i<ew_doc.run_count;i++) {
    const struct ew_run *r=&ew_doc.runs[i];
    if(r->kind!=EW_RUN_IMAGE)continue;
    qa_image_mouse(r->x-hscroll+1,top()+r->y-scroll+1,EW_MOUSE_RIGHT);
    return image_menu;
  }
  return 0;
}
int qa_context_view_menu(void) {
  qa_image_mouse(ew_screen_width-1,ew_screen_height-1,EW_MOUSE_RIGHT);
  return image_menu;
}
void qa_context_choose(void) {
  qa_image_mouse(image_menu_x+1,image_menu_y+1,EW_MOUSE_LEFT);
}
void qa_context_choose_row(int row) {
  qa_image_mouse(image_menu_x+1,image_menu_y+row*IMAGE_MENU_H+1,EW_MOUSE_LEFT);
}
int qa_view_state(int i) {
  unsigned w,h;
  if (!image_view_size(&w,&h)) return -1;
  return i==0 ? (int)w : i==1 ? (int)h : i==2 ? view_left : view_top;
}
void qa_repaint_bad_address(const char *url) {
  key(EW_KEY_F6);strncpy(address,url,sizeof(address)-1);draw();
  qa_repaint_writes_reset();key(EW_KEY_ENTER);if(dirty)draw();
}
int qa_repaint_download(void) {return download_edit;}
void qa_repaint_save(const char *path) {
  strncpy(download_name,path,sizeof(download_name)-1);
  key(EW_KEY_ENTER);if(dirty)draw();
}

void qa_save_disk_full(const char *path) {
  save_short_then_full=1;
  qa_repaint_save(path);
  save_short_then_full=0;
}
void qa_save_truncated(void) {ew_fetch_truncated=1;}
void qa_save_drop_source(void) {ew_source_free();}

void qa_repaint_click_back(void) {
  struct ew_mouse_event e;memset(&e,0,sizeof(e));e.x=15;e.y=NAV_Y+2;
  e.buttons=e.pressed=EW_MOUSE_LEFT;mouse_event(&e);if(dirty)draw();
}
int qa_repaint_editing(void) {return editing;}
unsigned qa_repaint_full_equivalence(void) {
  qa_repaint_snapshot();dirty=31;draw();
  return qa_repaint_difference(0,0,640,ew_screen_height);
}

/* Scroll tests can queue independent UI damage before flushing the renderer. */
void qa_scroll_move(int target) {scroll=target;dirty|=DRAW_SCROLL;}
void qa_scroll_flush(void) {if(dirty)draw();}
void qa_scroll_queue_key(int which) {
  static const int codes[]={EW_KEY_DOWN,EW_KEY_UP,EW_KEY_PGDN,EW_KEY_PGUP,
    EW_KEY_TAB,EW_KEY_F6,EW_KEY_ESC,EW_KEY_F2,EW_KEY_F3,EW_KEY_RIGHT};
  key(which>=0 && which<10?codes[which]:which);
}
int qa_scroll_position(void) {return scroll;}
int qa_scroll_copies(void) {return scroll_copies;}
int qa_scroll_delta(void) {return last_scroll_delta;}
int qa_scroll_top(void) {return last_scroll_top;}
int qa_scroll_bottom(void) {return last_scroll_bottom;}
void qa_scroll_open_select(void) {
  unsigned i;for(i=0;i<ew_doc.link_count;i++)
    if(ew_doc.links[i].kind==EW_RUN_SELECT){focused=i;activate();break;}
}
void qa_scroll_drag_step(int amount) {
  int y,height;struct ew_mouse_event e;
  thumb(&y,&height);memset(&e,0,sizeof(e));e.x=630;e.y=y+height/2;
  e.buttons=e.pressed=EW_MOUSE_LEFT;mouse_event(&e);
  e.pressed=0;e.y+=amount;mouse_event(&e);
  e.buttons=0;mouse_event(&e);
}
int qa_scroll_loaded_images(void) {
  unsigned i;int count=0;
  for(i=0;i<ew_doc.run_count;i++)if(ew_doc.runs[i].kind==EW_RUN_IMAGE && ew_doc.runs[i].style!=255)count++;
  return count;
}

void qa_focus_step(int direction) {focus_next(direction); if(dirty)draw();}
void qa_focus_noimages(int enabled) {load_images=!enabled;}

/* Reference the original complete reparse/paint after image loading, not just
 * the optimized document's current runs. This catches stale layout as well as
 * missed/transparent pixels in the incremental image update. */
unsigned qa_repaint_reparse_equivalence(void) {
  qa_repaint_snapshot();
  ew_parse_source(current);measure_page();dirty=DRAW_ALL;draw();
  return qa_repaint_difference(0,0,640,ew_screen_height);
}

void qa_repaint_complete_images(void) {
  ew_images_load();dirty=DRAW_IMAGES;draw();
}
unsigned long qa_repaint_outside_images(void) {
  int x,y;unsigned i;unsigned long total=0;
  for(y=0;y<ew_screen_height;y++)for(x=0;x<640;x++) {
    for(i=0;i<ew_doc.run_count;i++) {
      const struct ew_run *r=&ew_doc.runs[i];
      if(r->kind==EW_RUN_IMAGE && r->style!=255 &&
          x>=r->x-hscroll && x<r->x-hscroll+r->n &&
          y>=top()+r->y-scroll && y<top()+r->y-scroll+r->w)break;
    }
    if(i==ew_doc.run_count)total+=writes[y][x];
  }
  return total;
}

const char *qa_address_value(void) {return address;}
const char *qa_address_status(void) {return status;}
void qa_address_base(const char *url) {strcpy(current,url);}

/* Dispatch a real left-button edge at a parsed link/control or blank viewport. */
void qa_repaint_click_link(int index) {
  unsigned i;
  struct ew_mouse_event e;
  memset(&e,0,sizeof(e));e.buttons=e.pressed=EW_MOUSE_LEFT;
  e.x=500;e.y=bottom()-5;
  for(i=0;i<ew_doc.run_count;i++) {
    struct ew_run *r=&ew_doc.runs[i];
    if(index>=0 && (int)r->link==index+1) {
      e.x=r->x-hscroll+2;e.y=top()+r->y-scroll+2;break;
    }
  }
  mouse_event(&e);if(dirty)draw();
}

/* Compare the actual painted address row with a requested address, restoring
 * the framebuffer afterward so a slow-response observer does not alter it. */
unsigned qa_address_painted_matches(const char *url) {
  const char *saved_loading=loading_url;
  int saved_dirty=dirty, saved_editing=editing, saved_download=download_edit;
  unsigned different;
  qa_repaint_snapshot();loading_url=url;editing=download_edit=0;
  dirty=DRAW_ADDRESS;draw();
  different=qa_repaint_difference(64,NAV_Y+1,640,NAV_Y+EW_CONTROL_HEIGHT-1);
  memcpy(pixels,snapshot,sizeof(pixels));
  loading_url=saved_loading;dirty=saved_dirty;editing=saved_editing;download_edit=saved_download;
  return !different;
}
const char *qa_current_url(void) {return current;}

/* Exercise the same renderer under the Nano-X compile-time paths. Real client
 * event/text transport is tested separately with the native Nano-X build. */
#ifdef ELKSWEB_NANOX
void ew_nanox_glyph(int x, int y, const unsigned char *glyph, int advance,
                    int height, int fg, int bg, int bold, int italic)
{
    int row, col, skew;
    unsigned char bits;
    if (bg >= 0) ew_fillrect(x, y, advance, height, bg);
    for (row = 0; row < height; row++) {
        bits = glyph[row];
        if (bold) bits |= bits >> 1;
        skew = italic ? (height - 1 - row) / 6 : 0;
        for (col = 0; col < advance; col++, bits <<= 1)
            if (bits & 128) ew_pixel(x + col + skew, y + row, fg);
    }
}
void ew_nanox_text_begin(void) {}
void ew_nanox_text_end(void) {}
int ew_nanox_progress_key(void) { return 0; }
int ew_platform_exposed(void) { return 0; }
int ew_platform_closed(void) { return 0; }
#endif
void qa_field_key(int code) {
  static const int codes[]={EW_KEY_LEFT,EW_KEY_RIGHT,EW_KEY_HOME,EW_KEY_END,
    EW_KEY_BACKSPACE,EW_KEY_DELETE,EW_KEY_ENTER};
  key(code>=0 && code<7 ? codes[code] : code);
  if(dirty)draw();
}
const char *qa_field_value(void) {return focused<0 ? "" : ew_doc.links[focused].value;}
unsigned qa_field_position(void) {return field_pos;}
int qa_field_band(int end) {
  unsigned i;int y,edge=end?top():bottom();
  for(i=0;i<ew_doc.run_count;i++) {
    struct ew_run *r=&ew_doc.runs[i];
    if((int)r->link!=focused+1)continue;
    y=top()+r->y-scroll+(end?run_height(r):0);
    if(end ? y>edge : y<edge)edge=y;
  }
  if(edge<top())edge=top();if(edge>bottom())edge=bottom();return edge;
}

void qa_download_key(int which) {
  static const int keys[]={EW_KEY_LEFT,EW_KEY_RIGHT,EW_KEY_HOME,EW_KEY_END,
    EW_KEY_BACKSPACE,EW_KEY_DELETE,EW_KEY_TAB,EW_KEY_BACKTAB};
  key(which >= 0 && which < 8 ? keys[which] : which);
  if(dirty)draw();
}
void qa_download_click_name(void) {
  struct ew_mouse_event e;memset(&e,0,sizeof(e));
  e.x=download_x()+8;e.y=105;e.buttons=e.pressed=EW_MOUSE_LEFT;
  mouse_event(&e);if(dirty)draw();
}
const char *qa_download_filename(void) {return download_name;}
void qa_download_style(int color, int inverted) {
  ew_color=color;inverse=inverted;dirty=DRAW_ALL;draw();
}
void qa_download_name(const char *name) {
  strncpy(download_name,name,sizeof(download_name)-1);
  download_name[sizeof(download_name)-1]=0;
  download_pos=strlen(download_name);dirty=DRAW_ALL;draw();
}

#ifdef ELKSWEB_NANOX
int qa_picker_tick(void) {
  poll_picker();
  if (dirty) draw();
  return picker_pid > 0;
}
void qa_picker_click(void) {
  struct ew_mouse_event e;
  memset(&e, 0, sizeof(e));
  e.x = download_button_x() + 92;
  e.y = 132;
  e.buttons = e.pressed = EW_MOUSE_LEFT;
  mouse_event(&e);
  if (dirty) draw();
}
#endif
