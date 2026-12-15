#include "core/tf_log.h"
#include "core/tf_mem.h"
#include "utest.h"

#include <stdio.h>

UTEST_STATE();

int main(int argc, const char* const argv[]) {
    tf_log_init(false);
    const int rc = utest_main(argc, argv);
    const size_t leaks = tf_mem_report_leaks();
    if (leaks > 0u) {
        (void)fprintf(
            stderr, "FAILURE: %zu memory allocation leak(s) detected across test suite!\n", leaks);
        return 1;
    }
    return rc;
}
