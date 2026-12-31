// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

namespace Emit {
Str declarations_of(Checker::Checker* c, Ast::SourceFile* file);

struct Written {
    std::mutex mu;
    Slice<Str> files, problems;
    Slice<Ast::Diagnostic*> diagnostics;
    bool is_incomplete = false;
};

using WriteFile = Func<bool(TsPath::RootedFilePath, Str)>;
void write_files(Compiler::Program* program, WriteFile to_disk, Written& written);

}
