// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Parser {
Slice<Str> remove_leading_newlines(Slice<Str> comments) {
    int i = 0;
    while (i < len(comments) && Strings::trim_left(comments[i], "\r\n") == "") i++;
    return comments.from(i);
}

Str trim_end(Str s) { return Strings::trim_right_func(s, StringUtil::is_white_space_like); }

Slice<Str> remove_trailing_whitespace(Slice<Str> comments) {
    auto end = len(comments);
    for (auto i = len(comments) - 1; i >= 0; --i) {
        if (auto trimmed = trim_end(comments[i]); trimmed == "") {
            end = i;
        } else {
            comments[i] = trimmed;
            break;
        }
    }
    return comments.to(end);
}

bool is_jsdoc_link_tag(Str kind) { return kind == "link" || kind == "linkcode" || kind == "linkplain"; }

bool is_object_or_object_array_type_reference(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindObjectKeyword: return true;
        case Ast::KindArrayType:
            return is_object_or_object_array_type_reference(node->as_array_type_node()->element_type);
        default: {
            if (Ast::is_type_reference_node(node)) {
                auto ref = node->as_type_reference_node();
                return Ast::is_identifier(ref->type_name) && ref->type_name->text() == "Object"
                    && !ref->Ast::NodeWithTypeArgumentsBase::type_arguments;
            }
            return false;
        }
    }
}

bool texts_equal(Ast::Node* a, Ast::Node* b) {
    while (!Ast::is_identifier(a) || !Ast::is_identifier(b)) {
        if (!Ast::is_identifier(a) && !Ast::is_identifier(b)
            && a->as_qualified_name()->right->text() == b->as_qualified_name()->right->text()) {
            a = a->as_qualified_name()->left;
            b = b->as_qualified_name()->left;
        } else {
            return false;
        }
    }
    return a->text() == b->text();
}

enum { StartsOperand = 1, StartsPlainType = 2, EndsExpression = 4 };

static constexpr auto token_uses = [] {
    struct {
        u8 of[Ast::KindCount] = {};
    } t;
    for (auto k : {Ast::KindIdentifier, Ast::KindStringLiteral, Ast::KindNumericLiteral, Ast::KindThisKeyword,
                   Ast::KindNullKeyword, Ast::KindTrueKeyword, Ast::KindFalseKeyword})
        t.of[k] |= StartsOperand;
    for (auto k : {Ast::KindIdentifier, Ast::KindStringLiteral, Ast::KindNullKeyword, Ast::KindTrueKeyword,
                   Ast::KindFalseKeyword, Ast::KindAnyKeyword, Ast::KindUnknownKeyword, Ast::KindStringKeyword,
                   Ast::KindNumberKeyword, Ast::KindBooleanKeyword, Ast::KindUndefinedKeyword, Ast::KindNeverKeyword,
                   Ast::KindVoidKeyword, Ast::KindObjectKeyword})
        t.of[k] |= StartsPlainType;
    for (auto k : {Ast::KindCommaToken, Ast::KindSemicolonToken, Ast::KindColonToken, Ast::KindCloseParenToken,
                   Ast::KindCloseBracketToken, Ast::KindCloseBraceToken, Ast::KindEndOfFile})
        t.of[k] |= EndsExpression;
    return t;
}();

bool is_missing_node_list(Ast::NodeList* list) { return list && list->nodes.begin() == missing_list_nodes.begin(); }

bool is_double_quoted_string(Ast::Node* node) {
    return Ast::is_string_literal(node) && !(node->as_string_literal()->token_flags & Ast::TokenFlagsSingleQuote);
}

Ast::Node* find_commonjs_module_indicator(Ast::Node* node) {
    Ast::Node* found{};
    auto visit = [&](this auto& visit, Ast::Node* n) -> bool {
        if (is_commonjs_module_indicator(n)) {
            found = n;
            return true;
        }
        return n->for_each_child(visit);
    };
    visit(node);
    return found;
}

