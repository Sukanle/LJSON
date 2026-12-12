// skl.ljson -- the C++23 API of LJSON: RAII documents and values over the C
// interface exported by skl.mwrap.ljson.
export module skl.ljson;

import std.compat;

// The C interface is re-exported so that one import gives a program both the
// C++ API below and the upstream C API; skl.mwrap.ljson itself still exports
// only the C interface.
export import skl.mwrap.ljson;

export namespace skl::ljson {

// The LJSON value kind, matching json_type_t.
enum class Type : uint8_t {
    Null = 0,
    Bool = 1,
    Int = 2,
    Hex = 3,
    Long = 4,
    LongHex = 5,
    Double = 6,
    String = 7,
    Binary = 8,
    Array = 9,
    Object = 10,
};

class Document;
class Pool;

// Why a parse failed.  The current C parser reports failure as a null pointer
// only; the finer kinds and the error location are reserved for the day the C
// layer carries them.
enum class ParseErrorKind : uint8_t {
    InvalidJson = 0,
    IoError = 1,
    OutOfMemory = 2,
    Unknown = 3,
};

class ParseError {
public:
    ParseError() noexcept = default;
    explicit ParseError(ParseErrorKind kind) noexcept
        : _kind(kind) {}
    ParseError(ParseErrorKind kind, std::string message)
        : _kind(kind)
        , _message(std::move(message)) {}
    ParseError(ParseErrorKind kind, size_t offset, std::string message)
        : _kind(kind)
        , _offset(offset)
        , _message(std::move(message)) {}

    [[nodiscard]] ParseErrorKind kind() const noexcept { return _kind; }
    // Empty until the C parser reports a source position.
    [[nodiscard]] std::optional<size_t> offset() const noexcept { return _offset; }
    // Empty until the C parser reports a diagnostic.
    [[nodiscard]] std::string_view message() const noexcept { return _message; }

private:
    ParseErrorKind _kind = ParseErrorKind::InvalidJson;
    std::optional<size_t> _offset;
    std::string _message;
};

// The result of a parse: a value, or a ParseError.  Kept as an alias so the
// error type can stay stable while the C layer gains detail.
template<typename T>
using ParseResult = std::expected<T, ParseError>;

// A non-owning view of one json_object.  A Value is valid while its owner
// (a Document or a Pool) is alive.  Copying a Value copies the view, not the
// JSON tree.
class Value {
public:
    Value() noexcept = default;

    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] explicit operator bool() const noexcept { return valid(); }

    [[nodiscard]] Type type() const noexcept;
    [[nodiscard]] bool is_null() const noexcept;
    [[nodiscard]] bool is_bool() const noexcept;
    [[nodiscard]] bool is_number() const noexcept;
    [[nodiscard]] bool is_integer() const noexcept;
    [[nodiscard]] bool is_string() const noexcept;
    [[nodiscard]] bool is_binary() const noexcept;
    [[nodiscard]] bool is_array() const noexcept;
    [[nodiscard]] bool is_object() const noexcept;

    // Children of an array or an object.  Other kinds have size 0.
    [[nodiscard]] size_t size() const noexcept;
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }

    // Typed access.  as_bool only accepts Bool; the numeric getters accept
    // every numeric kind (integer or Double) and convert, as the C API does;
    // as_string/as_binary require that exact kind.
    [[nodiscard]] std::optional<bool> as_bool() const noexcept;
    [[nodiscard]] std::optional<int32_t> as_int() const noexcept;
    [[nodiscard]] std::optional<uint32_t> as_uint() const noexcept;
    [[nodiscard]] std::optional<int64_t> as_long() const noexcept;
    [[nodiscard]] std::optional<uint64_t> as_ulong() const noexcept;
    [[nodiscard]] std::optional<double> as_double() const noexcept;
    [[nodiscard]] std::optional<std::string_view> as_string() const noexcept;
    [[nodiscard]] std::optional<std::span<const std::byte>> as_binary() const noexcept;

    // Object access.  find/at return nullopt when the member is absent.
    [[nodiscard]] std::optional<Value> find(std::string_view key) const noexcept;
    [[nodiscard]] std::optional<Value> at(size_t index) const noexcept;
    [[nodiscard]] Value operator[](std::string_view key) const noexcept;
    [[nodiscard]] Value operator[](size_t index) const noexcept;
    [[nodiscard]] bool contains(std::string_view key) const noexcept;

    // Array items or object member values, in document order.
    [[nodiscard]] std::vector<Value> items() const;
    // Object member keys, in document order.
    [[nodiscard]] std::vector<std::string> keys() const;

    // Print this subtree.  nullopt means the printer failed.
    [[nodiscard]] std::optional<std::string> to_string(bool pretty = false) const;

    // Append to an array.  The returned Value is the new item, or invalid on
    // failure (including when this Value is not an array).
    [[nodiscard]] Value append_null() const;
    [[nodiscard]] Value append_bool(bool value) const;
    [[nodiscard]] Value append_int(int32_t value) const;
    [[nodiscard]] Value append_hex(uint32_t value) const;
    [[nodiscard]] Value append_long(int64_t value) const;
    [[nodiscard]] Value append_ulong(uint64_t value) const;
    [[nodiscard]] Value append_double(double value) const;
    [[nodiscard]] Value append_string(std::string_view value) const;
    [[nodiscard]] Value append_binary(std::span<const std::byte> value) const;
    [[nodiscard]] Value append_array() const;
    [[nodiscard]] Value append_object() const;

    // Insert or replace a member of an object.  An existing member keeps its
    // position; a new member is appended.
    [[nodiscard]] Value set_null(std::string_view key) const;
    [[nodiscard]] Value set_bool(std::string_view key, bool value) const;
    [[nodiscard]] Value set_int(std::string_view key, int32_t value) const;
    [[nodiscard]] Value set_hex(std::string_view key, uint32_t value) const;
    [[nodiscard]] Value set_long(std::string_view key, int64_t value) const;
    [[nodiscard]] Value set_ulong(std::string_view key, uint64_t value) const;
    [[nodiscard]] Value set_double(std::string_view key, double value) const;
    [[nodiscard]] Value set_string(std::string_view key, std::string_view value) const;
    [[nodiscard]] Value set_binary(std::string_view key, std::span<const std::byte> value) const;
    [[nodiscard]] Value set_array(std::string_view key) const;
    [[nodiscard]] Value set_object(std::string_view key) const;

    // Remove an object member or an array item.
    [[nodiscard]] bool erase(std::string_view key) const;
    [[nodiscard]] bool erase(size_t index) const;
    [[nodiscard]] bool clear() const;

