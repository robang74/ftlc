#include "lzcc/compile.h"

#include <cstddef>
#include <cstdio>
#include <string>

namespace {
void diagnostic(const char* data, std::size_t size, void* user) {
    static_cast<std::string*>(user)->append(data, size);
}
}

int main() {
    if (lzcc_compile_v3_abi_version() != LZCC_COMPILE_V3_ABI_VERSION) {
        std::fprintf(stderr, "unexpected compiler-library ABI v3 version\n");
        return 1;
    }

    const char* exports[] = {"jit_answer"};
    lzcc_compile_request_v3 request{};
    request.base.optimization = "-O2";
    request.base.exports = exports;
    request.base.export_count = 1;
    request.source_text = "extern \"C\" int jit_answer(void) { return 42; }\n";
    request.source_name = "jit_answer.cpp";

    std::string diagnostics;
    lzcc_compile_callbacks callbacks{};
    callbacks.diagnostic = diagnostic;
    callbacks.user = &diagnostics;

    lzcc_jit_image* image = nullptr;
    int status = lzcc_jit_compile(&request, nullptr, nullptr, &callbacks, &image);
    if (status != 0 || !image) {
        std::fprintf(stderr, "lzcc_jit_compile failed (%d):\n%s", status, diagnostics.c_str());
        if (image) lzcc_jit_destroy(image);
        return 2;
    }

    using Answer = int (*)(void);
    auto answer = reinterpret_cast<Answer>(lzcc_jit_lookup(image, "jit_answer"));
    if (!answer) {
        std::fprintf(stderr, "JIT export jit_answer was not found\n");
        lzcc_jit_destroy(image);
        return 3;
    }
    const int value = answer();
    const int destroy_status = lzcc_jit_destroy(image);
    if (value != 42 || destroy_status != 0) {
        std::fprintf(stderr, "JIT module returned %d (expected 42), destroy status %d\n", value, destroy_status);
        return 4;
    }

    std::puts("jit module: compile/lookup/call/destroy passed");
    return 0;
}
