// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Scanner {
struct GroupNameReference {
    int pos{};
    int end{};
    Str name{};
};

struct DecimalEscapeValue {
    int pos{};
    int end{};
    int value{};
};

struct KeywordEntry {
    Str text{};
    Ast::Kind kind{};
};

struct ScannerState {
    int pos{};
    int full_start_pos{};
    int token_start_{};
    Ast::Kind token_{};
    Str token_value_{};
    Ast::TokenFlags token_flags_{};
    Slice<Ast::CommentDirective> comment_directives_{};
    int skip_jsdoc_leading_asterisks{};
};

struct Scanner : ScannerState {
    Str text{};
    int end{};
    Core::LanguageVariant language_variant{};
    Core::ScriptTarget script_target{};
    ErrorCallback on_error{};
    bool skip_trivia{};
    void check_regular_expression_flag_availability(RegularExpressionFlags flag, int pos, int size);
    void reset();
    Ast::Kind token() { return token_; }
    Ast::TokenFlags token_flags() { return token_flags_; }
    int token_full_start() { return full_start_pos; }
    int token_start() { return token_start_; }
    int token_end() { return pos; }
    Str token_text();
    Str token_value() { return token_value_; }
    Core::TextRange token_range();
    Slice<Ast::CommentDirective> comment_directives() { return comment_directives_; }
    ScannerState mark();
    void rewind(ScannerState state);
    void reset_pos(int pos);
    void reset_token_state(int pos);
    void set_skip_jsdoc_leading_asterisks(bool skip);
    void set_skip_trivia(bool skip);
    bool has_unicode_escape();
    bool has_extended_unicode_escape();
    bool has_preceding_line_break();
    bool has_preceding_jsdoc_comment();
    bool has_preceding_jsdoc_leading_asterisks();
    bool has_preceding_jsdoc_with_see_or_link();
    void scan_jsdoc_comment_for_tags(Str comment_text);
    void set_text(Str text);
    void set_on_error(ErrorCallback error_callback);
    void set_language_variant(Core::LanguageVariant language_variant);
    void set_script_target(Core::ScriptTarget script_target);
    Core::ScriptTarget language_version();
    void error(Diagnostics::Message* diagnostic);
    COLD void error_at(Diagnostics::Message* diagnostic, int pos, int length, Slice<Any> args);
    rune char_();
    rune char_at(int offset);
    Tup2<rune, int> char_and_size();
    template <class F> void scan_ascii_while(const F& pred);
    SLOW Ast::Kind scan();
    Ast::Kind scan_other();
    Ast::Kind take(int length, Ast::Kind kind);
    bool scan_conflict_marker();
    void process_comment_directive(int start, int end, bool multiline);
    Ast::Kind re_scan_less_than_token();
    Ast::Kind re_scan_greater_than_token();
    void re_scan_greater_than_token_inner();
    Ast::Kind re_scan_template_token(bool is_tagged_template);
    Ast::Kind re_scan_asterisk_equals_token();
    Ast::Kind re_scan_slash_token(Slice<bool> report_errors);
    Ast::Kind re_scan_jsx_token(bool allow_multiline_jsx_text);
    Ast::Kind re_scan_hash_token();
    Ast::Kind re_scan_question_token();
    Ast::Kind scan_jsx_token();
    Ast::Kind scan_jsx_token_ex(bool allow_multiline_jsx_text);
    Ast::Kind scan_jsx_identifier();
    Ast::Kind scan_jsx_attribute_value();
    Ast::Kind scan_jsdoc_comment_text_token(bool in_backticks);
    bool can_follow_jsdoc_at();
    Ast::Kind scan_jsdoc_token();
    bool scan_identifier(int prefix_length, IdentifierVariant variant);
    COLD Str scan_identifier_parts(IdentifierVariant variant);
    COLD Tup2<rune, bool> scan_identifier_escape(Func<bool(rune)> is_valid, bool allow_surrogate_pair_escape);
    Str scan_string(bool jsx_attribute_string);
    Ast::Kind scan_template_and_set_token_value(bool should_emit_invalid_escape_error);
    Str scan_escape_sequence(EscapeSequenceScanningFlags flags);
    COLD rune scan_unicode_escape(bool should_emit_invalid_escape_error);
    Tup2<rune, bool> scan_low_surrogate_escape(rune high);
    rune peek_unicode_escape();
    Ast::Kind scan_number();
    Str scan_number_fragment();
    Tup2<Str, bool> scan_digits();
    Str scan_hex_digits(int min_count, bool scan_as_many_as_possible, bool can_have_separators);
    Str scan_binary_or_octal_digits(i32 base);
    Ast::Kind scan_big_int_suffix();
    void scan_invalid_character();
};

struct SkipTriviaOptions {
    bool stop_after_line_break{};
    bool stop_at_comments{};
    bool in_jsdoc{};
};

constexpr int min_keyword_length = 2;
constexpr int max_keyword_length = 11;
constexpr i64 keyword_hash_multiplier = 0x9e6867bfu;
bool token_is_identifier_or_keyword(Ast::Kind token);
Str strip_leading_jsdoc_comment(Str line);
Str get_text_of_node_from_source_text(Str source_text, Ast::Node* node, bool include_trivia);
u8 keyword_hash(Str s, u32 multiplier);
Ast::Kind lookup_keyword(Str str);
bool has_jsdoc_tag(Str text, std::initializer_list<Str> tags);
Ast::Kind get_identifier_token(Str str);
bool is_word_character(rune ch);
bool is_identifier_start(rune ch);
bool is_identifier_part(rune ch);
bool is_identifier_part_ex(rune ch, Core::LanguageVariant language_variant);
Slice<Str> get_viable_keyword_suggestions();
int skip_trivia(Str text, int pos);
int skip_trivia_ex(Str text, int pos, SkipTriviaOptions* options);
bool is_conflict_marker_trivia(Str text, int pos);
int scan_conflict_marker_trivia(Str text, int pos,
                                Func<void(Diagnostics::Message*, int, int, Slice<Any>)> report_error);
bool is_shebang_trivia(Str text, int pos);
int scan_shebang_trivia(Str text, int pos);
int get_ecma_line_of_position(Ast::SourceFile* source_file, int pos);
int get_ecma_end_line_position(Ast::SourceFile* source_file, int line);
int compute_position_of_line_and_byte_offset(Slice<Core::TextPos> line_starts, int line, int byte_offset);
Iter::Seq<Ast::CommentRange> iterate_comment_ranges(Ast::NodeFactory* f, Str text, int pos, bool trailing);

}