bool is_commonjs_module_indicator(Ast::Node* node) {
    if (is_any<Ast::JSDeclarationKindModuleExports, Ast::JSDeclarationKindExportsProperty,
               Ast::JSDeclarationKindObjectDefinePropertyExports>(Ast::get_assignment_declaration_kind(node)))
        return true;
    return Ast::is_require_call(node, false);
}

bool is_export_modifier(Ast::Node* modifier) { return modifier->kind == Ast::KindExportKeyword; }

bool is_type_heritage_clause(bool is_interface, Ast::Kind token) {
    return is_interface && token == Ast::KindExtendsKeyword || !is_interface && token == Ast::KindImplementsKeyword;
}

bool is_valid_heritage_type_reference_expression(Ast::Node* node) {
    if (Ast::is_identifier(node)) return Ast::node_is_present(node);
    return Ast::is_property_access_expression(node) && !Ast::is_optional_chain(node)
        && Ast::node_is_present(node->name()) && is_valid_heritage_type_reference_expression(node->expression());
}

bool modifier_list_has_async(Ast::ModifierList* modifiers) {
    return modifiers && (modifiers->modifier_flags & Ast::ModifierFlagsAsync);
}

Str get_space_suggestion(Str expression_text) {
    for (auto keyword : viable_keyword_suggestions)
        if (len(expression_text) > len(keyword) + 2 && Strings::has_prefix(expression_text, keyword))
            return keyword + " " + expression_text.from(len(keyword));
    return "";
}

bool is_contextual_type_prefix_keyword(Ast::Kind token) {
    return is_any<Ast::KindKeyOfKeyword, Ast::KindUniqueKeyword, Ast::KindReadonlyKeyword, Ast::KindInferKeyword>(
        token);
}

bool type_has_arrow_function_blocking_parse_error(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindTypeReference: return Ast::node_is_missing(node->as_type_reference_node()->type_name);
        case Ast::KindFunctionType:
        case Ast::KindConstructorType:
            return is_missing_node_list(node->function_like_data()->parameters)
                || type_has_arrow_function_blocking_parse_error(node->type());
        case Ast::KindParenthesizedType: return type_has_arrow_function_blocking_parse_error(node->type());
    }
    return false;
}

bool should_consume_binary_operator(Ast::Kind operator_, Ast::OperatorPrecedence operator_precedence,
                                    Ast::OperatorPrecedence current_precedence) {
    if (operator_precedence > current_precedence) return true;
    return operator_precedence == current_precedence && operator_ == Ast::KindAsteriskAsteriskToken;
}

bool is_reserved_word(Ast::Kind token) {
    return Ast::KindFirstReservedWord <= token && token <= Ast::KindLastReservedWord;
}

Slice<Ast::Diagnostic*> attach_file_to_diagnostics(Slice<Ast::Diagnostic*> diagnostics, Ast::SourceFile* file) {
    for (auto d : diagnostics) {
        d->set_file(file);
        for (auto r : d->related_information()) r->set_file(file);
    }
    return diagnostics;
}

Slice<Ast::Pragma> get_comment_pragmas(Ast::NodeFactory* f, Str source_text) {
    Slice<Ast::Pragma> pragmas{};
    Scanner::get_leading_comment_ranges(f, source_text, 0)([&](Ast::CommentRange comment_range) -> bool {
        auto comment = source_text.sub(comment_range.pos(), comment_range.end());
        pragmas.push_all(extract_pragmas(comment_range, comment));
        return true;
    });
    return pragmas;
}

