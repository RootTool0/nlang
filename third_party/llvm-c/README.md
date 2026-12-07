# Vendored LLVM-C headers

This directory contains the C interface headers from the LLVM project:

* Upstream: https://github.com/llvm/llvm-project
* Tag: `llvmorg-23.1.0`
* Path upstream: `llvm/include/llvm-c`
* License: Apache License v2.0 with LLVM Exceptions (see `LICENSE.TXT`)

Only the headers are vendored. The actual library is the locally installed
`C:\Program Files\LLVM` (`LLVM-C.dll` + `LLVM-C.lib`).

`include/llvm/Config/*.def` and `include/llvm/Config/llvm-config.h` are not part
of the installed binary distribution, so minimal copies for the x86-64 target
are provided here. Keep them in sync with the LLVM version above.
