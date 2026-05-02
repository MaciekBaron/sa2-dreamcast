#if NO_SOUND

#include "lib/m4a/m4a_internal.h"

// Stub song headers for symbols referenced directly from C code.
// With trackCount=0, MPlayStart processes no tracks and returns harmlessly.
struct MP2KSongHeader se_ring_copy = { 0 };
struct MP2KSongHeader mus_sp_stage_trick = { 0 };

#endif
