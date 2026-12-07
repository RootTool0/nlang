#pragma once

namespace nlang {

// Compiles a tiny LLVM module to a COFF object file and reports whether the
// vendored LLVM-C bindings, the DLL and the x86-64 target are usable.
//
// outDir may be null, in which case the system temporary directory is used.
// Returns 0 on success.
int runLlvmSelftest(const char* outDir);

} // namespace nlang
