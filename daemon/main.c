#include "sinty_matrix_daemon.h"
#include "../firmware/uno-q/version.h"

#include <stdio.h>

extern const char *sinty_matrix_daemon_error_name(int32_t code);

int main(int argc, char **argv)
{
    const uint8_t *profile = argc > 1 ? (const uint8_t *) argv[1] : NULL;
    const int32_t result = sinty_matrix_daemon_run(profile, SINTY_MATRIX_FIRMWARE_VERSION);
    if (result != 0) {
        fprintf(stderr, "error: %s\n", sinty_matrix_daemon_error_name(result));
        return 1;
    }
    return 0;
}
