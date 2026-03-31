#include "filters.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

//достать пиксель (x,y) в канале k
#define G(im, x, y, k) (im).d[((y) * (im).w + (x)) * (im).c + (k)]
#define GET_P(im, x, y, k) im.d[((y) * im.w + (x)) * im.c + (k)]
//Яркость, учитывая дисбаланс яркости цветов
#define GET_LUM(im, x, y) (0.2126f * (im).d[((y)*(im).w + (x))*(im).c + 0] + 0.7152f * (im).d[((y)*(im).w + (x))*(im).c + 1] + 0.0722f * (im).d[((y)*(im).w + (x))*(im).c + 2])

//Место под картинку
img_t img_new(int w, int h, int c) { return (img_t) { w, h, c, (uint8_t*)calloc(w * h * c, 1) }; }
//Загружаю картинку
img_t img_ld(const char* p) { img_t i; i.d = stbi_load(p, &i.w, &i.h, &i.c, 0); return i; }
//Сохраняю картинку
void img_sv(const char* p, img_t i) { stbi_write_png(p, i.w, i.h, i.c, i.d, i.w * i.c); }
//Освободить занятое картинкой место
void img_fr(img_t* i) { if (i->d) free(i->d); }

//Размытие
void fx_blur(img_t im, int r) {
    if (r < 1) return;
    img_t t = img_new(im.w, im.h, im.c);
    int size = 2 * r + 1;
    for (int y = 0; y < im.h; y++) {
        for (int k = 0; k < im.c; k++) {
            int sum = 0;
            for (int i = -r; i <= r; i++) {
                int px = (i < 0) ? 0 : ((i >= im.w) ? im.w - 1 : i);
                sum += G(im, px, y, k);
            }
            for (int x = 0; x < im.w; x++) {
                G(t, x, y, k) = (uint8_t)(sum / size);
                int l = x - r, ri = x + r + 1;
                sum += G(im, (ri >= im.w ? im.w - 1 : ri), y, k);
                sum -= G(im, (l < 0 ? 0 : l), y, k);
            }
        }
    }
    for (int x = 0; x < im.w; x++) {
        for (int k = 0; k < im.c; k++) {
            int sum = 0;
            for (int i = -r; i <= r; i++) {
                int py = (i < 0) ? 0 : ((i >= im.h) ? im.h - 1 : i);
                sum += G(t, x, py, k);
            }
            for (int y = 0; y < im.h; y++) {
                G(im, x, y, k) = (uint8_t)(sum / size);
                int t_ = y - r, b = y + r + 1;
                sum += G(t, x, (b >= im.h ? im.h - 1 : b), k);
                sum -= G(t, x, (t_ < 0 ? 0 : t_), k);
            }
        }
    }
    img_fr(&t);
}

//Пикселизация
void fx_pxl(img_t im, int s) {
    for (int y = 0; y < im.h; y += s) {
        for (int x = 0; x < im.w; x += s) {
            for (int k = 0; k < im.c; k++) {
                int v = GET_P(im, x, y, k);
                for (int dy = 0; dy < s && y + dy < im.h; dy++)
                    for (int dx = 0; dx < s && x + dx < im.w; dx++)
                        GET_P(im, x + dx, y + dy, k) = v;
            }
        }
    }
}

//Эффект линзы
void fx_lens(img_t im, float k) {
    img_t t = img_new(im.w, im.h, im.c);
    float cx = im.w / 2.0f, cy = im.h / 2.0f;
    for (int y = 0; y < im.h; y++) {
        for (int x = 0; x < im.w; x++) {
            float dx = x - cx, dy = y - cy;
            float r = sqrtf(dx * dx + dy * dy);
            float nr = r * (1.0f + k * (r / sqrtf(cx * cx + cy * cy)));
            int nx = (int)(cx + (dx / r) * nr), ny = (int)(cy + (dy / r) * nr);
            if (nx >= 0 && nx < im.w && ny >= 0 && ny < im.h)
                for (int c = 0; c < im.c; c++) GET_P(t, x, y, c) = GET_P(im, nx, ny, c);
        }
    }
    memcpy(im.d, t.d, im.w * im.h * im.c); img_fr(&t);
}

//Смещение пикселей
void fx_smudge(img_t im, int len) {
    for (int y = 1; y < im.h; y++) {
        for (int x = 1; x < im.w; x++) {
            if (rand() % 100 < 20) {
                int ox = x - (rand() % len), oy = y - (rand() % len);
                if (ox >= 0 && oy >= 0)
                    for (int k = 0; k < im.c; k++) GET_P(im, x, y, k) = GET_P(im, ox, oy, k);
            }
        }
    }
}

