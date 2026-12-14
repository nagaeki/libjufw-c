#ifndef JUFW_PLAN_H
#define JUFW_PLAN_H

#include <jufw/result.h>

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t abi_version;
    size_t struct_size;
    const char *data;
    size_t length;
} jufw_bytes;

typedef struct {
    uint32_t abi_version;
    size_t struct_size;
    const char *name;
    const char *flavor;
    const char *version;
} jufw_backend_descriptor;

typedef struct {
    uint32_t abi_version;
    size_t struct_size;
    jufw_bytes configuration_json;
    jufw_bytes observed_firewall_snapshot;
    jufw_backend_descriptor firewall_backend;
} jufw_plan_request;

typedef struct jufw_plan jufw_plan;

typedef struct {
    uint32_t abi_version;
    size_t struct_size;
    jufw_status status;
    jufw_plan *plan;
    jufw_error *error;
} jufw_plan_result;

#define JUFW_BYTES_INIT {JUFW_ABI_VERSION, sizeof(jufw_bytes), NULL, 0u}

#define JUFW_BACKEND_DESCRIPTOR_INIT                                           \
    {JUFW_ABI_VERSION, sizeof(jufw_backend_descriptor), NULL, NULL, NULL}

#define JUFW_PLAN_REQUEST_INIT                                                 \
    {JUFW_ABI_VERSION, sizeof(jufw_plan_request), JUFW_BYTES_INIT,             \
     JUFW_BYTES_INIT, JUFW_BACKEND_DESCRIPTOR_INIT}

/* Plans the supported configuration. The plan or error in the result belongs
 * to the library and is released by jufw_plan_result_dispose(). */
JUFW_API jufw_plan_result
jufw_plan_configuration(const jufw_plan_request *request);

JUFW_API void jufw_plan_result_dispose(jufw_plan_result *result);

/* The returned JSON string belongs to the caller and is released with
 * jufw_string_dispose(). */
JUFW_API char *jufw_plan_render_json(const jufw_plan *plan);

#if (defined(JUFW_PLAN_IMPLEMENTATION) &&                                      \
     !defined(JUFW_RESULT_IMPLEMENTATION) && !defined(JUFW_IMPLEMENTATION))
#error "JUFW_PLAN_IMPLEMENTATION requires JUFW_RESULT_IMPLEMENTATION"
#endif

#if defined(JUFW_PLAN_IMPLEMENTATION) || defined(JUFW_IMPLEMENTATION)
#include <json-c/json.h>

#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define JUFW_MAX_FILTER_NAME_LENGTH 23u
#define JUFW_MAX_INTERFACE_NAME_LENGTH 15u
#define JUFW_RESTORE_PAYLOAD_SIZE 1024u

typedef struct {
    jufw_status status;
    char message[256];
    char location[160];
} jufw_diagnostic;

typedef struct {
    unsigned int insert_position;
    char filter_name[JUFW_MAX_FILTER_NAME_LENGTH + 1u];
    char interface_name[JUFW_MAX_INTERFACE_NAME_LENGTH + 1u];
    char protocol[4];
    int destination_port;
} jufw_configuration;

struct jufw_plan {
    char backend_name[16];
    char backend_flavor[8];
    char backend_version[64];
    unsigned int insert_position;
    char restore_payload[JUFW_RESTORE_PAYLOAD_SIZE];
};

static void jufw_diagnostic_init(jufw_diagnostic *diagnostic) {
    if (diagnostic == NULL) {
        return;
    }
    diagnostic->status = JUFW_STATUS_OK;
    diagnostic->message[0] = '\0';
    diagnostic->location[0] = '\0';
}

static void jufw_diagnostic_set(jufw_diagnostic *diagnostic, jufw_status status,
                                const char *location, const char *format, ...) {
    va_list arguments;

    if (diagnostic == NULL) {
        return;
    }

    diagnostic->status = status;
    if (location == NULL) {
        diagnostic->location[0] = '\0';
    } else {
        (void)snprintf(diagnostic->location, sizeof(diagnostic->location), "%s",
                       location);
    }

    va_start(arguments, format);
    (void)vsnprintf(diagnostic->message, sizeof(diagnostic->message), format,
                    arguments);
    va_end(arguments);
}

static int jufw_configuration_fail(jufw_diagnostic *diagnostic,
                                   jufw_status status, const char *location,
                                   const char *message) {
    jufw_diagnostic_set(diagnostic, status, location, "%s", message);
    return 0;
}

static int jufw_key_is_allowed(const char *key, const char *const *allowed,
                               size_t allowed_count) {
    size_t index;
    for (index = 0u; index < allowed_count; ++index) {
        if (strcmp(key, allowed[index]) == 0) {
            return 1;
        }
    }
    return 0;
}

static int jufw_require_only_keys(json_object *object, const char *location,
                                  const char *const *allowed,
                                  size_t allowed_count,
                                  jufw_diagnostic *diagnostic) {
    json_object_iter iterator;
    json_object_object_foreachC(object, iterator) {
        if (!jufw_key_is_allowed(iterator.key, allowed, allowed_count)) {
            jufw_diagnostic_set(diagnostic,
                                JUFW_STATUS_UNSUPPORTED_CONFIGURATION, location,
                                "unknown field '%s'", iterator.key);
            return 0;
        }
    }
    return 1;
}

