#include "sinty_matrix_daemon.h"
#include "../../uno-q/native/version.h"

#include <stddef.h>

int main(int argc, char **argv)
{
    const uint8_t *profile = argc > 1 ? (const uint8_t *) argv[1] : NULL;
    const int32_t result = sinty_matrix_daemon_run(profile, SINTY_MATRIX_FIRMWARE_VERSION);
    if (result != 0) {
        sinty_matrix_daemon_report_error(result);
        return 1;
    }
    return 0;
}
