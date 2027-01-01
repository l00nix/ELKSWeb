#!/usr/bin/env python3
"""Create a disposable native timing build from an unmodified browser main.c.

Run the resulting browser with a local abpage.htm fixture and -video MODE.
Measure the existing load, final draw, and seven normal scroll-key paths;
the output is printed only after the graphics console has been restored.
"""
import sys
from pathlib import Path

def instrument(source):
    def replace(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError("Timing harness requires the matching browser source: " + old)
        source = source.replace(old, new)

    replace('#include <errno.h>', '#include <errno.h>\n#include <sys/time.h>\nstatic unsigned long ab_ms(void) { struct timeval tv; gettimeofday(&tv,0); return (unsigned long)tv.tv_sec*1000UL+tv.tv_usec/1000UL; }')
    old = '''  int k, i;
  struct ew_mouse_event event;'''
    replace(old, old + '''
  static const int ab_keys[]={EW_KEY_DOWN,EW_KEY_DOWN,EW_KEY_DOWN,EW_KEY_UP,
                             EW_KEY_PGDN,EW_KEY_PGUP,EW_KEY_HOME};
  static const char *ab_names[]={"down1","down2","down3","up1","pgdn","pgup","home"};
  unsigned long ab_begin,ab_paint,ab_page_ms,ab_final_ms,ab_sum=0,ab_times[7];
  int ab_positions[7],ab_ok,ab_count=0,ab_height,ab_runs,ab_changed=0;''')
    replace('''  load_initial(url);
  while (!stopping) {''', '''  ab_begin=ab_ms();
  ab_ok=load_initial(url);
  ab_paint=ab_ms();
  if(dirty)draw();
  ab_final_ms=ab_ms()-ab_paint;
  ab_page_ms=ab_ms()-ab_begin;
  ab_height=ew_doc.height;ab_runs=ew_doc.run_count;
  if(ew_doc.truncated||ew_fetch_truncated||ab_height<=bottom()-top())ab_ok=0;
  if(ab_ok) {
    sleep(2);
    for(i=0;i<7;i++) {
      int before=scroll;
      if(ew_getkey()==EW_KEY_ESC){ab_ok=0;break;}
      ab_begin=ab_ms();
      key(ab_keys[i]);
      if(dirty)draw();
      ab_times[i]=ab_ms()-ab_begin;
      ab_sum+=ab_times[i];ab_positions[i]=scroll;ab_count++;
      if(scroll!=before)ab_changed++;
      sleep(1);
    }
  }
  stopping=1;
  while (!stopping) {''')
    replace('''  printf(EW_APP_NAME " closed.\\n");
  return 0;''', '''  printf(EW_APP_NAME " closed.\\n");
  printf("ABPAGE mode=%s total_ms=%lu final_draw_ms=%lu runs=%d height=%d\\n",
         video_mode?video_mode:"unknown",ab_page_ms,ab_final_ms,ab_runs,ab_height);
  for(i=0;i<ab_count;i++)
    printf("ABSCROLL %s ms=%lu y=%d\\n",ab_names[i],ab_times[i],ab_positions[i]);
  printf("ABRESULT scroll_count=%d scroll_ms=%lu changed=%d complete=%d\\n",
         ab_count,ab_sum,ab_changed,ab_ok&&ab_count==7&&ab_changed==7);
  return !(ab_ok&&ab_count==7&&ab_changed==7);''')
    return source

if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit("Usage: console_timing.py SOURCE/main.c OUTPUT/main.c")
    source, output = map(Path, sys.argv[1:])
    if source.resolve() == output.resolve():
        sys.exit("Output must be a separate disposable file")
    output.write_text(instrument(source.read_text()))