static int jufw_require_object(json_object *parent, const char *key,
                               const char *location, json_object **value,
                               jufw_diagnostic *diagnostic) {
    if (!json_object_object_get_ex(parent, key, value)) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            location, "missing required field '%s'", key);
        return 0;
    }
    if (!json_object_is_type(*value, json_type_object)) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            location, "'%s' must be an object", key);
        return 0;
    }
    return 1;
}

static int jufw_require_array(json_object *parent, const char *key,
                              const char *location, json_object **value,
                              jufw_diagnostic *diagnostic) {
    if (!json_object_object_get_ex(parent, key, value)) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            location, "missing required field '%s'", key);
        return 0;
    }
    if (!json_object_is_type(*value, json_type_array)) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            location, "'%s' must be an array", key);
        return 0;
    }
    return 1;
}

static int jufw_require_single_array_item(json_object *parent, const char *key,
                                          const char *location,
                                          json_object **item,
                                          jufw_diagnostic *diagnostic) {
    json_object *array;

    if (!jufw_require_array(parent, key, location, &array, diagnostic)) {
        return 0;
    }
    if (json_object_array_length(array) != 1u) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            location, "'%s' must contain exactly one item",
                            key);
        return 0;
    }

    *item = json_object_array_get_idx(array, 0u);
    if (!json_object_is_type(*item, json_type_object)) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            location, "the '%s' item must be an object", key);
        return 0;
    }
    return 1;
}

static int jufw_require_string(json_object *parent, const char *key,
                               const char *location, const char **value,
                               jufw_diagnostic *diagnostic) {
    json_object *field;

    if (!json_object_object_get_ex(parent, key, &field)) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            location, "missing required field '%s'", key);
        return 0;
    }
    if (!json_object_is_type(field, json_type_string)) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            location, "'%s' must be a nonempty string", key);
        return 0;
    }

    *value = json_object_get_string(field);
    if (*value == NULL || (*value)[0] == '\0') {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            location, "'%s' must be a nonempty string", key);
        return 0;
    }
    return 1;
}

static int jufw_valid_filter_name(const char *name) {
    const unsigned char *cursor;
    size_t length = strlen(name);

    if (length == 0u || length > JUFW_MAX_FILTER_NAME_LENGTH) {
        return 0;
    }

    for (cursor = (const unsigned char *)name; *cursor != '\0'; ++cursor) {
        if (!(isalnum(*cursor) != 0 || *cursor == '-' || *cursor == '_' ||
              *cursor == '.')) {
            return 0;
        }
    }
    return 1;
}

static int jufw_valid_interface_name(const char *name) {
    const unsigned char *cursor;
    size_t length = strlen(name);

    if (length == 0u || length > JUFW_MAX_INTERFACE_NAME_LENGTH) {
        return 0;
    }

    for (cursor = (const unsigned char *)name; *cursor != '\0'; ++cursor) {
        if (!(isalnum(*cursor) != 0 || *cursor == '-' || *cursor == '_' ||
              *cursor == '.' || *cursor == ':')) {
            return 0;
        }
    }
    return 1;
}

static int jufw_json_has_trailing_non_whitespace(const char *data,
                                                 size_t length, size_t offset) {
    while (offset < length) {
        if (isspace((unsigned char)data[offset]) == 0) {
            return 1;
        }
        offset += 1u;
    }
    return 0;
}

static json_object *jufw_parse_json_document(const char *data, size_t length,
                                             jufw_diagnostic *diagnostic) {
    struct json_tokener *tokener;
    struct json_object *root;
    enum json_tokener_error parse_error;
    size_t parse_end;

    if (length == 0u) {
        (void)jufw_configuration_fail(diagnostic, JUFW_STATUS_INVALID_JSON,
                                      "configuration",
                                      "configuration JSON is empty");
        return NULL;
    }
    if (length > (size_t)INT_MAX) {
        (void)jufw_configuration_fail(diagnostic, JUFW_STATUS_INVALID_JSON,
                                      "configuration",
                                      "configuration JSON is too large");
        return NULL;
    }
    if (data == NULL) {
        (void)jufw_configuration_fail(diagnostic, JUFW_STATUS_INVALID_JSON,
                                      "configuration",
                                      "configuration JSON pointer is null");
        return NULL;
    }

    tokener = json_tokener_new();
    if (tokener == NULL) {
        (void)jufw_configuration_fail(diagnostic, JUFW_STATUS_INTERNAL_ERROR,
                                      "configuration",
                                      "could not allocate a JSON parser");
        return NULL;
    }

    json_tokener_set_flags(tokener, JSON_TOKENER_STRICT);
    root = json_tokener_parse_ex(tokener, data, (int)length);
    parse_error = json_tokener_get_error(tokener);
    parse_end = (size_t)json_tokener_get_parse_end(tokener);
    if (parse_error != json_tokener_success || root == NULL ||
        jufw_json_has_trailing_non_whitespace(data, length, parse_end)) {
        (void)jufw_configuration_fail(
                diagnostic, JUFW_STATUS_INVALID_JSON, "configuration",
                "configuration is not exactly one valid JSON value");
        if (root != NULL) {
            json_object_put(root);
        }
        root = NULL;
    }

    json_tokener_free(tokener);
    return root;
}

