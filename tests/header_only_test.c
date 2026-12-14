#define JUFW_RESULT_IMPLEMENTATION
#define JUFW_PLAN_IMPLEMENTATION
#include <jufw/plan.h>

#include <stdio.h>
#include <string.h>

int main(void) {
    jufw_plan_result result = jufw_plan_configuration(NULL);
    char *rendered;

    if (result.status != JUFW_STATUS_INVALID_ARGUMENT || result.error == NULL) {
        fprintf(stderr, "header-only planning did not return an error\n");
        jufw_plan_result_dispose(&result);
        return 1;
    }

    rendered = jufw_error_render_json(result.error);
    if (rendered == NULL ||
        strstr(rendered, "\"code\":\"invalid_argument\"") == NULL) {
        fprintf(stderr,
                "header-only error renderer returned unexpected JSON\n");
        jufw_string_dispose(rendered);
        jufw_plan_result_dispose(&result);
        return 1;
    }

    jufw_string_dispose(rendered);
    jufw_plan_result_dispose(&result);
    return 0;
}
