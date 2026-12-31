// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Printer {
struct EmitContext {
    P<Ast::NodeFactory> factory{};
    HashMap<Ast::Node*, Ast::Node*> original_{};
    HashMap<Ast::Node*, Ast::NodeList*> display{};
    Collections::Set<Ast::Node*> verbatim{};
    void set_original(Ast::Node* node, Ast::Node* original, bool allow_overwrite = false);
    Ast::Node* original(Ast::Node* node) { return original_[node]; }
    Ast::Node* most_original(Ast::Node* node);
};

struct SymbolAccessibilityResult {
    SymbolAccessibility accessibility{};
    Slice<Ast::Node*> aliases_to_make_visible{};
    Str error_symbol_name{};
    Ast::Node* error_node{};
    Str error_module_name{};
};

}
