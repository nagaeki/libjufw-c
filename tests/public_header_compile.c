#include "jufw/jufw.h"

static jufw_plan_request request = JUFW_PLAN_REQUEST_INIT;

int jufw_public_header_compiles_as_c99(void) {
    return request.abi_version == JUFW_ABI_VERSION;
}