Slice<Ast::Pragma> extract_pragmas(Ast::CommentRange comment_range, Str text) {
    if (comment_range.kind == Ast::KindSingleLineCommentTrivia) {
        int pos = 2;
        auto triple_slash = match(text, pos, "/");
        if (triple_slash) pos++;
        pos = skip_blanks(text, pos);
        if (triple_slash && match(text, pos, "<")) {
            if (extract_name(text, pos + 1) != "reference") return nullptr;
            pos += 10;
            auto args = make_map<Str, Ast::PragmaArgument>();
            while (true) {
                pos = skip_blanks(text, pos);
                if (match(text, pos, "/>")) break;
                auto arg_name = extract_name(text, pos);
                if (arg_name == "") break;
                pos = skip_blanks(text, pos + len(arg_name));
                if (!match(text, pos, "=")) break;
                pos = skip_blanks(text, pos + 1);
                auto [value, ok] = extract_quoted_string(text, pos);
                if (!ok) break;
                args.set(arg_name, init<Ast::PragmaArgument>([&](Ast::PragmaArgument& o_) {
                             o_.name = arg_name;
                             o_.value = value;
                             static_cast<Core::TextRange&>(o_) = Core::new_text_range(
                                 comment_range.pos() + pos + 1, comment_range.pos() + pos + 1 + len(value));
                         }));
                pos += len(value) + 2;
            }
            return slice_of<Ast::Pragma>(init<Ast::Pragma>([&](Ast::Pragma& o_) {
                static_cast<Ast::CommentRange&>(o_) = comment_range;
                o_.name = "reference";
                o_.args = args;
            }));
        }
        if (match(text, pos, "@")) {
            ++pos;
            auto pragma_name = extract_name(text, pos);
            if (!(pragma_name == "ts-check" || pragma_name == "ts-nocheck")) return nullptr;
            return slice_of<Ast::Pragma>(init<Ast::Pragma>([&](Ast::Pragma& o_) {
                static_cast<Ast::CommentRange&>(o_) = comment_range;
                o_.name = pragma_name;
            }));
        }
    }
    if (comment_range.kind == Ast::KindMultiLineCommentTrivia) {
        text = Strings::trim_suffix(text, "*/");
        int pos = 2;
        Slice<Ast::Pragma> pragmas{};
        while (true) {
            if (pos = skip_to(text, pos, "@"); pos < 0) break;
            auto name_pos = pos + 1;
            auto name_end = skip_non_blanks(text, name_pos);
            if (name_end == name_pos) {
                ++pos;
                continue;
            }
            auto line_end = line_end_pos(text, pos);
            auto pragma_name = Strings::to_lower(text.sub(name_pos, name_end));
            if (pragma_name == "jsx" || pragma_name == "jsxfrag" || pragma_name == "jsximportsource"
                || pragma_name == "jsxruntime") {
                auto start = skip_blanks(text, name_end);
                if (auto arg_end = skip_non_blanks(text, start); arg_end != start) {
                    auto args = make_map<Str, Ast::PragmaArgument>(1);
                    args.set("factory", init<Ast::PragmaArgument>([&](Ast::PragmaArgument& o_) {
                                 o_.name = "factory";
                                 o_.value = text.sub(start, arg_end);
                                 static_cast<Core::TextRange&>(o_) =
                                     Core::new_text_range(comment_range.pos() + start, comment_range.pos() + arg_end);
                             }));
                    pragmas.push(init<Ast::Pragma>([&](Ast::Pragma& o_) {
                        static_cast<Ast::CommentRange&>(o_) = comment_range;
                        o_.name = pragma_name;
                        o_.args = args;
                    }));
                }
            }
            pos = line_end;
        }
        return pragmas;
    }
    return nullptr;
}

bool match(Str text, int pos, Str s) { return Strings::has_prefix(text.from(pos), s); }

int skip_blanks(Str text, int pos) {
    while (pos < len(text) && (text[pos] == ' ' || text[pos] == '\t')) pos++;
    return pos;
}

int skip_non_blanks(Str text, int pos) {
    while (pos < len(text) && (text[pos] != ' ' && text[pos] != '\t' && text[pos] != '\r' && text[pos] != '\n')) pos++;
    return pos;
}

int skip_to(Str text, int pos, Str s) {
    if (pos >= len(text)) return -1;
    auto i = Strings::index(text.from(pos), s);
    if (i < 0) return -1;
    return pos + i;
}