private:
    friend class Document;
    explicit Value(void *raw) noexcept
        : _raw(raw) {}
    void *_raw = nullptr;
};

// An owning DOM tree.  Parse failures are reported as ParseError by the static
// parse functions; no exception is thrown for JSON syntax.
class Document {
public:
    Document() noexcept = default;
    ~Document();

    Document(Document &&other) noexcept;
    Document &operator=(Document &&other) noexcept;
    Document(const Document &) = delete;
    Document &operator=(const Document &) = delete;

    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] explicit operator bool() const noexcept { return valid(); }
    [[nodiscard]] Value root() const noexcept;
    [[nodiscard]] size_t size() const noexcept;

    // Malloc-backed modes: plain string (mode 1) and streaming file (mode 4).
    [[nodiscard]] static ParseResult<Document> parse(std::string_view text);
    [[nodiscard]] static ParseResult<Document> parse_file(const std::filesystem::path &path);

    // Empty roots allocated by the same malloc-backed path.
    [[nodiscard]] static Document make_null();
    [[nodiscard]] static Document make_array();
    [[nodiscard]] static Document make_object();

    [[nodiscard]] std::optional<std::string> to_string(bool pretty = false) const;
    [[nodiscard]] bool write_file(const std::filesystem::path &path, bool pretty = false) const;
    void reset() noexcept;

private:
    friend class Pool;
    Document(void *root, std::shared_ptr<void> keepalive, bool owned) noexcept;

    void *_root = nullptr;
    std::shared_ptr<void> _keepalive;
    bool _owned = false;
};

// RAII memory pool.  Parsed documents keep the pool alive, so a Document may
// outlive the Pool object that produced it.  refresh() is only safe when no
// Document from this pool is in use.
class Pool {
public:
    Pool();
    ~Pool();

    Pool(Pool &&other) noexcept;
    Pool &operator=(Pool &&other) noexcept;
    Pool(const Pool &) = delete;
    Pool &operator=(const Pool &) = delete;

    // Mode 2: pool-backed DOM from a string (strings are copied).
    [[nodiscard]] ParseResult<Document> parse(std::string_view text);
    // Mode 5: pool-backed DOM from a file (streaming).
    [[nodiscard]] ParseResult<Document> parse_file(const std::filesystem::path &path);
    // Mode 3: pool-backed DOM that reuses the buffer in place.  The buffer is
    // moved into the returned document's keepalive.
    [[nodiscard]] ParseResult<Document> parse_reuse(std::string text);

    void refresh() noexcept;
    [[nodiscard]] size_t memory_usage() const noexcept;

private:
    struct State;
    std::shared_ptr<State> _state;
};

// One SAX parse event.  String and binary views are valid only for the
// duration of the callback; copy them if they must outlive it.
struct SaxEvent {
    Type type = Type::Null;
    bool end = false;       // closing Array/Object event
    std::string_view key;   // empty for array items and the root
    bool bool_value = false;
    int64_t int_value = 0;
    uint64_t uint_value = 0;
    double double_value = 0.0;
    std::string_view string_value;
    std::span<const std::byte> binary_value;
};

// Return false to stop parsing.  The callback is invoked for every event.
using SaxCallback = std::function<bool(const SaxEvent &)>;

[[nodiscard]] ParseResult<void> parse_sax(std::string_view text, const SaxCallback &callback);
[[nodiscard]] ParseResult<void> parse_sax_file(const std::filesystem::path &path, const SaxCallback &callback);

// The jnum number engine.
struct Number {
    Type type = Type::Null;
    bool boolean = false;
    int64_t integer = 0;
    uint64_t unsigned_integer = 0;
    double floating = 0.0;
};

[[nodiscard]] std::optional<Number> parse_number(std::string_view text);
[[nodiscard]] std::string format_int(int32_t value);
[[nodiscard]] std::string format_long(int64_t value);
[[nodiscard]] std::string format_hex(uint32_t value);
[[nodiscard]] std::string format_hex(uint64_t value);
[[nodiscard]] std::string format_double(double value);

}   // namespace skl::ljson
