// The macro submodule on its own: JSON_VERSION and JSON_SAX_APIS_SUPPORT are
// global constants exported by skl.mwrap.ljson.macros.
import skl.mwrap.ljson.macros;

static_assert(JSON_VERSION == 0X050006);
static_assert(JSON_SAX_APIS_SUPPORT == 1);

int main() { return 0; }
