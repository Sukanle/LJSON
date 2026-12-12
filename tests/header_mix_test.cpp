// A unit that includes <json.h> and imports the module: every #include comes
// before the first import.  The header's entities are the module's entities;
// the header's own macros and static inline functions stay usable, and the
// module adds the adapted API in its namespace.
#include "json.h"

import sukanle.mwrap.ljson;

#include <cstdio>
#include <cstring>

namespace ljson = sukanle::mwrap::ljson;

static int failures = 0;

static void expect(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", what);
    }
}

int main() {
    char text[] = R"({"name":"mixed","array":[1,2]})";
    json_object* root = ljson::json_parse_str(text, std::strlen(text));
    expect(root != nullptr, "parse through the module after the header");
    if (!root) return failures;

    // json_get_object_item is the header's declaration and the module's export.
    json_object* name = json_get_object_item(root, "name", nullptr);
    expect(name != nullptr && std::strcmp(name->value.vstr, "mixed") == 0, "header entity");
    expect(ljson::json_get_int_value(json_get_array_item(
               json_get_object_item(root, "array", nullptr), 0, nullptr)) == 1,
           "adapted entity");
    json_del_object(root);

    // The header's static inline helpers and its macro aliases still work.
    json_object* array = json_create_array();
    expect(array != nullptr, "header json_create_array");
    expect(json_array_append_null(array) != nullptr, "header json_array_append_null macro");
    expect(json_array_append(array, 5) != nullptr, "header json_array_append overload");

    size_t length = 0;
    char* printed = ljson::json_print_unformat(array, 4, &length, nullptr);
    expect(printed != nullptr && std::strcmp(printed, "[null,5]") == 0, "print header-built array");
    json_memory_free(printed);
    json_del_object(array);

    // The header's macros as constants still expand in this unit; the module's
    // are the same values in a namespace.  An active macro also expands in a
    // qualified name, so the header's value is captured first.
    constexpr int header_version = JSON_VERSION;
#undef JSON_VERSION
    static_assert(header_version == sukanle::mwrap::ljson::macros::JSON_VERSION);
    return failures;
}
