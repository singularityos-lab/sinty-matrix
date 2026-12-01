#ifndef SINTY_MATRIX_SWD_H
#define SINTY_MATRIX_SWD_H

#include <stdbool.h>
#include <stdint.h>

struct matrix_pins {
    void *state;
    bool (*set)(void *, uint64_t, uint64_t);
    int32_t (*get)(void *, uint8_t);
    bool (*direction)(void *, uint8_t, bool);
};

#endif