//вспомогательная функция для теней, ищет от чего отбрасывать тень
void mask_dilate(img_t m, int r) {
    img_t tmp = img_new(m.w, m.h, 1);
    for (int y = 0; y < m.h; y++) {
        for (int x = 0; x < m.w; x++) {
            int mv = 0;
            for (int dy = -r; dy <= r; dy++) {
                for (int dx = -r; dx <= r; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx >= 0 && nx < m.w && ny >= 0 && ny < m.h)
                        if (m.d[ny * m.w + nx] > mv) mv = m.d[ny * m.w + nx];
                }
            }
            tmp.d[y * m.w + x] = mv;
        }
    }
    memcpy(m.d, tmp.d, m.w * m.h); img_fr(&tmp);
}

//Тень
void fx_shdw(img_t im, int dx, int dy, int len, float str, uint8_t th) {
    img_t m = img_new(im.w, im.h, 1);
    for (int i = 0; i < im.w * im.h; i++) m.d[i] = (GET_LUM(im, i % im.w, i / im.w) < th) ? 255 : 0;
    mask_dilate(m, 2);
    img_t s = img_new(im.w, im.h, 1);
    for (int y = 0; y < im.h; y++) {
        for (int x = 0; x < im.w; x++) {
            if (m.d[y * im.w + x] == 0) continue;
            for (int i = 1; i <= len; i++) {
                float t = (float)i / (float)len;
                int tx = x + (int)(dx * t), ty = y + (int)(dy * t);
                if (tx >= 0 && tx < im.w && ty >= 0 && ty < im.h) {
                    float val = (1.0f - t) * str * 255.0f;
                    if (val > s.d[ty * im.w + tx]) s.d[ty * im.w + tx] = (uint8_t)val;
                }
            }
        }
    }
    for (int i = 0; i < im.w * im.h; i++) {
        float sv = s.d[i] / 255.0f;
        for (int k = 0; k < 3; k++) im.d[i * 3 + k] = (uint8_t)(im.d[i * 3 + k] * (1.0f - sv));
    }
    img_fr(&s); img_fr(&m);
}

int cmp_px(const void* a, const void* b) {
    uint8_t* p1 = (uint8_t*)a; uint8_t* p2 = (uint8_t*)b;
    return (p1[0] * 54 + p1[1] * 183 + p1[2] * 19) - (p2[0] * 54 + p2[1] * 183 + p2[2] * 19);
}

//Сортировка
void fx_sort(img_t im) { for (int y = 0; y < im.h; y++) qsort(im.d + (y * im.w * im.c), im.w, im.c, cmp_px); }

//Нахождение контуров с фильтром Собеля
void fx_edge(img_t im) {
    img_t t = img_new(im.w, im.h, im.c);
    int w = im.w, h = im.h, c = im.c;
    for (int y = 1; y < h - 1; y++) {
        for (int x = 1; x < w - 1; x++) {
            for (int k = 0; k < 3; k++) {
                int gx = -G(im, x - 1, y - 1, k) + G(im, x + 1, y - 1, k) - 2 * G(im, x - 1, y, k) + 2 * G(im, x + 1, y, k) - G(im, x - 1, y + 1, k) + G(im, x + 1, y + 1, k);
                int gy = -G(im, x - 1, y - 1, k) - 2 * G(im, x, y - 1, k) - G(im, x + 1, y - 1, k) + G(im, x - 1, y + 1, k) + 2 * G(im, x, y + 1, k) + G(im, x + 1, y + 1, k);
                int v = sqrt(gx * gx + gy * gy);
                t.d[(y * w + x) * c + k] = (v > 255) ? 255 : v;
            }
        }
    }
    memcpy(im.d, t.d, w * h * c); img_fr(&t);
}

//Шум
void fx_noise(img_t im, float p) { for (int i = 0; i < im.w * im.h * im.c; i++) if (((float)rand() / RAND_MAX) < p) im.d[i] = rand() % 256; }

//Инвертирование цветов + контраст
void fx_color(img_t im, int type, float val) {
    for (int i = 0; i < im.w * im.h * im.c; i += im.c) {
        if (type == 0) for (int k = 0; k < 3; k++) im.d[i + k] = 255 - im.d[i + k];
        else if (type == 1) for (int k = 0; k < 3; k++) {
            int v = (int)((im.d[i + k] - 128) * val + 128);
            im.d[i + k] = (v < 0) ? 0 : (v > 255) ? 255 : v;
        }
    }
}