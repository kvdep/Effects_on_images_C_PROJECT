#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <time.h>

#ifdef _MSC_VER
#pragma warning(disable : 4996)
#endif

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

typedef struct { int w, h, c; uint8_t* d; } img_t;

/* --- Core Utilities --- */

img_t img_new(int w, int h, int c) { return (img_t) { w, h, c, (uint8_t*)calloc(w * h * c, 1) }; }
img_t img_ld(const char* p) { img_t i; i.d = stbi_load(p, &i.w, &i.h, &i.c, 0); return i; }
void img_sv(const char* p, img_t i) { stbi_write_png(p, i.w, i.h, i.c, i.d, i.w * i.c); }
void img_fr(img_t* i) { if (i->d) free(i->d); }

/* --- Filters --- */

#define GET_P(im, x, y, k) im.d[((y) * im.w + (x)) * im.c + (k)]
#define G(im, x, y, k) (im).d[((y) * (im).w + (x)) * (im).c + (k)]

// 1. Размытие (Box Blur) - O(N*R)
void fx_blur(img_t im, int r) {
    if (r < 1) return;
    img_t t = img_new(im.w, im.h, im.c);
    int size = 2 * r + 1;

    // Горизонтальный проход
    for (int y = 0; y < im.h; y++) {
        for (int k = 0; k < im.c; k++) {
            int sum = 0;
            // Инициализация окна
            for (int i = -r; i <= r; i++) {
                int px = (i < 0) ? 0 : ((i >= im.w) ? im.w - 1 : i);
                sum += G(im, px, y, k);
            }
            // Скольжение
            for (int x = 0; x < im.w; x++) {
                G(t, x, y, k) = (uint8_t)(sum / size);
                int left = x - r;
                int right = x + r + 1;
                // Добавляем справа, убираем слева с clamp-ом
                sum += G(im, (right >= im.w ? im.w - 1 : right), y, k);
                sum -= G(im, (left < 0 ? 0 : left), y, k);
            }
        }
    }

    // Вертикальный проход
    for (int x = 0; x < im.w; x++) {
        for (int k = 0; k < im.c; k++) {
            int sum = 0;
            for (int i = -r; i <= r; i++) {
                int py = (i < 0) ? 0 : ((i >= im.h) ? im.h - 1 : i);
                sum += G(t, x, py, k);
            }
            for (int y = 0; y < im.h; y++) {
                G(im, x, y, k) = (uint8_t)(sum / size);
                int top = y - r;
                int bot = y + r + 1;
                sum += G(t, x, (bot >= im.h ? im.h - 1 : bot), k);
                sum -= G(t, x, (top < 0 ? 0 : top), k);
            }
        }
    }
    img_fr(&t);
}
// 2. Пикселизация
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

// 3. Рыбий глаз (k > 0 - выпуклый, k < 0 - вогнутый)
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

// 4. Smudge (Сдвиг пикселей со случайным накоплением)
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

// 5. Тень на основе Собеля
#define GET_LUM(im, x, y) \
    ((0.2126f * (im).d[((y) * (im).w + (x)) * (im).c + 0] + \
      0.7152f * (im).d[((y) * (im).w + (x)) * (im).c + 1] + \
      0.0722f * (im).d[((y) * (im).w + (x)) * (im).c + 2]))

// threshold: 0-255. Пиксели темнее этого значения будут отбрасывать тень.
// Помогает сделать маску сплошной (fill holes)
void mask_dilate(img_t mask, int r) {
    img_t tmp = img_new(mask.w, mask.h, 1);
    for (int y = 0; y < mask.h; y++) {
        for (int x = 0; x < mask.w; x++) {
            int max_v = 0;
            for (int dy = -r; dy <= r; dy++) {
                for (int dx = -r; dx <= r; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx >= 0 && nx < mask.w && ny >= 0 && ny < mask.h)
                        if (mask.d[ny * mask.w + nx] > max_v) max_v = mask.d[ny * mask.w + nx];
                }
            }
            tmp.d[y * mask.w + x] = max_v;
        }
    }
    memcpy(mask.d, tmp.d, mask.w * mask.h);
    img_fr(&tmp);
}


void fx_shdw(img_t im, int dx, int dy, int len, float str, uint8_t threshold) {
    img_t mask = img_new(im.w, im.h, 1);

    // 1. Создаем маску (силуэт)
    for (int y = 0; y < im.h; y++) {
        for (int x = 0; x < im.w; x++) {
            mask.d[y * im.w + x] = (GET_LUM(im, x, y) < threshold) ? 255 : 0;
        }
    }

    // 2. Расширяем маску, чтобы закрыть дыры в line art
    mask_dilate(mask, 2);

    img_t s = img_new(im.w, im.h, 1);
    // 3. Проецируем тень от сплошного силуэта
    for (int y = 0; y < im.h; y++) {
        for (int x = 0; x < im.w; x++) {
            if (mask.d[y * im.w + x] == 0) continue;

            for (int i = 1; i <= len; i++) {
                float t = (float)i / (float)len;
                int tx = x + (int)(dx * t);
                int ty = y + (int)(dy * t);

                if (tx >= 0 && tx < im.w && ty >= 0 && ty < im.h) {
                    float decay = 1.0f - t;
                    float val = decay * str * 255.0f;
                    int idx = ty * im.w + tx;
                    if (val > s.d[idx]) s.d[idx] = (uint8_t)val;
                }
            }
        }
    }

    // 4. Композиция
    for (int i = 0; i < im.w * im.h; i++) {
        float s_val = s.d[i] / 255.0f;
        for (int k = 0; k < 3; k++) {
            int p = im.d[i * 3 + k];
            im.d[i * 3 + k] = (uint8_t)(p * (1.0f - s_val));
        }
    }
    img_fr(&s); img_fr(&mask);
}