static int jufw_parse_metadata(json_object *root, unsigned int *insert_position,
                               jufw_diagnostic *diagnostic) {
    json_object *metadata;
    json_object *position;
    int64_t position_value;
    static const char *const allowed[] = {"insert-position"};

    *insert_position = 1u;
    if (!json_object_object_get_ex(root, "metadata", &metadata)) {
        return 1;
    }
    if (!json_object_is_type(metadata, json_type_object)) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION, "metadata",
                "'metadata' must be an object");
    }
    if (!jufw_require_only_keys(metadata, "metadata", allowed,
                                sizeof(allowed) / sizeof(allowed[0]),
                                diagnostic)) {
        return 0;
    }

    if (!json_object_object_get_ex(metadata, "insert-position", &position)) {
        return 1;
    }
    if (!json_object_is_type(position, json_type_int)) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "metadata.insert-position",
                "insert position must be a positive integer");
    }

    position_value = json_object_get_int64(position);
    if (position_value < 1 || position_value > UINT_MAX) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "metadata.insert-position",
                "insert position must be a positive integer");
    }
    *insert_position = (unsigned int)position_value;
    return 1;
}

static int jufw_parse_match(json_object *term,
                            jufw_configuration *configuration,
                            jufw_diagnostic *diagnostic) {
    json_object *from;
    json_object *field;
    const char *protocol;
    int64_t port;
    static const char *const allowed[] = {"protocol", "destination-port"};

    if (!json_object_object_get_ex(term, "from", &from)) {
        configuration->protocol[0] = '\0';
        configuration->destination_port = 0;
        return 1;
    }
    if (!json_object_is_type(from, json_type_object)) {
        return jufw_configuration_fail(diagnostic,
                                       JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                                       "configuration.firewall...term.from",
                                       "'from' must be an object");
    }
    if (json_object_object_length(from) == 0) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "configuration.firewall...term.from",
                "'from' must contain at least one match condition");
    }
    if (!jufw_require_only_keys(from, "configuration.firewall...term.from",
                                allowed, sizeof(allowed) / sizeof(allowed[0]),
                                diagnostic)) {
        return 0;
    }

    configuration->protocol[0] = '\0';
    configuration->destination_port = 0;

    if (json_object_object_get_ex(from, "protocol", &field)) {
        if (!json_object_is_type(field, json_type_string)) {
            return jufw_configuration_fail(
                    diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                    "configuration.firewall...term.from.protocol",
                    "protocol must be 'tcp' or 'udp'");
        }
        protocol = json_object_get_string(field);
        if (strcmp(protocol, "tcp") != 0 && strcmp(protocol, "udp") != 0) {
            return jufw_configuration_fail(
                    diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                    "configuration.firewall...term.from.protocol",
                    "protocol must be 'tcp' or 'udp'");
        }
        (void)snprintf(configuration->protocol, sizeof(configuration->protocol),
                       "%s", protocol);
    }

    if (json_object_object_get_ex(from, "destination-port", &field)) {
        if (!json_object_is_type(field, json_type_int)) {
            return jufw_configuration_fail(
                    diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                    "configuration.firewall...term.from.destination-port",
                    "destination-port must be an integer from 1 through 65535");
        }
        port = json_object_get_int64(field);
        if (port < 1 || port > 65535) {
            return jufw_configuration_fail(
                    diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                    "configuration.firewall...term.from.destination-port",
                    "destination-port must be an integer from 1 through 65535");
        }
        if (configuration->protocol[0] == '\0') {
            return jufw_configuration_fail(
                    diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                    "configuration.firewall...term.from.destination-port",
                    "destination-port requires protocol");
        }
        configuration->destination_port = (int)port;
    }

    return 1;
}

