/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../image/gif.h"
#include "../image/dimensions.h"
#include "../font/body_font.h"
#include "elks_platform.h"
#include "elksweb.h"
#include "version.h"
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#define IMAGE_LIMIT 8
/* One display row of packed colour pixels, plus the odd-start nibble. */
#define EW_TANDY_LINE 321
#define EW_MONO_LINE ((EW_GIF_MAX_WIDTH+7)/8)
static struct ew_gif images[IMAGE_LIMIT];
static unsigned image_count;
static unsigned natural_width[IMAGE_LIMIT], natural_height[IMAGE_LIMIT];
/* URLs must survive reflow, which replaces ew_doc.text. Keep one packed
 * far block per page, with offsets instead of eight full URL slots. */
static char EW_FAR *image_urls;
static unsigned image_off[IMAGE_LIMIT], url_used, url_space;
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
    const char EW_FAR *p = image_urls + image_off[i];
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
void ew_images_clear(void) {
  unsigned i;
  for (i = 0; i < image_count; i++) ew_gif_free(&images[i]);
  image_count = url_space = url_used = 0;
  document_error[0] = 0;
  color_bytes = 0;
  memset(natural_width, 0, sizeof(natural_width));
  memset(natural_height, 0, sizeof(natural_height));
  ew_far_free(image_urls);
  image_urls = NULL;
}
int ew_images_load_document(const char *url) {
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
  url_space=url_used=strlen(url)+1;
  image_off[0]=0;
  image_urls=ew_far_alloc(url_space);
  if (!image_urls) return document_fail("Not enough memory for image URL");
  ew_copy_to_far(image_urls,url,strlen(url)+1);
  image_count=1;
  natural_width[0]=width;
  natural_height[0]=height;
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
  result=decode(compressed,amount,&images[0]);
  ew_far_free(compressed);
  if (result==EW_GIF_OK) return 0;
  document_fail(gif ? ew_gif_error(result) :
      known ? "Image dimensions available; PNG/JPEG pixels are unsupported" :
              "Unrecognized or incomplete image document");
  return known ? 1 : -1;
}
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
#ifndef ELKSWEB_NANOX
  /* Give the online or local two-ink logo solid yellow paper in blue/yellow CGA.
   * Change the white palette entry once, before decoding. Other GIFs keep
   * their normal dithering. The file and the monochrome renderer are untouched. */
  if (ew_color == EW_COLOR_CGA_GRAY && size >= 19 &&
      (!strcmp(url, EW_HOME_URL "elksweb.gif") ||
       !strcmp(!strncmp(url, "file://", 7) ? url + 7 : url, "/lib/web/elksweb.gif")) &&
      (compressed[10] & 0x87) == 0x80 &&
      compressed[13] == 255 && compressed[14] == 255 && compressed[15] == 255)
    compressed[15] = 85;
