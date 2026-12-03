/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../image/gif.h"
#ifdef ELKSWEB_NANOX
#include "../image/gifanim.h"
#include <sys/time.h>
#endif
#include "../image/dimensions.h"
#include "../font/body_font.h"
#include "elks_platform.h"
#include "elksweb.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#if defined(__ia16__) || defined(EW_TEST_IMAGE_HELPERS)
#include <sys/wait.h>
#endif
#define IMAGE_LIMIT 8
/* One display row of packed colour pixels, plus the odd-start nibble. */
#define EW_TANDY_LINE 321
#define EW_MONO_LINE ((EW_GIF_MAX_WIDTH+7)/8)
static struct ew_gif images[IMAGE_LIMIT];
static unsigned image_count;
static unsigned natural_width[IMAGE_LIMIT], natural_height[IMAGE_LIMIT];
static char EW_FAR *image_urls;
static char document_error[96];
/* Sixteen-colour images cost four times the monochrome storage, so their
 * total is capped. An image that would exceed what is left, or that memory
 * cannot hold, is stored at 3/4 scale, repeatedly down to about a quarter, and
 * enlarged when drawn,
 * instead of being lost. */
#define COLOR_CACHE_BYTES 81920UL
static unsigned long color_bytes;
static int decode(const unsigned char EW_FAR *data, unsigned size, struct ew_gif *image) {
  unsigned width, height, limit_width, limit_height, attempt;
  unsigned long need;
  int result = EW_GIF_NO_MEMORY;
  if (!ew_color) return ew_gif_decode_aspect(data, size, image, ew_pixel_aspect);
  if (size < 10) return ew_gif_decode_color(data, size, image, 1, 1);
  limit_width = EW_PAGE_WIDTH - 8;
  limit_height = 200;
  for (attempt = 0; attempt < 6; ++attempt, limit_width -= limit_width >> 2,
                                 limit_height -= limit_height >> 2) {
    width = data[6] | ((unsigned)data[7] << 8);
    height = data[8] | ((unsigned)data[9] << 8);
    if (width > limit_width) {
      height = (unsigned)((unsigned long)height * limit_width / (width ? width : 1));
      width = limit_width;
    }
    if (height > limit_height) {
      width = (unsigned)((unsigned long)width * limit_height / height);
      height = limit_height;
    }
    need = (unsigned long)((width + 1) >> 1) * height;
    if (color_bytes + need > COLOR_CACHE_BYTES) continue;
    result = ew_gif_decode_color(data, size, image, limit_width, limit_height);
    if (result != EW_GIF_NO_MEMORY) break;
  }
  if (result == EW_GIF_OK) color_bytes += (unsigned long)image->stride * image->height;
  return result;
}
const char *ew_image_document_error(void) { return document_error; }
static int document_fail(const char *message) {
  strncpy(document_error, message, sizeof(document_error)-1);
  document_error[sizeof(document_error)-1]=0;
  return -1;
}
static int image_find(const char *url) {
  unsigned i;
  for (i = 0; i < image_count; ++i) {
    const char EW_FAR *p = image_urls + i * EW_URL;
    const char *q = url;
    while (*p && *p == *q) { ++p; ++q; }
    if (!*p && !*q) return (int)i;
  }
  return -1;
}
int ew_image_lookup(const char *url, unsigned *width, unsigned *height) {
  int i = image_find(url);
  if (width) *width = i < 0 ? 0 : natural_width[i];
  if (height) *height = i < 0 ? 0 : natural_height[i];
  return i >= 0 && images[i].pixels ? i : -1;
}
int ew_image_raster_size(const char *url, unsigned *width, unsigned *height) {
  int i = ew_image_lookup(url, NULL, NULL);
  if (i < 0) return 0;
  *width = images[i].width;
  *height = images[i].height;
  return *width && *height;
}
#ifdef ELKSWEB_NANOX
static struct ew_gif_anim *animation;
static unsigned char EW_FAR *animation_source;
static unsigned frame_delay;
static unsigned long frame_started;
static int timer_started;

