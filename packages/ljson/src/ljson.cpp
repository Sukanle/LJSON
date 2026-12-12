// The implementation of the C++ API in skl.ljson.  Everything here goes
// through the C interface exported by skl.mwrap.ljson.
module skl.ljson;

import std.compat;
import skl.mwrap.ljson;

namespace skl::ljson {


namespace {

constexpr size_t kMaxStringLength = (size_t{1} << 26) - 1;

json_object *raw(void *value) noexcept { return static_cast<json_object *>(value); }
const json_object *raw(const void *value) noexcept { return static_cast<const json_object *>(value); }

bool is_integer_type(json_type_t type) noexcept {
    switch (type) {
        case JSON_INT:
        case JSON_HEX:
        case JSON_LINT:
        case JSON_LHEX: return true;
        default:        return false;
    }
}

bool is_number_type(json_type_t type) noexcept { return is_integer_type(type) || type == JSON_DOUBLE; }

Type from_c(json_type_t type) noexcept {
    switch (type) {
        case JSON_BOOL:   return Type::Bool;
        case JSON_INT:    return Type::Int;
        case JSON_HEX:    return Type::Hex;
        case JSON_LINT:   return Type::Long;
        case JSON_LHEX:   return Type::LongHex;
        case JSON_DOUBLE: return Type::Double;
        case JSON_STRING: return Type::String;
        case JSON_BINARY: return Type::Binary;
        case JSON_ARRAY:  return Type::Array;
        case JSON_OBJECT: return Type::Object;
        default:          return Type::Null;
    }
}

json_type_t to_c(Type type) noexcept {
    switch (type) {
        case Type::Bool:    return JSON_BOOL;
        case Type::Int:     return JSON_INT;
        case Type::Hex:     return JSON_HEX;
        case Type::Long:    return JSON_LINT;
        case Type::LongHex: return JSON_LHEX;
        case Type::Double:  return JSON_DOUBLE;
        case Type::String:  return JSON_STRING;
        case Type::Binary:  return JSON_BINARY;
        case Type::Array:   return JSON_ARRAY;
        case Type::Object:  return JSON_OBJECT;
        default:            return JSON_NULL;
    }
}

json_strinfo_t string_info(std::string_view text) noexcept {
    json_strinfo_t info{};
    if (text.size() > kMaxStringLength) return info;
    info.len = static_cast<uint32_t>(text.size());
    for (unsigned char ch : text) {
        switch (ch) {
            case '"':
            case '\\':
            case '\b':
            case '\f':
            case '\n':
            case '\r':
            case '\t':
            case '\v': info.escaped = 1; break;
            default:
                if (ch < ' ') info.escaped = 1;
                break;
        }
    }
    return info;
}

bool make_string(std::string_view text, std::string &storage, json_string_t &out) noexcept {
    if (text.size() > kMaxStringLength) return false;
    storage.assign(text.data(), text.size());
    out.str = storage.data();
    out.info = string_info(text);
    return true;
}

bool make_key(std::string_view text, std::string &storage, json_string_t &out) noexcept {
    return make_string(text, storage, out);
}

json_binary_t make_binary(std::span<const std::byte> bytes) noexcept {
    json_binary_t out{};
    if (bytes.size() > kMaxStringLength) return out;
    out.bin = const_cast<void *>(static_cast<const void *>(bytes.data()));
    out.info.len = static_cast<uint32_t>(bytes.size());
    return out;
}

json_object *append_item(json_object *array, json_type_t type, const void *value) noexcept {
    if (array == nullptr) return nullptr;
    return ::json_add_new_item_to_array(array, type, const_cast<void *>(value));
}

json_object *set_item(json_object *object, std::string_view key, json_type_t type, const void *value) noexcept {
    if (object == nullptr || key.size() > kMaxStringLength) return nullptr;

    json_object *item = ::json_create_item(type, const_cast<void *>(value));
    if (item == nullptr) return nullptr;

    std::string key_storage(key);
    json_string_t jkey{};
    if (!make_key(key, key_storage, jkey)) {
        ::json_del_object(item);
        return nullptr;
    }
    if (json_set_key(item, &jkey) < 0) {
        ::json_del_object(item);
        return nullptr;
    }
    if (::json_replace_item_in_object(object, item) < 0) {
        ::json_del_object(item);
        return nullptr;
    }
    return item;
}

std::optional<std::string> print_tree(json_object *root, bool pretty) {
    if (root == nullptr) return std::nullopt;
    size_t length = 0;
    const int total = ::json_item_total_get(root);
    char *text =
        pretty ? json_print_format(root, total, &length, nullptr) : json_print_unformat(root, total, &length, nullptr);
    if (text == nullptr) return std::nullopt;
    std::string out(text, length);
    ::json_memory_free(text);
    return out;
}

ParseError invalid_json_error() { return ParseError(ParseErrorKind::InvalidJson, "invalid JSON"); }

ParseError io_error(const std::filesystem::path &path) {
    return ParseError(ParseErrorKind::IoError, "cannot read " + path.string());
}

ParseError pool_unavailable_error() {
    return ParseError(ParseErrorKind::Unknown, "the memory pool is no longer available");
}

// The C parser does not say whether a failure was syntax or I/O, so a file is
// probed once before the streaming call to at least report an unreadable path.
bool readable_file(const std::filesystem::path &path) {
    std::ifstream stream(path, std::ios::binary);
    return stream.good();
}

}   // namespace
// ---------------------------------------------------------------- Document

Document::Document(void *root, std::shared_ptr<void> keepalive, bool owned) noexcept
    : _root(root)
    , _keepalive(std::move(keepalive))
    , _owned(owned) {}

Document::~Document() {
    if (_root != nullptr && _owned) ::json_del_object(raw(_root));
}

Document::Document(Document &&other) noexcept
    : _root(other._root)
    , _keepalive(std::move(other._keepalive))
    , _owned(other._owned) {
    other._root = nullptr;
    other._owned = false;
}

Document &Document::operator=(Document &&other) noexcept {
    if (this == &other) return *this;
    reset();
    _root = other._root;
    _keepalive = std::move(other._keepalive);
    _owned = other._owned;
    other._root = nullptr;
    other._owned = false;
    return *this;
}

void Document::reset() noexcept {
    if (_root != nullptr && _owned) ::json_del_object(raw(_root));
    _root = nullptr;
    _keepalive.reset();
    _owned = false;
}

bool Document::valid() const noexcept { return _root != nullptr; }

Value Document::root() const noexcept { return Value(_root); }

size_t Document::size() const noexcept {
    if (_root == nullptr) return 0;
    const int total = ::json_item_total_get(raw(_root));
    return total < 0 ? 0 : static_cast<size_t>(total);
}

ParseResult<Document> Document::parse(std::string_view text) {
    std::string buffer(text);
    json_object *root = json_parse_str(buffer.data(), buffer.size());
    if (root == nullptr) return std::unexpected(invalid_json_error());
    return Document(root, {}, true);
}

ParseResult<Document> Document::parse_file(const std::filesystem::path &path) {
    if (!readable_file(path)) return std::unexpected(io_error(path));
    const std::string name = path.string();
    json_object *root = json_parse_file(name.c_str());
    if (root == nullptr) return std::unexpected(invalid_json_error());
    return Document(root, {}, true);
}

Document Document::make_null() { return Document(json_create_null(), {}, true); }
Document Document::make_array() { return Document(json_create_array(), {}, true); }
Document Document::make_object() { return Document(json_create_object(), {}, true); }

std::optional<std::string> Document::to_string(bool pretty) const { return print_tree(raw(_root), pretty); }

bool Document::write_file(const std::filesystem::path &path, bool pretty) const {
    json_object *root = raw(_root);
    if (root == nullptr) return false;
    const std::string name = path.string();
    const int total = ::json_item_total_get(root);
    char *result = pretty ? json_fprint_format(root, total, name.c_str(), nullptr)
                          : json_fprint_unformat(root, total, name.c_str(), nullptr);
    return result != nullptr;
}

// --------------------------------------------------------------------- Pool

struct Pool::State {
    json_mem_t mem{};

