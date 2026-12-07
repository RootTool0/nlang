#include "nlang/llvm/selftest.h"

#include <llvm-c/Core.h>
#include <llvm-c/Target.h>
#include <llvm-c/TargetMachine.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace nlang {
namespace {

std::string quote(const std::filesystem::path& p) {
    return "\"" + p.string() + "\"";
}

} // namespace

int runLlvmSelftest(const char* outDir) {
    namespace fs = std::filesystem;

    std::error_code ec;
    fs::path dir;
    if (outDir != nullptr && outDir[0] != '\0') {
        dir = fs::path(outDir);
    } else {
        dir = fs::temp_directory_path(ec);
        if (ec) {
            std::fprintf(stderr, "LLVM-C selftest: cannot resolve temp dir: %s\n",
                         ec.message().c_str());
            return 1;
        }
    }

    fs::create_directories(dir, ec);
    if (ec) {
        std::fprintf(stderr, "LLVM-C selftest: cannot create %s: %s\n",
                     dir.string().c_str(), ec.message().c_str());
        return 1;
    }

    const fs::path objPath = dir / "nlang_llvm_selftest.obj";

    LLVMInitializeAllTargetInfos();
    LLVMInitializeAllTargets();
    LLVMInitializeAllTargetMCs();
    LLVMInitializeAllAsmPrinters();

    const char* triple = "x86_64-pc-windows-msvc";
    LLVMTargetRef target = nullptr;
    char* err = nullptr;
    if (LLVMGetTargetFromTriple(triple, &target, &err) != 0) {
        std::fprintf(stderr, "LLVM-C selftest: no target for %s: %s\n", triple,
                     err != nullptr ? err : "unknown error");
        if (err != nullptr) {
            LLVMDisposeMessage(err);
        }
        return 1;
    }

    LLVMContextRef ctx = LLVMContextCreate();
    LLVMModuleRef mod = LLVMModuleCreateWithNameInContext("nlang_selftest", ctx);

    LLVMTypeRef i32 = LLVMInt32TypeInContext(ctx);
    LLVMTypeRef mainTy = LLVMFunctionType(i32, nullptr, 0, 0);
    LLVMValueRef mainFn = LLVMAddFunction(mod, "main", mainTy);

    LLVMBasicBlockRef entry = LLVMAppendBasicBlockInContext(ctx, mainFn, "entry");
    LLVMBuilderRef builder = LLVMCreateBuilderInContext(ctx);
    LLVMPositionBuilderAtEnd(builder, entry);
    LLVMBuildRet(builder, LLVMConstInt(i32, 42, 0));
    LLVMDisposeBuilder(builder);

    LLVMTargetMachineRef tm =
        LLVMCreateTargetMachine(target, triple, "x86-64", "", LLVMCodeGenLevelDefault,
                                LLVMRelocDefault, LLVMCodeModelDefault);
    if (tm == nullptr) {
        std::fprintf(stderr, "LLVM-C selftest: cannot create target machine\n");
        LLVMDisposeModule(mod);
        LLVMContextDispose(ctx);
        return 1;
    }

    const std::string obj = objPath.string();
    const LLVMBool failed =
        LLVMTargetMachineEmitToFile(tm, mod, obj.data(), LLVMObjectFile, &err);

    LLVMDisposeTargetMachine(tm);
    LLVMDisposeModule(mod);
    LLVMContextDispose(ctx);

    if (failed != 0) {
        std::fprintf(stderr, "LLVM-C selftest: emit failed: %s\n",
                     err != nullptr ? err : "unknown error");
        if (err != nullptr) {
            LLVMDisposeMessage(err);
        }
        return 1;
    }

    const auto size = fs::file_size(objPath, ec);
    if (ec || size == 0) {
        std::fprintf(stderr, "LLVM-C selftest: object file is missing or empty\n");
        return 1;
    }

    std::printf("LLVM-C selftest OK (%s, %llu bytes)\n", quote(objPath).c_str(),
                static_cast<unsigned long long>(size));
    return 0;
}

} // namespace nlang
