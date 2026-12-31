// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

namespace Emit {
struct Declarations : SourceEdits {
    Checker::Checker* c;
    ::Declarations::DeclarationChecker& checker;
    ::Declarations::Findings& found;
    Declarations(Checker::Checker* c, Ast::SourceFile* file, ::Declarations::DeclarationChecker& checker)
        : SourceEdits(file), c(c), checker(checker), found(*checker.findings) {}
    void write(Output& out);
    bool is_kept(Ast::Node* n);
    bool has_base(Ast::Node* n);
    bool drops_exports = false;
    bool drops_comments = false;
    int modifiers(Ast::Node* n, u32 dropped);
    void statements(Ast::NodeList* list, Ast::Node* container);
    void statement(Ast::Node* n);
    Slice<Str> imported_names(Ast::Node* clause);
    void imports(Ast::Node* n);
    Pieces from_comment(Ast::Node* n);
    Pieces signature(Ast::Node* f);
    void variables(Ast::Node* n);
    void variable(Ast::Node* n, Pieces& all);
    void enumeration(Ast::Node* n);
    void heritage(Ast::Node* n);
    void members(Ast::Node* n);
    void member(Ast::Node* n);
    void parameter(Ast::Node* n);
    void pattern(Ast::Node* name);
    int type(Ast::Node* n, int at);
    Pieces type_parameters(Ast::Node* n);
    void type_parameters(Ast::Node* n, int at) {
        auto all = type_parameters(n);
        if (len(all) && !is_written(n->type_parameters()[0])) after(at, all);
    }
    Str expandos(Ast::Node* n, Str name);
    Str default_name(Ast::Node* e);
    void export_assignment(Ast::Node* n);
    void visit(Ast::Node* n);
};

}
