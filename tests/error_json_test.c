#include "jufw/jufw.h"

#include <json-c/json.h>

#include <stdio.h>
#include <string.h>

static int failures;

static void expect_true(int condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        failures += 1;
    }
}

static json_object *object_field(json_object *object, const char *key) {
    json_object *value = NULL;
    if (object != NULL) {
        (void)json_object_object_get_ex(object, key, &value);
    }
    return value;
}

static int string_field_equals(json_object *object, const char *key,
                               const char *expected) {
    json_object *field = object_field(object, key);
    return field != NULL && json_object_is_type(field, json_type_string) &&
           strcmp(json_object_get_string(field), expected) == 0;
}

static int int_field_equals(json_object *object, const char *key,
                            int64_t expected) {
    json_object *field = object_field(object, key);
    return field != NULL && json_object_is_type(field, json_type_int) &&
           json_object_get_int64(field) == expected;
}

int main(void) {
    static const char malformed_configuration[] = "{";
    static const char snapshot[] = "*filter\n"
                                   ":INPUT ACCEPT [0:0]\n"
                                   ":FORWARD ACCEPT [0:0]\n"
                                   ":OUTPUT ACCEPT [0:0]\n"
                                   "COMMIT\n";
    jufw_plan_request request = JUFW_PLAN_REQUEST_INIT;
    jufw_plan_result result;
    char *rendered = NULL;
    json_object *root = NULL;

    request.configuration_json.data = malformed_configuration;
    request.configuration_json.length = sizeof(malformed_configuration) - 1u;
    request.observed_firewall_snapshot.data = snapshot;
    request.observed_firewall_snapshot.length = sizeof(snapshot) - 1u;
    request.firewall_backend.name = "iptables";
    request.firewall_backend.flavor = "nft";
    request.firewall_backend.version = "1.8.9";

    result = jufw_plan_configuration(&request);
    expect_true(result.status == JUFW_STATUS_INVALID_JSON,
                "malformed configuration is rejected as invalid JSON");
    expect_true(result.plan == NULL, "failed planning does not return a plan");
    expect_true(result.error != NULL,
                "failed planning returns an opaque error");
    expect_true(jufw_error_status(result.error) == JUFW_STATUS_INVALID_JSON,
                "error exposes its stable status");
    expect_true(jufw_error_message(result.error) != NULL,
                "error exposes a human-readable message");
    expect_true(jufw_error_location(result.error) != NULL,
                "error exposes its configuration location");

    rendered = jufw_error_render_json(result.error);
    expect_true(rendered != NULL, "error renders as library-owned JSON");
    if (rendered != NULL) {
        root = json_tokener_parse(rendered);
    }
    expect_true(root != NULL, "rendered error is valid JSON");
    if (root != NULL) {
        json_object *error_object = object_field(root, "error");
        expect_true(int_field_equals(root, "format_version",
                                     (int64_t)JUFW_JSON_FORMAT_VERSION),
                    "error JSON is versioned");
        expect_true(string_field_equals(error_object, "code", "invalid_json"),
                    "error JSON exposes a stable code");
        expect_true(
                string_field_equals(error_object, "location", "configuration"),
                "error JSON includes the precise location");
    }

    jufw_string_dispose(rendered);
    json_object_put(root);
    jufw_plan_result_dispose(&result);
    return failures == 0 ? 0 : 1;
}
