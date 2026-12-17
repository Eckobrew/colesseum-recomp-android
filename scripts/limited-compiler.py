#!/usr/bin/env python3
"""Bound compiler/linker address space so a large generated chunk fails safely."""
import os
import resource
import sys

# The build driver chooses a per-process cap together with its concurrency.
# Children inherit the cap; this also bounds the linker launched by Clang.
LIMIT = int(os.environ.get('COLOSSEUM_COMPILER_MEMORY_MB', '2048')) * 1024 ** 2
if len(sys.argv) < 2:
    raise SystemExit('Usage: limited-compiler.py <compiler> [arguments...]')
soft, hard = resource.getrlimit(resource.RLIMIT_AS)
if hard != resource.RLIM_INFINITY:
    LIMIT = min(LIMIT, hard)
resource.setrlimit(resource.RLIMIT_AS, (LIMIT, LIMIT))
os.execvp(sys.argv[1], sys.argv[1:])
