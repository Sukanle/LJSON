// The C interface and the C++ API in one unit.  skl.ljson re-exports
// skl.mwrap.ljson, so the upstream C names and skl::ljson are both available
// after a single import.  Do not also include json.h/jnum.h: the header's
// static inline functions have C linkage and would conflict with the module's
// adapted global functions.
import std.compat;
import skl.ljson;

using namespace skl::ljson;

static int failures = 0;

static void expect(bool ok, const char *what) {
    if (!ok) {
        ++failures;
        std::cerr << "FAIL: " << what << '\n';
    }
}

int main() {
    // The C interface, directly in the global namespace.
    char text[] = R"({"name":"mixed","array":[1,2]})";
    json_object *root = json_parse_str(text, strlen(text));
    expect(root != nullptr, "C parse");
    if (!root) return failures;

    json_object *name = json_get_object_item(root, "name", nullptr);
    expect(name != nullptr && strcmp(name->value.vstr, "mixed") == 0, "C member access");

    json_object *array = json_create_array();
    json_add_int_to_array(array, 5);
    size_t length = 0;
    char *printed = json_print_unformat(array, json_item_total_get(array), &length, nullptr);
    expect(printed != nullptr && strncmp(printed, "[5]", 3) == 0, "C create/print");
    json_memory_free(printed);
    json_del_object(array);
    json_del_object(root);

    // The C++ API beside it.
    auto document = Document::parse(R"({"name":"mixed","array":[1,2]})");
    expect(document.has_value(), "C++ parse");
    if (document) {
        Value root = document->root();
        expect(root["name"].as_string() == "mixed", "C++ member");
        expect(root["array"].size() == 2, "C++ array");
        auto compact = document->to_string(false);
        expect(compact.has_value(), "C++ print");
    }

    return failures;
}
