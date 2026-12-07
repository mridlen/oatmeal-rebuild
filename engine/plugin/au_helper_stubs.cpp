// Oatmeal64 — macOS AUv2 build only. clap-wrapper's build helper (a small tool that writes the component's Info.plist
// and entry points; in the explicit configuration it never loads the plugin) links clap-wrapper-shared-detail, which
// this project compiles with STATICALLY_LINKED_CLAP_ENTRY for the plugin itself. These two stand-ins satisfy the
// linker for the helper; they are never called.
#include <clap/entry.h>
#include "detail/os/osutil.h"

const clap_plugin_entry_t clap_entry = {CLAP_VERSION_INIT, nullptr, nullptr, nullptr};

namespace os {
fs::path getPluginPath() { return {}; }
}  // namespace os
