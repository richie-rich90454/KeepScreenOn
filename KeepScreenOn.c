/*
 * KeepScreenOn is organized by product responsibility under src/.
 * These modules are intentionally included into one translation unit so the
 * size-optimized compiler can optimize across module boundaries without
 * adding runtime calls, data indirection, or image overhead.
 */
#include "src/core/runtime_state.c"
#include "src/core/gui_sync.c"
#include "src/core/power_api.c"
#if KEEPSCREENON_FULL
#include "src/full/request.c"
#include "src/full/tray.c"
#include "src/full/cli.c"
#include "src/full/power_hook.c"
#include "src/full/controls.c"
#endif
#include "src/lite/lite.c"
#include "src/ui/state.c"
#include "src/ui/window.c"
#include "src/app/entry.c"