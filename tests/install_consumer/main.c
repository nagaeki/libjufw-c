#include <jufw/plan.h>

#include <stdio.h>
#include <string.h>

int main(void) {
    static const char snapshot[] = "*filter\n"
                                   ":INPUT ACCEPT [0:0]\n"
                                   ":FORWARD ACCEPT [0:0]\n"
                                   ":OUTPUT ACCEPT [0:0]\n"
                                   "COMMIT\n";
    jufw_plan_request request = JUFW_PLAN_REQUEST_INIT;
    jufw_plan_result result;
    char *rendered;

    request.configuration_json.data = "{";
    request.configuration_json.length = 1u;
    request.observed_firewall_snapshot.data = snapshot;
    request.observed_firewall_snapshot.length = sizeof(snapshot) - 1u;
    request.firewall_backend.name = "iptables";
    request.firewall_backend.flavor = "legacy";
    request.firewall_backend.version = "1.8.9";

    result = jufw_plan_configuration(&request);
    if (result.status != JUFW_STATUS_INVALID_JSON || result.error == NULL) {
        fprintf(stderr, "installed API did not return the expected error\n");
        jufw_plan_result_dispose(&result);
        return 1;
    }

    rendered = jufw_error_render_json(result.error);
    if (rendered == NULL ||
        strstr(rendered, "\"code\":\"invalid_json\"") == NULL) {
        fprintf(stderr, "installed API did not render error JSON\n");
        jufw_string_dispose(rendered);
        jufw_plan_result_dispose(&result);
        return 1;
    }

    jufw_string_dispose(rendered);
    jufw_plan_result_dispose(&result);
    return 0;
}
