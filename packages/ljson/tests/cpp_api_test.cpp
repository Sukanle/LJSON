// The C++ API (skl.ljson): RAII documents, STL-style values, pool parsing,
// SAX events and the jnum helpers.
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
    // Parse and read a DOM.
    auto document = Document::parse(R"({"name":"LJSON","ids":[1,2,3],"ok":true,"pi":3.5,"mask":0xCAFE})");
    expect(document.has_value(), "parse");
    if (!document) return failures;

    Value root = document->root();
    expect(root.is_object(), "root object");
    expect(root.size() == 5, "member count");
    expect(root["name"].as_string() == "LJSON", "string member");
    expect(root["ok"].as_bool() == true, "bool member");
    expect(root["pi"].as_double() == 3.5, "double member");
    expect(root["mask"].as_uint() == 0XCAFE, "hex member");
    expect(!root["missing"].valid(), "missing member");
    expect(root.contains("ids"), "contains");

    Value ids = root["ids"];
    expect(ids.is_array() && ids.size() == 3, "array size");
    expect(ids[0].as_int() == 1 && ids[2].as_long() == 3, "array items");
    expect(ids.at(3) == std::nullopt, "array bounds");
    expect(root["name"].is_string() && root["pi"].is_number(), "type checks");

    auto invalid = Document::parse(R"({"unterminated": )");
    expect(!invalid, "invalid JSON fails");
    expect(invalid.error().kind() == ParseErrorKind::InvalidJson, "invalid JSON kind");
    expect(!invalid.error().message().empty(), "invalid JSON message");

    auto missing = Document::parse_file("ljson-m-file-that-does-not-exist.json");
    expect(!missing, "missing file fails");
    expect(missing.error().kind() == ParseErrorKind::IoError, "missing file kind");

    auto keys = root.keys();
    expect(keys.size() == 5 && keys.front() == "name", "object keys");
    auto items = ids.items();
    expect(items.size() == 3 && items[1].as_int() == 2, "array items()");

    // Build a document through the C++ mutation API.
    Document built = Document::make_object();
    expect(built.valid(), "make_object");
    Value object = built.root();
    object.set_string("name", "built");
    object.set_int("version", 5);
    object.set_bool("ok", true);
    object.set_double("ratio", 0.5);
    Value array = object.set_array("values");
    array.append_int(10);
    array.append_string("eleven");
    array.append_object().set_int("nested", 12);
    object.set_object("meta").set_long("id", 42);
    (void)object.set_null("nothing");

    auto printed = built.to_string(false);
    expect(printed.has_value(), "print built");
    expect(printed && printed->find("\"name\":\"built\"") != std::string::npos, "printed content");
    expect(printed && printed->find("\"nested\":12") != std::string::npos, "nested content");

    auto reparsed = Document::parse(*printed);
    expect(reparsed.has_value(), "reparse built");
    if (reparsed) {
        Value again = reparsed->root();
        expect(again["version"].as_int() == 5, "reparsed int");
        expect(again["values"].size() == 3, "reparsed array");
        expect(again["values"][1].as_string() == "eleven", "reparsed string");
    }

    // Field replacement keeps the member and updates its value.
    expect(object.set_int("version", 6).as_int() == 6, "replace member");
    expect(object["version"].as_int() == 6, "replaced value");
    expect(object.erase("nothing"), "erase member");
    expect(!object.contains("nothing"), "erased member");
    expect(object["values"].erase(size_t{0}), "erase array item");
    expect(object["values"].size() == 2, "array after erase");

    // clear() removes every child of an object or an array.
    Document scratch = Document::make_object();
    (void)scratch.root().set_int("a", 1);
    expect(scratch.root().clear() && scratch.root().empty(), "clear object");
    Value scratch_array = scratch.root().set_array("arr");
    (void)scratch_array.append_int(1);
    expect(scratch_array.clear() && scratch_array.empty(), "clear array");

    // File round trip.
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "LJSON-cpp-tests";
    std::filesystem::create_directories(dir);
    const std::filesystem::path path = dir / "document.json";
    expect(built.write_file(path, true), "write_file");
    auto from_file = Document::parse_file(path);
    expect(from_file.has_value(), "parse_file");
    if (from_file) expect(from_file->root()["name"].as_string() == "built", "file content");
    std::filesystem::remove_all(dir);

    // Pool parsing, including a document that outlives the Pool object.
    std::optional<Document> pooled;
    {
        Pool pool;
        auto result = pool.parse(R"({"pool":[1,2],"text":"yes"})");
        expect(result.has_value(), "pool parse");
        if (result) pooled = std::move(*result);
        expect(pool.memory_usage() > 0, "pool memory");
        auto reused = pool.parse_reuse(std::string(R"({"reuse":{"a":1}})"));
        expect(reused.has_value(), "pool reuse parse");
        if (reused) expect(reused->root()["reuse"]["a"].as_int() == 1, "reuse content");
        pool.refresh();
    }
    expect(pooled && pooled->root()["text"].as_string() == "yes", "pool lifetime");

    // SAX events.
    int events = 0;
    bool saw_name = false;
    bool saw_object_end = false;
    const auto sax_ok = parse_sax(R"({"name":"LJSON","list":[1,2]})", [&](const SaxEvent &event) {
        ++events;
        if (!event.end && event.type == Type::String && event.key == "name" && event.string_value == "LJSON") {
            saw_name = true;
        }
        if (event.end && event.type == Type::Object) saw_object_end = true;
        return true;
    });
    expect(sax_ok.has_value(), "parse_sax");
    expect(events > 0 && saw_name, "sax string event");
    expect(saw_object_end, "sax object end");

    // jnum helpers.
    auto number = parse_number("42");
    expect(number && number->type == Type::Int && number->integer == 42, "jnum parse int");
    auto hex_number = parse_number("0xCAFE");
    expect(hex_number && hex_number->type == Type::Hex && hex_number->unsigned_integer == 0XCAFE, "jnum parse hex");
    expect(format_double(9.9) == "9.9", "jnum dtoa");
    expect(format_int(-7) == "-7", "jnum itoa");
    expect(format_hex(0XCAFEU) == "0xcafe", "jnum htoa");

    return failures;
}
