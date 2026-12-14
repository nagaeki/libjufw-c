#include <jufw/result.h>

int jufw_result_declaration_compiles(const jufw_error *error) {
    return jufw_error_status(error) != JUFW_STATUS_OK;
}