static int jufw_parse_term(json_object *filter,
                           jufw_configuration *configuration,
                           jufw_diagnostic *diagnostic) {
    json_object *terms;
    json_object *term;
    json_object *then;
    const char *term_name;
    json_object_iter iterator;
    int action_count = 0;
    int accept_is_true = 0;
    static const char *const filter_allowed[] = {"name", "term"};
    static const char *const term_allowed[] = {"name", "from", "then"};

    if (!jufw_require_array(filter, "term", "configuration.firewall", &terms,
                            diagnostic)) {
        return 0;
    }
    if (json_object_array_length(terms) != 1u) {
        return jufw_configuration_fail(diagnostic,
                                       JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                                       "configuration.firewall...filter.term",
                                       "issue 1 requires exactly one term");
    }
    term = json_object_array_get_idx(terms, 0u);
    if (!json_object_is_type(term, json_type_object)) {
        return jufw_configuration_fail(diagnostic,
                                       JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                                       "configuration.firewall...filter.term",
                                       "term item must be an object");
    }
    if (!jufw_require_only_keys(
                filter, "configuration.firewall...filter", filter_allowed,
                sizeof(filter_allowed) / sizeof(*filter_allowed), diagnostic) ||
        !jufw_require_only_keys(
                term, "configuration.firewall...filter.term", term_allowed,
                sizeof(term_allowed) / sizeof(*term_allowed), diagnostic)) {
        return 0;
    }
    if (!jufw_require_string(term, "name",
                             "configuration.firewall...filter.term", &term_name,
                             diagnostic)) {
        return 0;
    }
    (void)term_name;

    if (!jufw_parse_match(term, configuration, diagnostic)) {
        return 0;
    }
    if (!jufw_require_object(term, "then",
                             "configuration.firewall...filter.term", &then,
                             diagnostic)) {
        return 0;
    }

    json_object_object_foreachC(then, iterator) {
        action_count += 1;
        if (strcmp(iterator.key, "accept") == 0 &&
            json_object_is_type(iterator.val, json_type_boolean) &&
            json_object_get_boolean(iterator.val) != 0) {
            accept_is_true = 1;
        }
    }

    if (action_count != 1 || !accept_is_true) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "configuration.firewall...filter.term.then",
                "issue 1 requires then.accept to be exactly true");
    }
    return 1;
}

static int jufw_parse_attachment(json_object *configuration_object,
                                 jufw_configuration *configuration,
                                 jufw_diagnostic *diagnostic) {
    json_object *interfaces;
    json_object *interface_item;
    json_object *units;
    json_object *unit;
    json_object *family;
    json_object *inet;
    json_object *filter;
    const char *name;
    const char *unit_name;
    const char *reference;
    static const char *const configuration_allowed[] = {"firewall",
                                                        "interfaces"};
    static const char *const interface_allowed[] = {"name", "unit"};
    static const char *const unit_allowed[] = {"name", "family"};
    static const char *const family_allowed[] = {"inet"};
    static const char *const inet_allowed[] = {"filter"};
    static const char *const filter_allowed[] = {"input"};

    if (!jufw_require_only_keys(
                configuration_object, "configuration", configuration_allowed,
                sizeof(configuration_allowed) / sizeof(*configuration_allowed),
                diagnostic) ||
        !jufw_require_object(configuration_object, "interfaces",
                             "configuration", &interfaces, diagnostic)) {
        return 0;
    }
    if (!jufw_require_single_array_item(interfaces, "interface", "interfaces",
                                        &interface_item, diagnostic) ||
        !jufw_require_only_keys(
                interface_item, "configuration.interfaces.interface",
                interface_allowed,
                sizeof(interface_allowed) / sizeof(*interface_allowed),
                diagnostic)) {
        return 0;
    }

    if (!jufw_require_string(interface_item, "name",
                             "configuration.interfaces.interface", &name,
                             diagnostic)) {
        return 0;
    }
    if (!jufw_valid_interface_name(name)) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "configuration.interfaces.interface.name",
                "interface name is not a valid Linux ingress name");
    }
    (void)snprintf(configuration->interface_name,
                   sizeof(configuration->interface_name), "%s", name);

    if (!jufw_require_array(interface_item, "unit",
                            "configuration.interfaces.interface", &units,
                            diagnostic)) {
        return 0;
    }
    if (json_object_array_length(units) != 1u) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "configuration.interfaces.interface.unit",
                "issue 1 requires exactly one interface unit");
    }
    unit = json_object_array_get_idx(units, 0u);
    if (!json_object_is_type(unit, json_type_object)) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "configuration.interfaces.interface.unit",
                "interface unit must be an object");
    }
    if (!jufw_require_only_keys(
                unit, "configuration.interfaces.interface.unit", unit_allowed,
                sizeof(unit_allowed) / sizeof(*unit_allowed), diagnostic)) {
        return 0;
    }
    if (!jufw_require_string(unit, "name",
                             "configuration.interfaces.interface.unit",
                             &unit_name, diagnostic)) {
        return 0;
    }
    if (strcmp(unit_name, "0") != 0) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "configuration.interfaces.interface.unit.name",
                "Version 1 requires interface unit name '0'");
    }

    if (!jufw_require_object(unit, "family",
                             "configuration.interfaces.interface.unit", &family,
                             diagnostic) ||
        !jufw_require_only_keys(
                family, "configuration...unit.family", family_allowed,
                sizeof(family_allowed) / sizeof(*family_allowed), diagnostic) ||
        !jufw_require_object(family, "inet", "configuration...unit.family",
                             &inet, diagnostic) ||
        !jufw_require_only_keys(
                inet, "configuration...unit.family.inet", inet_allowed,
                sizeof(inet_allowed) / sizeof(*inet_allowed), diagnostic) ||
        !jufw_require_object(inet, "filter", "configuration...unit.family.inet",
                             &filter, diagnostic) ||
        !jufw_require_only_keys(
                filter, "configuration...unit.family.inet.filter",
                filter_allowed,
                sizeof(filter_allowed) / sizeof(*filter_allowed), diagnostic)) {
        return 0;
    }

    if (!jufw_require_string(filter, "input",
                             "configuration...unit.family.inet.filter",
                             &reference, diagnostic)) {
        return 0;
    }
    if (strcmp(reference, configuration->filter_name) != 0) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "configuration...unit.family.inet.filter.input",
                "filter attachment references an unknown filter");
    }
    return 1;
}

