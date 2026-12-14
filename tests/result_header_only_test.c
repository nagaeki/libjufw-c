#define JUFW_RESULT_IMPLEMENTATION
#include <jufw/result.h>

int main(void) {
    char *rendered = jufw_error_render_json(NULL);
    jufw_string_dispose(rendered);
    return jufw_error_status(NULL) == JUFW_STATUS_INVALID_ARGUMENT ? 0 : 1;
}
