// CC0 minih264, pinned in setup.sh. ARM11 has no NEON.
#define MINIH264_IMPLEMENTATION
#define H264E_MAX_THREADS 0
#define H264E_SVC_API 0
#include "build/h264/minih264e.h"