int line_end_pos(Str text, int pos) {
    while (pos < len(text)) {
        auto [ch, size] = Utf8::decode_rune_in_string(text.from(pos));
        if (StringUtil::is_line_break(ch)) return pos;
        pos += size;
    }
    return len(text);
}

Str extract_name(Str text, int pos) {
    auto start = pos;
    while (pos < len(text)
           && (text[pos] >= 'A' && text[pos] <= 'Z' || text[pos] >= 'a' && text[pos] <= 'z' || text[pos] == '-'))
        ++pos;
    return Strings::to_lower(text.sub(start, pos));
}

Tup2<Str, bool> extract_quoted_string(Str text, int pos) {
    if (pos == len(text)) return {"", false};
    auto quote = text[pos];
    if (quote != '\'' && quote != '"') return {"", false};
    ++pos;
    auto start = pos;
    while (pos < len(text) && text[pos] != quote) pos++;
    if (pos == len(text)) return {"", false};
    return {text.sub(start, pos), true};
}

bool is_same_entity_name(Ast::Node* expression, Ast::Node* name) {
    if (Ast::is_identifier(expression) && Ast::is_identifier(name)) {
        return expression->text() == name->text();
    } else if (Ast::is_property_access_expression(expression) && Ast::is_qualified_name(name)) {
        return expression->name()->text() == name->as_qualified_name()->right->text()
            && is_same_entity_name(expression->expression(), name->as_qualified_name()->left);
    }
    return false;
}

Tup2<Ast::ParameterDeclaration*, bool> find_matching_parameter(Ast::Node* fun,
                                                               Ast::JSDocParameterOrPropertyTag* parameter_tag,
                                                               Ast::Node* js_doc) {
    int tag_index = -1;
    int param_count = -1;
    for (auto tag : js_doc->as_jsdoc()->tags->nodes) {
        if (tag->kind == Ast::KindJSDocParameterTag) {
            ++param_count;
            if (tag->as_jsdoc_parameter_or_property_tag() == parameter_tag) {
                tag_index = param_count;
                break;
            }
        }
    }
    for (auto [parameter_index, parameter] : enumerate(fun->parameters())) {
        if (parameter->name()->kind == Ast::KindIdentifier) {
            if (parameter_tag->name()->kind == Ast::KindIdentifier
                && (parameter->name()->text() == parameter_tag->name()->text()
                    || parameter_index == tag_index && len(parameter_tag->name()->text()) == 0)) {
                return {parameter->as_parameter_declaration(), true};
            }
        } else if (parameter_index == tag_index) {
            return {parameter->as_parameter_declaration(), true};
        }
    }
    return {nullptr, false};
}

Ast::Node* skip_satisfies_expressions(Ast::Node* node) {
    while (node && node->kind == Ast::KindSatisfiesExpression) node = node->expression();
    return node;
}

Ast::Node* get_function_like_host(Ast::Node* host) {
    auto fun = host;
    switch (host->kind) {
        case Ast::KindVariableStatement:
            if (auto nodes = host->as_variable_statement()
                                 ->declaration_list->as_variable_declaration_list()
                                 ->declarations->nodes;
                len(nodes) != 0)
                fun = nodes[0]->initializer();
            break;
        case Ast::KindPropertyAssignment:
        case Ast::KindPropertyDeclaration: fun = host->initializer(); break;
        case Ast::KindExportAssignment:
        case Ast::KindReturnStatement: fun = host->expression(); break;
        case Ast::KindExpressionStatement: fun = Ast::get_right_most_assigned_expression(host->expression()); break;
    }
    fun = skip_satisfies_expressions(fun);
    if (Ast::is_function_like(fun)) return fun;
    return nullptr;
}

Ast::ClassLikeBase* get_class_like_data(Ast::Node* parent) {
    switch (parent->kind) {
        case Ast::KindClassDeclaration: return parent->as_class_declaration();
        case Ast::KindClassExpression: return parent->as_class_expression();
    }
    return nullptr;
}

}
