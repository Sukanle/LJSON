// The numeric engine: number<->string conversion, standalone (jnum.h) and
// through the module's adapted static inline functions.
import sukanle.mwrap.ljson;

#include <cstdio>
#include <cstdint>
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
    static_assert(sukanle::mwrap::ljson::macros::JSON_VERSION == 0x050006);
    static_assert(sukanle::mwrap::ljson::macros::JSON_SAX_APIS_SUPPORT == 1);

    char buffer[32];

    // Number -> string.
    expect(jnum_itoa(-123, buffer) == 4 && std::strcmp(buffer, "-123") == 0, "jnum_itoa");
    expect(jnum_ltoa(1234567890123LL, buffer) == 13 &&
               std::strcmp(buffer, "1234567890123") == 0,
           "jnum_ltoa");
    expect(jnum_htoa(0xDEADBEEFu, buffer) == 10 &&
               std::strcmp(buffer, "0xdeadbeef") == 0,
           "jnum_htoa");
    expect(jnum_lhtoa(0x123456789abcdef0ULL, buffer) == 18 &&
               std::strcmp(buffer, "0x123456789abcdef0") == 0,
           "jnum_lhtoa");
    expect(jnum_dtoa(9.9, buffer) == 3 && std::strcmp(buffer, "9.9") == 0, "jnum_dtoa");

    // String -> number, through the adapter and upstream's own entry points.
    jnum_type_t type = JNUM_NULL;
    jnum_value_t value{};
    expect(ljson::jnum_parse("  -42", &type, &value) == 5 && type == JNUM_INT &&
               value.vint == -42,
           "jnum_parse skips whitespace");
    expect(jnum_parse_num("17", &type, &value) == 2 && type == JNUM_INT &&
               value.vint == 17,
           "jnum_parse_num");
    expect(jnum_parse_num("2.5e3", &type, &value) == 5 && type == JNUM_DOUBLE &&
               value.vdbl == 2500.0,
           "jnum_parse_num double");
    expect(ljson::jnum_atoi(" +99") == 99, "jnum_atoi");
    expect(ljson::jnum_atol(" -1234567890123") == -1234567890123LL, "jnum_atol");
    expect(ljson::jnum_atod(" 2.5e3") == 2500.0, "jnum_atod");
    expect(ljson::jnum_atoi("nonsense") == 0, "invalid number is zero");

    return failures;
}
