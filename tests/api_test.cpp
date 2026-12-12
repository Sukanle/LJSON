// Parse, read, edit and print through sukanle.mwrap.ljson: the classic DOM mode
// (json_parse_str) and the adapted static inline API under its upstream names.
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

static json_string_t string(char* text) {
    json_string_t value{};
    value.str = text;
    ljson::json_string_info_update(&value);
    return value;
}

int main() {
    // A JSON5 document: a trailing comma, a hex number and NaN-free special
    // numbers are on by default.
    char text[] = R"({"Name":"LJSON","Year":2019,"Score":9.9,"Mask":0xdeadbeef,)"
                  R"("Tags":["fast","stream","json5",],})";
    json_object* root = ljson::json_parse_str(text, std::strlen(text));
    expect(root != nullptr, "json_parse_str");
    if (!root) return failures;

    json_object* name = json_get_object_item(root, "Name", nullptr);
    expect(name != nullptr && name->ikey.type == JSON_STRING, "string member");
    expect(name && std::strcmp(name->value.vstr, "LJSON") == 0, "string value");

    expect(ljson::json_get_int_value(json_get_object_item(root, "Year", nullptr)) == 2019,
           "int value");
    expect(ljson::json_get_double_value(json_get_object_item(root, "Score", nullptr)) == 9.9,
           "double value");
    expect(ljson::json_get_hex_value(json_get_object_item(root, "Mask", nullptr)) == 0xDEADBEEFu,
           "hex value");

    // json_get_items gives O(1) array access by index.
    json_items_t items{};
    json_object* tags = json_get_object_item(root, "Tags", nullptr);
    expect(tags != nullptr && json_get_items(tags, &items) == 0, "json_get_items");
    expect(items.count == 3, "array size through json_items_t");
    expect(std::strcmp(items.items[2].json->value.vstr, "json5") == 0, "third tag");
    json_free_items(&items);

    // Print: formatted and compact.
    size_t length = 0;
    char* pretty = ljson::json_print_format(root, json_item_total_get(root), &length, nullptr);
    expect(pretty != nullptr && std::strlen(pretty) == length, "json_print_format length");
    expect(pretty && std::strstr(pretty, "\"Name\"") != nullptr, "formatted output");
    json_memory_free(pretty);

    length = 0;
    char* compact = ljson::json_print_unformat(root, json_item_total_get(root), &length, nullptr);
    expect(compact != nullptr &&
               std::strcmp(compact, R"({"Name":"LJSON","Year":2019,"Score":9.9,)"
                                   R"("Mask":0xdeadbeef,"Tags":["fast","stream","json5"]})") == 0,
           "compact output");
    json_memory_free(compact);

    // Edit the tree: set, add, replace and delete.
    json_object* year = json_get_object_item(root, "Year", nullptr);
    expect(ljson::json_set_int_value(year, 2020) == 0, "json_set_int_value");
    expect(ljson::json_get_int_value(year) == 2020, "updated int");

    json_string_t key = string(const_cast<char*>("Owner"));
    json_string_t value = string(const_cast<char*>("Sukanle"));
    expect(ljson::json_add_string_to_object(root, &key, &value) != nullptr,
           "json_add_string_to_object");

    json_object* replacement = ljson::json_create_int(42);
    json_string_t replacement_key = string(const_cast<char*>("Answer"));
    expect(ljson::json_set_key(replacement, &replacement_key) == 0, "json_set_key");
    expect(json_replace_item_in_object(root, replacement) == 0, "json_replace_item_in_object");
    expect(ljson::json_get_int_value(json_get_object_item(root, "Answer", nullptr)) == 42,
           "replaced item");

    expect(json_del_item_from_object(root, "Score") == 0, "json_del_item_from_object");
    expect(json_get_object_item(root, "Score", nullptr) == nullptr, "deleted item");

    // The macro aliases are functions of the same name.
    json_string_t nil_key = string(const_cast<char*>("Nil"));
    expect(ljson::json_object_append_null(root, &nil_key) != nullptr, "json_object_append_null");
    json_string_t list_key = string(const_cast<char*>("List"));
    json_object* list = ljson::json_add_array_to_object(root, &list_key);
    expect(list != nullptr, "json_add_array_to_object");
    expect(ljson::json_array_append_null(list) != nullptr, "json_array_append_null");
    expect(ljson::json_array_append(list, 7) != nullptr, "json_array_append(int)");

    // A deep copy is an independent tree.
    json_object* copy = json_deepcopy(root);
    expect(copy != nullptr, "json_deepcopy");
    expect(ljson::json_get_int_value(json_get_object_item(copy, "Answer", nullptr)) == 42,
           "copy content");
    json_del_object(copy);

    // Unknown keys and malformed JSON.
    expect(json_get_object_item(root, "missing", nullptr) == nullptr, "missing key");
    char broken[] = R"({"unterminated": )";
    expect(ljson::json_parse_str(broken, std::strlen(broken)) == nullptr, "parse failure");

    json_del_object(root);

    // A program builds a document with the create/add helpers, no source text.
    json_object* built = ljson::json_create_object();
    json_string_t number_key = string(const_cast<char*>("n"));
    expect(ljson::json_object_append(built, &number_key, 3.5) != nullptr,
           "json_object_append(double)");
    json_string_t array_key = string(const_cast<char*>("a"));
    expect(ljson::json_add_array_to_object(built, &array_key) != nullptr,
           "json_add_array_to_object");
    json_del_object(built);

    return failures;
}
