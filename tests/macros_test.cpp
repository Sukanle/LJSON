// The macro submodule on its own: JSON_VERSION and JSON_SAX_APIS_SUPPORT are
// constants of sukanle::mwrap::ljson::macros.
import sukanle.mwrap.ljson.macros;

namespace macros = sukanle::mwrap::ljson::macros;

static_assert(macros::JSON_VERSION == 0x050006);
static_assert(macros::JSON_SAX_APIS_SUPPORT == 1);

int main() {
    return 0;
}