#endif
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
/* Repeated URLs make this an upper bound. Stop counting at the old cap. */
static unsigned image_url_space(void) {
  unsigned i, n = 0;
  for (i = 0; i < ew_doc.run_count; ++i) {
    const struct ew_run EW_FAR *r = &ew_doc.runs[i];
    if (r->kind == EW_RUN_IMAGE) {
      const char EW_FAR *p = ew_doc.text + r->off;
      do {
        if (++n == IMAGE_LIMIT * EW_URL) return n;
      } while (*p++);
    }
  }
  return n;
}
void ew_images_load(void) {
  unsigned i;
  static char url[EW_URL];
  for (i = 0; i < ew_doc.run_count; i++) {
    struct ew_run EW_FAR *r = &ew_doc.runs[i];
    int index;
    unsigned len;
    if (r->kind != EW_RUN_IMAGE) continue;
    ew_copy_from_far(url, ew_doc.text + r->off, sizeof(url));
    index = image_find(url);
    if (index >= 0) {
      if (images[index].pixels) r->style = index;
      continue;
    }
    if (image_count == IMAGE_LIMIT) {
      if (!document_error[0]) document_fail("Image limit reached. Some images skipped");
      continue;
    }
    if (!image_urls) {
      url_space = image_url_space();
      image_urls = ew_far_alloc(url_space);
    }
    len = strlen(url) + 1;
    if (!image_urls || len > url_space - url_used) {
      document_fail("Not enough memory for images");
      break;
    }
    index = image_count++;
    image_off[index] = url_used;
    ew_copy_to_far(image_urls + url_used, url, len);
    url_used += len;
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
      const char EW_FAR *cached = image_urls + image_off[k];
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
    const char EW_FAR *cached=image_urls+image_off[i];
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
  int cursor,advance,color=ew_color ? inverse : inverse ? 1 : 0;
  if (left<=end) {
    if (y>=top && y<bottom) ew_fillrect(left,y,end-left+1,1,color);
    if (last>=top && last<bottom && last!=y)
      ew_fillrect(left,(int)last,end-left+1,1,color);
  }
  if (first<=finish) {
    if (x>=0 && x<EW_SCREEN_WIDTH) ew_fillrect(x,first,1,finish-first+1,color);
    if (right>=0 && right<EW_SCREEN_WIDTH && right!=x)
      ew_fillrect((int)right,first,1,finish-first+1,color);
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
  /* Half-width opaque images use two aligned bits per source row.
   * Count both bits together and cancel the factor of two in the test. */
  if (!image->opacity && right-left==2 && !(left&1)) {
    unsigned count=0;
    at=top*image->stride+(left>>3);
    mask=0xc0U>>(left&7);
    for (row=top;row<bottom;++row,at+=image->stride) {
      bits=image->pixels[at]&mask;
      if (bits) count+=1+(bits==mask);
    }
    return (count<<4)>(bottom-top)*(2*bayer[((y&3)<<2)|(x&3)]+1);
  }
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
#ifdef ELKSWEB_NANOX
static int same_opaque_row(const struct ew_gif *image, unsigned a, unsigned b) {
  const unsigned char EW_FAR *left;
  const unsigned char EW_FAR *right;
  unsigned i;
  if (a==b) return 1;
  left=image->pixels+a*image->stride;
  right=image->pixels+b*image->stride;
  for (i=0;i<image->stride;++i)
    if (left[i]!=right[i]) return 0;
  return 1;
}
#endif

void ew_image_draw(const struct ew_run EW_FAR *r, int x, int y, int top, int bottom,
                   int inverse) {
  unsigned row, col, sy, sx, first_row, last_row, first_col, last_col;
  unsigned start_sx, start_error, x_error, y_error, x_step, y_step;
  unsigned x_remainder, y_remainder, previous_row=65535U;
  unsigned char bits[EW_TANDY_LINE], opacity[80];
  unsigned long scaled;
  int screen_x, screen_y, reduce, color;
  unsigned end_y;
  struct ew_gif *image;
  if (top<0) top=0;
  if (bottom>EW_SCREEN_HEIGHT) bottom=EW_SCREEN_HEIGHT;
  if (!r->n || !r->w || top>=bottom || y>=bottom ||
      (long)y+r->w<=top || x>=EW_SCREEN_WIDTH || (long)x+r->n<=0)
    return;
  if (r->style >= image_count || !images[r->style].pixels) {
    image_placeholder(r,x,y,top,bottom,inverse);
    return;
  }
  image = &images[r->style];
  reduce=image->depth!=4 &&
         (image->width>r->n || image->height/(unsigned)ew_pixel_aspect>r->w);
  first_col=x<0 ? (unsigned)(-(long)x) : 0;
  last_col=(long)x+r->n>EW_SCREEN_WIDTH ? (unsigned)(EW_SCREEN_WIDTH-(long)x) : r->n;
  first_row=y<top ? (unsigned)(top-(long)y) : 0;
  last_row=(long)y+r->w>bottom ? (unsigned)(bottom-(long)y) : r->w;
  /* Division is confined to setup. The quotient/remainder recurrence is
   * exactly floor(destination * source_size / destination_size), including
   * clipped starts and both enlargement and reduction, without a map buffer.
   */
  scaled=(unsigned long)first_col*image->width;
  start_sx=(unsigned)(scaled/r->n);
  start_error=(unsigned)(scaled%r->n);
  x_step=image->width/r->n;
  x_remainder=image->width%r->n;
  scaled=(unsigned long)first_row*image->height;
  sy=(unsigned)(scaled/r->w);
  y_error=(unsigned)(scaled%r->w);
  y_step=image->height/r->w;
  y_remainder=image->height%r->w;
  screen_y=y<top ? top : y;
  for (row=first_row;row<last_row;++row,++screen_y) {
    end_y=sy+y_step+(y_error>=r->w-y_remainder);
    if (!reduce && image->depth!=4 && sy!=previous_row) {
      ew_gif_copy_row(image,sy,bits,opacity);
      previous_row=sy;
    }
    sx=start_sx;
    x_error=start_error;
    screen_x=x<0 ? 0 : x;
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
      if (image->width==r->n && !cover) {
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
      } else if (!cover && x_step==2 && !x_remainder) {
        /* At half width every sample is the high nibble of a byte. */
        col=first_col;
        if (at) { bits[0]=source[col++]>>4; ++at; }
        for (;col+1<last_col;col+=2,at+=2)
          bits[at>>1]=(source[col]&0xf0)|(source[col+1]>>4);
        if (col<last_col) bits[at>>1]=source[col]&0xf0;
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
        if (x_error>=r->n-x_remainder) { x_error-=r->n-x_remainder; ++sx; }
        else x_error+=x_remainder;
        }
      }
#ifdef ELKSWEB_NANOX
      if (!cover) {
        unsigned rows=1, next_sy=sy, next_error=y_error;
        /* Reuse the sampled row only when the entire stored source row
         * matches. Use the same recurrence even when a strip starts inside
         * an image or the scale skips source rows. */
        while (row+rows<last_row) {
          unsigned test_sy=next_sy+y_step;
          unsigned test_error=next_error;
          if (test_error>=r->w-y_remainder) {
            test_error-=r->w-y_remainder; ++test_sy;
          } else test_error+=y_remainder;
          if (!same_opaque_row(image,next_sy,test_sy)) break;
          next_sy=test_sy; next_error=test_error;
          ++rows;
        }
        ew_nanox_rows4(screen_x,screen_y,bits,count,rows);
        row+=rows-1; screen_y+=rows-1;
        sy=next_sy; y_error=next_error;
      } else
#endif
        ew_row4(screen_x,screen_y,bits,cover ? opacity : NULL,count);
      goto next_row;
    }
    if (!reduce && image->width==r->n) {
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
                            sx+x_step+(x_error>=r->n-x_remainder),end_y,col,row);
      } else color=(opacity[sx>>3] & (0x80U>>(sx&7))) ?
                    !!(bits[sx>>3] & (0x80U>>(sx&7))) : -1;
      if (color>=0) {
        bits[2*EW_MONO_LINE+(at>>3)]|=mask;
        if (color) bits[EW_MONO_LINE+(at>>3)]|=mask;
      }
      sx+=x_step;
      /* Subtract before adding so even a 65535-pixel destination cannot
       * overflow the native unsigned 16-bit remainder accumulator. */
      if (x_error>=r->n-x_remainder) {
        x_error-=r->n-x_remainder;
        ++sx;
      } else x_error+=x_remainder;
    }
    ew_row1(screen_x,screen_y,bits+EW_MONO_LINE,bits+2*EW_MONO_LINE,
            0,(int)(last_col-first_col),inverse);
next_row:
    sy+=y_step;
    if (y_error>=r->w-y_remainder) {
      y_error-=r->w-y_remainder;
      ++sy;
    } else y_error+=y_remainder;
  }
}
