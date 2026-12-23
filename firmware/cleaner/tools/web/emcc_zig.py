#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# emcc stand-in: zig cc for wasm32-wasi (for a machine that cannot download Emscripten). Takes the emcc options
# fm1-base's tools/build.py --web passes, and EMCC_CFLAGS as emcc does.
import os, shlex, subprocess, sys
a, out, link = sys.argv[1:], [], "-c" not in sys.argv
for x in a:
    if x == "--no-entry":
        out += ["-mexec-model=reactor"]
    elif x.startswith("-sSTACK_SIZE="):
        out += ["-Wl,-z,stack-size=" + x.split("=")[1]]
    elif x.startswith("-sINITIAL_MEMORY="):
        pass                             # (zig's wasm-ld call takes no --initial-memory: the memory starts at what
                                         # the image needs and grows, as wasi-libc's allocator asks)
    elif x.startswith("-s"):
        pass
    else:
        out.append(x)
if link:
    out += ["-Wl,--export-dynamic", "-Wl,--strip-debug"]
sys.exit(subprocess.call([sys.executable, "-m", "ziglang", "cc", "-target", "wasm32-wasi",
                          *shlex.split(os.environ.get("EMCC_CFLAGS", "")), *out]))