static int jufw_parse_filter(json_object *configuration_object,
                             jufw_configuration *configuration,
                             jufw_diagnostic *diagnostic) {
    json_object *firewall;
    json_object *family;
    json_object *inet;
    json_object *filter_item;
    const char *name;
    static const char *const firewall_allowed[] = {"family"};
    static const char *const family_allowed[] = {"inet"};
    static const char *const inet_allowed[] = {"filter"};

    if (!jufw_require_object(configuration_object, "firewall", "configuration",
                             &firewall, diagnostic) ||
        !jufw_require_only_keys(
                firewall, "configuration.firewall", firewall_allowed,
                sizeof(firewall_allowed) / sizeof(*firewall_allowed),
                diagnostic) ||
        !jufw_require_object(firewall, "family", "configuration.firewall",
                             &family, diagnostic) ||
        !jufw_require_only_keys(
                family, "configuration.firewall.family", family_allowed,
                sizeof(family_allowed) / sizeof(*family_allowed), diagnostic) ||
        !jufw_require_object(family, "inet", "configuration.firewall.family",
                             &inet, diagnostic) ||
        !jufw_require_only_keys(
                inet, "configuration.firewall.family.inet", inet_allowed,
                sizeof(inet_allowed) / sizeof(*inet_allowed), diagnostic) ||
        !jufw_require_single_array_item(inet, "filter",
                                        "configuration.firewall.family.inet",
                                        &filter_item, diagnostic)) {
        return 0;
    }

    if (!jufw_require_string(filter_item, "name",
                             "configuration.firewall.family.inet.filter", &name,
                             diagnostic)) {
        return 0;
    }
    if (!jufw_valid_filter_name(name)) {
        return jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "configuration.firewall.family.inet.filter.name",
                "filter name must use safe iptables chain characters and be at "
                "most "
                "23 characters");
    }
    (void)snprintf(configuration->filter_name,
                   sizeof(configuration->filter_name), "%s", name);

    return jufw_parse_term(filter_item, configuration, diagnostic);
}

static int jufw_parse_configuration(const char *data, size_t length,
                                    jufw_configuration *configuration,
                                    jufw_diagnostic *diagnostic) {
    json_object *root = NULL;
    json_object *format_version;
    json_object *configuration_object;
    int64_t version;
    static const char *const root_allowed[] = {"format_version", "metadata",
                                               "configuration"};

    if (configuration == NULL || diagnostic == NULL) {
        return 0;
    }
    memset(configuration, 0, sizeof(*configuration));
    jufw_diagnostic_init(diagnostic);

    root = jufw_parse_json_document(data, length, diagnostic);
    if (root == NULL) {
        return 0;
    }
    if (!json_object_is_type(root, json_type_object)) {
        (void)jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "configuration", "document root must be an object");
        json_object_put(root);
        return 0;
    }
    if (!jufw_require_only_keys(root, "configuration", root_allowed,
                                sizeof(root_allowed) / sizeof(*root_allowed),
                                diagnostic)) {
        json_object_put(root);
        return 0;
    }

    if (!json_object_object_get_ex(root, "format_version", &format_version)) {
        (void)jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "format_version", "format_version is required");
        json_object_put(root);
        return 0;
    }
    if (!json_object_is_type(format_version, json_type_int)) {
        (void)jufw_configuration_fail(
                diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                "format_version", "format_version must be integer 1");
        json_object_put(root);
        return 0;
    }
    version = json_object_get_int64(format_version);
    if (version != 1) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_UNSUPPORTED_CONFIGURATION,
                            "format_version", "unsupported format_version %lld",
                            (long long)version);
        json_object_put(root);
        return 0;
    }

    if (!jufw_parse_metadata(root, &configuration->insert_position,
                             diagnostic) ||
        !jufw_require_object(root, "configuration", "configuration",
                             &configuration_object, diagnostic) ||
        !jufw_parse_filter(configuration_object, configuration, diagnostic) ||
        !jufw_parse_attachment(configuration_object, configuration,
                               diagnostic)) {
        json_object_put(root);
        return 0;
    }

    json_object_put(root);
    return 1;
}

static int jufw_snapshot_fail(jufw_diagnostic *diagnostic, jufw_status status,
                              const char *message) {
    jufw_diagnostic_set(diagnostic, status, "observed_firewall_snapshot", "%s",
                        message);
    return 0;
}

static int jufw_snapshot_line_equals(const char *line, size_t length,
                                     const char *expected) {
    size_t expected_length = strlen(expected);
    return length == expected_length && memcmp(line, expected, length) == 0;
}

static int jufw_valid_counter_part(const char *text, size_t length,
                                   size_t *offset) {
    size_t index = *offset;
    size_t start = index;

    while (index < length && isdigit((unsigned char)text[index]) != 0) {
        index += 1u;
    }
    if (index == start) {
        return 0;
    }
    *offset = index;
    return 1;
}

