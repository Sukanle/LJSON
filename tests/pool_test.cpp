// The memory-pool modes (2 and 3) and the reuse loop: the zero-heap pattern of
// the upstream README, through the adapted API.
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
    json_mem_t mem;
    pjson_memory_init(&mem);

    // Mode 2: the pool allocates, strings are copied, the source stays intact.
    char fast_text[] = R"({"id":11,"name":"pool","values":[1,2,3]})";
    const char* fast_text_copy = R"({"id":11,"name":"pool","values":[1,2,3]})";
    json_object* fast = ljson::json_fast_parse_str(fast_text, std::strlen(fast_text), &mem);
    expect(fast != nullptr, "json_fast_parse_str");
    if (fast) {
        expect(std::strcmp(fast_text, fast_text_copy) == 0, "pool mode keeps the source");
        expect(ljson::json_get_int_value(json_get_object_item(fast, "id", nullptr)) == 11,
               "pool int");
        expect(pjson_memory_statistics(&mem.obj_mgr) >=
                   (int)sizeof(json_object),
               "pjson_memory_statistics");
    }
    pjson_memory_refresh(&mem);

    // Mode 3: reuse the source buffer in place.  The source must be writable and
    // stays owned by the caller while the tree is in use.
    mem.valid = true;
    mem.obj_mgr.mem_size = 4096;
    char reused_text[] = R"({"id":12,"name":"reuse","values":[4,5,6]})";
    json_object* reused = ljson::json_reuse_parse_str(reused_text, std::strlen(reused_text), &mem);
    expect(reused != nullptr, "json_reuse_parse_str");
    if (reused) {
        json_object* name = json_get_object_item(reused, "name", nullptr);
        expect(name != nullptr && std::strcmp(name->value.vstr, "reuse") == 0, "reuse string");
        // A reuse-mode string points into the source buffer, not into a copy.
        const char* begin = reused_text;
        const char* end = reused_text + sizeof(reused_text);
        expect(name && name->value.vstr >= begin && name->value.vstr < end,
               "reuse keeps strings in place");

        json_items_t items{};
        json_object* values = json_get_object_item(reused, "values", nullptr);
        expect(json_get_items(values, &items) == 0 && items.count == 3, "reuse items");
        if (items.count == 3) {
            expect(ljson::json_get_lint_value(items.items[0].json) == 4, "reuse first value");
            expect(ljson::json_get_lint_value(items.items[2].json) == 6, "reuse last value");
        }
        json_free_items(&items);

        size_t length = 0;
        char* printed = ljson::json_print_unformat(reused, 16, &length, nullptr);
        expect(printed != nullptr &&
                   std::strcmp(printed, R"({"id":12,"name":"reuse","values":[4,5,6]})") == 0,
               "print a reuse tree");
        json_memory_free(printed);
    }

    // The next iteration reuses the same block: no new allocation in the loop.
    pjson_memory_refresh(&mem);
    char next_text[] = R"({"id":13,"name":"again","values":[7]})";
    json_object* next = ljson::json_reuse_parse_str(next_text, std::strlen(next_text), &mem);
    expect(next != nullptr, "second reuse parse");
    expect(ljson::json_get_int_value(json_get_object_item(next, "id", nullptr)) == 13,
           "second reuse value");
    pjson_memory_refresh(&mem);

    // Editing through the pool interfaces.
    json_string_t key{};
    key.str = const_cast<char*>("created");
    ljson::json_string_info_update(&key);
    json_object* created = ljson::pjson_create_object(&mem);
    expect(created != nullptr, "pjson_create_object");
    expect(ljson::pjson_add_int_to_object(created, &key, 99, &mem) != nullptr,
           "pjson_add_int_to_object");
    expect(ljson::json_get_int_value(json_get_object_item(created, "created", nullptr)) == 99,
           "pool-created member");

    // Do not delete individual nodes of a pool; free the whole pool once.
    pjson_memory_free(&mem);
    return failures;
}
