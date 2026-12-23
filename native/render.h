#pragma once
#include <stdint.h>
#include <stddef.h>

enum { WIDTH=2560, HEIGHT=1600, FRAMES=150 };
typedef struct __attribute__((packed)) {
    uint32_t index;
    uint8_t b, g, r, first, last;
} Point;
_Static_assert(sizeof(Point)==9, "pack.py record format");

typedef struct { uint32_t count, crc; Point points[]; } Art;
extern const Art artwork;
extern const uint8_t artwork_end[];

typedef struct { unsigned x, y, w, h; } Box;

static Box viewport(unsigned w, unsigned h) {
    unsigned n = w/8 < h/5 ? w/8 : h/5;
    if (n > WIDTH/8) n = WIDTH/8;
    return (Box){(w-n*8)/2, (h-n*5)/2, n*8, n*5};
}

static int valid(const Art *art, size_t len) {
    if (len < sizeof(Art) || !art->count || art->count > WIDTH*HEIGHT ||
        sizeof(Art) + sizeof(Point)*art->count != len) return 0;
    uint32_t crc = ~0u;
    const uint8_t *p = (const uint8_t *)art;
    for (size_t i = sizeof(Art); i<len; i++) {
        crc ^= p[i];
        for (int bit=0; bit<8; bit++) crc = (crc>>1) ^ ((crc&1) ? 0xedb88320u : 0);
    }
    if (~crc != art->crc) return 0;
    for (unsigned i=0; i<art->count; i++) {
        const Point *q = art->points+i;
        if (q->index >= WIDTH*HEIGHT || q->first >= q->last || q->last > FRAMES)
            return 0;
    }
    return 1;
}

// Project one sample per destination pixel. Adjacent source pixels never
// compete for the same output slot, even if intermediate frames are skipped.
static Box advance(const Art *art, Box v, uint32_t *out, unsigned prev, unsigned now) {
    unsigned left=v.w, top=v.h, right=0, bottom=0;
    for (unsigned i=0; i<art->count; i++) {
        const Point *p=art->points+i;
        if (p->first >= now || p->last <= prev) continue;
        unsigned sx=p->index%WIDTH, sy=p->index/WIDTH;
        unsigned x=((sx+1)*v.w-1)/WIDTH, y=((sy+1)*v.h-1)/HEIGHT;
        if (x*WIDTH/v.w != sx || y*HEIGHT/v.h != sy) continue;
        unsigned a=256;
        if (now < p->last) {
            unsigned t=(now-p->first)*256/(p->last-p->first);
            a=(t*t*(768-2*t))>>16;
        }
        out[y*v.w+x]=((p->b*a)>>8) | (((p->g*a)>>8)<<8) | (((p->r*a)>>8)<<16);
        if (x < left) left=x;
        if (x >= right) right=x+1;
        if (y < top) top=y;
        if (y >= bottom) bottom=y+1;
    }
    if (!right) return (Box){0};
    return (Box){left,top,right-left,bottom-top};
}
