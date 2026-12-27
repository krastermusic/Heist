#include "plugin.h"

// AU compatibility diagnostic: the audio unit can instantiate without a
// custom editor view. Hosts retain the generic parameter UI when available.
Editor* CreateEditor(Plugin*) { return nullptr; }
