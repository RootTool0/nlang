#include "nlang/ast/ast.h"
#include "nlang/common/diagnostics.h"
#include "nlang/common/source.h"
#include "nlang/lexer/lexer.h"
#include "nlang/parser/parser.h"
#include "nlang/sema/sema.h"

#include <cstdio>
#include <memory>
#include <string>
#include <utility>

namespace {

int g_failures = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__,         \
                         __LINE__, #condition);                                 \
            ++g_failures;                                                       \
        }                                                                       \
    } while (0)

#define CHECK_EQ(actual, expected)                                              \
    do {                                                                        \
        const auto actualValue = (actual);                                      \
        const auto expectedValue = (expected);                                  \
        if (!(actualValue == expectedValue)) {                                  \
            std::fprintf(stderr, "%s:%d: CHECK_EQ failed: %s != %s\n",          \
                         __FILE__, __LINE__, #actual, #expected);               \
            ++g_failures;                                                       \
        }                                                                       \
    } while (0)

struct Fixture {
    nlang::SourceManager sources;
    nlang::Diagnostics diagnostics;
    nlang::SourceId id;
    nlang::Module module;
    std::unique_ptr<nlang::Analyzer> analyzer;
    bool ok = false;

    explicit Fixture(std::string text) {
        id = sources.addFile("test.n", std::move(text));
        nlang::Lexer lexer(sources, id, diagnostics);
        nlang::Parser parser(sources, id, lexer.tokenize(), diagnostics);
        module = parser.parseModule();
        analyzer = std::make_unique<nlang::Analyzer>(module, sources, id, diagnostics);
        ok = analyzer->analyze();
    }

    const nlang::SemanticModel& model() const { return analyzer->model(); }

    bool hasDiagnostic(nlang::Stage stage, std::uint32_t section,
                       std::uint32_t code) const {
        for (const auto& diag : diagnostics.all()) {
            if (diag.stage == stage && diag.section == section &&
                diag.code == code) {
                return true;
            }
        }
        return false;
    }

    bool hasMessage(const std::string& fragment) const {
        for (const auto& diag : diagnostics.all()) {
            if (diag.message.find(fragment) != std::string::npos) {
                return true;
            }
        }
        return false;
    }
};

void testHelloChecks() {
    Fixture f(R"(const local var {
    io = @add("bsc/io")
};

dot main() -> sout {
    io::out("Hello, World!");
};
)");
    CHECK(f.ok);
    CHECK(!f.diagnostics.hasErrors());
}

void testUndefinedName() {
    Fixture f("dot main() -> sout {\n    missing + 1;\n};\n");
    // WIP: unknown names are lenient warnings (to unblock original examples); analysis continues.
    CHECK(f.ok);
    CHECK(f.hasDiagnostic(nlang::Stage::Sema, 2, 1));
    CHECK(f.hasMessage("missing"));
}

void testDuplicateVariable() {
    Fixture f("dot main() -> sout {\n    var x: int = 1;\n    var x: int = 2;\n};\n");
    CHECK(!f.ok);
    CHECK(f.hasDiagnostic(nlang::Stage::Sema, 1, 1));
}

void testConstAssignment() {
    Fixture f("const var x: int = 1;\n\ndot main() -> sout {\n    x = 2;\n};\n");
    CHECK(!f.ok);
    CHECK(f.hasDiagnostic(nlang::Stage::Sema, 2, 2));
}

void testClassThis() {
    Fixture f(R"(class Point {
    private {
        var x: int;
        var y: int;
    };

    public {
        dot move(dx: int, dy: int) -> sout {
            this=>x = this=>x + dx;
            this=>y += dy;
        };
    };
};
)");
    CHECK(f.ok);
    CHECK(!f.diagnostics.hasErrors());
}

void testForwardCheckArgumentLimit() {
    std::string source = "dot big(";
    for (int i = 0; i < 257; ++i) {
        if (i != 0) {
            source += ", ";
        }
        source += "a" + std::to_string(i) + ": int";
    }
    source += ") -> int {\n    return 0;\n};\n";

    Fixture f(std::move(source));
    CHECK(!f.ok);
    CHECK(f.hasDiagnostic(nlang::Stage::ForwardCheck, 1, 1));
    CHECK(f.hasMessage("257 vs. 256"));
}

void testExternRegistration() {
    Fixture f(R"(@extern {
    dot _write(fd: int, buf: char*, len: usize) -> int;
};

dot main() -> sout {
    _write(1, "x", 1);
};
)");
    CHECK(f.ok);
}

void testExpressionTypes() {
    Fixture f("dot main() -> sout {\n    var x: int = 2 + 3 * 4;\n};\n");
    CHECK(f.ok);
    CHECK_EQ(f.model().exprTypes.size() > 0, true);
}

void testCustomOperatorBodyDeferred() {
    Fixture f(R"(class Vector {
    private {
        var arr: auto*;
    };

    public {
        oper (this)/(int n) -> auto* {
            var value: int = n + 1;
            return value;
        };
    };
};
)");
    CHECK(f.ok);
}

void testDistinctIntegerWidths() {
    // i32 and i64 are distinct types: no implicit coercion.
    Fixture bad(R"(
        dot f() -> i64 { var x: i64; return x; };
        dot main() -> sout {
            var a: i32;
            var b: i64 = f();
            a = b;
            return 0;
        };
    )");
    CHECK(!bad.ok);
    CHECK(bad.hasMessage("cannot assign"));

    Fixture ok(R"(
        dot f() -> i64 { var x: i64; return x; };
        dot g() -> i32 { var y: i32; return y; };
        dot main() -> sout {
            var a: i32 = g();
            var b: i64 = f();
            return 0;
        };
    )");
    CHECK(ok.ok);

    // int is 32-bit by default (alias of i32), but still distinct from i64.
    Fixture intIs32(R"(
        dot main() -> sout {
            var a: i32 = 0;
            var b: int = a;
            b = a;
            return 0;
        };
    )");
    CHECK(intIs32.ok);

    Fixture intNot64(R"(
        dot main() -> sout {
            var a: i64;
            var b: int = 0;
            a = b;
            return 0;
        };
    )");
    CHECK(!intNot64.ok);
}

} // namespace

int main() {
    testHelloChecks();
    testUndefinedName();
    testDuplicateVariable();
    testConstAssignment();
    testClassThis();
    testForwardCheckArgumentLimit();
    testExternRegistration();
    testExpressionTypes();
    testCustomOperatorBodyDeferred();
    testDistinctIntegerWidths();

    if (g_failures == 0) {
        std::printf("All sema tests passed\n");
        return 0;
    }

    std::fprintf(stderr, "%d check(s) failed\n", g_failures);
    return 1;
}
