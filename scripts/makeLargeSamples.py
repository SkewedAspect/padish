#!/usr/bin/env python3
#-----------------------------------------------------------------------------------------------------------------------
# Large Samples
#
# Writes text10MB.txt and text100MB.txt (an 8-digit line number, then 6-18 random words, LF endings) and
# longLine50MB.txt (the same words with no newlines), each cut to an exact MiB size, into the given folder or
# build/samples. The files share one seeded random generator, so every run writes the same bytes only while they're
# written in this order.
#-----------------------------------------------------------------------------------------------------------------------

import os
import random
import sys

WORDS = [ "the", "quick", "brown", "fox", "jumps", "over", "lazy", "dog", "padish", "opens", "files", "faster",
          "than", "anything", "else", "on", "this", "machine", "while", "0123456789", "{}[]();" ]
MIB = 1024 * 1024
SEED = 20261129


def write_lines(path, size, rng):
    with open(path, "wb") as out:
        written = 0
        number = 0
        while written < size:
            chunk = []
            for _ in range(10000):
                words = rng.choices(WORDS, k=rng.randint(6, 18))
                chunk.append(f"{ number:08d} { ' '.join(words) }\n")
                number += 1
            data = "".join(chunk).encode()[:size - written]
            out.write(data)
            written += len(data)


def write_single_line(path, size, rng):
    with open(path, "wb") as out:
        written = 0
        while written < size:
            data = (" ".join(rng.choices(WORDS, k=100000)) + " ").encode()[:size - written]
            out.write(data)
            written += len(data)


root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "build", "samples")
os.makedirs(folder, exist_ok=True)

rng = random.Random(SEED)
write_lines(os.path.join(folder, "text10MB.txt"), 10 * MIB, rng)
write_lines(os.path.join(folder, "text100MB.txt"), 100 * MIB, rng)
write_single_line(os.path.join(folder, "longLine50MB.txt"), 50 * MIB, rng)

#-----------------------------------------------------------------------------------------------------------------------
