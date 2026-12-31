// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

namespace Checker {
static bool claim(Ast::Node* node) {
    auto old = __atomic_fetch_or(reinterpret_cast<u32*>(&node->flags), u32(Ast::NodeFlagsClaimed), __ATOMIC_RELAXED);
    return !(old & Ast::NodeFlagsClaimed);
}

static bool is_claimed(Ast::Node* node) {
    return __atomic_load_n(reinterpret_cast<u32*>(&node->flags), __ATOMIC_RELAXED) & u32(Ast::NodeFlagsClaimed);
}

static bool is_listed(Ast::Node* node) {
    switch (node->parent->kind) {
        case Ast::KindSourceFile:
        case Ast::KindModuleBlock:
        case Ast::KindBlock:
        case Ast::KindCaseClause:
        case Ast::KindDefaultClause: return true;
        case Ast::KindClassDeclaration:
        case Ast::KindClassExpression: return Ast::is_class_element(node);
        default: return false;
    }
}

}
