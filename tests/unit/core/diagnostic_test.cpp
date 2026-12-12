#include <gtest/gtest.h>

#include "compiler/settings.h"
#include "core/diagnostic.h"

TEST(Diagnostic, FormatsFileLineColumnSeverityAndMessage) {
    const lilac::Diagnostic diag{
        lilac::Severity::Error,
        {"x.llc", 2, 5},
        "boom",
    };

    EXPECT_EQ(diag.to_string(), "x.llc:2:5: error: boom");
}

TEST(SourceLocation, DefaultsToOneOne) {
    const lilac::SourceLocation location;
    EXPECT_EQ(location.line, 1u);
    EXPECT_EQ(location.column, 1u);
    EXPECT_TRUE(location.file.empty());
}

TEST(CompilerOptions, Defaults) {
    const lilac::CompilerOptions options;
    EXPECT_EQ(options.output, std::filesystem::path{"a.out"});
    EXPECT_EQ(options.optimization_level, 0u);
    EXPECT_EQ(options.emit, lilac::EmitKind::Executable);
    EXPECT_FALSE(options.debug);
    EXPECT_TRUE(options.verify);
}
