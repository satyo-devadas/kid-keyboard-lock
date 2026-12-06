/* Renders the lock badge to raw BGRA bytes on stdout (used by make_assets.py).
 * Usage: render_lock <size> <on 0|1> <progress 0..1> <small 0|1> <premultiplied 0|1> */
#include <stdio.h>
#include <stdlib.h>
#include "../src/draw.h"

int main(int argc, char **argv) {
    if (argc < 6) {
        fprintf(stderr, "usage: %s size on progress small premul\n", argv[0]);
        return 1;
    }
    int s = atoi(argv[1]), on = atoi(argv[2]), small = atoi(argv[4]), pm = atoi(argv[5]);
    float pr = (float)atof(argv[3]);
    unsigned char *b = malloc((size_t)s * s * 4);
    if (!b) return 1;
    kl_draw_lock(b, s, on, pr, small, pm);
    fwrite(b, 1, (size_t)s * s * 4, stdout);
    free(b);
    return 0;
}
