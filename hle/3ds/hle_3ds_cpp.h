#ifndef HLE_3DS_CPP_H
#define HLE_3DS_CPP_H
#include <stdint.h>
int hle_3ds_cpp_init(void);
void hle_3ds_cpp_exit(void);
/* Non-waiting poll. Returns fresh calibrated input only; disconnect means neutral. */
int hle_3ds_cpp_read(uint32_t *keys, int16_t *x, int16_t *y);
#endif
