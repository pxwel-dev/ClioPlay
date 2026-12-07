#ifndef CLIO_GLOBAL_TEXT_H
#define CLIO_GLOBAL_TEXT_H
#ifdef __cplusplus
extern "C" {
#endif
int cliou_load(const char*path);
void cliou_unload(void);
int cliou_ready(void);
int cliou_width(const char*text,int face);
/* Visible glyph bounds relative to cliou_draw's origin; no framebuffer work. */
int cliou_bounds(const char*text,int face,int bounds[4]);
void cliou_draw(int x,int y,int face,const char*text,unsigned short colour,int limit);
unsigned cliou_missing(void);
unsigned cliou_shapes(void);
int cliou_open(const char*path);
void cliou_close(int fd);
int cliou_size(int fd);
int cliou_read(int fd,unsigned off,void*data,unsigned len);
void*cliou_map(int fd,unsigned off,unsigned len);
void cliou_unmap(void*p,unsigned off,unsigned len);
void cliou_pixel(int x,int y,unsigned short colour,int alpha);
#ifdef __cplusplus
}
#endif
#endif
