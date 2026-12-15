// rcheevos (third_party/rcheevos, MIT) in one file: RetroAchievements' server API (runtime/retroach.c) and the runtime
// that evaluates achievements' conditions (runtime/hle/ach_ra.c)
#ifndef _WIN32
#include <strings.h>  // (strncasecmp, which the server API uses: POSIX keeps it here, not in string.h)
#endif
#include "../third_party/rcheevos/src/util/rc_compat.c"
#include "../third_party/rcheevos/src/util/rc_util.c"
#include "../third_party/rcheevos/src/util/rc_version.c"
#include "../third_party/rcheevos/src/util/md5.c"
#include "../third_party/rcheevos/src/api/rc_api_common.c"
#include "../third_party/rcheevos/src/api/rc_api_runtime.c"
#include "../third_party/rcheevos/src/api/rc_api_user.c"
#include "../third_party/rcheevos/src/runtime/rc_alloc.c"
#include "../third_party/rcheevos/src/runtime/rc_condition.c"
#include "../third_party/rcheevos/src/runtime/rc_condset.c"
#include "../third_party/rcheevos/src/runtime/rc_consoleinfo.c"
#include "../third_party/rcheevos/src/runtime/rc_format.c"
#include "../third_party/rcheevos/src/runtime/rc_lboard.c"
#include "../third_party/rcheevos/src/runtime/rc_memref.c"
#include "../third_party/rcheevos/src/runtime/rc_operand.c"
#include "../third_party/rcheevos/src/runtime/rc_richpresence.c"
#include "../third_party/rcheevos/src/runtime/rc_runtime.c"
#include "../third_party/rcheevos/src/runtime/rc_runtime_progress.c"
#include "../third_party/rcheevos/src/runtime/rc_trigger.c"
#include "../third_party/rcheevos/src/runtime/rc_typed_value.c"
#include "../third_party/rcheevos/src/runtime/rc_value.c"
