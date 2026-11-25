/* Pack variable-sized SPU updates into complete NDSP buffers. No SDK dependency. */
#ifndef AUDIO_3DS_PACKET_H
#define AUDIO_3DS_PACKET_H
#include <stdint.h>
#include <string.h>
#define AUDIO_3DS_FRAMES 256u
typedef struct {
    int16_t pcm[AUDIO_3DS_FRAMES * 2u];
    uint32_t frames;
} Audio3dsPacket;
/* submit copies the packet before returning; false means the hardware queue is full. */
static uint32_t audio_3ds_packet_push(Audio3dsPacket *p, const int16_t *src, uint32_t frames,
                                    int (*submit)(void *, const int16_t *, uint32_t), void *user)
{
    uint32_t dropped = 0;
    while (frames) {
        uint32_t n = AUDIO_3DS_FRAMES - p->frames;
        if (n > frames) n = frames;
        memcpy(p->pcm + p->frames * 2u, src, n * 2u * sizeof(*src));
        p->frames += n;
        src += n * 2u;
        frames -= n;
        if (p->frames == AUDIO_3DS_FRAMES) {
            if (!submit(user, p->pcm, AUDIO_3DS_FRAMES)) dropped += AUDIO_3DS_FRAMES;
            p->frames = 0;
        }
    }
    return dropped;
}
#endif