static void end_animation(void) {
  ew_gif_anim_close(animation); animation=NULL;
  ew_far_free(animation_source); animation_source=NULL;
  timer_started=0;
}
#endif
void ew_images_clear(void) {
  unsigned i;
#ifdef ELKSWEB_NANOX
  end_animation();
#endif
  for (i = 0; i < image_count; i++) ew_gif_free(&images[i]);
  image_count = 0;
  document_error[0] = 0;
  color_bytes = 0;
  memset(natural_width, 0, sizeof(natural_width));
  memset(natural_height, 0, sizeof(natural_height));
  ew_far_free(image_urls);
  image_urls = NULL;
}
#if defined(__ia16__) || defined(EW_TEST_IMAGE_HELPERS)
#ifndef EW_PNG_HELPER
#define EW_PNG_HELPER "/lib/web/pngdecode"
#define EW_JPEG_HELPER "/lib/web/jpgdecode"
#endif
#ifndef EW_STILL_HELPER
#define EW_STILL_HELPER "/lib/web/stilldecode"
#endif
static int helper_read(int fd, unsigned char *p, unsigned size)
{
  while (size) {
    int n = read(fd, p, size);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) return -1;
    p += n;
    size -= n;
  }
  return 0;
}

static unsigned helper_le16(const unsigned char *p)
{
  return p[0] | ((unsigned)p[1] << 8);
}

/* Standalone previews only. Helpers run with the raw source on stdin and
 * emit a bounded WXR1 raster on stdout; a failed helper leaves no bitmap. */
extern int ew_fetch_truncated;
static int helper_preview(const char *path, unsigned *nw, unsigned *nh,
                          struct ew_gif *image)
{
  unsigned char header[12], row[160];
  int input, ends[2], status = 0, valid = 0, extra, opaque = 1;
  unsigned w, h, ow, oh, stride, mask_stride, x, y;
  pid_t pid, done;
  if (!ew_color || !path || access(path, X_OK)) return -1;
  if (ew_fetch_truncated) return -1;
  input = ew_source_open_read();
  if (input < 0) return -1;
  if (pipe(ends)) { close(input); return -1; }
#ifdef __ia16__
  pid = vfork();
#else
  pid = fork();
#endif
  if (pid == 0) {
    if (dup2(input, 0) < 0 || dup2(ends[1], 1) < 0) _exit(126);
    if (input > 1) close(input);
    if (ends[0] > 1) close(ends[0]);
    if (ends[1] > 1) close(ends[1]);
    execl(path, path, (char *)0);
    _exit(127);
  }
  close(ends[1]);
  close(input);
  if (pid == (pid_t)-1) { close(ends[0]); return -1; }
  if (helper_read(ends[0], header, sizeof(header)) ||
      memcmp(header, "WXR1", 4)) goto finish;
  w = helper_le16(header + 4); h = helper_le16(header + 6);
  ow = helper_le16(header + 8); oh = helper_le16(header + 10);
  if (!w || !h || w > 160 || h > 100 || w > ow || h > oh ||
      (*nw && ow != *nw) || (*nh && oh != *nh)) goto finish;
  stride = (w + 1) >> 1;
  mask_stride = (w + 7) >> 3;
  image->pixels = ew_far_alloc(stride * h);
  image->opacity = ew_far_alloc(mask_stride * h);
  if (!image->pixels || !image->opacity) goto finish;
  for (y = 0; y < h; ++y) {
    if (helper_read(ends[0], row, w)) goto finish;
    for (x = 0; x < mask_stride; ++x) image->opacity[y*mask_stride+x] = 0;
    for (x = 0; x < w; ++x) {
      unsigned color = row[x], at = y*stride+(x>>1);
      if (color < 16)
        image->opacity[y*mask_stride+(x>>3)] |= 0x80U >> (x&7);
      else if (color == 255) { color = 0; opaque = 0; }
      else goto finish;
      if (x&1) image->pixels[at] |= color;
      else image->pixels[at] = color << 4;
    }
  }
  do { extra = read(ends[0], row, 1); } while (extra < 0 && errno == EINTR);
  valid = extra == 0;
finish:
  close(ends[0]);
  do { done = waitpid(pid, &status, 0); } while (done == (pid_t)-1 && errno == EINTR);
  if (!valid || done != pid || !WIFEXITED(status) || WEXITSTATUS(status)) {
    ew_gif_free(image);
    return -1;
  }
  if (opaque) { ew_far_free(image->opacity); image->opacity = NULL; }
  *nw = ow; *nh = oh;
  image->width = w; image->height = h; image->stride = stride; image->depth = 4;
  color_bytes += stride*h;
  return 0;
}
#endif

