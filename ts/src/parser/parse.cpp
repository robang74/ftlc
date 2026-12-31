// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Parser {
Slice<Ast::Node*> parse_jsdoc_for_node(Ast::SourceFile* source_file, Ast::Node* node) {
    auto p = get_parser();
    auto taken = p;
    Defer give_back([&] { put_parser(taken); });
    p->initialize_state(source_file->parse_options(), source_file->text(), source_file->script_kind);
    auto ranges = get_jsdoc_comment_ranges(&p->factory, nullptr, node, source_file->text());
    if (len(ranges) == 0) return nullptr;
    return p->parse_jsdoc_comments(node, ranges);
}

Parser* new_parser() { return create<Parser>(); }

Parser* get_parser() { return as<Parser*>(parser_pool.get()); }

void put_parser(Parser* p) {
    *p = Parser{.scanner = p->scanner};
    parser_pool.put(Any(p));
}

Ast::SourceFile* parse_source_file(Ast::SourceFileParseOptions opts, Str source_text, Core::ScriptKind script_kind) {
    if (opts.lazy && Skim::has_odd_lines(source_text)) opts.lazy = false;
    if (opts.lazy && source_text.p[source_text.n])
        source_text = (source_text + Str("\0")).to(source_text.n);
    auto p = get_parser();
    auto taken = p;
    Defer give_back([&] { put_parser(taken); });
    p->initialize_state(opts, source_text, script_kind);
    p->next_token();
    if (p->script_kind == Core::ScriptKindJSON) return p->parse_json_text();
    Ast::building = true;
    Defer not_building([] { Ast::building = false; });
    return p->parse_source_file_worker();
}

Ast::Node* parse_isolated_entity_name(Str text) {
    auto p = get_parser();
    auto taken = p;
    Defer give_back([&] { put_parser(taken); });
    p->initialize_state(Ast::SourceFileParseOptions{}, text, Core::ScriptKindJS);
    p->next_token();
    auto entity_name = p->parse_entity_name(true, false, nullptr);
    return p->token == Ast::KindEndOfFile && len(p->diagnostics) == 0 ? entity_name : nullptr;
}

template <Ast::Kind operator_, Ast::Node* (Parser::*parse_constituent_type)()>
Ast::Node* Parser::parse_union_or_intersection_type() {
    auto pos = node_pos();
    auto type_node = token == operator_ ? nullptr : (this->*parse_constituent_type)();
    if (token != operator_) return type_node;
    return parse_union_or_intersection_type_rest(
        operator_, [](Parser* p) -> Ast::Node* { return (p->*parse_constituent_type)(); }, type_node, pos);
}

}
