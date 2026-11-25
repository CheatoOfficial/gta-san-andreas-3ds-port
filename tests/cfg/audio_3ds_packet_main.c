#include <assert.h>
#include <stdio.h>
#include "audio_3ds_packet.h"
static unsigned packets, slots, expected;
static int submit(void *user, const int16_t *pcm, uint32_t frames)
{
    (void)user;
    assert(frames == 256);
    if (!slots) { expected += frames; return 0; }
    --slots;
    ++packets;
    for (unsigned i = 0; i < frames; ++i, ++expected) {
        assert(pcm[2*i] == (int16_t)expected);
        assert(pcm[2*i+1] == (int16_t)~expected);
    }
    return 1;
}
static void push(Audio3dsPacket *p, unsigned first, unsigned n, unsigned drops)
{
    int16_t src[1024*2];
    assert(n <= 1024);
    for (unsigned i=0; i<n; ++i) { src[2*i]=(int16_t)(first+i); src[2*i+1]=(int16_t)~(first+i); }
    assert(audio_3ds_packet_push(p,src,n,submit,0) == drops);
}
int main(void)
{
    Audio3dsPacket p = {0};
    slots=96;
    /* The real driver advances in 64-frame blocks, further split at timer edges. */
    for (unsigned i=0; i<384; ++i) push(&p,i*64,64,0);
    assert(packets==96 && expected==24576 && p.frames==0);
    packets=expected=0;
    slots=96;
    /* One millisecond updates must fill all 24,576 available frames, not use
       the 96 slots after only 4,608 frames (the hardware crackle regression). */
    for (unsigned i=0; i<512; ++i) push(&p,i*48,48,0);
    assert(packets==96 && expected==24576 && p.frames==0);
    push(&p,expected,256,256); /* saturated: drop exactly one complete packet */
    slots=2;
    push(&p,expected,255,0);
    assert(p.frames==255 && packets==96);
    push(&p,expected+255,257,0); /* cross both an update and a packet boundary */
    assert(p.frames==0 && packets==98);
    slots=4;
    push(&p,expected,1024,0);
    assert(packets==102 && p.frames==0);
    push(&p,expected,0,0);
    puts("NDSP packet continuity, burst capacity, saturation and reuse passed");
    return 0;
}
