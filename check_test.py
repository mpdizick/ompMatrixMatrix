#!/usr/bin/env python3
"""
check_test.py
Author: Mason Dizick (mpdizick@coastal.edu)
Called by 'make test' to verify serial vs parallel output matrices match.
Usage: python3 check_test.py <serial.mat> <pth_p2.mat> <pth_p4.mat> <omp_p2.mat>
"""
import struct
import sys

def load(f):
    with open(f, 'rb') as fp:
        r, c = struct.unpack('ii', fp.read(8))
        vals = list(struct.unpack(str(r * c) + 'd', fp.read(r * c * 8)))
    return vals

def check(label, a, b, tol=1e-9):
    ok = all(abs(x - y) < tol for x, y in zip(a, b))
    status = 'PASS' if ok else 'FAIL'
    print(f'  {label}: {status}')
    return ok

if len(sys.argv) != 5:
    print(f'Usage: {sys.argv[0]} serial.mat pth_p2.mat pth_p4.mat omp_p2.mat')
    sys.exit(1)

v1 = load(sys.argv[1])
v2 = load(sys.argv[2])
v3 = load(sys.argv[3])
v4 = load(sys.argv[4])

all_ok = True
all_ok &= check('Serial vs Pthreads(P=2)', v1, v2)
all_ok &= check('Serial vs Pthreads(P=4)', v1, v3)
all_ok &= check('Serial vs OpenMP(P=2)  ', v1, v4)

if not all_ok:
    sys.exit(1)