static int load_document_pixels(const char *url,int animate) {
  static unsigned char header[512];
  unsigned char EW_FAR *compressed;
  unsigned i, amount, head, width=0, height=0;
  int known, gif, result;
  ew_images_clear();
  if (!url || strlen(url)>=EW_URL) return document_fail("Image URL too long");
  if (!ew_source_length) return document_fail("Empty image document");
  if (ew_source_error()[0]) return document_fail(ew_source_error());
  head=ew_source_length>sizeof(header) ? sizeof(header) : (unsigned)ew_source_length;
  for (i=0;i<head;++i) header[i]=ew_source_byte((uint32_t)i);
  if (ew_source_error()[0]) return document_fail(ew_source_error());
  known=ew_image_dimensions(header,head,&width,&height);
  gif=head>=6 && !memcmp(header,"GIF8",4) &&
      (header[4]=='7' || header[4]=='9') && header[5]=='a';
  /* Standalone mode cannot navigate or append inline images. Keep only its
   * one cache key instead of allocating all eight full-length URL slots. */
  image_urls=ew_far_alloc(animate ? strlen(url)+1U : (unsigned long)IMAGE_LIMIT*EW_URL);
  if (!image_urls) return document_fail("Not enough memory for image URL");
  ew_copy_to_far(image_urls,url,strlen(url)+1);
  image_count=1;
  natural_width[0]=width;
  natural_height[0]=height;
#if defined(__ia16__) || defined(EW_TEST_IMAGE_HELPERS)
  /* JPEG metadata can be after a long APP/EXIF segment, beyond the probe. */
  if (!gif) {
    const char *helper = known && head >= 8 && !memcmp(header, "\211PNG\r\n\032\n", 8)
                         ? EW_PNG_HELPER : head >= 2 && header[0] == 255 && header[1] == 216
                         ? EW_JPEG_HELPER : (head>=2 && header[0]=='B' && header[1]=='M') ||
                           (head>=4 && header[0]==10 && header[1]==5 && header[2]==1)
                         ? EW_STILL_HELPER : NULL;
    if (helper) {
      if (access(helper, X_OK)) {
        char missing[96];
        snprintf(missing,sizeof(missing),"Preview unavailable; install %s",helper);
        document_fail(missing);
        return known ? 1 : -1;
      }
      if (!helper_preview(helper, &natural_width[0], &natural_height[0], &images[0]))
        return 0;
      document_fail("Image preview failed (unsupported data, display or memory limit)");
      return known ? 1 : -1;
    }
  }
#endif
  if (known && !gif) {
    document_fail("Image dimensions available; PNG/JPEG pixels are unsupported");
    return 1;
  }
  if (gif && ew_source_length>EW_SOURCE) {
    document_fail("GIF document exceeds 60000-byte decoder limit");
    return known ? 1 : -1;
  }
  amount=ew_source_length>EW_SOURCE ? EW_SOURCE : (unsigned)ew_source_length;
  compressed=ew_far_alloc(amount);
  if (!compressed) {
    document_fail("Not enough memory to decode image");
    return known ? 1 : -1;
  }
  for (i=0;i<amount;++i) compressed[i]=ew_source_byte((uint32_t)i);
  if (ew_source_error()[0]) {
    ew_far_free(compressed);
    return document_fail(ew_source_error());
  }
  known=ew_image_dimensions(compressed,amount,&natural_width[0],&natural_height[0]);
#ifdef ELKSWEB_NANOX
  if (animate && gif && ew_color &&
      (animation=ew_gif_anim_open(compressed,amount,&images[0],&frame_delay)) != NULL) {
    animation_source=compressed;
    return 0;
  }
#else
  (void)animate;
#endif
  result=decode(compressed,amount,&images[0]);
  ew_far_free(compressed);
  if (result==EW_GIF_OK) return 0;
  document_fail(gif ? ew_gif_error(result) :
      known ? "Image dimensions available; PNG/JPEG pixels are unsupported" :
              "Unrecognized or incomplete image document");
  return known ? 1 : -1;
}
int ew_images_load_document(const char *url) {
  return load_document_pixels(url,0);
}
#ifdef ELKSWEB_NANOX
int ew_images_load_viewer(const char *url) {
  return load_document_pixels(url,1);
}
/* Called after painting and checking input. Start counting after a draw or
 * menu dismissal rather than trying to catch up through a backlog of frames. */
int ew_animation_tick(struct ew_gif_rect *rect) {
  struct timeval tv;
  unsigned long now;
  int result;
  if (!animation || gettimeofday(&tv,NULL)) return 0;
  now=(unsigned long)tv.tv_sec*1000UL+(unsigned long)tv.tv_usec/1000UL;
  if (!timer_started) {
    frame_started=now; timer_started=1;
    return 0;
  }
  if (now-frame_started < frame_delay) return 0;
  timer_started=0;
  result=ew_gif_anim_step(animation,&images[0],rect,&frame_delay);
  if (result<=0) end_animation();
  return result;
}
#endif
/* Spill file for unknown lengths or a failed direct allocation; opened lazily so
 * the common sized response never touches /tmp. */
