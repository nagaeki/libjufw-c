#ifndef JUFW_RESULT_H
#define JUFW_RESULT_H

#include <stddef.h>
#include <stdint.h>

#ifndef JUFW_API
#if defined(_WIN32) && defined(JUFW_BUILDING_LIBRARY)
#define JUFW_API __declspec(dllexport)
#elif defined(_WIN32)
#define JUFW_API __declspec(dllimport)
#elif defined(__GNUC__) || defined(__clang__)
#define JUFW_API __attribute__((visibility("default")))
#else
#define JUFW_API
#endif
#endif

#define JUFW_ABI_VERSION 1u
#define JUFW_JSON_FORMAT_VERSION 1u

typedef enum jufw_status {
    JUFW_STATUS_OK = 0,
    JUFW_STATUS_INVALID_ARGUMENT = 1,
    JUFW_STATUS_INVALID_JSON = 2,
    JUFW_STATUS_UNSUPPORTED_CONFIGURATION = 3,
    JUFW_STATUS_INVALID_SNAPSHOT = 4,
    JUFW_STATUS_INTERNAL_ERROR = 5,
    JUFW_STATUS_OUT_OF_RANGE = 6,
} jufw_status;

typedef struct jufw_error jufw_error;

JUFW_API char *jufw_error_render_json(const jufw_error *error);

JUFW_API jufw_status jufw_error_status(const jufw_error *error);

JUFW_API const char *jufw_error_message(const jufw_error *error);

JUFW_API const char *jufw_error_location(const jufw_error *error);

JUFW_API void jufw_string_dispose(char *value);

#if defined(JUFW_RESULT_IMPLEMENTATION) || defined(JUFW_IMPLEMENTATION)
#include <json-c/json.h>

#include <stdlib.h>
#include <string.h>

struct jufw_error {
    jufw_status status;
    char message[256];
    char location[160];
};

static int jufw_copy_text_internal(char *destination, size_t capacity,
                                   const char *source) {
    size_t length;

    if (destination == NULL || capacity == 0u || source == NULL) {
        return 0;
    }
    length = strlen(source);
    if (length >= capacity) {
        return 0;
    }
    memcpy(destination, source, length + 1u);
    return 1;
}

static jufw_error *jufw_error_create_internal(jufw_status status,
                                              const char *message,
                                              const char *location) {
    jufw_error *error = (jufw_error *)calloc(1u, sizeof(*error));
    if (error == NULL) {
        return NULL;
    }

    error->status = status;
    (void)jufw_copy_text_internal(error->message, sizeof(error->message),
                                  message == NULL ? "internal error" : message);
    if (location != NULL) {
        (void)jufw_copy_text_internal(error->location, sizeof(error->location),
                                      location);
    }
    return error;
}

static const char *jufw_status_name_internal(jufw_status status) {
    switch (status) {
    case JUFW_STATUS_OK:
        return "ok";
    case JUFW_STATUS_INVALID_ARGUMENT:
        return "invalid_argument";
    case JUFW_STATUS_INVALID_JSON:
        return "invalid_json";
    case JUFW_STATUS_UNSUPPORTED_CONFIGURATION:
        return "unsupported_configuration";
    case JUFW_STATUS_INVALID_SNAPSHOT:
        return "invalid_snapshot";
    case JUFW_STATUS_INTERNAL_ERROR:
        return "internal_error";
    case JUFW_STATUS_OUT_OF_RANGE:
        return "out_of_range";
    default:
        return "unknown";
    }
}

static char *jufw_error_copy_json_string(json_object *object) {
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

char *jufw_error_render_json(const jufw_error *error) {
    json_object *root;
    json_object *error_object;
    char *rendered;

    if (error == NULL) {
        return NULL;
    }

    root = json_object_new_object();
    error_object = json_object_new_object();
    if (root == NULL || error_object == NULL) {
        json_object_put(root);
        json_object_put(error_object);
        return NULL;
    }

    json_object_object_add(
            error_object, "code",
            json_object_new_string(jufw_status_name_internal(error->status)));
    json_object_object_add(error_object, "status",
                           json_object_new_int64(error->status));
    json_object_object_add(error_object, "message",
                           json_object_new_string(error->message));
    if (error->location[0] == '\0') {
        json_object_object_add(error_object, "location",
                               json_object_new_null());
    } else {
        json_object_object_add(error_object, "location",
                               json_object_new_string(error->location));
    }

    json_object_object_add(root, "format_version",
                           json_object_new_int64(JUFW_JSON_FORMAT_VERSION));
    json_object_object_add(root, "error", error_object);
    rendered = jufw_error_copy_json_string(root);
    json_object_put(root);
    return rendered;
}

jufw_status jufw_error_status(const jufw_error *error) {
    return error == NULL ? JUFW_STATUS_INVALID_ARGUMENT : error->status;
}

const char *jufw_error_message(const jufw_error *error) {
    return error == NULL ? NULL : error->message;
}

const char *jufw_error_location(const jufw_error *error) {
    if (error == NULL || error->location[0] == '\0') {
        return NULL;
    }
    return error->location;
}

void jufw_string_dispose(char *value) { free(value); }
#endif

#endif
