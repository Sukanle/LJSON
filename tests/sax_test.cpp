// SAX: parse without building a tree, and print without building a document.
import sukanle.mwrap.ljson;

#include <cstdint>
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

struct Counts {
    int events = 0;
    int strings = 0;
    int collections = 0;
};

static Counts g_counts;

static json_sax_ret_t callback(json_sax_parser_t* parser) {
    // The parser's depth entry carries the current type.
    const json_strinfo_t& info = parser->array[parser->index].info;
    if (info.type == JSON_STRING) {
        ++g_counts.strings;
    }
    if (info.type == JSON_ARRAY || info.type == JSON_OBJECT) {
        ++g_counts.collections;
    }
    ++g_counts.events;
    return JSON_SAX_PARSE_CONTINUE;
}

static json_string_t key(const char* name) {
    json_string_t value{};
    value.str = const_cast<char*>(name);
    ljson::json_string_info_update(&value);
    return value;
}

int main() {
    // SAX parsing: values arrive in callbacks, no tree is built.
    char text[] = R"({"name":"sax","n":7,"list":[1,"two",false]})";
    const int rc = ljson::json_sax_parse_str(text, std::strlen(text), callback);
    expect(rc == 0, "json_sax_parse_str");
    expect(g_counts.events > 0, "callback called");
    expect(g_counts.strings >= 2, "string events");
    expect(g_counts.collections >= 4, "array and object start/finish events");

    // SAX printing: a document built directly into the output buffer.
    json_sax_print_hd handle = ljson::json_sax_print_unformat_start(16, nullptr);
    expect(handle != nullptr, "json_sax_print_unformat_start");

    json_string_t ka = key("a");
    json_string_t kb = key("b");
    json_string_t kc = key("c");
    json_string_t two = key("two");
    expect(ljson::json_sax_print_object_start(handle, nullptr) >= 0, "object start");
    expect(ljson::json_sax_print_int(handle, &ka, 1) >= 0, "sax int");
    expect(ljson::json_sax_print_string(handle, &kb, &two) >= 0, "sax string");
    expect(ljson::json_sax_print_array_start(handle, &kc) >= 0, "array start");
    expect(ljson::json_sax_print_array_item(handle, true) >= 0, "sax array item bool");
    expect(ljson::json_sax_print_array_null(handle) >= 0, "sax array null");
    expect(ljson::json_sax_print_array_finish(handle) >= 0, "array finish");
    expect(ljson::json_sax_print_object_finish(handle) >= 0, "object finish");

    size_t length = 0;
    char* printed = json_sax_print_finish(handle, &length, nullptr);
    expect(printed != nullptr, "json_sax_print_finish");
    expect(printed && std::strcmp(printed,
                                  R"({"a":1,"b":"two","c":[true,null]})") == 0,
           "sax printed document");
    expect(printed && std::strlen(printed) == length, "sax printed length");
    json_memory_free(printed);

    // json_sax_print_value is the generic form behind the typed helpers.
    handle = ljson::json_sax_print_unformat_start(8, nullptr);
    const int32_t one = 1;
    expect(json_sax_print_value(handle, JSON_INT, nullptr, &one) >= 0, "json_sax_print_value");
    printed = json_sax_print_finish(handle, &length, nullptr);
    expect(printed != nullptr && std::strcmp(printed, "1") == 0, "generic sax value");
    json_memory_free(printed);

    return failures;
}
