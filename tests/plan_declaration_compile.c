#include <jufw/plan.h>

static jufw_plan_request request = JUFW_PLAN_REQUEST_INIT;

int jufw_plan_declaration_compiles(void) {
    return request.abi_version == JUFW_ABI_VERSION;
}
