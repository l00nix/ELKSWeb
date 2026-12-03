/* Validate the viewer's actual rectangle blit against an independent whole
 * framebuffer repaint, with deterministic time and a real decoded GIF. */
#define ew_row4 unused_row4
#include "qa_repaint_shim.c"
#undef ew_row4
#include <sys/time.h>

static unsigned long tick;
int gettimeofday(struct timeval *tv, void *tz) {
  (void)tz;
  tv->tv_sec=tick/1000; tv->tv_usec=(tick%1000)*1000;
  return 0;
}
void ew_row4(int x,int y,const unsigned char *line,const unsigned char *mask,int w) {
  int i;
  for(i=0;i<w;i++) if (!mask || mask[i/8]&(128>>(i%8))) {
    unsigned n=i+(x&1);
    ew_pixel(x+i,y,(line[n/2]>>(n%2 ? 0 : 4))&15);
  }
}
int main(int argc,char **argv) {
  static unsigned char original[480][640], partial[480][640];
  unsigned w,h,step;
  int x,y,i,j,x0,x1,y0,y1,changed;
  if(argc<3) return 1;
  ew_color=1;ew_pixel_aspect=1;ew_screen_height=200;ew_screen_width=320;
  viewer_title=argv[1];chrome=0;
  strcpy(current,argv[1]);
  if(ew_source_local(current) || ew_images_load_viewer(current)) return 2;
  ew_document_type=EW_CONTENT_IMAGE;
  viewer_run.kind=EW_RUN_IMAGE;ew_doc.runs=&viewer_run;ew_doc.run_count=1;
  for(i=0;i<atoi(argv[2]);i++) image_view_key('+');
  if(atoi(argv[2])==2){image_view_key(EW_KEY_RIGHT);image_view_key(EW_KEY_RIGHT);}
  if(!image_view_size(&w,&h))return 3;
  x=w>(unsigned)SW ? -view_left : (SW-(int)w)/2;
  y=h>(unsigned)EW_SCREEN_HEIGHT ? -view_top : (EW_SCREEN_HEIGHT-(int)h)/2;
  x0=x+(118UL*w+173)/174;x1=x+(130UL*w+173)/174;
  y0=y+(13UL*h+79)/80;y1=y+(19UL*h+79)/80;
  dirty=DRAW_ALL;draw();
  for(step=0;step<2;step++){
    memcpy(original,pixels,sizeof(original));
    qa_repaint_writes_reset();viewer_tick();
    tick+=step ? 159 : 4799;viewer_tick();
    if(qa_repaint_writes(0,0,SW,EW_SCREEN_HEIGHT))return 4;
    tick++;viewer_tick();changed=0;
    for(j=0;j<EW_SCREEN_HEIGHT;j++)for(i=0;i<SW;i++){
      if(writes[j][i] && (i<x0 || i>=x1 || j<y0 || j>=y1))return 5;
      if(original[j][i]!=pixels[j][i])changed++;
    }
    if(!changed)return 6;
    memcpy(partial,pixels,sizeof(partial));
    dirty=DRAW_ALL;draw();
    if(memcmp(partial,pixels,sizeof(partial)))return 7;
  }
  ew_images_clear();ew_source_free();return 0;
}