// 1. Pixel Sort (Row-based, by brightness)
int cmp_px(const void* a, const void* b) {
    uint8_t* p1 = (uint8_t*)a;
    uint8_t* p2 = (uint8_t*)b;
    int l1 = (p1[0] * 54 + p1[1] * 183 + p1[2] * 19);
    int l2 = (p2[0] * 54 + p2[1] * 183 + p2[2] * 19);
    return l1 - l2;
}

void fx_sort(img_t im) {
    for (int y = 0; y < im.h; y++) {
        qsort(im.d + (y * im.w * im.c), im.w, im.c, cmp_px);
    }
}

// 2. Sobel Edge Detection
void fx_edge(img_t im) {
    img_t tmp = img_new(im.w, im.h, im.c);
    int w = im.w, h = im.h, c = im.c;
    for (int y = 1; y < h - 1; y++) {
        for (int x = 1; x < w - 1; x++) {
            for (int k = 0; k < 3; k++) {
                int gx = -im.d[((y - 1) * w + (x - 1)) * c + k] + im.d[((y - 1) * w + (x + 1)) * c + k]
                    - 2 * im.d[(y * w + (x - 1)) * c + k] + 2 * im.d[(y * w + (x + 1)) * c + k]
                    - im.d[((y + 1) * w + (x - 1)) * c + k] + im.d[((y + 1) * w + (x + 1)) * c + k];
                int gy = -im.d[((y - 1) * w + (x - 1)) * c + k] - 2 * im.d[((y - 1) * w + x) * c + k] - im.d[((y - 1) * w + (x + 1)) * c + k]
                    + im.d[((y + 1) * w + (x - 1)) * c + k] + 2 * im.d[((y + 1) * w + x) * c + k] + im.d[((y + 1) * w + (x + 1)) * c + k];
                int v = sqrt(gx * gx + gy * gy);
                tmp.d[(y * w + x) * c + k] = (v > 255) ? 255 : v;
            }
        }
    }
    memcpy(im.d, tmp.d, w * h * c);
    img_fr(&tmp);
}

// 3. Noise (Salt & Pepper)
// Исправленный шум
void fx_noise(img_t im, float p) {
    for (int i = 0; i < im.w * im.h * im.c; i++) {
        if (((float)rand() / RAND_MAX) < p) im.d[i] = rand() % 256;
    }
}


// 4. Color: Sepia & Contrast
void fx_color(img_t im, int type, float val) {
    int sz = im.w * im.h * im.c;
    for (int i = 0; i < sz; i += im.c) {
        if (type == 0) { // Invert
            im.d[i] = 255 - im.d[i]; im.d[i + 1] = 255 - im.d[i + 1]; im.d[i + 2] = 255 - im.d[i + 2];
        }
        else if (type == 1) { // Contrast
            for (int k = 0; k < 3; k++) {
                int v = (int)((im.d[i + k] - 128) * val + 128);
                im.d[i + k] = (v < 0) ? 0 : (v > 255) ? 255 : v;
            }
        }
    }
}

/* --- Main Dispatcher --- */

int main(int argc, char** argv) {
    if (argc < 4) {
        printf("Usage: %s <in> <out> <fx_id> [param]\nIDs: 0:Sort, 1:Edge, 2:Noise, 3:Invert, 4:Contrast\n", argv[0]);
        return 1;
    }

    img_t im = img_ld(argv[1]);
    if (!im.d) return 1;

    int id = atoi(argv[3]);
    float p1 = (argc > 4) ? atof(argv[4]) : 0;
    float p2 = (argc > 5) ? atof(argv[5]) : 0;
    float p3 = (argc > 6) ? atof(argv[6]) : 0;
    float p4 = (argc > 7) ? atof(argv[7]) : 0;
    float p5 = (argc > 8) ? atof(argv[8]) : 0;

    if (id == 0) fx_sort(im);
    else if (id == 1) fx_edge(im);
    else if (id == 2) fx_noise(im, p1);
    else if (id == 3) fx_color(im, 0, 0);
    else if (id == 4) fx_color(im, 1, p1);
    else if (id == 5) fx_blur(im, (int)p1);
    else if (id == 6) fx_pxl(im, (int)p1);
    else if (id == 7) fx_lens(im, p1);
    else if (id == 8) fx_smudge(im, (int)p1);
    else if (id == 9) fx_shdw(im, (int)p1, (int)p2, (int)p3, (float)p4, (int)p5);

    img_sv(argv[2], im);
    img_fr(&im);
    return 0;
}