static int jufw_parse_builtin_chain(const char *line, size_t length,
                                    const char *name) {
    size_t offset = 1u;
    size_t name_length = strlen(name);

    if (length < 2u || line[0] != ':') {
        return 0;
    }
    if (length < offset + name_length + 10u ||
        memcmp(line + offset, name, name_length) != 0) {
        return 0;
    }
    offset += name_length;
    if (line[offset] != ' ') {
        return 0;
    }
    offset += 1u;

    if (length >= offset + 6u && memcmp(line + offset, "ACCEPT", 6u) == 0) {
        offset += 6u;
    } else if (length >= offset + 4u &&
               memcmp(line + offset, "DROP", 4u) == 0) {
        offset += 4u;
    } else {
        return 0;
    }

    if (length < offset + 3u || line[offset] != ' ' ||
        line[offset + 1u] != '[') {
        return 0;
    }
    offset += 2u;
    if (!jufw_valid_counter_part(line, length, &offset) || offset >= length ||
        line[offset] != ':') {
        return 0;
    }
    offset += 1u;
    if (!jufw_valid_counter_part(line, length, &offset) ||
        offset + 1u != length || line[offset] != ']') {
        return 0;
    }
    return 1;
}

static int jufw_mark_builtin(const char *line, size_t length, int *seen) {
    if (jufw_parse_builtin_chain(line, length, "INPUT")) {
        seen[0] += 1;
        return 1;
    }
    if (jufw_parse_builtin_chain(line, length, "FORWARD")) {
        seen[1] += 1;
        return 1;
    }
    if (jufw_parse_builtin_chain(line, length, "OUTPUT")) {
        seen[2] += 1;
        return 1;
    }
    return 0;
}

static int jufw_validate_empty_snapshot(const char *data, size_t length,
                                        unsigned int insert_position,
                                        jufw_diagnostic *diagnostic) {
    size_t position = 0u;
    int saw_table = 0;
    int saw_commit = 0;
    int builtins[3] = {0, 0, 0};

    jufw_diagnostic_init(diagnostic);
    if (insert_position > 4u) {
        jufw_diagnostic_set(
                diagnostic, JUFW_STATUS_OUT_OF_RANGE,
                "metadata.insert-position",
                "insert position %u exceeds the empty INPUT/FORWARD "
                "boundary",
                insert_position);
        return 0;
    }
    if (data == NULL || length == 0u) {
        return jufw_snapshot_fail(
                diagnostic, JUFW_STATUS_INVALID_SNAPSHOT,
                "snapshot must contain one canonical filter table");
    }

    while (position < length) {
        size_t line_start = position;
        size_t line_end;
        size_t trimmed_start;
        size_t trimmed_end;
        const char *line;
        size_t line_length;

        while (position < length && data[position] != '\n') {
            position += 1u;
        }
        line_end = position;
        if (position < length && data[position] == '\n') {
            position += 1u;
        }

        trimmed_start = line_start;
        trimmed_end = line_end;
        while (trimmed_start < trimmed_end &&
               isspace((unsigned char)data[trimmed_start]) != 0) {
            trimmed_start += 1u;
        }
        while (trimmed_end > trimmed_start &&
               isspace((unsigned char)data[trimmed_end - 1u]) != 0) {
            trimmed_end -= 1u;
        }

        line = data + trimmed_start;
        line_length = trimmed_end - trimmed_start;
        if (line_length == 0u || line[0] == '#') {
            continue;
        }

        if (!saw_table) {
            if (!jufw_snapshot_line_equals(line, line_length, "*filter")) {
                return jufw_snapshot_fail(
                        diagnostic, JUFW_STATUS_INVALID_SNAPSHOT,
                        "snapshot must contain exactly the filter table");
            }
            saw_table = 1;
            continue;
        }

        if (jufw_snapshot_line_equals(line, line_length, "COMMIT")) {
            if (saw_commit) {
                return jufw_snapshot_fail(
                        diagnostic, JUFW_STATUS_INVALID_SNAPSHOT,
                        "snapshot contains more than one COMMIT");
            }
            saw_commit = 1;
            continue;
        }
        if (saw_commit) {
            return jufw_snapshot_fail(diagnostic, JUFW_STATUS_INVALID_SNAPSHOT,
                                      "content appears after COMMIT");
        }

        if (jufw_mark_builtin(line, line_length, builtins)) {
            continue;
        }
        if (line[0] == ':') {
            return jufw_snapshot_fail(diagnostic, JUFW_STATUS_INVALID_SNAPSHOT,
                                      "empty snapshot may declare only INPUT, "
                                      "FORWARD, and OUTPUT");
        }
        if (line[0] == '-') {
            return jufw_snapshot_fail(diagnostic, JUFW_STATUS_INVALID_SNAPSHOT,
                                      "empty snapshot must not contain rules");
        }
        return jufw_snapshot_fail(diagnostic, JUFW_STATUS_INVALID_SNAPSHOT,
                                  "snapshot contains an unrecognized line");
    }

    if (!saw_table || !saw_commit || builtins[0] != 1 || builtins[1] != 1 ||
        builtins[2] != 1) {
        return jufw_snapshot_fail(diagnostic, JUFW_STATUS_INVALID_SNAPSHOT,
                                  "snapshot must declare INPUT, FORWARD, and "
                                  "OUTPUT exactly once");
    }
    return 1;
}

