/* Minimal llvm-config.h for the vendored LLVM-C headers.
 *
 * The full LLVM installation on this machine ships only binaries
 * (LLVM-C.dll / LLVM-C.lib), so the generated config headers are not
 * available. The LLVM-C headers only need the version macros and the
 * export-annotation switch; everything else is handled by the DLL.
 */
#ifndef LLVM_CONFIG_H
#define LLVM_CONFIG_H

#define LLVM_VERSION_MAJOR 23
#define LLVM_VERSION_MINOR 1
#define LLVM_VERSION_PATCH 0
#define LLVM_VERSION_STRING "23.1.0"

/* Link against LLVM-C.dll (see Visibility.h). */
#define LLVM_ENABLE_LLVM_C_EXPORT_ANNOTATIONS 1

#define LLVM_ENABLE_THREADS 1
#define LLVM_ENABLE_ABI_BREAKING_CHECKS 0

#endif /* LLVM_CONFIG_H */
