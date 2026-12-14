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

static jufw_plan_request make_request(void) {
    static const char configuration[] =
            "{"
            "\"format_version\":1,"
            "\"metadata\":{\"insert-position\":1},"
            "\"configuration\":{"
            "\"firewall\":{\"family\":{\"inet\":{\"filter\":[{"
            "\"name\":\"edge-in\","
            "\"term\":[{"
            "\"name\":\"allow-ssh\","
            "\"from\":{\"protocol\":\"tcp\",\"destination-port\":22},"
            "\"then\":{\"accept\":true}"
            "}]"
            "}]}}},"
            "\"interfaces\":{\"interface\":[{"
            "\"name\":\"eth0\","
            "\"unit\":[{\"name\":\"0\",\"family\":{\"inet\":{\"filter\":{"
            "\"input\":\"edge-in\""
            "}}}}]"
            "}]}"
            "}"
            "}";
    static const char snapshot[] = "*filter\n"
                                   ":INPUT ACCEPT [0:0]\n"
                                   ":FORWARD ACCEPT [0:0]\n"
                                   ":OUTPUT ACCEPT [0:0]\n"
                                   "COMMIT\n";
    jufw_plan_request request = JUFW_PLAN_REQUEST_INIT;

    request.configuration_json.data = configuration;
    request.configuration_json.length = sizeof(configuration) - 1u;
    request.observed_firewall_snapshot.data = snapshot;
    request.observed_firewall_snapshot.length = sizeof(snapshot) - 1u;
    request.firewall_backend.name = "iptables";
    request.firewall_backend.flavor = "legacy";
    request.firewall_backend.version = "1.8.9";
    return request;
}

int main(void) {
    jufw_plan_request request = make_request();
    jufw_plan_result result = jufw_plan_configuration(&request);
    char *rendered = NULL;
    json_object *root = NULL;

    expect_true(result.status == JUFW_STATUS_OK,
                "minimal configuration produces a plan");
    expect_true(result.plan != NULL, "successful result owns a plan");
    expect_true(result.error == NULL, "successful result has no error");

    if (result.plan != NULL) {
        rendered = jufw_plan_render_json(result.plan);
    }

    expect_true(rendered != NULL, "plan renders as JSON");
    if (rendered != NULL) {
        root = json_tokener_parse(rendered);
    }
    expect_true(root != NULL, "rendered plan is valid JSON");

    if (root != NULL) {
        json_object *backend = object_field(root, "backend");
        json_object *diagnostics = object_field(root, "diagnostics");
        json_object *commands = object_field(root, "commands");
        json_object *command = NULL;
        json_object *arguments = NULL;
        json_object *shell_command = object_field(root, "shell_command");

        expect_true(int_field_equals(root, "format_version",
                                     (int64_t)JUFW_JSON_FORMAT_VERSION),
                    "plan JSON is versioned");
        expect_true(string_field_equals(backend, "name", "iptables"),
                    "plan records the backend name");
        expect_true(string_field_equals(backend, "flavor", "legacy"),
                    "plan records the backend flavor");
        expect_true(string_field_equals(backend, "version", "1.8.9"),
                    "plan records the backend version");
        expect_true(json_object_get_boolean(object_field(root, "change")) != 0,
                    "plan is marked applicable");
        expect_true(int_field_equals(root, "insert_position", 1),
                    "plan reports the resolved insert position");
        expect_true(diagnostics != NULL &&
                            json_object_array_length(diagnostics) == 0u,
                    "plan has no weakening diagnostics");
        expect_true(shell_command == NULL,
                    "plan does not expose a shell command string");

        expect_true(commands != NULL &&
                            json_object_array_length(commands) == 1u,
                    "plan contains exactly one command descriptor");
        if (commands != NULL && json_object_array_length(commands) == 1u) {
            command = json_object_array_get_idx(commands, 0u);
            arguments = object_field(command, "arguments");
            expect_true(string_field_equals(command, "executable",
                                            "iptables-restore"),
                        "plan uses iptables-restore");
            expect_true(arguments != NULL &&
                                json_object_array_length(arguments) == 1u &&
                                strcmp(json_object_get_string(
                                               json_object_array_get_idx(
                                                       arguments, 0u)),
                                       "--noflush") == 0,
                        "restore argument is structured and no-flush");
            expect_true(string_field_equals(
                                command, "stdin",
                                "*filter\n"
                                ":JUFW-edge-in - [0:0]\n"
                                "-I INPUT 1 -i eth0 -j JUFW-edge-in\n"
                                "-I FORWARD 1 -i eth0 -j JUFW-edge-in\n"
                                "-A JUFW-edge-in -p tcp --dport 22 -j ACCEPT\n"
                                "-A JUFW-edge-in -j DROP\n"
                                "COMMIT\n"),
                        "restore payload contains the expected managed rules");
        }
    }

    jufw_string_dispose(rendered);
    json_object_put(root);
    jufw_plan_result_dispose(&result);
    return failures == 0 ? 0 : 1;
}
