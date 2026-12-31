// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
struct ConditionNames {
    Checker* c;
    u64 roots = 0, all = 0;
    bool unknown = false;
    void any() { roots = all = ~u64(0); }
    void name(u64 bit, bool root) { roots |= root ? bit : 0, all |= bit; }
    void read(Ast::Node* n, int level) {
        switch (n->kind) {
            case Ast::KindThisKeyword: return name(Ast::name_bit(1), true);
            case Ast::KindIdentifier: {
                auto links = c->symbol_node_links.try_get(n);
                if (!links || !links->resolved_symbol) {
                    unknown = true;
                    return;
                }
                name(Ast::name_bit(n->as_identifier()->text.a->h), true);
                if (!c->is_constant_variable(links->resolved_symbol)) return;
                auto declaration =
                    links->resolved_symbol
                        ->value_declaration();
                while (Ast::is_binding_element(declaration)) declaration = declaration->parent->parent;
                if (level == 5) return any();
                if (Ast::is_variable_declaration(declaration) && declaration->initializer())
                    read(declaration->initializer(), level + 1);
                return;
            }
            case Ast::KindPropertyAccessExpression:
                if (!Ast::is_identifier(n->name())) return any();
                name(Ast::name_bit(n->name()->as_identifier()->text.a->h), false);
                return read(n->expression(), level);
            case Ast::KindParenthesizedExpression:
            case Ast::KindNonNullExpression:
            case Ast::KindSatisfiesExpression:
            case Ast::KindTypeOfExpression: return read(n->expression(), level);
            case Ast::KindPrefixUnaryExpression: return read(n->as_prefix_unary_expression()->operand, level);
            case Ast::KindCallExpression:
                all = ~u64(0);
                read(n->expression(), level);
                for (auto argument : n->arguments()) read(argument, level);
                return;
            case Ast::KindBinaryExpression:
                if (Ast::is_logical_or_coalescing_binary_expression(n)) return any();
                if (n->as_binary_expression()->operator_token->kind == Ast::KindInKeyword) all = ~u64(0);
                read(n->as_binary_expression()->left, level);
                return read(n->as_binary_expression()->right, level);
            case Ast::KindStringLiteral:
            case Ast::KindNoSubstitutionTemplateLiteral:
            case Ast::KindNumericLiteral:
            case Ast::KindTrueKeyword:
            case Ast::KindFalseKeyword:
            case Ast::KindNullKeyword:
            case Ast::KindArrowFunction:
            case Ast::KindFunctionExpression:
            case Ast::KindObjectLiteralExpression:
            case Ast::KindArrayLiteralExpression:
            case Ast::KindNewExpression:
            case Ast::KindAwaitExpression:
            case Ast::KindRegularExpressionLiteral: return;
            default: return any();
        }
    }
};

bool Checker::can_narrow(FlowState* f, Ast::FlowNode* condition) {
    auto all =
        __atomic_load_n(&condition->own, __ATOMIC_ACQUIRE);
    if (!all) {
        ConditionNames names{this};
        names.read(condition->node, 0);
        if (names.unknown) return true;
        condition->names = names.roots;
        all = names.all | Ast::name_bit(0);
        __atomic_store_n(&condition->own, all, __ATOMIC_RELEASE);
    }
    return (condition->names & f->root) && ((all & f->names) == f->names || f->names == ~u64(0))
        || f->declared_type == auto_type || f->declared_type == auto_array_type;
}

}
