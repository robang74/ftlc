// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Parser {
struct JSDocInfo {
    Ast::Node* parent{};
    Slice<Ast::Node*> js_docs{};
};

struct ParserState {
    Scanner::ScannerState scanner_state{};
    Ast::NodeFlags context_flags{};
    int diagnostics_len{};
    int js_diagnostics_len{};
    int jsdoc_infos_len{};
    bool statement_has_await_identifier{};
    bool has_parse_error{};
    Ast::Node* common_js_module_indicator{};
    bool jsdoc_has_commonjs_construct{};
};

using Scanner::token_is_identifier_or_keyword;
template <auto f> constexpr auto call = [](Parser* p) { return (p->*f)(); };
void collect_module_references(Ast::SourceFile* file, Ast::Node* node, bool in_ambient_module);
Slice<Ast::Node*> parse_jsdoc_for_node(Ast::SourceFile* source_file, Ast::Node* node);
Slice<Str> remove_leading_newlines(Slice<Str> comments);
Slice<Str> remove_trailing_whitespace(Slice<Str> comments);
bool is_jsdoc_link_tag(Str kind);
Parser* new_parser();
Parser* get_parser();
void put_parser(Parser* p);
bool is_double_quoted_string(Ast::Node* node);
Ast::Node* find_commonjs_module_indicator(Ast::Node* node);
bool is_commonjs_module_indicator(Ast::Node* node);
bool is_declare_modifier(Ast::Node* modifier);
bool is_export_modifier(Ast::Node* modifier);
bool is_type_heritage_clause(bool is_interface, Ast::Kind token);
bool is_valid_heritage_type_reference_expression(Ast::Node* node);
bool modifier_list_has_async(Ast::ModifierList* modifiers);
Str get_space_suggestion(Str expression_text);
bool type_has_arrow_function_blocking_parse_error(Ast::Node* node);
bool is_reserved_word(Ast::Kind token);
Slice<Ast::Diagnostic*> attach_file_to_diagnostics(Slice<Ast::Diagnostic*> diagnostics, Ast::SourceFile* file);
Slice<Ast::Pragma> get_comment_pragmas(Ast::NodeFactory* f, Str source_text);
Slice<Ast::Pragma> extract_pragmas(Ast::CommentRange comment_range, Str text);
bool match(Str text, int pos, Str s);
int skip_blanks(Str text, int pos);
int skip_non_blanks(Str text, int pos);
int skip_to(Str text, int pos, Str s);
int line_end_pos(Str text, int pos);
Str extract_name(Str text, int pos);
Tup2<Str, bool> extract_quoted_string(Str text, int pos);
bool is_same_entity_name(Ast::Node* expression, Ast::Node* name);
Tup2<Ast::ParameterDeclaration*, bool> find_matching_parameter(Ast::Node* fun,
                                                               Ast::JSDocParameterOrPropertyTag* parameter_tag,
                                                               Ast::Node* js_doc);
Ast::Node* get_function_like_host(Ast::Node* host);
Ast::ClassLikeBase* get_class_like_data(Ast::Node* parent);

}
