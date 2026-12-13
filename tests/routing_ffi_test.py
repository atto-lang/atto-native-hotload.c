"""Independent integer oracle for canonical native bucket selection."""
import ctypes
from pathlib import Path
import random
import sys


def oracle(salt, key):
    modulus = 1 << 64
    z = ((key ^ salt) + 0x9e3779b97f4a7c15) % modulus
    z = ((z ^ (z // (1 << 30))) * 0xbf58476d1ce4e5b9) % modulus
    z = ((z ^ (z // (1 << 27))) * 0x94d049bb133111eb) % modulus
    z ^= z // (1 << 31)
    return z % 10000


def check(ok):
    if not ok:
        raise RuntimeError('bucket parity mismatch')


def run(library, vectors):
    lib = ctypes.CDLL(library)
    bucket = lib.atto_hotload_bucket_v1
    bucket.argtypes = [ctypes.c_uint64, ctypes.c_uint64]
    bucket.restype = ctypes.c_uint32
    cases = 0
    for line in Path(vectors).read_text().splitlines():
        if not line or line.startswith('#'):
            continue
        s, k, expected = line.split()
        s, k, expected = int(s, 16), int(k, 16), int(expected)
        check(bucket(s, k) == oracle(s, k) == expected)
        cases += 1
    check(cases == 32)
    rng = random.Random(20261211)
    for _ in range(200000):
        s, k = rng.getrandbits(64), rng.getrandbits(64)
        check(bucket(s, k) == oracle(s, k))
    print('routing parity: 32 canonical vectors, 200000 differential pairs passed')


if __name__ == '__main__':
    run(sys.argv[1], sys.argv[2])