static int jufw_request_structure_is_valid(const jufw_plan_request *request) {
    return request->abi_version == JUFW_ABI_VERSION &&
           request->struct_size == sizeof(*request) &&
           request->configuration_json.abi_version == JUFW_ABI_VERSION &&
           request->configuration_json.struct_size ==
                   sizeof(request->configuration_json) &&
           request->observed_firewall_snapshot.abi_version ==
                   JUFW_ABI_VERSION &&
           request->observed_firewall_snapshot.struct_size ==
                   sizeof(request->observed_firewall_snapshot) &&
           request->firewall_backend.abi_version == JUFW_ABI_VERSION &&
           request->firewall_backend.struct_size ==
                   sizeof(request->firewall_backend);
}

static jufw_plan_result jufw_make_result(jufw_status status, jufw_plan *plan,
                                         jufw_error *error) {
    jufw_plan_result result;
    result.abi_version = JUFW_ABI_VERSION;
    result.struct_size = sizeof(result);
    result.status = status;
    result.plan = plan;
    result.error = error;
    return result;
}

static jufw_plan_result jufw_result_from_error(jufw_status status,
                                               const char *message,
                                               const char *location) {
    jufw_error *error = jufw_error_create_internal(status, message, location);
    if (error == NULL) {
        return jufw_make_result(JUFW_STATUS_INTERNAL_ERROR, NULL, NULL);
    }
    return jufw_make_result(status, NULL, error);
}

static jufw_plan_result
jufw_result_from_diagnostic(const jufw_diagnostic *diagnostic) {
    return jufw_result_from_error(
            diagnostic->status, diagnostic->message,
            diagnostic->location[0] == '\0' ? NULL : diagnostic->location);
}

static int jufw_validate_backend(const jufw_backend_descriptor *backend,
                                 jufw_diagnostic *diagnostic) {
    if (backend->name == NULL || strcmp(backend->name, "iptables") != 0) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_INVALID_ARGUMENT,
                            "firewall_backend.name",
                            "firewall backend name must be 'iptables'");
        return 0;
    }
    if (backend->flavor == NULL || (strcmp(backend->flavor, "legacy") != 0 &&
                                    strcmp(backend->flavor, "nft") != 0)) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_INVALID_ARGUMENT,
                            "firewall_backend.flavor",
                            "iptables flavor must be 'legacy' or 'nft'");
        return 0;
    }
    if (backend->version == NULL || backend->version[0] == '\0' ||
        strlen(backend->version) >= 64u) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_INVALID_ARGUMENT,
                            "firewall_backend.version",
                            "iptables version must be a nonempty string "
                            "shorter than 64 bytes");
        return 0;
    }
    return 1;
}

static int jufw_build_restore_payload(const jufw_configuration *configuration,
                                      jufw_plan *plan,
                                      jufw_diagnostic *diagnostic) {
    int written;
    const char *match = "";
    char match_buffer[64];

    if (configuration->destination_port != 0) {
        (void)snprintf(match_buffer, sizeof(match_buffer), "-p %s --dport %d ",
                       configuration->protocol,
                       configuration->destination_port);
        match = match_buffer;
    } else if (configuration->protocol[0] != '\0') {
        (void)snprintf(match_buffer, sizeof(match_buffer), "-p %s ",
                       configuration->protocol);
        match = match_buffer;
    }

    written = snprintf(
            plan->restore_payload, sizeof(plan->restore_payload),
            "*filter\n"
            ":JUFW-%s - [0:0]\n"
            "-I INPUT %u -i %s -j JUFW-%s\n"
            "-I FORWARD %u -i %s -j JUFW-%s\n"
            "-A JUFW-%s %s-j ACCEPT\n"
            "-A JUFW-%s -j DROP\n"
            "COMMIT\n",
            configuration->filter_name, configuration->insert_position,
            configuration->interface_name, configuration->filter_name,
            configuration->insert_position, configuration->interface_name,
            configuration->filter_name, configuration->filter_name, match,
            configuration->filter_name);

    if (written < 0 || (size_t)written >= sizeof(plan->restore_payload)) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_INTERNAL_ERROR,
                            "plan.commands[0].stdin",
                            "generated iptables-restore payload is too large");
        return 0;
    }
    return 1;
}

