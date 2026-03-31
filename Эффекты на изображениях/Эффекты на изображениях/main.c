#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include "filters.h"

int main(int argc, char** argv) {
    if (argc < 4) return 1;
    img_t im = img_ld(argv[1]);
    if (!im.d) return 1;

    char* e;
    int id = (int)strtol(argv[3], &e, 10);
    float p[5]; for (int i = 0; i < 5; ++i) p[i] = (argc > 4 + i) ? strtof(argv[4 + i], NULL) : 0;

    if (id == 0) fx_sort(im);
    else if (id == 1) fx_edge(im);
    else if (id == 2) fx_noise(im, p[0]);
    else if (id == 3) fx_color(im, 0, 0);
    else if (id == 4) fx_color(im, 1, p[0]);
    else if (id == 5) fx_blur(im, (int)p[0]);
    else if (id == 6) fx_pxl(im, (int)p[0]);
    else if (id == 7) fx_lens(im, p[0]);
    else if (id == 8) fx_smudge(im, (int)p[0]);
    else if (id == 9) fx_shdw(im, (int)p[0], (int)p[1], (int)p[2], p[3], (uint8_t)p[4]);

    img_sv(argv[2], im);
    img_fr(&im);
    return 0;
}