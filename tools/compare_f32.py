"""Compare two raw little-endian float32 sample dumps and report the largest difference.

simple_audio's test_mp3_float_decode_is_exact writes the float decode of
testing/fixtures/tone_440_2s.mp3 to testing/output/mp3_float_<platform>.f32 on
each platform. This compares two of them: same frame count, and the largest
absolute difference at most a limit (1e-6 by default).

Usage:
    python3 -I tools/compare_f32.py A.f32 B.f32 [limit]

Exit code 0 when the counts match and the largest difference is within the
limit, 1 otherwise.

Copyright (c) 2026 Larry Rix - MIT License
"""

import struct
import sys


def read_floats(a_path):
    with open(a_path, "rb") as l_file:
        l_bytes = l_file.read()
    if len(l_bytes) % 4 != 0:
        raise SystemExit("%s: size %d is not a whole number of float32 samples" % (a_path, len(l_bytes)))
    return struct.unpack("<%df" % (len(l_bytes) // 4), l_bytes)


def main(a_args):
    if len(a_args) not in (2, 3):
        raise SystemExit(__doc__)
    l_limit = float(a_args[2]) if len(a_args) == 3 else 1e-6
    l_first = read_floats(a_args[0])
    l_second = read_floats(a_args[1])
    print("%s: %d samples" % (a_args[0], len(l_first)))
    print("%s: %d samples" % (a_args[1], len(l_second)))
    if len(l_first) != len(l_second):
        print("FAIL: sample counts differ")
        return 1
    l_worst = 0.0
    l_at = 0
    l_identical = 0
    for l_index, (l_a, l_b) in enumerate(zip(l_first, l_second)):
        l_diff = abs(l_a - l_b)
        if l_diff == 0.0:
            l_identical += 1
        if l_diff > l_worst:
            l_worst = l_diff
            l_at = l_index
    print("identical samples: %d of %d" % (l_identical, len(l_first)))
    print("largest difference: %.9g at frame %d (limit %.3g)" % (l_worst, l_at, l_limit))
    if l_worst <= l_limit:
        print("PASS")
        return 0
    print("FAIL")
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