    State() { pjson_memory_init(&mem); }
    ~State() { pjson_memory_free(&mem); }
};

Pool::Pool()
    : _state(std::make_shared<State>()) {}
Pool::~Pool() = default;
Pool::Pool(Pool &&other) noexcept = default;
Pool &Pool::operator=(Pool &&other) noexcept = default;

ParseResult<Document> Pool::parse(std::string_view text) {
    if (!_state) return std::unexpected(pool_unavailable_error());
    std::string buffer(text);
    json_object *root = json_fast_parse_str(buffer.data(), buffer.size(), &_state->mem);
    if (root == nullptr) return std::unexpected(invalid_json_error());
    return Document(root, _state, false);
}

ParseResult<Document> Pool::parse_file(const std::filesystem::path &path) {
    if (!_state) return std::unexpected(pool_unavailable_error());
    if (!readable_file(path)) return std::unexpected(io_error(path));
    const std::string name = path.string();
    json_object *root = json_fast_parse_file(name.c_str(), &_state->mem);
    if (root == nullptr) return std::unexpected(invalid_json_error());
    return Document(root, _state, false);
}

ParseResult<Document> Pool::parse_reuse(std::string text) {
    if (!_state) return std::unexpected(pool_unavailable_error());
    auto buffer = std::make_shared<std::string>(std::move(text));
    json_object *root = json_reuse_parse_str(buffer->data(), buffer->size(), &_state->mem);
    if (root == nullptr) return std::unexpected(invalid_json_error());

    struct Keepalive {
        std::shared_ptr<State> pool;
        std::shared_ptr<std::string> text;
    };
    auto keepalive = std::make_shared<Keepalive>(Keepalive{_state, std::move(buffer)});
    return Document(root, keepalive, false);
}

void Pool::refresh() noexcept {
    if (_state) pjson_memory_refresh(&_state->mem);
}

size_t Pool::memory_usage() const noexcept {
    if (!_state) return 0;
    const int objects = pjson_memory_statistics(&_state->mem.obj_mgr);
    const int keys = pjson_memory_statistics(&_state->mem.key_mgr);
    const int strings = pjson_memory_statistics(&_state->mem.str_mgr);
    return static_cast<size_t>(objects < 0 ? 0 : objects)
         + static_cast<size_t>(keys < 0 ? 0 : keys)
         + static_cast<size_t>(strings < 0 ? 0 : strings);
}

// -------------------------------------------------------------------- Value

bool Value::valid() const noexcept { return _raw != nullptr; }

Type Value::type() const noexcept {
    return valid() ? from_c(static_cast<json_type_t>(raw(_raw)->ikey.type)) : Type::Null;
}

bool Value::is_null() const noexcept { return valid() && type() == Type::Null; }
bool Value::is_bool() const noexcept { return valid() && type() == Type::Bool; }

bool Value::is_number() const noexcept {
    return valid() && is_number_type(static_cast<json_type_t>(raw(_raw)->ikey.type));
}

bool Value::is_integer() const noexcept {
    return valid() && is_integer_type(static_cast<json_type_t>(raw(_raw)->ikey.type));
}

bool Value::is_string() const noexcept { return valid() && type() == Type::String; }
bool Value::is_binary() const noexcept { return valid() && type() == Type::Binary; }
bool Value::is_array() const noexcept { return valid() && type() == Type::Array; }
bool Value::is_object() const noexcept { return valid() && type() == Type::Object; }

size_t Value::size() const noexcept {
    if (!valid()) return 0;
    json_object *value = raw(_raw);
    if (value->ikey.type == JSON_ARRAY) {
        const int count = ::json_get_array_size(value);
        return count < 0 ? 0 : static_cast<size_t>(count);
    }
    if (value->ikey.type == JSON_OBJECT) {
        const int count = ::json_get_object_size(value);
        return count < 0 ? 0 : static_cast<size_t>(count);
    }
    return 0;
}

std::optional<bool> Value::as_bool() const noexcept {
    if (!is_bool()) return std::nullopt;
    return raw(_raw)->value.vnum.vbool;
}

std::optional<int32_t> Value::as_int() const noexcept {
    if (!is_number()) return std::nullopt;
    return static_cast<int32_t>(json_get_lint_value(raw(_raw)));
}

std::optional<uint32_t> Value::as_uint() const noexcept {
    if (!is_number()) return std::nullopt;
    return static_cast<uint32_t>(json_get_lhex_value(raw(_raw)));
}

std::optional<int64_t> Value::as_long() const noexcept {
    if (!is_number()) return std::nullopt;
    return static_cast<int64_t>(json_get_lint_value(raw(_raw)));
}

std::optional<uint64_t> Value::as_ulong() const noexcept {
    if (!is_number()) return std::nullopt;
    return static_cast<uint64_t>(json_get_lhex_value(raw(_raw)));
}

std::optional<double> Value::as_double() const noexcept {
    if (!is_number()) return std::nullopt;
    return json_get_double_value(raw(_raw));
}

std::optional<std::string_view> Value::as_string() const noexcept {
    if (!is_string()) return std::nullopt;
    const json_object *value = raw(_raw);
    if (value->value.vstr == nullptr) return std::nullopt;
    return std::string_view(value->value.vstr, value->istr.len);
}

std::optional<std::span<const std::byte>> Value::as_binary() const noexcept {
    if (!is_binary()) return std::nullopt;
    const json_object *value = raw(_raw);
    if (value->value.vbin == nullptr) return std::nullopt;
    return std::span<const std::byte>(static_cast<const std::byte *>(value->value.vbin), value->istr.len);
}

std::optional<Value> Value::find(std::string_view key) const noexcept {
    if (!is_object() || key.size() > kMaxStringLength) return std::nullopt;
    std::string key_storage(key);
    json_object *item = ::json_get_object_item(raw(_raw), key_storage.c_str(), nullptr);
    if (item == nullptr) return std::nullopt;
    return Value(item);
}

std::optional<Value> Value::at(size_t index) const noexcept {
    if (!is_array() || index >= size()) return std::nullopt;
    json_object *item = ::json_get_array_item(raw(_raw), static_cast<int>(index), nullptr);
    if (item == nullptr) return std::nullopt;
    return Value(item);
}

Value Value::operator[](std::string_view key) const noexcept { return find(key).value_or(Value{}); }

Value Value::operator[](size_t index) const noexcept { return at(index).value_or(Value{}); }

bool Value::contains(std::string_view key) const noexcept { return find(key).has_value(); }

std::vector<Value> Value::items() const {
    std::vector<Value> out;
    if (!is_array() && !is_object()) return out;

    json_object *parent = raw(_raw);
    struct json_list *head = &parent->value.head;
    if (head->next == head) return out;

    json_object *first = reinterpret_cast<json_object *>(head->next->next);
    json_object *item = first;
    out.reserve(size());
    do {
        out.emplace_back(Value(item));
        item = reinterpret_cast<json_object *>(item->list.next);
    } while (item != first);
    return out;
}

std::vector<std::string> Value::keys() const {
    std::vector<std::string> out;
    if (!is_object()) return out;

    json_object *parent = raw(_raw);
    struct json_list *head = &parent->value.head;
    if (head->next == head) return out;

    json_object *first = reinterpret_cast<json_object *>(head->next->next);
    json_object *item = first;
    out.reserve(size());
    do {
        out.emplace_back(item->key == nullptr ? std::string{} : std::string(item->key, item->ikey.len));
        item = reinterpret_cast<json_object *>(item->list.next);
    } while (item != first);
    return out;
}

std::optional<std::string> Value::to_string(bool pretty) const { return print_tree(raw(_raw), pretty); }

Value Value::append_null() const { return Value(append_item(raw(_raw), JSON_NULL, nullptr)); }

Value Value::append_bool(bool value) const { return Value(append_item(raw(_raw), JSON_BOOL, &value)); }

Value Value::append_int(int32_t value) const { return Value(append_item(raw(_raw), JSON_INT, &value)); }

Value Value::append_hex(uint32_t value) const { return Value(append_item(raw(_raw), JSON_HEX, &value)); }

Value Value::append_long(int64_t value) const { return Value(append_item(raw(_raw), JSON_LINT, &value)); }

Value Value::append_ulong(uint64_t value) const { return Value(append_item(raw(_raw), JSON_LHEX, &value)); }

Value Value::append_double(double value) const { return Value(append_item(raw(_raw), JSON_DOUBLE, &value)); }

Value Value::append_string(std::string_view value) const {
    if (!is_array() || value.size() > kMaxStringLength) return Value{};
    std::string storage;
    json_string_t text{};
    if (!make_string(value, storage, text)) return Value{};
    return Value(append_item(raw(_raw), JSON_STRING, &text));
}

Value Value::append_binary(std::span<const std::byte> value) const {
    if (!is_array() || value.size() > kMaxStringLength) return Value{};
    json_binary_t binary = make_binary(value);
    return Value(append_item(raw(_raw), JSON_BINARY, &binary));
}

Value Value::append_array() const { return Value(append_item(raw(_raw), JSON_ARRAY, nullptr)); }

Value Value::append_object() const { return Value(append_item(raw(_raw), JSON_OBJECT, nullptr)); }

Value Value::set_null(std::string_view key) const { return Value(set_item(raw(_raw), key, JSON_NULL, nullptr)); }

Value Value::set_bool(std::string_view key, bool value) const {
    return Value(set_item(raw(_raw), key, JSON_BOOL, &value));
}

Value Value::set_int(std::string_view key, int32_t value) const {
    return Value(set_item(raw(_raw), key, JSON_INT, &value));
}

Value Value::set_hex(std::string_view key, uint32_t value) const {
    return Value(set_item(raw(_raw), key, JSON_HEX, &value));
}

Value Value::set_long(std::string_view key, int64_t value) const {
    return Value(set_item(raw(_raw), key, JSON_LINT, &value));
}

Value Value::set_ulong(std::string_view key, uint64_t value) const {
    return Value(set_item(raw(_raw), key, JSON_LHEX, &value));
}

Value Value::set_double(std::string_view key, double value) const {
    return Value(set_item(raw(_raw), key, JSON_DOUBLE, &value));
}

Value Value::set_string(std::string_view key, std::string_view value) const {
    if (!is_object() || value.size() > kMaxStringLength) return Value{};
    std::string storage;
    json_string_t text{};
    if (!make_string(value, storage, text)) return Value{};
    return Value(set_item(raw(_raw), key, JSON_STRING, &text));
}

Value Value::set_binary(std::string_view key, std::span<const std::byte> value) const {
    if (!is_object() || value.size() > kMaxStringLength) return Value{};
    json_binary_t binary = make_binary(value);
    return Value(set_item(raw(_raw), key, JSON_BINARY, &binary));
}

Value Value::set_array(std::string_view key) const { return Value(set_item(raw(_raw), key, JSON_ARRAY, nullptr)); }

Value Value::set_object(std::string_view key) const { return Value(set_item(raw(_raw), key, JSON_OBJECT, nullptr)); }

bool Value::erase(std::string_view key) const {
    if (!is_object() || key.size() > kMaxStringLength) return false;
    std::string key_storage(key);
    return ::json_del_item_from_object(raw(_raw), key_storage.c_str()) == 0;
}

bool Value::erase(size_t index) const {
    if (!is_array() || index >= size()) return false;
    return ::json_del_item_from_array(raw(_raw), static_cast<int>(index)) == 0;
}

bool Value::clear() const {
    if (is_array()) {
        while (size() != 0) {
            if (!erase(size_t{0})) return false;
        }
        return true;
    }
    if (is_object()) {
        for (const std::string &key : keys()) {
            if (!erase(key)) return false;
        }
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------- SAX

namespace {

struct SaxState {
    const SaxCallback *callback = nullptr;
    std::exception_ptr error;
};

thread_local SaxState *g_sax_state = nullptr;

json_sax_ret_t sax_callback(json_sax_parser_t *parser) {
    SaxState *state = g_sax_state;
    if (state == nullptr || state->callback == nullptr) return JSON_SAX_PARSE_CONTINUE;

    try {
        SaxEvent event{};
        if (parser->index >= 0 && parser->array != nullptr) {
            const json_string_t &key = parser->array[parser->index];
            event.type = from_c(static_cast<json_type_t>(key.info.type));
            if (key.str != nullptr) event.key = std::string_view(key.str, key.info.len);
        }

        switch (event.type) {
            case Type::Array:
            case Type::Object:  event.end = parser->value.vcmd == JSON_SAX_FINISH; break;
            case Type::Bool:    event.bool_value = parser->value.vnum.vbool; break;
            case Type::Int:     event.int_value = parser->value.vnum.vint; break;
            case Type::Hex:     event.uint_value = parser->value.vnum.vhex; break;
            case Type::Long:    event.int_value = parser->value.vnum.vlint; break;
            case Type::LongHex: event.uint_value = parser->value.vnum.vlhex; break;
            case Type::Double:  event.double_value = parser->value.vnum.vdbl; break;
            case Type::String:
                if (parser->value.vstr.str != nullptr) {
                    event.string_value = std::string_view(parser->value.vstr.str, parser->value.vstr.info.len);
                }
                break;
            case Type::Binary:
                if (parser->value.vbin.bin != nullptr) {
                    event.binary_value = std::span<const std::byte>(
                        static_cast<const std::byte *>(parser->value.vbin.bin), parser->value.vbin.info.len);
                }
                break;
            default: break;
        }

        if (!(*state->callback)(event)) return JSON_SAX_PARSE_STOP;
        return JSON_SAX_PARSE_CONTINUE;
    } catch (...) {
        state->error = std::current_exception();
        return JSON_SAX_PARSE_STOP;
    }
}

bool run_sax(char *text, size_t length, const SaxCallback &callback) {
    SaxState state{&callback, {}};
    SaxState *previous = g_sax_state;
    g_sax_state = &state;
    const int result = json_sax_parse_str(text, length, &sax_callback);
    g_sax_state = previous;
    if (state.error) std::rethrow_exception(state.error);
    return result == 0;
}

}   // namespace

ParseResult<void> parse_sax(std::string_view text, const SaxCallback &callback) {
    std::string buffer(text);
    if (!run_sax(buffer.data(), buffer.size(), callback)) return std::unexpected(invalid_json_error());
    return {};
}

ParseResult<void> parse_sax_file(const std::filesystem::path &path, const SaxCallback &callback) {
    if (!readable_file(path)) return std::unexpected(io_error(path));
    SaxState state{&callback, {}};
    SaxState *previous = g_sax_state;
    g_sax_state = &state;
    const std::string name = path.string();
    const int result = json_sax_parse_file(name.c_str(), &sax_callback);
    g_sax_state = previous;
    if (state.error) std::rethrow_exception(state.error);
    if (result != 0) return std::unexpected(invalid_json_error());
    return {};
}

// --------------------------------------------------------------------- jnum

std::optional<Number> parse_number(std::string_view text) {
    std::string buffer(text);
    jnum_type_t type = JNUM_NULL;
    jnum_value_t value{};
    const int used = jnum_parse(buffer.c_str(), &type, &value);
    if (used <= 0 || type == JNUM_NULL) return std::nullopt;

    Number number{};
    switch (type) {
        case JNUM_BOOL:
            number.type = Type::Bool;
            number.boolean = value.vbool;
            break;
        case JNUM_INT:
            number.type = Type::Int;
            number.integer = value.vint;
            break;
        case JNUM_HEX:
            number.type = Type::Hex;
            number.unsigned_integer = value.vhex;
            break;
        case JNUM_LINT:
            number.type = Type::Long;
            number.integer = value.vlint;
            break;
        case JNUM_LHEX:
            number.type = Type::LongHex;
            number.unsigned_integer = value.vlhex;
            break;
        case JNUM_DOUBLE:
            number.type = Type::Double;
            number.floating = value.vdbl;
            break;
        default: return std::nullopt;
    }
    return number;
}

std::string format_int(int32_t value) {
    char buffer[32];
    const int length = jnum_itoa(value, buffer);
    return std::string(buffer, length < 0 ? 0 : static_cast<size_t>(length));
}

std::string format_long(int64_t value) {
    char buffer[32];
    const int length = jnum_ltoa(value, buffer);
    return std::string(buffer, length < 0 ? 0 : static_cast<size_t>(length));
}

std::string format_hex(uint32_t value) {
    char buffer[32];
    const int length = jnum_htoa(value, buffer);
    return std::string(buffer, length < 0 ? 0 : static_cast<size_t>(length));
}

std::string format_hex(uint64_t value) {
    char buffer[32];
    const int length = jnum_lhtoa(value, buffer);
    return std::string(buffer, length < 0 ? 0 : static_cast<size_t>(length));
}

std::string format_double(double value) {
    char buffer[32];
    const int length = jnum_dtoa(value, buffer);
    return std::string(buffer, length < 0 ? 0 : static_cast<size_t>(length));
}

}   // namespace skl::ljson
