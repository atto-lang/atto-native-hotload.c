#ifndef ATTO_HOTLOAD_H
#define ATTO_HOTLOAD_H

#include <stdint.h>
#include "atto_image.h"
#include "atto_routing.h"
#include "atto_arena.h"
#include "atto_generation.h"
#include "atto_migration.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Provisional foundation version; not the LLVM image ABI version. */
#define ATTO_HOTLOAD_ABI_VERSION UINT32_C(1)

uint32_t atto_hotload_abi_version(void);

#ifdef __cplusplus
}
#endif

#endif
