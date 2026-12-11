#include "atto_image.h"
#include "atto_arena.h"
#include "atto_generation.h"
#include "atto_migration.h"
#include "atto_hotload.h"
#include <stdlib.h>

int main(void)
{
    return atto_hotload_abi_version() == ATTO_HOTLOAD_ABI_VERSION
        && ATTO_HOTLOAD_ABI_VERSION == UINT32_C(1)
        ? EXIT_SUCCESS : EXIT_FAILURE;
}
