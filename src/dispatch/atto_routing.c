#include "atto_routing.h"

uint32_t atto_hotload_bucket_v1(uint64_t salt, uint64_t key)
{
    uint64_t z = (key ^ salt) + UINT64_C(0x9e3779b97f4a7c15);
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    z ^= z >> 31;
    return (uint32_t)(z % ATTO_HOTLOAD_BPS_TOTAL);
}