static char spill_path[40];
static int spill_fd = -1;
static int open_spill(void) {
  unsigned attempt;
  for (attempt = 0; attempt < 16; ++attempt) {
    snprintf(spill_path, sizeof(spill_path), "/tmp/ei%04x%02x.gif",
             (unsigned)getpid() & 0xffffU, attempt);
    spill_fd = open(spill_path, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (spill_fd >= 0) return spill_fd;
    if (errno != EEXIST) return -1;
  }
  return -1;
}
static unsigned char EW_FAR *read_spill(int32_t size) {
  static unsigned char chunk[512];
  unsigned char EW_FAR *compressed;
  unsigned count = 0, i;
  int got;
  if (lseek(spill_fd, 0L, SEEK_SET) < 0) return NULL;
  compressed = ew_far_alloc((unsigned long)size);
  if (!compressed) {
    document_fail("Not enough memory to decode image");
    return NULL;
  }
  while ((uint32_t)count < (uint32_t)size) {
    unsigned want = (unsigned)size - count;
    if (want > sizeof(chunk)) want = sizeof(chunk);
    got = read(spill_fd, chunk, want);
    if (got < 0 && errno == EINTR) continue;
    if (got <= 0) {
      ew_far_free(compressed);
      return NULL;
    }
    for (i = 0; i < (unsigned)got; ++i) compressed[count++] = chunk[i];
  }
  return compressed;
}
static int load_image(const char *url, struct ew_gif *image,
                      unsigned *width, unsigned *height) {
  static char final[EW_URL], error[96];
  int result = -1;
  int32_t size;
  unsigned char EW_FAR *compressed = NULL;
  spill_fd = -1;
  size = ew_fetch_image(url, EW_SOURCE, &compressed, open_spill, final, error,
                        sizeof(error));
  if (size > 0 && !compressed && spill_fd >= 0) compressed = read_spill(size);
  if (size < 0 && !strcmp(error, "Not enough memory to decode image"))
    document_fail(error);
  if (size <= 0 || !compressed) goto done;
  ew_image_dimensions(compressed, (unsigned)size, width, height);
  result = decode(compressed, (unsigned)size, image);
  if (result == EW_GIF_NO_MEMORY) document_fail(ew_gif_error(result));
  result = result == EW_GIF_OK ? 0 : -1;
done:
  ew_far_free(compressed);
  if (spill_fd >= 0) {
    close(spill_fd);
    unlink(spill_path);
    spill_fd = -1;
  }
  return result;
}
void ew_images_load(void) {
  unsigned i;
  static char url[EW_URL];
  for (i = 0; i < ew_doc.run_count; i++) {
    struct ew_run EW_FAR *r = &ew_doc.runs[i];
    int index;
    if (r->kind != EW_RUN_IMAGE) continue;
    ew_copy_from_far(url, ew_doc.text + r->off, sizeof(url));
    index = image_find(url);
    if (index >= 0) {
      if (images[index].pixels) r->style = index;
      continue;
    }
    if (image_count == IMAGE_LIMIT) continue;
    if (!image_urls) image_urls = ew_far_alloc((unsigned long)IMAGE_LIMIT * EW_URL);
    if (!image_urls) {
      document_fail("Not enough memory for image URL");
      break;
    }
    index = image_count++;
    ew_copy_to_far(image_urls + (unsigned)index * EW_URL, url, strlen(url) + 1);
    if (!load_image(url, &images[index], &natural_width[index],
                    &natural_height[index])) r->style = index;
  }
}
static unsigned image_alt_offset(const struct ew_run EW_FAR *r) {
  unsigned pos, end;
  if (!r || r->kind!=EW_RUN_IMAGE || !ew_doc.text || r->off>=ew_doc.text_len) return 0;
  pos=r->off;
  end=(unsigned long)pos+EW_URL<ew_doc.text_len ? pos+EW_URL : ew_doc.text_len;
  while (pos<end && ew_doc.text[pos]) ++pos;
  return pos<end && pos+1<ew_doc.text_len ? pos+1 : 0;
}
const char EW_FAR *ew_image_alt(const struct ew_run EW_FAR *r) {
  unsigned start=image_alt_offset(r), pos=start, n=0;
  if (!start) return NULL;
  while (pos<ew_doc.text_len && n<EW_IMAGE_ALT && ew_doc.text[pos]) { ++pos; ++n; }
  return pos<ew_doc.text_len && n<EW_IMAGE_ALT ? ew_doc.text+start : NULL;
}
/* Pages are parsed with no images loaded, so an unsized image was laid out
 * from a zero natural size. Reflow only when one now has a known size. */
int ew_images_resized(void) {
  unsigned i, j, pos, k;
  for (i = 0; i < ew_doc.run_count; i++) {
    const struct ew_run EW_FAR *r = &ew_doc.runs[i];
    const char EW_FAR *alt = ew_image_alt(r);
    const char EW_FAR *url;
    if (r->kind != EW_RUN_IMAGE) continue;
    if (!alt) return 1;
    pos = image_alt_offset(r);
    while (*alt++) ++pos;
    if (pos + 1 >= ew_doc.text_len ||
        !(ew_doc.text[pos + 1] & EW_IMAGE_UNSIZED)) continue;
    url = ew_doc.text + r->off;
    for (k = 0; k < image_count; ++k) {
      const char EW_FAR *cached = image_urls + k * EW_URL;
      for (j = 0; j < EW_URL && url[j] && url[j] == cached[j]; ++j) {}
      if (j < EW_URL && !url[j] && !cached[j]) {
        if (natural_width[k] || natural_height[k]) return 1;
        break;
      }
    }
  }
  return 0;
}
int ew_image_is_map(const struct ew_run EW_FAR *r) {
  const char EW_FAR *alt=ew_image_alt(r);
  unsigned pos=image_alt_offset(r);
  if (!alt) return 0;
  while (*alt++) ++pos;
  return pos+1<ew_doc.text_len && (ew_doc.text[pos+1]&EW_LINK_ISMAP)!=0;
}
int ew_image_map_point(const struct ew_run EW_FAR *r,int x,int y,
                       unsigned *map_x,unsigned *map_y) {
  unsigned i,j,width,height;
  if (!ew_image_is_map(r) || !r->n || !r->w || x<0 || y<0 ||
      (unsigned)x>=r->n || (unsigned)y>=r->w || !map_x || !map_y) return -1;
  width=r->n; height=(unsigned)r->w*ew_pixel_aspect;
  for (i=0;i<image_count;++i) {
    const char EW_FAR *cached=image_urls+i*EW_URL;
    const char EW_FAR *url=ew_doc.text+r->off;
    for (j=0;j<EW_URL && url[j] && url[j]==cached[j];++j) {}
    if (j<EW_URL && !url[j] && !cached[j]) {
      if (natural_width[i]) width=natural_width[i];
      if (natural_height[i]) height=natural_height[i];
      break;
    }
  }
  *map_x=(unsigned)((unsigned long)(unsigned)x*width/r->n);
  *map_y=(unsigned)((unsigned long)(unsigned)y*height/r->w);
  return 0;
}
static void image_placeholder(const struct ew_run EW_FAR *r,int x,int y,
                               int top,int bottom,int inverse) {
  const char EW_FAR *alt=ew_image_alt(r);
  long right=(long)x+r->n-1, last=(long)y+r->w-1;
  int left=x<0 ? 0 : x, end=right>=EW_SCREEN_WIDTH ? EW_SCREEN_WIDTH-1 : (int)right;
  int first=y<top ? top : y, finish=last>=bottom ? bottom-1 : (int)last;
  int col,row,cursor,advance,color=ew_color ? inverse : inverse ? 1 : 0;
  for (col=left;col<=end;++col) {
    if (y>=top && y<bottom) ew_pixel(col,y,color);
    if (last>=top && last<bottom && last!=y) ew_pixel(col,(int)last,color);
  }
  for (row=first;row<=finish;++row) {
    if (x>=0 && x<EW_SCREEN_WIDTH) ew_pixel(x,row,color);
    if (right>=0 && right<EW_SCREEN_WIDTH && right!=x) ew_pixel((int)right,row,color);
  }
  /* Keep glyphs inside the image; the active display clip crops partial
   * rows at viewport/exposed-strip edges, just like ordinary page text. */
  if (y+2+EW_BODY_HEIGHT<=top || y+2>=bottom || r->w<EW_BODY_HEIGHT+4) return;
  if (x+2>=0 && (long)x+11<right && x+11<EW_SCREEN_WIDTH)
    ew_body_draw(x+2,y+2,'?',color,-1,0,0);
  cursor=x+12;
  while (alt && *alt) {
    advance=ew_body_char_width((unsigned char)*alt,0);
    if ((long)cursor+advance>=right || cursor+advance>EW_SCREEN_WIDTH) break;
    if (cursor>=0) ew_body_draw(cursor,y+2,(unsigned char)*alt,color,-1,0,0);
    cursor+=advance;
    ++alt;
  }
}
/* Reduce coverage before dithering again: sampling one bit from an already
 * dithered image can turn a gray patch entirely white. Three coverage bands
 * (white, black, transparent) retain both tone and transparent background.
 * The largest box is 640*480, so counts/products must be 32-bit on ELKS.
 */
static int reduced_pixel(const struct ew_gif *image, unsigned left, unsigned top,
                         unsigned right, unsigned bottom, unsigned x, unsigned y) {
  static const unsigned char bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
  unsigned row,col,at,mask;
  unsigned char bits,coverage;
  unsigned long opaque=0,white=0,threshold;
  if (right==left) ++right;
  if (bottom==top) ++bottom;
  threshold=(unsigned long)(right-left)*(bottom-top)*
            (2*bayer[((y&3)<<2)|(x&3)]+1);
  for (row=top;row<bottom;++row) {
    at=row*image->stride+(left>>3);
    mask=0;
    for (col=left;col<right;++col) {
      if (!mask) {
        mask=0x80U>>(col&7);
        bits=image->pixels[at];
        coverage=image->opacity ? image->opacity[at] : 255;
        ++at;
      }
      if (coverage&mask) {
        ++opaque;
        if (bits&mask) ++white;
      }
      mask>>=1;
    }
  }
  if ((opaque<<5)<=threshold) return -1;
  return (white<<5)>threshold;
}
/* Fit the original dimensions, not the downsampled decoder preview, to
 * the display.  In doubled-aspect video modes one row is two image units. */
void ew_image_fit(unsigned width, unsigned height, unsigned box_w,
                  unsigned box_h, unsigned aspect, unsigned *w, unsigned *h) {
  unsigned long physical_h = (unsigned long)box_h * aspect;
  *w = *h = 0;
  if (!width || !height || !box_w || !physical_h) return;
  if ((unsigned long)width * physical_h >= (unsigned long)height * box_w) {
    *w = box_w;
    *h = ((unsigned long)height * box_w + (aspect * (unsigned long)width) / 2)
         / (aspect * (unsigned long)width);
  } else {
    *h = box_h;
    *w = ((unsigned long)width * physical_h + height / 2) / height;
  }
  if (!*w) *w = 1;
  if (!*h) *h = 1;
}
#ifdef ELKSWEB_NANOX
/* Vertically enlarged images repeat the same scaled source row. Draw each
 * visible colour run once as a rectangle, not once per destination row. */
static void image_draw_repeat4(int x, int y, const unsigned char *line,
                              const unsigned char *mask, unsigned width,
                              unsigned rows) {
  unsigned i, start=0, phase=x&1;
  int last=-1, ink;
  for (i=0;i<width;++i) {
    unsigned n=phase+i;
    ink=(!mask || (mask[i>>3]&(0x80U>>(i&7)))) ?
         (line[n>>1]>>((n&1) ? 0 : 4))&15 : -1;
    if (ink==last) continue;
    if (last>=0) ew_fillrect(x+(int)start,y,i-start,rows,last);
    start=i;
    last=ink;
  }
  if (last>=0) ew_fillrect(x+(int)start,y,width-start,rows,last);
}
#endif
static void image_draw_rows(const struct ew_gif *image, int x, int y,
                            int left, int right, int top, int bottom, int inverse,
                            unsigned width, unsigned height) {
  unsigned row, col, sy, sx, first_row, last_row, first_col, last_col;
  unsigned start_sx, start_error, x_error, y_error, x_step, y_step;
  unsigned x_remainder, y_remainder, previous_row=65535U;
  unsigned char bits[EW_TANDY_LINE], opacity[80];
  unsigned long scaled;
  int screen_x, screen_y, reduce, color;
  unsigned end_y;
  reduce=image->depth!=4 &&
         (image->width>width || image->height/(unsigned)ew_pixel_aspect>height);
  first_col=x<left ? (unsigned)(left-(long)x) : 0;
  last_col=(long)x+width>right ? (unsigned)(right-(long)x) : width;
  first_row=y<top ? (unsigned)(top-(long)y) : 0;
  last_row=(long)y+height>bottom ? (unsigned)(bottom-(long)y) : height;
  /* Division is confined to setup. The quotient/remainder recurrence is
   * exactly floor(destination * source_size / destination_size), including
   * clipped starts and both enlargement and reduction, without a map buffer.
   */
  scaled=(unsigned long)first_col*image->width;
  start_sx=(unsigned)(scaled/width);
  start_error=(unsigned)(scaled%width);
  x_step=image->width/width;
  x_remainder=image->width%width;
  scaled=(unsigned long)first_row*image->height;
  sy=(unsigned)(scaled/height);
  y_error=(unsigned)(scaled%height);
  y_step=image->height/height;
  y_remainder=image->height%height;
  screen_y=y<top ? top : y;
  for (row=first_row;row<last_row;++row,++screen_y) {
    end_y=sy+y_step+(y_error>=height-y_remainder);
    if (!reduce && image->depth!=4 && sy!=previous_row) {
      ew_gif_copy_row(image,sy,bits,opacity);
      previous_row=sy;
    }
    sx=start_sx;
    x_error=start_error;
    screen_x=x<left ? left : x;
    if (image->depth==4) {
      /* Assemble the row in near memory at the display's nibble phase, then
       * hand it to the driver as whole bytes. */
      const unsigned char EW_FAR *source=image->pixels+sy*image->stride;
      const unsigned char EW_FAR *cover=image->opacity ?
          image->opacity+sy*((image->width+7)>>3) : NULL;
      unsigned at=screen_x&1, count=last_col-first_col;
      unsigned char pixel;
      if (count>640) count=640;
      if (cover) memset(opacity,0,80);
      if (image->width==width && !cover) {
        /* Natural width: whole bytes, moved once from far memory. An image
         * at the other nibble phase is the same bytes shifted by four bits. */
        unsigned bytes=(count+at+1)>>1, have=image->stride-(sx>>1);
        unsigned char previous=0, current;
        source+=sx>>1;
        if (!((sx^at)&1)) for (col=0;col<bytes;++col) bits[col]=source[col];
        else if (at) for (col=0;col<bytes;++col) {
          current=col<have ? source[col] : 0;
          bits[col]=(unsigned char)(previous<<4)|(current>>4);
          previous=current;
        } else for (col=0,previous=source[0];col<bytes;++col) {
          current=col+1<have ? source[col+1] : 0;
          bits[col]=(unsigned char)(previous<<4)|(current>>4);
          previous=current;
        }
      } else {
        /* Scaled or transparent: bring the stored row near, then sample. */
        unsigned char stored[320], covered[80];
        for (col=0;col<image->stride && col<320;++col) stored[col]=source[col];
        if (cover) for (col=0;col<(image->width+7)>>3 && col<80;++col) covered[col]=cover[col];
        for (col=0;col<count;++col,++at) {
        pixel=stored[sx>>1];
        pixel=sx&1 ? pixel&15 : pixel>>4;
        if (at&1) bits[at>>1]=(bits[at>>1]&0xf0)|pixel;
        else bits[at>>1]=pixel<<4;
        if (cover && (covered[sx>>3]&(0x80U>>(sx&7)))) opacity[col>>3]|=0x80U>>(col&7);
        sx+=x_step;
        if (x_error>=width-x_remainder) { x_error-=width-x_remainder; ++sx; }
        else x_error+=x_remainder;
        }
      }
#ifdef ELKSWEB_NANOX
      if (!y_step && y_remainder) {
        unsigned span=1U+(height-1U-y_error)/y_remainder;
        if (span>last_row-row) span=last_row-row;
        if (span>1) {
          image_draw_repeat4(screen_x,screen_y,bits,cover ? opacity : NULL,count,span);
          /* Advance across the repeated rows; next_row advances the last. */
          y_error+=(span-1U)*y_remainder;
          row+=span-1U;
          screen_y+=span-1U;
          goto next_row;
        }
      }
#endif
      ew_row4(screen_x,screen_y,bits,cover ? opacity : NULL,count);
      goto next_row;
    }
    if (!reduce && image->width==width) {
      ew_row1(screen_x,screen_y,bits,image->opacity ? opacity : NULL,
              start_sx,(int)(last_col-first_col),inverse);
      goto next_row;
    }
    /* The colour-row scratch buffer also fits three monochrome rows: keep
     * the sampled source at its start and pack destination bits and coverage
     * after it. This avoids extra image storage and per-pixel Nano-X requests.
     * Sampling and dithering still use the original image-relative phase. */
    memset(bits+EW_MONO_LINE,0,2*EW_MONO_LINE);
    for (col=first_col;col<last_col;++col) {
      unsigned at=col-first_col;
      unsigned char mask=0x80U>>(at&7);
      if (reduce) {
        color=reduced_pixel(image,sx,sy,
                            sx+x_step+(x_error>=width-x_remainder),end_y,col,row);
      } else color=(opacity[sx>>3] & (0x80U>>(sx&7))) ?
                    !!(bits[sx>>3] & (0x80U>>(sx&7))) : -1;
      if (color>=0) {
        bits[2*EW_MONO_LINE+(at>>3)]|=mask;
        if (color) bits[EW_MONO_LINE+(at>>3)]|=mask;
      }
      sx+=x_step;
      /* Subtract before adding so even a 65535-pixel destination cannot
       * overflow the native unsigned 16-bit remainder accumulator. */
      if (x_error>=width-x_remainder) {
        x_error-=width-x_remainder;
        ++sx;
      } else x_error+=x_remainder;
    }
    ew_row1(screen_x,screen_y,bits+EW_MONO_LINE,bits+2*EW_MONO_LINE,
            0,(int)(last_col-first_col),inverse);
next_row:
    sy+=y_step;
    if (y_error>=height-y_remainder) {
      y_error-=height-y_remainder;
      ++sy;
    } else y_error+=y_remainder;
  }
}

/* Render only the visible destination. Scaling retains its original x/y
 * phase even when only an exposure strip, a zoomed crop, or GIF damage
 * falls in this rectangle. Background is known because image boxes occupy
 * their own part of the page: never read a possibly obscured window back. */
static void image_draw_region(const struct ew_run EW_FAR *r, int x, int y,
                       int left, int right, int top, int bottom, int inverse,
                       unsigned width, unsigned height, int bg, int clear) {
  const struct ew_gif *image;
  long xend=(long)x+width, yend=(long)y+height;
  if (left<x) left=x;
  if (left<0) left=0;
  if (right>EW_SCREEN_WIDTH) right=EW_SCREEN_WIDTH;
  if (right>xend) right=(int)xend;
  if (top<y) top=y;
  if (top<0) top=0;
  if (bottom>EW_SCREEN_HEIGHT) bottom=EW_SCREEN_HEIGHT;
  if (bottom>yend) bottom=(int)yend;
  if (!width || !height || left>=right || top>=bottom) return;
  if (r->style >= image_count || !images[r->style].pixels) {
    if (clear) ew_fillrect(left,top,right-left,bottom-top,bg);
    image_placeholder(r,x,y,top,bottom,inverse);
    return;
  }
  image = &images[r->style];
#ifdef ELKSWEB_NANOX
  {
    int band=ew_nanox_image_begin(left,top,right-left,bottom-top);
    while (band) {
      int end=bottom-top<band ? bottom : top+band;
      if (image->opacity) ew_fillrect(left,top,right-left,end-top,bg);
      image_draw_rows(image,x,y,left,right,top,end,inverse,width,height);
      ew_nanox_image_present(end-top);
      top=end;
      if (top==bottom) {
        ew_nanox_image_end();
        return;
      }
    }
  }
#endif
  if (clear && image->opacity) ew_fillrect(left,top,right-left,bottom-top,bg);
  image_draw_rows(image,x,y,left,right,top,bottom,inverse,width,height);
}

void ew_image_draw_box(const struct ew_run EW_FAR *r, int x, int y,
                       int top, int bottom, int inverse, unsigned width, unsigned height,
                       int bg) {
  image_draw_region(r,x,y,0,EW_SCREEN_WIDTH,top,bottom,inverse,width,height,bg,1);
}
#ifdef ELKSWEB_NANOX
/* Nearest-neighbour sampling uses floor(dest * source / display).
 * The inverse dirty bounds must round up at both exclusive endpoints. */
static unsigned map_edge(unsigned pos,unsigned dst,unsigned src) {
  return (unsigned)(((unsigned long)pos*dst+src-1)/src);
}
void ew_animation_draw(const struct ew_run EW_FAR *r, int x, int y,
                       unsigned w,unsigned h,const struct ew_gif_rect *d,int bg) {
  int x0,x1,y0,y1;
  unsigned sw=images[0].width,sh=images[0].height;
  if (!sw || !sh || !d->w || !d->h) return;
  x0=x+(int)map_edge(d->x,w,sw); x1=x+(int)map_edge(d->x+d->w,w,sw);
  y0=y+(int)map_edge(d->y,h,sh); y1=y+(int)map_edge(d->y+d->h,h,sh);
  if (x0<0) x0=0;
  if (x1>EW_SCREEN_WIDTH) x1=EW_SCREEN_WIDTH;
  if (y0<0) y0=0;
  if (y1>EW_SCREEN_HEIGHT) y1=EW_SCREEN_HEIGHT;
  if (x0>=x1 || y0>=y1) return;
  ew_clip(EW_SCREEN_WIDTH,0,EW_SCREEN_HEIGHT);
  image_draw_region(r,x,y,x0,x1,y0,y1,0,w,h,bg,1);
}
#endif
void ew_image_draw(const struct ew_run EW_FAR *r, int x, int y, int right, int top,
                   int bottom, int inverse, int bg, int clear) {
  image_draw_region(r,x,y,0,right,top,bottom,inverse,r->n,r->w,bg,clear);
}
