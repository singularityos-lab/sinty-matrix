#define _POSIX_C_SOURCE 200809L
#include "swd.h"
#include <time.h>

bool sinty_matrix_swd_set(struct matrix_pins *pins, uint64_t mask, uint64_t value)
{
    return pins->set(pins->state, mask, value);
}

int32_t sinty_matrix_swd_get(struct matrix_pins *pins, uint8_t line)
{
    return pins->get(pins->state, line);
}

bool sinty_matrix_swd_direction(struct matrix_pins *pins, uint8_t line, bool output)
{
    return pins->direction(pins->state, line, output);
}

void sinty_matrix_flash_pause(int32_t nanoseconds)
{
    const struct timespec time = { .tv_nsec = nanoseconds };
    nanosleep(&time, NULL);
}
