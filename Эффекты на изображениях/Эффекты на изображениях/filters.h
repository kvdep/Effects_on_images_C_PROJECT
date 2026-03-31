#pragma once
#ifndef FILTERS_H
#define FILTERS_H

#include <stdint.h>

typedef struct { int w, h, c; uint8_t* d; } img_t;

img_t img_new(int w, int h, int c);
img_t img_ld(const char* p);
void img_sv(const char* p, img_t i);
void img_fr(img_t* i);

void fx_blur(img_t im, int r);
void fx_pxl(img_t im, int s);
void fx_lens(img_t im, float k);
void fx_smudge(img_t im, int len);
void fx_shdw(img_t im, int dx, int dy, int len, float str, uint8_t th);
void fx_sort(img_t im);
void fx_edge(img_t im);
void fx_noise(img_t im, float p);
void fx_color(img_t im, int type, float val);

#endif