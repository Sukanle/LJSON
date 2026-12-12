// File streaming: mode 4 (DOM from file), mode 5 (DOM from file with a pool),
// DOM print to file, and mode 7 (SAX from file).
import sukanle.mwrap.ljson;

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace ljson = sukanle::mwrap::ljson;

static int failures = 0;

static void expect(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", what);
    }
}

static int g_events = 0;

static json_sax_ret_t counting_callback(json_sax_parser_t*) {
    ++g_events;
    return JSON_SAX_PARSE_CONTINUE;
}

static std::string read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

int main() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ljson-m-tests";
    std::filesystem::create_directories(dir);
    const std::filesystem::path source = dir / "source.json";
    const std::filesystem::path output = dir / "output.json";
    const std::string document = R"({"name":"file","values":[1,2,3],"ok":true})";
    {
        std::ofstream out(source, std::ios::binary | std::ios::trunc);
        out << document;
    }

    // Mode 4: parse while reading.
    json_object* root = ljson::json_parse_file(source.string().c_str());
    expect(root != nullptr, "json_parse_file");
    if (root) {
        json_object* name = json_get_object_item(root, "name", nullptr);
        expect(name != nullptr && std::strcmp(name->value.vstr, "file") == 0, "file member");
        json_del_object(root);
    }

    // Mode 5: parse while reading, allocate from the pool.
    json_mem_t mem;
    pjson_memory_init(&mem);
    root = ljson::json_fast_parse_file(source.string().c_str(), &mem);
    expect(root != nullptr, "json_fast_parse_file");
    expect(root && json_get_array_size(json_get_object_item(root, "values", nullptr)) == 3,
           "file array");
    pjson_memory_free(&mem);

    // DOM print to a file, while printing.
    root = ljson::json_parse_file(source.string().c_str());
    expect(root != nullptr, "second file parse");
    if (root) {
        char* result = ljson::json_fprint_unformat(root, json_item_total_get(root),
                                                   output.string().c_str(), nullptr);
        // Printing to a file returns the literal "ok"; it is not allocated.
        expect(result != nullptr && std::strcmp(result, "ok") == 0, "json_fprint_unformat");
        expect(read_file(output) == document, "streamed file output");
        json_del_object(root);
    }

    // Mode 7: SAX parse while reading, constant memory.
    g_events = 0;
    const int rc = ljson::json_sax_parse_file(source.string().c_str(), counting_callback);
    expect(rc == 0, "json_sax_parse_file");
    expect(g_events > 0, "SAX file callback");

    std::filesystem::remove_all(dir);
    return failures;
}