static jufw_plan *jufw_plan_create(const jufw_configuration *configuration,
                                   const jufw_backend_descriptor *backend,
                                   jufw_diagnostic *diagnostic) {
    jufw_plan *plan = (jufw_plan *)calloc(1u, sizeof(*plan));
    if (plan == NULL) {
        jufw_diagnostic_set(diagnostic, JUFW_STATUS_INTERNAL_ERROR, "plan",
                            "could not allocate a Firewall Plan");
        return NULL;
    }

    plan->insert_position = configuration->insert_position;
    if (!jufw_copy_text_internal(plan->backend_name, sizeof(plan->backend_name),
                                 backend->name) ||
        !jufw_copy_text_internal(plan->backend_flavor,
                                 sizeof(plan->backend_flavor),
                                 backend->flavor) ||
        !jufw_copy_text_internal(plan->backend_version,
                                 sizeof(plan->backend_version),
                                 backend->version) ||
        !jufw_build_restore_payload(configuration, plan, diagnostic)) {
        free(plan);
        if (diagnostic->message[0] == '\0') {
            jufw_diagnostic_set(
                    diagnostic, JUFW_STATUS_INVALID_ARGUMENT,
                    "firewall_backend",
                    "backend descriptor contains an oversized value");
        }
        return NULL;
    }
    return plan;
}

jufw_plan_result jufw_plan_configuration(const jufw_plan_request *request) {
    jufw_configuration configuration;
    jufw_diagnostic diagnostic;
    jufw_plan *plan;

    if (request == NULL) {
        return jufw_result_from_error(JUFW_STATUS_INVALID_ARGUMENT,
                                      "request is null", "request");
    }
    if (!jufw_request_structure_is_valid(request)) {
        return jufw_result_from_error(
                JUFW_STATUS_INVALID_ARGUMENT,
                "request descriptors have an unsupported ABI version or size",
                "request");
    }
    if (!jufw_validate_backend(&request->firewall_backend, &diagnostic)) {
        return jufw_result_from_diagnostic(&diagnostic);
    }
    if (!jufw_parse_configuration(request->configuration_json.data,
                                  request->configuration_json.length,
                                  &configuration, &diagnostic)) {
        return jufw_result_from_diagnostic(&diagnostic);
    }
    if (!jufw_validate_empty_snapshot(
                request->observed_firewall_snapshot.data,
                request->observed_firewall_snapshot.length,
                configuration.insert_position, &diagnostic)) {
        return jufw_result_from_diagnostic(&diagnostic);
    }

    plan = jufw_plan_create(&configuration, &request->firewall_backend,
                            &diagnostic);
    if (plan == NULL) {
        return jufw_result_from_diagnostic(&diagnostic);
    }
    return jufw_make_result(JUFW_STATUS_OK, plan, NULL);
}

void jufw_plan_result_dispose(jufw_plan_result *result) {
    if (result == NULL) {
        return;
    }
    free(result->plan);
    free(result->error);
    result->plan = NULL;
    result->error = NULL;
    result->status = JUFW_STATUS_OK;
}

static char *jufw_plan_copy_json_string(json_object *object) {
    const char *rendered;
    size_t length;
    char *copy;

    if (object == NULL) {
        return NULL;
    }
    rendered = json_object_to_json_string_ext(object, JSON_C_TO_STRING_PLAIN);
    if (rendered == NULL) {
        return NULL;
    }
    length = strlen(rendered);
    copy = (char *)malloc(length + 1u);
    if (copy != NULL) {
        memcpy(copy, rendered, length + 1u);
    }
    return copy;
}

char *jufw_plan_render_json(const jufw_plan *plan) {
    json_object *root;
    json_object *backend;
    json_object *diagnostics;
    json_object *commands;
    json_object *command;
    json_object *arguments;
    char *rendered;

    if (plan == NULL) {
        return NULL;
    }

    root = json_object_new_object();
    backend = json_object_new_object();
    diagnostics = json_object_new_array();
    commands = json_object_new_array();
    command = json_object_new_object();
    arguments = json_object_new_array();
    if (root == NULL || backend == NULL || diagnostics == NULL ||
        commands == NULL || command == NULL || arguments == NULL) {
        json_object_put(root);
        json_object_put(backend);
        json_object_put(diagnostics);
        json_object_put(commands);
        json_object_put(command);
        json_object_put(arguments);
        return NULL;
    }

    json_object_object_add(backend, "name",
                           json_object_new_string(plan->backend_name));
    json_object_object_add(backend, "flavor",
                           json_object_new_string(plan->backend_flavor));
    json_object_object_add(backend, "version",
                           json_object_new_string(plan->backend_version));

    json_object_array_add(arguments, json_object_new_string("--noflush"));
    json_object_object_add(command, "executable",
                           json_object_new_string("iptables-restore"));
    json_object_object_add(command, "arguments", arguments);
    json_object_object_add(command, "stdin",
                           json_object_new_string(plan->restore_payload));
    json_object_array_add(commands, command);

    json_object_object_add(root, "format_version",
                           json_object_new_int64(JUFW_JSON_FORMAT_VERSION));
    json_object_object_add(root, "backend", backend);
    json_object_object_add(root, "change", json_object_new_boolean(1));
    json_object_object_add(root, "insert_position",
                           json_object_new_int64(plan->insert_position));
    json_object_object_add(root, "diagnostics", diagnostics);
    json_object_object_add(root, "commands", commands);

    rendered = jufw_plan_copy_json_string(root);
    json_object_put(root);
    return rendered;
}
#endif

#endif
