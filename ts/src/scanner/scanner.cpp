// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Scanner {
INLINE u8 keyword_hash(Str s, u32 multiplier) {
    auto x = u32(len(s)) | (u32(s[0]) << 8) | (u32(s[1]) << 16) | (u32(s[len(s) - 1]) << 24);
    return u8((x * multiplier) >> 24);
}

INLINE Ast::Kind lookup_keyword(Str str) {
    if (u32(len(str) - min_keyword_length) > max_keyword_length - min_keyword_length || u8(str[0] - 'a') >= 26)
        return Ast::KindUnknown;
    auto entry = &keyword_table[keyword_hash(str, keyword_hash_multiplier)];
    return len(entry->text) == len(str) && same_bytes(entry->text.p, str.p, len(str)) ? entry->kind : Ast::KindUnknown;
}

Scanner default_scanner() { return Scanner{.skip_trivia = true}; }

Scanner* new_scanner() {
    Scanner& s = *alloc<Scanner>(default_scanner());
    return &s;
}

void Scanner::reset() { *this = default_scanner(); }
Str Scanner::token_text() { return text.sub(token_start_, pos); }
Core::TextRange Scanner::token_range() { return Core::new_text_range(token_start_, pos); }
ScannerState Scanner::mark() { return static_cast<ScannerState&>(*this); }
void Scanner::rewind(ScannerState state) { static_cast<ScannerState&>(*this) = state; }

void Scanner::reset_pos(int pos) {
    if (pos < 0) panic(Str("Cannot reset token state to negative position"));
    this->pos = pos;
    full_start_pos = pos;
    token_start_ = pos;
}

void Scanner::reset_token_state(int pos) {
    reset_pos(pos);
    token_ = Ast::KindUnknown;
    token_value_ = "";
    token_flags_ = Ast::TokenFlagsNone;
}

void Scanner::set_skip_jsdoc_leading_asterisks(bool skip) {
    if (skip) skip_jsdoc_leading_asterisks += 1;
    else skip_jsdoc_leading_asterisks += -1;
}

void Scanner::set_skip_trivia(bool skip) { skip_trivia = skip; }
bool Scanner::has_unicode_escape() { return (token_flags_ & Ast::TokenFlagsUnicodeEscape) != Ast::TokenFlags(0); }

bool Scanner::has_extended_unicode_escape() {
    return (token_flags_ & Ast::TokenFlagsExtendedUnicodeEscape) != Ast::TokenFlags(0);
}

bool Scanner::has_preceding_line_break() {
    return (token_flags_ & Ast::TokenFlagsPrecedingLineBreak) != Ast::TokenFlags(0);
}

bool Scanner::has_preceding_jsdoc_comment() {
    return (token_flags_ & Ast::TokenFlagsPrecedingJSDocComment) != Ast::TokenFlags(0);
}

bool Scanner::has_preceding_jsdoc_leading_asterisks() {
    return (token_flags_ & Ast::TokenFlagsPrecedingJSDocLeadingAsterisks) != Ast::TokenFlags(0);
}

bool Scanner::has_preceding_jsdoc_with_see_or_link() {
    return (token_flags_ & Ast::TokenFlagsPrecedingJSDocWithSeeOrLink) != Ast::TokenFlags(0);
}

void Scanner::scan_jsdoc_comment_for_tags(Str comment_text) {
    for (int i; (i = Strings::index_byte(comment_text, '@')) >= 0;) {
        comment_text = comment_text.from(i + 1);
        if (has_jsdoc_tag(comment_text, {"see", "link", "linkcode", "linkplain"})) {
            token_flags_ |= Ast::TokenFlagsPrecedingJSDocWithSeeOrLink;
            return;
        }
    }
}

bool has_jsdoc_tag(Str text, std::initializer_list<Str> tags) {
    for (auto tag : tags) {
        if (!Strings::has_prefix(text, tag)) continue;
        if (len(text) == len(tag)) return true;
        auto ch = text[len(tag)];
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '}' || ch == '*') return true;
    }
    return false;
}

void Scanner::set_text(Str text) {
    this->text = text;
    end = len(text);
    static_cast<ScannerState&>(*this) = ScannerState{};
}

void Scanner::set_on_error(ErrorCallback error_callback) { on_error = error_callback; }

void Scanner::set_language_variant(Core::LanguageVariant language_variant) {
    this->language_variant = language_variant;
}

void Scanner::set_script_target(Core::ScriptTarget script_target) { this->script_target = script_target; }

Core::ScriptTarget Scanner::language_version() {
    if (script_target == Core::ScriptTargetNone) return Core::ScriptTargetLatest;
    return script_target;
}

void Scanner::error(Diagnostics::Message* diagnostic) { error_at(diagnostic, pos, 0, nullptr); }

void Scanner::error_at(Diagnostics::Message* diagnostic, int pos, int length, Slice<Any> args) {
    if (on_error != nullptr) on_error(diagnostic, pos, length, args);
}

rune Scanner::char_() {
    if (pos < end) return rune(text[pos]);
    return -1;
}

rune Scanner::char_at(int offset) {
    if (pos + offset < end) return rune(text[pos + offset]);
    return -1;
}

Tup2<rune, int> Scanner::char_and_size() {
    if (pos < end) {
        if (auto b = text[pos]; b < Utf8::rune_self) return {rune(b), 1};
    }
    return Utf8::decode_rune_in_string(text.from(pos));
}

template <class F> void Scanner::scan_ascii_while(const F& pred) {
    auto p = text.p + pos, e = text.p + end;
    while (p < e && u8(*p) < Utf8::rune_self && pred(u8(*p))) p++;
    pos = int(p - text.p);
}

INLINE const char* name_chars_end(const char* p, const char* e) {
#ifdef __AVX2__
    const auto low = _mm_setr_epi8(26, 30, 30, 30, 31, 30, 30, 30, 30, 30, 28, 4, 4, 4, 4, 12);
    const auto high = _mm_setr_epi8(0, 0, 1, 2, 4, 8, 4, 16, 0, 0, 0, 0, 0, 0, 0, 0);
    for (; e - p >= 16; p += 16) {
        auto x = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        auto upper = _mm_and_si128(_mm_srli_epi16(x, 4), _mm_set1_epi8(15));
        auto is = _mm_and_si128(_mm_shuffle_epi8(low, x), _mm_shuffle_epi8(high, upper));
        if (int stop = _mm_movemask_epi8(_mm_cmpeq_epi8(is, _mm_setzero_si128()))) return p + __builtin_ctz(stop);
    }
#endif
    while (p < e && is_ascii_identifier_part[u8(*p)]) p++;
    return p;
}

INLINE const char* plain_text_end(const char* p, const char* e, char quote) {
#ifdef __AVX2__
    for (; e - p >= 16; p += 16) {
        auto q = reinterpret_cast<const u8*>(p);
        if (auto stop = bytes_equal(q, u8(quote)) | bytes_equal(q, '\\') | bytes_equal(q, '\n') | bytes_equal(q, '\r'))
            return p + __builtin_ctz(stop);
    }
#endif
    while (p < e && *p != quote && *p != '\\' && *p != '\n' && *p != '\r') p++;
    return p;
}

INLINE const char* ascii_name_end(const char* p, const char* e) {
    p = name_chars_end(p, e);
    return p >= e || u8(*p) < Utf8::rune_self && *p != '\\' ? p : nullptr;
}

static const auto token_of_char = [] {
    Array<Ast::Kind, 256> r{};
    for (auto [text, kind] : {Tup2<u8, Ast::Kind>{'(', Ast::KindOpenParenToken},
                              {')', Ast::KindCloseParenToken},
                              {',', Ast::KindCommaToken},
                              {':', Ast::KindColonToken},
                              {';', Ast::KindSemicolonToken},
                              {'[', Ast::KindOpenBracketToken},
                              {']', Ast::KindCloseBracketToken},
                              {'{', Ast::KindOpenBraceToken},
                              {'}', Ast::KindCloseBraceToken},
                              {'~', Ast::KindTildeToken},
                              {'@', Ast::KindAtToken}})
        r[text] = kind;
    for (int c = 0; c < 128; ++c)
        if (StringUtil::is_ascii_letter(c) || c == '_' || c == '$') r[c] = Ast::KindIdentifier;
    return r;
}();
Ast::Kind Scanner::scan() {
    full_start_pos = pos;
    token_flags_ = Ast::TokenFlagsNone;
    if (LIKELY(skip_trivia)) {
        auto p = text.p + pos, e = text.p + end;
        constexpr u64 breaks = 1 << '\n' | 1 << '\r',
                      blanks = u64(1) << ' ' | 1 << '\t' | 1 << '\v' | 1 << '\f' | breaks;
        for (; p < e && u8(*p) <= ' ' && blanks >> *p & 1;
             p++)
            if (breaks >> *p & 1) token_flags_ |= Ast::TokenFlagsPrecedingLineBreak;
        pos = int(p - text.p);
        if (auto kind = p < e ? token_of_char[u8(*p)] : Ast::KindUnknown; kind != Ast::KindUnknown) {
            token_start_ = pos;
            if (kind != Ast::KindIdentifier) {
                ++pos;
                return token_ = kind;
            }
            if (auto stop = ascii_name_end(p + 1, e)) {
                pos = int(stop - text.p);
                token_value_ = Str(p, int(stop - p));
                return token_ = get_identifier_token(token_value_);
            }
        } else if (e - p > 1) {
            auto is = *p == '.' && token_of_char[u8(p[1])] == Ast::KindIdentifier ? Ast::KindDotToken
                : *p != '='                                                       ? Ast::KindUnknown
                : p[1] == ' '                                                     ? Ast::KindEqualsToken
                : p[1] == '>'                                                     ? Ast::KindEqualsGreaterThanToken
                                                                                  : Ast::KindUnknown;
            if (is != Ast::KindUnknown) {
                token_start_ = pos;
                pos += is == Ast::KindEqualsGreaterThanToken ? 2 : 1;
                return token_ = is;
            }
        }
    }
    return scan_other();
}

INLINE Ast::Kind Scanner::take(int length, Ast::Kind kind) {
    pos += length;
    return kind;
}

bool Scanner::scan_conflict_marker() {
    if (char_at(1) != char_() || !is_conflict_marker_trivia(text, pos)) return false;
    auto report = [this](Diagnostics::Message* message, int pos, int length, Slice<Any> args) {
        error_at(message, pos, length, args);
    };
    pos = scan_conflict_marker_trivia(text, pos, report);
    token_ = Ast::KindConflictMarkerTrivia;
    return true;
}

Ast::Kind Scanner::scan_other() {
    while (true) {
        if (skip_trivia)
            while (pos < end && text[pos] == ' ') pos++;
        auto ch = char_();
        token_start_ = pos;
        if (auto kind = token_of_char[ch & 255]; ch >= 0 && kind != Ast::KindUnknown) {
            if (kind != Ast::KindIdentifier) {
                ++pos;
                return token_ = kind;
            }
            scan_identifier(0, IdentifierVariantStandard);
            return token_ = get_identifier_token(token_value_);
        }
        switch (ch) {
            case '\t':
            case 0xb:
            case 0xc:
            case ' ': {
                ++pos;
                if (skip_trivia) continue;
                while (true) {
                    auto [ch, size] = char_and_size();
                    if (!StringUtil::is_white_space_single_line(ch)) break;
                    pos += size;
                }
                token_ = Ast::KindWhitespaceTrivia;
                break;
            }
            case '\n':
            case '\r':
                token_flags_ |= Ast::TokenFlagsPrecedingLineBreak;
                if (skip_trivia) {
                    ++pos;
                    scan_ascii_while([&](u8 b) { return b == ' ' || b >= '\t' && b <= '\r'; });
                    continue;
                }
                token_ = take(ch == '\r' && char_at(1) == '\n' ? 2 : 1, Ast::KindNewLineTrivia);
                break;
            case '!':
                if (char_at(1) == '=')
                    if (char_at(2) == '=') token_ = take(3, Ast::KindExclamationEqualsEqualsToken);
                    else token_ = take(2, Ast::KindExclamationEqualsToken);
                else token_ = take(1, Ast::KindExclamationToken);
                break;
            case '"':
            case '\'':
                token_value_ = scan_string(false);
                token_ = Ast::KindStringLiteral;
                break;
            case '`': token_ = scan_template_and_set_token_value(false); break;
            case '%':
                token_ = char_at(1) == '=' ? take(2, Ast::KindPercentEqualsToken) : take(1, Ast::KindPercentToken);
                break;
            case '&': {
                auto next = char_at(1);
                if (next == '&')
                    if (char_at(2) == '=') token_ = take(3, Ast::KindAmpersandAmpersandEqualsToken);
                    else token_ = take(2, Ast::KindAmpersandAmpersandToken);
                else if (next == '=') token_ = take(2, Ast::KindAmpersandEqualsToken);
                else token_ = take(1, Ast::KindAmpersandToken);
                break;
            }
            case '*': {
                if (auto next = char_at(1); next == '=') {
                    token_ = take(2, Ast::KindAsteriskEqualsToken);
                } else if (next == '*') {
                    if (char_at(2) == '=') token_ = take(3, Ast::KindAsteriskAsteriskEqualsToken);
                    else token_ = take(2, Ast::KindAsteriskAsteriskToken);
                } else {
                    ++pos;
                    if (skip_jsdoc_leading_asterisks != 0
                        && !(token_flags_ & Ast::TokenFlagsPrecedingJSDocLeadingAsterisks)
                        && (token_flags_ & Ast::TokenFlagsPrecedingLineBreak)) {
                        token_flags_ |= Ast::TokenFlagsPrecedingJSDocLeadingAsterisks;
                        continue;
                    }
                    token_ = Ast::KindAsteriskToken;
                }
                break;
            }
            case '+': {
                auto next = char_at(1);
                if (next == '=') token_ = take(2, Ast::KindPlusEqualsToken);
                else if (next == '+') token_ = take(2, Ast::KindPlusPlusToken);
                else token_ = take(1, Ast::KindPlusToken);
                break;
            }
            case '-': {
                auto next = char_at(1);
                if (next == '=') token_ = take(2, Ast::KindMinusEqualsToken);
                else if (next == '-') token_ = take(2, Ast::KindMinusMinusToken);
                else token_ = take(1, Ast::KindMinusToken);
                break;
            }
            case '.': {
                auto next = char_at(1);
                if (StringUtil::is_digit(next)) token_ = scan_number();
                else if (next == '.' && char_at(2) == '.') token_ = take(3, Ast::KindDotDotDotToken);
                else token_ = take(1, Ast::KindDotToken);
                break;
            }
            case '/': {
                if (char_at(1) == '/') {
                    pos += 2;
                    while (true) {
                        scan_ascii_while([&](u8 b) { return b != '\n' && b != '\r'; });
                        auto [ch1, size] = char_and_size();
                        if (size == 0 || StringUtil::is_line_break(ch1)) break;
                        pos += size;
                    }
                    process_comment_directive(token_start_, pos, false);
                    if (skip_trivia) continue;
                    token_ = Ast::KindSingleLineCommentTrivia;
                    return token_;
                }
                if (char_at(1) == '*') {
                    pos += 2;
                    auto is_jsdoc = char_() == '*' && char_at(1) != '/';
                    bool comment_closed = false;
                    auto last_line_start = token_start_;
                    for (auto p = text.p + pos + 1, e = text.p + end;
                         ;) {
                        p = p < e ? static_cast<const char*>(memchr(p, '/', usize(e - p))) : nullptr;
                        if (!p) {
                            pos = end;
                            break;
                        }
                        ++p;
                        if (p[-2] == '*') {
                            pos = int(p - text.p);
                            comment_closed = true;
                            break;
                        }
                    }
                    for (int i = pos; i > token_start_; --i)
                        if (u8 b = text[i - 1]; b == '\n' || b == '\r'
                            || (b == 0xA8 || b == 0xA9) && i - token_start_ > 3 && text[i - 2] == 0x80
                                && text[i - 3] == 0xE2) {
                            last_line_start = i;
                            token_flags_ |= Ast::TokenFlagsPrecedingLineBreak;
                            break;
                        }
                    if (is_jsdoc) {
                        token_flags_ |= Ast::TokenFlagsPrecedingJSDocComment;
                        scan_jsdoc_comment_for_tags(text.sub(token_start_, pos));
                    }
                    process_comment_directive(last_line_start, pos, true);
                    if (!comment_closed) error(Diagnostics::Asterisk_Slash_expected);
                    if (skip_trivia) continue;
                    if (!comment_closed) token_flags_ |= Ast::TokenFlagsUnterminated;
                    token_ = Ast::KindMultiLineCommentTrivia;
                    return token_;
                }
                token_ = char_at(1) == '=' ? take(2, Ast::KindSlashEqualsToken) : take(1, Ast::KindSlashToken);
                break;
            }
            case '0': {
                if (char_at(1) == 'X' || char_at(1) == 'x') {
                    auto start = pos;
                    pos += 2;
                    auto digits = scan_hex_digits(1, true, true);
                    if (digits == "") {
                        error(Diagnostics::Hexadecimal_digit_expected);
                        digits = "0";
                    }
                    auto raw_text = text.sub(start, pos);
                    token_value_ = Strings::has_prefix(raw_text, "0x") && raw_text.from(2) == digits
                        ? raw_text
                        : Str("0x") + digits;
                    token_flags_ |= Ast::TokenFlagsHexSpecifier;
                    token_ = scan_big_int_suffix();
                    break;
                }
                if (auto letter = char_at(1) | 0x20; letter == 'b' || letter == 'o') {
                    pos += 2;
                    auto digits = scan_binary_or_octal_digits(letter == 'b' ? 2 : 8);
                    if (digits == "") {
                        error(letter == 'b' ? Diagnostics::Binary_digit_expected : Diagnostics::Octal_digit_expected);
                        digits = "0";
                    }
                    token_value_ = (letter == 'b' ? Str("0b") : "0o") + digits;
                    token_flags_ |= letter == 'b' ? Ast::TokenFlagsBinarySpecifier : Ast::TokenFlagsOctalSpecifier;
                    token_ = scan_big_int_suffix();
                    break;
                }
                [[fallthrough]];
            }
            case '1':
            case '2':
            case '3':
            case '4':
            case '5':
            case '6':
            case '7':
            case '8':
            case '9': token_ = scan_number(); break;
            case '<':
                if (scan_conflict_marker()) {
                    if (skip_trivia) continue;
                    return token_;
                }
                if (char_at(1) == '<')
                    if (char_at(2) == '=') token_ = take(3, Ast::KindLessThanLessThanEqualsToken);
                    else token_ = take(2, Ast::KindLessThanLessThanToken);
                else if (char_at(1) == '=') token_ = take(2, Ast::KindLessThanEqualsToken);
                else if (language_variant == Core::LanguageVariantJSX && char_at(1) == '/' && char_at(2) != '*')
                    token_ = take(2, Ast::KindLessThanSlashToken);
                else token_ = take(1, Ast::KindLessThanToken);
                break;
            case '=':
                if (scan_conflict_marker()) {
                    if (skip_trivia) continue;
                    return token_;
                }
                if (char_at(1) == '=')
                    if (char_at(2) == '=') token_ = take(3, Ast::KindEqualsEqualsEqualsToken);
                    else token_ = take(2, Ast::KindEqualsEqualsToken);
                else if (char_at(1) == '>') token_ = take(2, Ast::KindEqualsGreaterThanToken);
                else token_ = take(1, Ast::KindEqualsToken);
                break;
            case '>':
                if (scan_conflict_marker()) {
                    if (skip_trivia) continue;
                    return token_;
                }
                token_ = take(1, Ast::KindGreaterThanToken);
                break;
            case '?':
                if (char_at(1) == '.' && !StringUtil::is_digit(char_at(2))) token_ = take(2, Ast::KindQuestionDotToken);
                else if (char_at(1) == '?')
                    if (char_at(2) == '=') token_ = take(3, Ast::KindQuestionQuestionEqualsToken);
                    else token_ = take(2, Ast::KindQuestionQuestionToken);
                else token_ = take(1, Ast::KindQuestionToken);
                break;
            case '^':
                token_ = char_at(1) == '=' ? take(2, Ast::KindCaretEqualsToken) : take(1, Ast::KindCaretToken);
                break;
            case '|':
                if (scan_conflict_marker()) {
                    if (skip_trivia) continue;
                    return token_;
                }
                if (char_at(1) == '|')
                    if (char_at(2) == '=') token_ = take(3, Ast::KindBarBarEqualsToken);
                    else token_ = take(2, Ast::KindBarBarToken);
                else if (char_at(1) == '=') token_ = take(2, Ast::KindBarEqualsToken);
                else token_ = take(1, Ast::KindBarToken);
                break;
            case '\\':
                if (scan_identifier(0, IdentifierVariantStandard)) token_ = get_identifier_token(token_value_);
                else scan_invalid_character();
                break;
            case '#':
                if (char_at(1) == '!') {
                    if (pos == 0) {
                        pos += 2;
                        for (auto [ch, size] = char_and_size(); size > 0 && !StringUtil::is_line_break(ch);
                             tie(ch, size) = char_and_size())
                            pos += size;
                        continue;
                    }
                    error_at(Diagnostics::X_can_only_be_used_at_the_start_of_a_file, pos, 2, nullptr);
                    token_ = take(2, Ast::KindUnknown);
                    break;
                }
                if (!scan_identifier(1, IdentifierVariantStandard)) {
                    error_at(Diagnostics::Invalid_character, pos - 1, 1, nullptr);
                    token_value_ = "#";
                }
                token_ = Ast::KindPrivateIdentifier;
                break;
            default: {
                if (ch < 0) {
                    token_ = Ast::KindEndOfFile;
                    break;
                }
                if (scan_identifier(0, IdentifierVariantStandard)) {
                    token_ = get_identifier_token(token_value_);
                    break;
                }
                auto [ch, size] = char_and_size();
                if (ch == Utf8::rune_error) {
                    error_at(Diagnostics::File_appears_to_be_binary, 0, 0, nullptr);
                    pos = len(text);
                    token_ = Ast::KindNonTextFileMarkerTrivia;
                    break;
                }
                if (StringUtil::is_white_space_single_line(ch)) {
                    pos += size;
                    if (skip_trivia) continue;
                    while (true) {
                        tie(ch, size) = char_and_size();
                        if (!StringUtil::is_white_space_single_line(ch)) break;
                        pos += size;
                    }
                    token_ = Ast::KindWhitespaceTrivia;
                    return token_;
                }
                if (StringUtil::is_line_break(ch)) {
                    token_flags_ |= Ast::TokenFlagsPrecedingLineBreak;
                    pos += size;
                    continue;
                }
                scan_invalid_character();
                break;
            }
        }
        return token_;
    }
}

void Scanner::process_comment_directive(int start, int end, bool multiline) {
    auto pos = start;
    if (multiline) {
        while (pos < end && (text[pos] == ' ' || text[pos] == '\t')) pos++;
        while (pos < end && (text[pos] == '/' || text[pos] == '*')) pos++;
    } else {
        pos += 2;
        while (pos < end && text[pos] == '/') pos++;
    }
    while (pos < end && (text[pos] == ' ' || text[pos] == '\t')) pos++;
    if (!(pos < end && text[pos] == '@')) return;
    ++pos;
    Ast::CommentDirectiveKind kind{};
    if (Strings::has_prefix(text.from(pos), "ts-expect-error")) kind = Ast::CommentDirectiveKindExpectError;
    else if (Strings::has_prefix(text.from(pos), "ts-ignore")) kind = Ast::CommentDirectiveKindIgnore;
    else return;
    comment_directives_.push(Ast::CommentDirective{.loc = Core::new_text_range(start, end), .kind = kind});
}

Ast::Kind Scanner::re_scan_less_than_token() {
    if (token_ == Ast::KindLessThanLessThanToken) {
        pos = token_start_ + 1;
        token_ = Ast::KindLessThanToken;
    }
    return token_;
}

Ast::Kind Scanner::re_scan_greater_than_token() {
    if (token_ == Ast::KindGreaterThanToken) re_scan_greater_than_token_inner();
    return token_;
}

void Scanner::re_scan_greater_than_token_inner() {
    pos = token_start_ + 1;
    if (char_() == '>') {
        if (char_at(1) == '>')
            if (char_at(2) == '=') token_ = take(3, Ast::KindGreaterThanGreaterThanGreaterThanEqualsToken);
            else token_ = take(2, Ast::KindGreaterThanGreaterThanGreaterThanToken);
        else if (char_at(1) == '=') token_ = take(2, Ast::KindGreaterThanGreaterThanEqualsToken);
        else token_ = take(1, Ast::KindGreaterThanGreaterThanToken);
    } else if (char_() == '=') {
        token_ = take(1, Ast::KindGreaterThanEqualsToken);
    }
}

Ast::Kind Scanner::re_scan_template_token(bool is_tagged_template) {
    pos = token_start_;
    token_ = scan_template_and_set_token_value(!is_tagged_template);
    return token_;
}

Ast::Kind Scanner::re_scan_asterisk_equals_token() {
    if (token_ != Ast::KindAsteriskEqualsToken)
        panic(Str("'ReScanAsteriskEqualsToken' should only be called on a '*='"));
    pos = token_start_ + 1;
    token_ = Ast::KindEqualsToken;
    return token_;
}

Ast::Kind Scanner::re_scan_slash_token(Slice<bool> report_errors) {
    auto should_report_errors = len(report_errors) > 0 && report_errors[0];
    if (token_ == Ast::KindSlashToken || token_ == Ast::KindSlashEqualsToken) {
        auto start_of_reg_exp_body = token_start_ + 1;
        auto p = start_of_reg_exp_body;
        bool in_escape = false;
        bool named_capture_groups = false;
        bool in_character_class = false;
        while (true) {
            if (p >= end) {
                token_flags_ |= Ast::TokenFlagsUnterminated;
                goto loop_break;
            }
            if (auto ch = rune(text[p]); StringUtil::is_line_break(ch)) {
                token_flags_ |= Ast::TokenFlagsUnterminated;
                goto loop_break;
            } else if (in_escape) {
                in_escape = false;
            } else if (ch == '/' && !in_character_class) {
                goto loop_break;
            } else if (ch == '[') {
                in_character_class = true;
            } else if (ch == '\\') {
                in_escape = true;
            } else if (ch == ']') {
                in_character_class = false;
            } else if (!in_character_class && ch == '(' && p + 1 < end && text[p + 1] == '?' && p + 2 < end
                       && text[p + 2] == '<' && (p + 3 >= end || text[p + 3] != '=' && text[p + 3] != '!')) {
                named_capture_groups = true;
            }
            ++p;
        }
    loop_break:;
        auto end_of_reg_exp_body = p;
        if (token_flags_ & Ast::TokenFlagsUnterminated) {
            p = start_of_reg_exp_body;
            in_escape = false;
            int character_class_depth = 0;
            bool in_decimal_quantifier = false;
            int group_depth = 0;
            while (p < end_of_reg_exp_body) {
                auto ch = rune(text[p]);
                if (in_escape) {
                    in_escape = false;
                } else if (ch == '\\') {
                    in_escape = true;
                } else if (ch == '[') {
                    ++character_class_depth;
                } else if (ch == ']' && character_class_depth != 0) {
                    --character_class_depth;
                } else if (character_class_depth == 0) {
                    if (ch == '{') {
                        in_decimal_quantifier = true;
                    } else if (ch == '}' && in_decimal_quantifier) {
                        in_decimal_quantifier = false;
                    } else if (!in_decimal_quantifier) {
                        if (ch == '(') group_depth++;
                        else if (ch == ')' && group_depth != 0) group_depth--;
                        else if (ch == ')' || ch == ']' || ch == '}') break;
                    }
                }
                ++p;
            }
            while (p > start_of_reg_exp_body) {
                auto [ch, size] = Utf8::decode_last_rune_in_string(text.to(p));
                if (StringUtil::is_white_space_like(ch) || ch == ';') p -= size;
                else break;
            }
            error_at(Diagnostics::Unterminated_regular_expression_literal, token_start_, p - token_start_, nullptr);
        } else {
            ++p;
            RegularExpressionFlags reg_exp_flags{};
            while (p < end) {
                auto [ch, size] = Utf8::decode_rune_in_string(text.from(p));
                if (ch == Utf8::rune_error || !is_identifier_part(ch)) break;
                if (should_report_errors) {
                    auto [flag, ok] = char_code_to_reg_exp_flag.find(ch);
                    if (!ok) {
                        error_at(Diagnostics::Unknown_regular_expression_flag, p, size, nullptr);
                    } else if (reg_exp_flags & flag) {
                        error_at(Diagnostics::Duplicate_regular_expression_flag, p, size, nullptr);
                    } else if (((reg_exp_flags | flag) & RegularExpressionFlagsAnyUnicodeMode)
                               == RegularExpressionFlagsAnyUnicodeMode) {
                        error_at(
                            Diagnostics::The_Unicode_u_flag_and_the_Unicode_Sets_v_flag_cannot_be_set_simultaneously, p,
                            size, nullptr);
                    } else {
                        reg_exp_flags |= flag;
                        check_regular_expression_flag_availability(flag, p, size);
                    }
                }
                p += size;
            }
            if (should_report_errors) {
                pos = start_of_reg_exp_body;
                auto save_end = end;
                auto save_token_pos = token_start_;
                auto save_token_flags = token_flags_;
                end = end_of_reg_exp_body;
                auto parser =
                    create(RegExpParser{.scanner = this,
                                        .end = end_of_reg_exp_body,
                                        .reg_exp_flags = reg_exp_flags,
                                        .any_unicode_mode = (reg_exp_flags & RegularExpressionFlagsAnyUnicodeMode)
                                            != RegularExpressionFlags(0),
                                        .unicode_sets_mode = (reg_exp_flags & RegularExpressionFlagsUnicodeSets)
                                            != RegularExpressionFlags(0),
                                        .annex_b = true,
                                        .named_capture_groups = named_capture_groups,
                                        .group_specifiers = make_map<Str, bool>()});
                parser->run();
                end = save_end;
                pos = p;
                token_start_ = save_token_pos;
                token_flags_ = save_token_flags;
            } else {
                pos = p;
            }
        }
        pos = p;
        token_value_ = text.sub(token_start_, pos);
        token_ = Ast::KindRegularExpressionLiteral;
    }
    return token_;
}

Ast::Kind Scanner::re_scan_jsx_token(bool allow_multiline_jsx_text) {
    pos = full_start_pos;
    token_start_ = full_start_pos;
    token_ = scan_jsx_token_ex(allow_multiline_jsx_text);
    return token_;
}

Ast::Kind Scanner::re_scan_hash_token() {
    if (token_ == Ast::KindPrivateIdentifier) {
        pos = token_start_ + 1;
        token_ = Ast::KindHashToken;
    }
    return token_;
}

Ast::Kind Scanner::re_scan_question_token() {
    if (token_ != Ast::KindQuestionQuestionToken) panic(Str("'reScanQuestionToken' should only be called on a '?\?'"));
    pos = token_start_ + 1;
    token_ = Ast::KindQuestionToken;
    return token_;
}

Ast::Kind Scanner::scan_jsx_token() { return scan_jsx_token_ex(true); }

Ast::Kind Scanner::scan_jsx_token_ex(bool allow_multiline_jsx_text) {
    full_start_pos = pos;
    token_start_ = pos;
    if (auto ch = char_(); ch < 0) {
        token_ = Ast::KindEndOfFile;
    } else if (ch == '<') {
        token_ = char_at(1) == '/' ? take(2, Ast::KindLessThanSlashToken) : take(1, Ast::KindLessThanToken);
    } else if (ch == '{') {
        token_ = take(1, Ast::KindOpenBraceToken);
    } else {
        int first_non_whitespace = 0;
        while (true) {
            auto [ch, size] = char_and_size();
            if (size == 0 || ch == '{') break;
            if (ch == '<') {
                if (scan_conflict_marker()) return token_;
                break;
            }
            if (ch == '>') error_at(Diagnostics::Unexpected_token_Did_you_mean_or_gt, pos, 1, nullptr);
            else if (ch == '}') error_at(Diagnostics::Unexpected_token_Did_you_mean_or_rbrace, pos, 1, nullptr);
            if (StringUtil::is_line_break(ch) && first_non_whitespace == 0) first_non_whitespace = -1;
            else if (!allow_multiline_jsx_text && StringUtil::is_line_break(ch) && first_non_whitespace > 0) break;
            else if (!StringUtil::is_white_space_like(ch)) first_non_whitespace = pos;
            pos += size;
        }
        token_value_ = text.sub(full_start_pos, pos);
        token_ = Ast::KindJsxText;
        if (first_non_whitespace == -1) token_ = Ast::KindJsxTextAllWhiteSpaces;
    }
    return token_;
}

Ast::Kind Scanner::scan_jsx_identifier() {
    if (token_ != Ast::KindPrivateIdentifier && token_is_identifier_or_keyword(token_)) {
        token_value_ += scan_identifier_parts(IdentifierVariantJSX);
        token_ = get_identifier_token(token_value_);
    }
    return token_;
}

Ast::Kind Scanner::scan_jsx_attribute_value() {
    full_start_pos = pos;
    for (auto [ch, size] = char_and_size(); size > 0 && StringUtil::is_white_space_like(ch);
         tie(ch, size) = char_and_size())
        pos += size;
    token_start_ = pos;
    switch (char_()) {
        case '"':
        case '\'':
            token_value_ = scan_string(true);
            token_ = Ast::KindStringLiteral;
            return token_;
        default: return scan();
    }
}

static constexpr auto plain_comment_byte = [] {
    std::array<bool, 256> t{};
    for (int i = 0; i < 128; ++i) t[usize(i)] = i != '\n' && i != '\r' && i != '`' && i != '{' && i != '@';
    return t;
}();
Ast::Kind Scanner::scan_jsdoc_comment_text_token(bool in_backticks) {
    full_start_pos = pos;
    token_flags_ = Ast::TokenFlagsNone;
    if (pos >= len(text)) {
        token_ = Ast::KindEndOfFile;
        return token_;
    }
    token_start_ = pos;
    while (pos < end && plain_comment_byte[u8(text[pos])]) pos++;
    for (auto [ch, size] = char_and_size(); pos < len(text) && !StringUtil::is_line_break(ch) && ch != '`';
         tie(ch, size) = char_and_size()) {
        if (!in_backticks) {
            if (ch == '{') {
                break;
            } else if (ch == '@' && pos >= 0) {
                auto [previous, _1] = Utf8::decode_last_rune_in_string(text.to(pos));
                if (StringUtil::is_white_space_single_line(previous)) {
                    auto [next, _2] = Utf8::decode_rune_in_string(text.from(pos + size));
                    if (is_identifier_start(next)) break;
                }
            }
        }
        pos += size;
    }
    if (pos == token_start_) return scan_jsdoc_token();
    token_value_ = text.sub(token_start_, pos);
    token_ = Ast::KindJSDocCommentTextToken;
    return token_;
}

bool Scanner::can_follow_jsdoc_at() {
    if (pos >= len(text)) return true;
    auto [ch, _1] = Utf8::decode_rune_in_string(text.from(pos));
    return is_identifier_start(ch) || StringUtil::is_white_space_single_line(ch) || StringUtil::is_line_break(ch);
}

Ast::Kind Scanner::scan_jsdoc_token() {
    full_start_pos = pos;
    token_flags_ = Ast::TokenFlagsNone;
    if (pos >= len(text)) {
        token_ = Ast::KindEndOfFile;
        return token_;
    }
    token_start_ = pos;
    auto [ch, size] = char_and_size();
    pos += size;
    switch (ch) {
        case '\t':
        case 0xb:
        case 0xc:
        case ' ':
            for (auto [ch2, size2] = char_and_size(); size2 > 0 && StringUtil::is_white_space_single_line(ch2);
                 tie(ch2, size2) = char_and_size())
                pos += size2;
            token_ = Ast::KindWhitespaceTrivia;
            return token_;
        case '@': token_ = Ast::KindAtToken; return token_;
        case '\r':
            if (char_() == '\n') pos++;
            [[fallthrough]];
        case '\n':
            token_flags_ |= Ast::TokenFlagsPrecedingLineBreak;
            token_ = Ast::KindNewLineTrivia;
            return token_;
        case '*': token_ = Ast::KindAsteriskToken; return token_;
        case '{': token_ = Ast::KindOpenBraceToken; return token_;
        case '}': token_ = Ast::KindCloseBraceToken; return token_;
        case '[': token_ = Ast::KindOpenBracketToken; return token_;
        case ']': token_ = Ast::KindCloseBracketToken; return token_;
        case '(': token_ = Ast::KindOpenParenToken; return token_;
        case ')': token_ = Ast::KindCloseParenToken; return token_;
        case '<': token_ = Ast::KindLessThanToken; return token_;
        case '>': token_ = Ast::KindGreaterThanToken; return token_;
        case '=': token_ = Ast::KindEqualsToken; return token_;
        case ',': token_ = Ast::KindCommaToken; return token_;
        case '.': token_ = Ast::KindDotToken; return token_;
        case '`': token_ = Ast::KindBacktickToken; return token_;
        case '#': token_ = Ast::KindHashToken; return token_;
    }
    pos = token_start_;
    if (scan_identifier(0, IdentifierVariantJSX)) {
        token_ = get_identifier_token(token_value_);
        return token_;
    }
    pos = token_start_ + size;
    token_ = Ast::KindUnknown;
    return token_;
}

bool Scanner::scan_identifier(int prefix_length, IdentifierVariant variant) {
    auto start = pos;
    pos += prefix_length;
    auto identifier_start = pos;
    auto ch = char_();
    if (variant != IdentifierVariantJSX && ch >= 0 && token_of_char[ch & 255] == Ast::KindIdentifier) {
        if (auto p = ascii_name_end(text.p + pos + 1, text.p + end)) {
            pos = int(p - text.p);
            token_value_ = text.sub(start, pos);
            return true;
        }
    }
    int size{};
    tie(ch, size) = char_and_size();
    if (is_identifier_start(ch)) {
        Core::LanguageVariant language_variant = Core::LanguageVariantStandard;
        if (variant == IdentifierVariantJSX) language_variant = Core::LanguageVariantJSX;
        while (true) {
            pos += size;
            tie(ch, size) = char_and_size();
            if (!is_identifier_part_ex(ch, language_variant)) break;
        }
        token_value_ = text.sub(start, pos);
        if (ch == '\\') token_value_ += scan_identifier_parts(variant);
        return true;
    }
    if (ch == '\\') {
        if (auto [escaped, ok] =
                scan_identifier_escape(is_identifier_start, variant == IdentifierVariantRegExpGroupName);
            ok) {
            token_value_ =
                text.sub(start, identifier_start) + Str(rune_to_str(escaped)) + scan_identifier_parts(variant);
            return true;
        }
    }
    return false;
}

Str Scanner::scan_identifier_parts(IdentifierVariant variant) {
    Strings::Builder sb{};
    auto start = pos;
    Core::LanguageVariant language_variant = Core::LanguageVariantStandard;
    if (variant == IdentifierVariantJSX) language_variant = Core::LanguageVariantJSX;
    while (true) {
        auto [ch, size] = char_and_size();
        if (is_identifier_part_ex(ch, language_variant)) {
            pos += size;
            continue;
        }
        if (ch == '\\') {
            auto escape_start = pos;
            auto [escaped, ok] =
                scan_identifier_escape([&](rune ch) { return is_identifier_part_ex(ch, language_variant); },
                                       variant == IdentifierVariantRegExpGroupName);
            if (ok) {
                sb.write_string(text.sub(start, escape_start));
                sb.write_rune(escaped);
                start = pos;
                continue;
            }
        }
        break;
    }
    sb.write_string(text.sub(start, pos));
    return Name(sb.view());
}

Tup2<rune, bool> Scanner::scan_identifier_escape(Func<bool(rune)> is_valid, bool allow_surrogate_pair_escape) {
    auto escaped = peek_unicode_escape();
    if (escaped >= 0 && is_valid(escaped)) return {scan_unicode_escape(true), true};
    if (allow_surrogate_pair_escape && char_at(2) != '{' && StringUtil::is_high_surrogate(escaped)) {
        auto saved_pos = pos;
        auto saved_token_flags = token_flags_;
        scan_unicode_escape(false);
        if (char_at(2) != '{') {
            if (auto [code_point, ok] = scan_low_surrogate_escape(escaped); ok && is_valid(code_point))
                return {code_point, true};
        }
        pos = saved_pos;
        token_flags_ = saved_token_flags;
    }
    return {0, false};
}

Str Scanner::scan_string(bool jsx_attribute_string) {
    auto quote = char_();
    if (quote == '\'') token_flags_ |= Ast::TokenFlagsSingleQuote;
    ++pos;
    auto start = pos;
    pos = int(plain_text_end(text.p + pos, text.p + end, char(quote)) - text.p);
    if (char_() == quote) return text.sub(start, pos++);
    Strings::Builder sb{};
    while (true) {
        pos = int(plain_text_end(text.p + pos, text.p + end, char(quote)) - text.p);
        auto ch = char_();
        if (ch < 0) {
            sb.write_string(text.sub(start, pos));
            token_flags_ |= Ast::TokenFlagsUnterminated;
            error(Diagnostics::Unterminated_string_literal);
            break;
        }
        if (ch == quote) {
            sb.write_string(text.sub(start, pos));
            ++pos;
            break;
        }
        if (ch == '\\' && !jsx_attribute_string) {
            sb.write_string(text.sub(start, pos));
            sb.write_string(
                scan_escape_sequence(EscapeSequenceScanningFlagsString | EscapeSequenceScanningFlagsReportErrors));
            start = pos;
            continue;
        }
        if ((ch == '\n' || ch == '\r') && !jsx_attribute_string) {
            sb.write_string(text.sub(start, pos));
            token_flags_ |= Ast::TokenFlagsUnterminated;
            error(Diagnostics::Unterminated_string_literal);
            break;
        }
        ++pos;
    }
    return Name(sb.view());
}

Ast::Kind Scanner::scan_template_and_set_token_value(bool should_emit_invalid_escape_error) {
    auto started_with_backtick = char_() == '`';
    ++pos;
    auto start = pos;
    auto parts = make_slice<Str>(0, 4);
    Ast::Kind token{};
    while (true) {
        scan_ascii_while([&](u8 b) { return b != '`' && b != '$' && b != '\\' && b != '\r'; });
        auto ch = char_();
        if (ch < 0 || ch == '`') {
            parts.push(text.sub(start, pos));
            if (ch == '`') {
                ++pos;
            } else {
                token_flags_ |= Ast::TokenFlagsUnterminated;
                error(Diagnostics::Unterminated_template_literal);
            }
            token = started_with_backtick ? Ast::KindNoSubstitutionTemplateLiteral : Ast::KindTemplateTail;
            break;
        }
        if (ch == '$' && char_at(1) == '{') {
            parts.push(text.sub(start, pos));
            pos += 2;
            token = started_with_backtick ? Ast::KindTemplateHead : Ast::KindTemplateMiddle;
            break;
        }
        if (ch == '\\') {
            parts.push(text.sub(start, pos));
            parts.push(
                scan_escape_sequence(EscapeSequenceScanningFlagsString
                                     | (should_emit_invalid_escape_error ? EscapeSequenceScanningFlagsReportErrors
                                                                         : EscapeSequenceScanningFlags(0))));
            start = pos;
            continue;
        }
        if (ch == '\r') {
            parts.push(text.sub(start, pos));
            ++pos;
            if (char_() == '\n') pos++;
            parts.push("\n");
            start = pos;
            continue;
        }
        ++pos;
    }
    token_value_ = Strings::join(parts, "");
    return token;
}

Str Scanner::scan_escape_sequence(EscapeSequenceScanningFlags flags) {
    auto start = pos;
    ++pos;
    auto ch = char_();
    if (ch < 0) {
        error(Diagnostics::Unexpected_end_of_text);
        return "";
    }
    ++pos;
    switch (ch) {
        case '0':
            if (!StringUtil::is_digit(char_())) return "\000";
            [[fallthrough]];
        case '1':
        case '2':
        case '3':
            if (StringUtil::is_octal_digit(char_())) pos++;
            [[fallthrough]];
        case '4':
        case '5':
        case '6':
        case '7': {
            if (StringUtil::is_octal_digit(char_())) pos++;
            token_flags_ |= Ast::TokenFlagsContainsInvalidEscape;
            if (flags & EscapeSequenceScanningFlagsReportInvalidEscapeErrors) {
                auto [code, _1] = Strconv::parse_int(text.sub(start + 1, pos), 8, 32);
                if ((flags & EscapeSequenceScanningFlagsRegularExpression)
                    && !(flags & EscapeSequenceScanningFlagsAtomEscape) && ch != '0') {
                    error_at(
                        Diagnostics::
                            Octal_escape_sequences_and_backreferences_are_not_allowed_in_a_character_class_If_this_was_intended_as_an_escape_sequence_use_the_syntax_0_instead,
                        start, pos - start, Args(Fmt::sprintf("\\x%02x", Args(code))));
                } else {
                    error_at(Diagnostics::Octal_escape_sequences_are_not_allowed_Use_the_syntax_0, start, pos - start,
                             Args(Fmt::sprintf("\\x%02x", Args(code))));
                }
                return Str(rune_to_str(rune(code)));
            }
            return text.sub(start, pos);
        }
        case '8':
        case '9':
            token_flags_ |= Ast::TokenFlagsContainsInvalidEscape;
            if (flags & EscapeSequenceScanningFlagsReportInvalidEscapeErrors) {
                if ((flags & EscapeSequenceScanningFlagsRegularExpression)
                    && !(flags & EscapeSequenceScanningFlagsAtomEscape))
                    error_at(
                        Diagnostics::Decimal_escape_sequences_and_backreferences_are_not_allowed_in_a_character_class,
                        start, pos - start, nullptr);
                else
                    error_at(Diagnostics::Escape_sequence_0_is_not_allowed, start, pos - start,
                             Args(text.sub(start, pos)));
                return Str(rune_to_str(ch));
            }
            return text.sub(start, pos);
        case 'b': return "\010";
        case 't': return "\t";
        case 'n': return "\n";
        case 'v': return "\013";
        case 'f': return "\014";
        case 'r': return "\r";
        case '\'': return "'";
        case '"': return "\"";
        case 'u': {
            auto extended = char_() == '{';
            pos -= 2;
            auto code_point = scan_unicode_escape((flags & EscapeSequenceScanningFlagsReportInvalidEscapeErrors)
                                                  != EscapeSequenceScanningFlags(0));
            if (extended) {
                if (!(flags & EscapeSequenceScanningFlagsAllowExtendedUnicodeEscape)) {
                    token_flags_ |= Ast::TokenFlagsContainsInvalidEscape;
                    if (flags & EscapeSequenceScanningFlagsReportInvalidEscapeErrors) {
                        error_at(
                            Diagnostics::
                                Unicode_escape_sequences_are_only_available_when_the_Unicode_u_flag_or_the_Unicode_Sets_v_flag_is_set,
                            start, pos - start, nullptr);
                    }
                }
                if (code_point < 0) return text.sub(start, pos);
                if (!(flags & EscapeSequenceScanningFlagsRegularExpression)
                    && StringUtil::is_high_surrogate(code_point)) {
                    if (auto [combined, ok] = scan_low_surrogate_escape(code_point); ok)
                        return Str(rune_to_str(combined));
                }
                return StringUtil::encode_js_string_rune(code_point);
            }
            if (code_point < 0) {
                return text.sub(start, pos);
            } else if (StringUtil::is_high_surrogate(code_point)) {
                if (!(flags & EscapeSequenceScanningFlagsRegularExpression)) {
                    if (auto [combined, ok] = scan_low_surrogate_escape(code_point); ok)
                        return Str(rune_to_str(combined));
                } else if ((flags & EscapeSequenceScanningFlagsAnyUnicodeMode) && char_() == '\\' && char_at(1) == 'u'
                           && char_at(2) != '{') {
                    auto saved_pos = pos;
                    auto next_code_point =
                        scan_unicode_escape((flags & EscapeSequenceScanningFlagsReportInvalidEscapeErrors)
                                            != EscapeSequenceScanningFlags(0));
                    if (StringUtil::is_low_surrogate(next_code_point))
                        return Str(rune_to_str(StringUtil::surrogate_pair_to_code_point(code_point, next_code_point)));
                    pos = saved_pos;
                }
            }
            return StringUtil::encode_js_string_rune(code_point);
        }
        case 'x': {
            for (; pos < start + 4; ++pos) {
                if (!StringUtil::is_hex_digit(char_())) {
                    token_flags_ |= Ast::TokenFlagsContainsInvalidEscape;
                    if (flags & EscapeSequenceScanningFlagsReportInvalidEscapeErrors)
                        error(Diagnostics::Hexadecimal_digit_expected);
                    return text.sub(start, pos);
                }
            }
            token_flags_ |= Ast::TokenFlagsHexEscape;
            auto [escaped_value, _2] = Strconv::parse_int(text.sub(start + 2, pos), 16, 32);
            return Str(rune_to_str(rune(escaped_value)));
        }
        case '\r':
            if (char_() == '\n') pos++;
            [[fallthrough]];
        case '\n': return "";
        default:
            if (ch >= Utf8::rune_self) {
                --pos;
                int size{};
                tie(ch, size) = Utf8::decode_rune_in_string(text.from(pos));
                pos += size;
            }
            if (ch == 0x2028 || ch == 0x2029) return "";
            if ((flags & EscapeSequenceScanningFlagsAnyUnicodeMode)
                || (flags & EscapeSequenceScanningFlagsRegularExpression)
                    && !(flags & EscapeSequenceScanningFlagsAnnexB) && is_identifier_part(ch)) {
                error_at(Diagnostics::This_character_cannot_be_escaped_in_a_regular_expression, start, pos - start,
                         nullptr);
            }
            return Str(rune_to_str(ch));
    }
}

rune Scanner::scan_unicode_escape(bool should_emit_invalid_escape_error) {
    pos += 2;
    auto start = pos;
    auto extended = char_() == '{';
    Str hex_digits{};
    if (extended) {
        ++pos;
        hex_digits = scan_hex_digits(1, true, false);
    } else {
        token_flags_ |= Ast::TokenFlagsUnicodeEscape;
        hex_digits = scan_hex_digits(4, false, false);
    }
    if (hex_digits == "") {
        token_flags_ |= Ast::TokenFlagsContainsInvalidEscape;
        if (should_emit_invalid_escape_error) error(Diagnostics::Hexadecimal_digit_expected);
        return -1;
    }
    auto [hex_value, _1] = Strconv::parse_int(hex_digits, 16, 32);
    if (extended) {
        bool is_invalid_extended_escape = false;
        if (hex_value > 0x10FFFF) {
            if (should_emit_invalid_escape_error) {
                error_at(Diagnostics::An_extended_Unicode_escape_value_must_be_between_0x0_and_0x10FFFF_inclusive,
                         start + 1, pos - start - 1, nullptr);
            }
            is_invalid_extended_escape = true;
        }
        if (pos >= end) {
            if (should_emit_invalid_escape_error) error(Diagnostics::Unexpected_end_of_text);
            is_invalid_extended_escape = true;
        } else if (char_() == '}') {
            ++pos;
        } else {
            if (should_emit_invalid_escape_error) error(Diagnostics::Unterminated_Unicode_escape_sequence);
            is_invalid_extended_escape = true;
        }
        if (is_invalid_extended_escape) {
            token_flags_ |= Ast::TokenFlagsContainsInvalidEscape;
            return -1;
        }
        token_flags_ |= Ast::TokenFlagsExtendedUnicodeEscape;
    }
    return rune(hex_value);
}

Tup2<rune, bool> Scanner::scan_low_surrogate_escape(rune high) {
    if (char_() != '\\' || char_at(1) != 'u') return {0, false};
    auto saved_pos = pos;
    auto saved_token_flags = token_flags_;
    auto low = scan_unicode_escape(false);
    if (StringUtil::is_low_surrogate(low)) return {StringUtil::surrogate_pair_to_code_point(high, low), true};
    pos = saved_pos;
    token_flags_ = saved_token_flags;
    return {0, false};
}

rune Scanner::peek_unicode_escape() {
    if (char_at(1) == 'u') {
        auto save_pos = pos;
        auto save_token_flags = token_flags_;
        auto code_point = scan_unicode_escape(false);
        pos = save_pos;
        token_flags_ = save_token_flags;
        return code_point;
    }
    return -1;
}

Ast::Kind Scanner::scan_number() {
    auto start = pos;
    while (StringUtil::is_digit(char_())) pos++;
    if (int n = pos - start; n && n < 16 && (n == 1 || text[start] != '0'))
        if (auto ch = char_(); ch < 0 || ch < Utf8::rune_self && !is_ascii_identifier_part[ch] && ch != '.') {
            token_value_ = text.sub(start, pos);
            return Ast::KindNumericLiteral;
        }
    pos = start;
    Str fixed_part{};
    if (char_() == '0') {
        ++pos;
        if (char_() == '_') {
            token_flags_ |= Ast::TokenFlagsContainsSeparator | Ast::TokenFlagsContainsInvalidSeparator;
            error_at(Diagnostics::Numeric_separators_are_not_allowed_here, pos, 1, nullptr);
            pos = start;
            fixed_part = scan_number_fragment();
        } else {
            auto [digits, is_octal] = scan_digits();
            if (digits == "") {
                fixed_part = "0";
            } else if (!is_octal) {
                token_flags_ |= Ast::TokenFlagsContainsLeadingZero;
                fixed_part = digits;
            } else {
                auto [val, _1] = Strconv::parse_int(digits, 8, 64);
                token_value_ = Strconv::format_int(val, 10);
                token_flags_ |= Ast::TokenFlagsOctal;
                auto with_minus = token_ == Ast::KindMinusToken;
                auto literal = (with_minus ? Str("-") : "") + "0o" + Strconv::format_int(val, 8);
                if (with_minus) start--;
                error_at(Diagnostics::Octal_literals_are_not_allowed_Use_the_syntax_0, start, pos - start,
                         Args(literal));
                return Ast::KindNumericLiteral;
            }
        }
    } else {
        fixed_part = scan_number_fragment();
    }
    auto fixed_part_end = pos;
    Str fractional_part = "";
    Str exponent_preamble = "";
    Str exponent_part = "";
    if (char_() == '.') {
        ++pos;
        fractional_part = scan_number_fragment();
    }
    auto end = pos;
    if (char_() == 'E' || char_() == 'e') {
        ++pos;
        token_flags_ |= Ast::TokenFlagsScientific;
        if (char_() == '+' || char_() == '-') pos++;
        auto start_numeric_part = pos;
        exponent_part = scan_number_fragment();
        if (exponent_part == "") {
            error(Diagnostics::Digit_expected);
        } else {
            exponent_preamble = text.sub(end, start_numeric_part);
            end = pos;
        }
    }
    if (token_flags_ & Ast::TokenFlagsContainsSeparator) {
        token_value_ = fixed_part;
        if (fractional_part != "") token_value_ += Str(".") + fractional_part;
        if (exponent_part != "") token_value_ += exponent_preamble + exponent_part;
    } else {
        token_value_ = text.sub(start, end);
    }
    if (token_flags_ & Ast::TokenFlagsContainsLeadingZero) {
        error_at(Diagnostics::Decimals_with_leading_zeros_are_not_allowed, start, pos - start, nullptr);
        token_value_ = JsNum::number_string(JsNum::from_string(token_value_));
        return Ast::KindNumericLiteral;
    }
    Ast::Kind result{};
    if (fixed_part_end == pos) {
        result = scan_big_int_suffix();
    } else {
        token_value_ = JsNum::number_string(JsNum::from_string(token_value_));
        result = Ast::KindNumericLiteral;
    }
    auto [ch, _2] = char_and_size();
    if (is_identifier_start(ch)) {
        auto id_start = pos;
        auto id = scan_identifier_parts(IdentifierVariantStandard);
        if (result != Ast::KindBigIntLiteral && len(id) == 1 && text[id_start] == 'n') {
            if (token_flags_ & Ast::TokenFlagsScientific) {
                error_at(Diagnostics::A_bigint_literal_cannot_use_exponential_notation, start, pos - start, nullptr);
                return result;
            }
            if (fixed_part_end < id_start) {
                error_at(Diagnostics::A_bigint_literal_must_be_an_integer, start, pos - start, nullptr);
                return result;
            }
        }
        error_at(Diagnostics::An_identifier_or_keyword_cannot_immediately_follow_a_numeric_literal, id_start,
                 pos - id_start, nullptr);
        pos = id_start;
    }
    return result;
}

Str Scanner::scan_number_fragment() {
    auto start = pos;
    bool allow_separator = false;
    bool is_previous_token_separator = false;
    Strings::Builder result{};
    while (true) {
        auto before = pos;
        scan_ascii_while([&](u8 b) { return b >= '0' && b <= '9'; });
        if (pos > before) {
            allow_separator = true;
            is_previous_token_separator = false;
        }
        if (char_() == '_') {
            token_flags_ |= Ast::TokenFlagsContainsSeparator;
            if (allow_separator) {
                allow_separator = false;
                is_previous_token_separator = true;
                result.write_string(text.sub(start, pos));
            } else {
                token_flags_ |= Ast::TokenFlagsContainsInvalidSeparator;
                if (is_previous_token_separator)
                    error_at(Diagnostics::Multiple_consecutive_numeric_separators_are_not_permitted, pos, 1, nullptr);
                else error_at(Diagnostics::Numeric_separators_are_not_allowed_here, pos, 1, nullptr);
            }
            ++pos;
            start = pos;
            continue;
        }
        break;
    }
    if (is_previous_token_separator) {
        token_flags_ |= Ast::TokenFlagsContainsInvalidSeparator;
        error_at(Diagnostics::Numeric_separators_are_not_allowed_here, pos - 1, 1, nullptr);
    }
    if (result.len() == 0) return text.sub(start, pos);
    result.write_string(text.sub(start, pos));
    return Name(result.view());
}

Tup2<Str, bool> Scanner::scan_digits() {
    auto start = pos;
    bool is_octal = true;
    while (StringUtil::is_digit(char_())) {
        if (!StringUtil::is_octal_digit(char_())) is_octal = false;
        ++pos;
    }
    return {text.sub(start, pos), is_octal};
}

Str Scanner::scan_hex_digits(int min_count, bool scan_as_many_as_possible, bool can_have_separators) {
    int digit_count = 0;
    auto start = pos;
    bool allow_separator = false;
    bool is_previous_token_separator = false;
    while (digit_count < min_count || scan_as_many_as_possible) {
        if (auto ch = char_(); StringUtil::is_hex_digit(ch)) {
            allow_separator = can_have_separators;
            is_previous_token_separator = false;
            ++digit_count;
        } else if (can_have_separators && ch == '_') {
            token_flags_ |= Ast::TokenFlagsContainsSeparator;
            if (allow_separator) {
                allow_separator = false;
                is_previous_token_separator = true;
            } else if (is_previous_token_separator) {
                error_at(Diagnostics::Multiple_consecutive_numeric_separators_are_not_permitted, pos, 1, nullptr);
            } else {
                error_at(Diagnostics::Numeric_separators_are_not_allowed_here, pos, 1, nullptr);
            }
        } else {
            break;
        }
        ++pos;
    }
    if (is_previous_token_separator)
        error_at(Diagnostics::Numeric_separators_are_not_allowed_here, pos - 1, 1, nullptr);
    if (digit_count < min_count) return "";
    auto digits = text.sub(start, pos);
    if (token_flags_ & Ast::TokenFlagsContainsSeparator) digits = Strings::replace_all(digits, "_", "");
    return Strings::to_lower(digits);
}

Str Scanner::scan_binary_or_octal_digits(i32 base) {
    Strings::Builder sb{};
    bool allow_separator = false;
    bool is_previous_token_separator = false;
    while (true) {
        if (auto ch = char_(); StringUtil::is_digit(ch) && ch - '0' < base) {
            sb.write_byte(u8(ch));
            allow_separator = true;
            is_previous_token_separator = false;
        } else if (ch == '_') {
            token_flags_ |= Ast::TokenFlagsContainsSeparator;
            if (allow_separator) {
                allow_separator = false;
                is_previous_token_separator = true;
            } else if (is_previous_token_separator) {
                error_at(Diagnostics::Multiple_consecutive_numeric_separators_are_not_permitted, pos, 1, nullptr);
            } else {
                error_at(Diagnostics::Numeric_separators_are_not_allowed_here, pos, 1, nullptr);
            }
        } else {
            break;
        }
        ++pos;
    }
    if (is_previous_token_separator)
        error_at(Diagnostics::Numeric_separators_are_not_allowed_here, pos - 1, 1, nullptr);
    return Name(sb.view());
}

Ast::Kind Scanner::scan_big_int_suffix() {
    if (char_() == 'n') {
        this->token_value_ += "n";
        if (token_flags_ & Ast::TokenFlagsBinaryOrOctalSpecifier)
            this->token_value_ = JsNum::parse_pseudo_big_int(this->token_value_) + "n";
        ++pos;
        return Ast::KindBigIntLiteral;
    }
    token_value_ = JsNum::number_string(JsNum::from_string(token_value_));
    return Ast::KindNumericLiteral;
}

void Scanner::scan_invalid_character() {
    auto [_1, size] = char_and_size();
    error_at(Diagnostics::Invalid_character, pos, size, nullptr);
    pos += size;
    token_ = Ast::KindUnknown;
}

Ast::Kind get_identifier_token(Str str) {
    if (auto keyword = lookup_keyword(str); keyword != Ast::KindUnknown) return keyword;
    return Ast::KindIdentifier;
}

bool is_valid_identifier(Str s) {
    if (len(s) == 0) return false;
    for (auto [i, ch] : Runes(s))
        if (i == 0 && !is_identifier_start(ch) || i != 0 && !is_identifier_part(ch)) return false;
    return true;
}

bool is_word_character(rune ch) { return StringUtil::is_ascii_letter(ch) || StringUtil::is_digit(ch) || ch == '_'; }

bool is_identifier_start(rune ch) {
    return StringUtil::is_ascii_letter(ch) || ch == '_' || ch == '$'
        || ch >= Utf8::rune_self && StringUtil::is_unicode_identifier_start(ch);
}

bool is_identifier_part(rune ch) { return is_identifier_part_ex(ch, Core::LanguageVariantStandard); }

bool is_identifier_part_ex(rune ch, Core::LanguageVariant language_variant) {
    return is_word_character(ch) || ch == '$' || ch >= Utf8::rune_self && StringUtil::is_unicode_identifier_part(ch)
        || language_variant == Core::LanguageVariantJSX && ch == '-';
}

Str token_to_string(Ast::Kind token) { return token_to_text[token]; }

Ast::Kind string_to_token(Str s) {
    auto [kind, ok] = text_to_token.find(s);
    if (ok) return kind;
    return Ast::KindUnknown;
}

Slice<Str> get_viable_keyword_suggestions() {
    auto result = make_slice<Str>(0, len(text_to_keyword));
    for (auto [text, _] : text_to_keyword)
        if (len(text) > 2) result.push(text);
    return result;
}

int skip_trivia(Str text, int pos) { return skip_trivia_ex(text, pos, nullptr); }

int skip_trivia_ex(Str text, int pos, SkipTriviaOptions* options) {
    if (Ast::position_is_synthesized(pos)) return pos;
    SkipTriviaOptions none{};
    if (!options) options = &none;
    auto text_len = len(text);
    bool can_consume_star = false;
    while (true) {
        if (pos >= text_len) return pos;
        auto [ch, size] = Utf8::decode_rune_in_string(text.from(pos));
        switch (ch) {
            case '\r':
                if (pos + 1 < text_len && text[pos + 1] == '\n') pos++;
                [[fallthrough]];
            case '\n':
                ++pos;
                if (options->stop_after_line_break) return pos;
                can_consume_star = options->in_jsdoc;
                continue;
            case '\t':
            case 0xb:
            case 0xc:
            case ' ': pos++; continue;
            case '/': {
                if (options->stop_at_comments) break;
                if (pos + 1 < text_len) {
                    if (text[pos + 1] == '/') {
                        pos += 2;
                        while (pos < text_len) {
                            auto [ch, size] = Utf8::decode_rune_in_string(text.from(pos));
                            if (StringUtil::is_line_break(ch)) break;
                            pos += size;
                        }
                        can_consume_star = false;
                        continue;
                    }
                    if (text[pos + 1] == '*') {
                        pos += 2;
                        while (pos < text_len) {
                            if (text[pos] == '*' && pos + 1 < text_len && text[pos + 1] == '/') {
                                pos += 2;
                                break;
                            }
                            auto [_1, size] = Utf8::decode_rune_in_string(text.from(pos));
                            pos += size;
                        }
                        can_consume_star = false;
                        continue;
                    }
                }
                break;
            }
            case '<':
            case '|':
            case '=':
            case '>':
                if (is_conflict_marker_trivia(text, pos)) {
                    pos = scan_conflict_marker_trivia(text, pos, nullptr);
                    can_consume_star = false;
                    continue;
                }
                break;
            case '#':
                if (pos == 0 && is_shebang_trivia(text, pos)) {
                    pos = scan_shebang_trivia(text, pos);
                    can_consume_star = false;
                    continue;
                }
                break;
            case '*':
                if (can_consume_star) {
                    ++pos;
                    can_consume_star = false;
                    continue;
                }
                break;
            default:
                if (ch > rune(max_ascii_character) && StringUtil::is_white_space_like(ch)) {
                    pos += size;
                    continue;
                }
                break;
        }
        return pos;
    }
}

bool is_conflict_marker_trivia(Str text, int pos) {
    if (pos < 0) panic(Str("pos < 0"));
    if (pos + 1 >= len(text) || text[pos + 1] != text[pos]) return false;
    auto at_line_start = pos == 0 || StringUtil::is_line_break(rune(text[pos - 1]));
    if (!at_line_start && text[pos - 1] > max_ascii_character) {
        auto [prev, _1] = Utf8::decode_last_rune_in_string(text.to(pos));
        at_line_start = StringUtil::is_line_break(prev);
    }
    if (at_line_start) {
        auto ch = text[pos];
        if ((pos + merge_conflict_marker_length) < len(text)) {
            for (int i = 0; i < merge_conflict_marker_length; ++i)
                if (text[pos + i] != ch) return false;
            return ch == '=' || text[pos + merge_conflict_marker_length] == ' ';
        }
    }
    return false;
}

int scan_conflict_marker_trivia(Str text, int pos,
                                Func<void(Diagnostics::Message*, int, int, Slice<Any>)> report_error) {
    if (report_error != nullptr)
        report_error(Diagnostics::Merge_conflict_marker_encountered, pos, merge_conflict_marker_length, nullptr);
    auto [ch, size] = Utf8::decode_rune_in_string(text.from(pos));
    auto length = len(text);
    if (ch == '<' || ch == '>') {
        while (pos < length && !StringUtil::is_line_break(ch)) {
            pos += size;
            tie(ch, size) = Utf8::decode_rune_in_string(text.from(pos));
        }
    } else {
        if (ch != '|' && ch != '=') panic(Str("Assertion failed: ch must be either '|' or '='"));
        while (pos < length) {
            auto current_char = text[pos];
            if ((current_char == '=' || current_char == '>') && rune(current_char) != ch
                && is_conflict_marker_trivia(text, pos))
                break;
            ++pos;
        }
    }
    return pos;
}

bool is_shebang_trivia(Str text, int pos) {
    if (len(text) < 2) return false;
    if (pos != 0) panic(Str("Shebangs check must only be done at the start of the file"));
    return text[0] == '#' && text[1] == '!';
}

int scan_shebang_trivia(Str text, int pos) {
    pos += 2;
    while (pos < len(text)) {
        auto [ch, size] = Utf8::decode_rune_in_string(text.from(pos));
        if (StringUtil::is_line_break(ch)) break;
        pos += size;
    }
    return pos;
}

Scanner* get_scanner_for_source_file(Ast::SourceFile* source_file, int pos) {
    auto s = new_scanner();
    s->text = source_file->text();
    s->pos = pos;
    s->end = len(s->text);
    s->language_variant = source_file->language_variant;
    s->scan();
    return s;
}

Ast::Kind scan_token_at_position(Ast::SourceFile* source_file, int pos) {
    return get_scanner_for_source_file(source_file, pos)->token_;
}

Core::TextRange get_range_of_token_at_position(Ast::SourceFile* source_file, int pos) {
    auto s = get_scanner_for_source_file(source_file, pos);
    return Core::new_text_range(s->token_start_, s->pos);
}

int get_token_pos_of_node(Ast::Node* node, Ast::SourceFile* source_file, bool include_jsdoc) {
    if (Ast::node_is_missing(node)) return node->pos();
    if (Ast::is_jsdoc_node(node) || node->kind == Ast::KindJsxText) {
        SkipTriviaOptions stop{.stop_at_comments = true};
        return skip_trivia_ex(source_file->text(), node->pos(), &stop);
    }
    if (include_jsdoc && len(node->jsdoc(source_file)) > 0)
        return get_token_pos_of_node(node->jsdoc(source_file)[0], source_file, false);
    SkipTriviaOptions jsdoc{.in_jsdoc = (node->flags & Ast::NodeFlagsJSDoc) != Ast::NodeFlags(0)};
    return skip_trivia_ex(source_file->text(), node->pos(), &jsdoc);
}

Core::TextRange get_error_range_for_arrow_function(Ast::SourceFile* source_file, Ast::Node* node) {
    auto pos = skip_trivia(source_file->text(), node->pos());
    auto body = node->body();
    if (body && body->kind == Ast::KindBlock) {
        auto start_line = get_ecma_line_of_position(source_file, body->pos());
        auto end_line = get_ecma_line_of_position(source_file, body->end());
        if (start_line < end_line)
            return Core::new_text_range(pos, get_ecma_end_line_position(source_file, start_line) + 1);
    }
    return Core::new_text_range(pos, node->end());
}

Ast::Node* find_originating_jsdoc_satisfies_tag(Ast::SourceFile* source_file, Ast::Node* node) {
    auto target_type = node->as_satisfies_expression()->type;
    if (!(target_type->flags & Ast::NodeFlagsReparsed)) return nullptr;
    for (auto current = node->parent; current; current = current->parent) {
        if (!(current->flags & Ast::NodeFlagsHasJSDoc)) continue;
        Ast::Node* first_satisfies_tag{};
        for (auto js_doc : current->eager_jsdoc(source_file)) {
            if (auto tags = js_doc->as_jsdoc()->tags; tags) {
                for (auto tag : tags->nodes) {
                    if (!Ast::is_jsdoc_satisfies_tag(tag)) continue;
                    if (!first_satisfies_tag) first_satisfies_tag = tag;
                    if (auto type_expr = tag->as_jsdoc_satisfies_tag()->type_expression; type_expr) {
                        if (auto t = type_expr->type(); t && t->loc == target_type->loc) return tag;
                    }
                }
            }
        }
        return first_satisfies_tag;
    }
    return nullptr;
}

COLD Core::TextRange get_error_range_for_node(Ast::SourceFile* source_file, Ast::Node* node) {
    auto error_node = node;
    switch (node->kind) {
        case Ast::KindSourceFile: {
            auto pos = skip_trivia(source_file->text(), 0);
            if (pos == len(source_file->text())) return Core::new_text_range(0, 0);
            return get_range_of_token_at_position(source_file, pos);
        }
        case Ast::KindFunctionDeclaration:
        case Ast::KindMethodDeclaration:
            if (node->flags & Ast::NodeFlagsReparsed) {
                error_node = node;
                break;
            }
            [[fallthrough]];
        case Ast::KindVariableDeclaration:
        case Ast::KindBindingElement:
        case Ast::KindClassDeclaration:
        case Ast::KindInterfaceDeclaration:
        case Ast::KindModuleDeclaration:
        case Ast::KindEnumDeclaration:
        case Ast::KindEnumMember:
        case Ast::KindFunctionExpression:
        case Ast::KindGetAccessor:
        case Ast::KindSetAccessor:
        case Ast::KindTypeAliasDeclaration:
        case Ast::KindJSTypeAliasDeclaration:
        case Ast::KindPropertyDeclaration:
        case Ast::KindPropertySignature:
        case Ast::KindNamespaceImport: error_node = Ast::get_name_of_declaration(node); break;
        case Ast::KindClassExpression: error_node = node->name(); break;
        case Ast::KindArrowFunction: return get_error_range_for_arrow_function(source_file, node);
        case Ast::KindCaseClause:
        case Ast::KindDefaultClause: {
            auto start = skip_trivia(source_file->text(), node->pos());
            auto end = node->end();
            auto statements = node->statements();
            if (len(statements) != 0) end = statements[0]->pos();
            return Core::new_text_range(start, end);
        }
        case Ast::KindReturnStatement:
        case Ast::KindYieldExpression: {
            return get_range_of_token_at_position(source_file, skip_trivia(source_file->text(), node->pos()));
        }
        case Ast::KindSatisfiesExpression: {
            if (auto js_doc_satisfies_tag = find_originating_jsdoc_satisfies_tag(source_file, node);
                js_doc_satisfies_tag)
                return get_range_of_token_at_position(
                    source_file, skip_trivia(source_file->text(), js_doc_satisfies_tag->tag_name()->pos()));
            auto pos = skip_trivia(source_file->text(), node->as_satisfies_expression()->expression->end());
            return get_range_of_token_at_position(source_file, pos);
        }
        case Ast::KindConstructor: {
            if (node->flags & Ast::NodeFlagsReparsed) {
                error_node = node;
                break;
            }
            auto scanner = get_scanner_for_source_file(source_file, node->pos());
            auto start = scanner->token_start();
            while (scanner->token() != Ast::KindConstructorKeyword && scanner->token() != Ast::KindStringLiteral
                   && scanner->token() != Ast::KindEndOfFile) {
                scanner->scan();
            }
            return Core::new_text_range(start, scanner->token_end());
        }
    }
    if (!error_node) return get_range_of_token_at_position(source_file, node->pos());
    auto pos = error_node->pos();
    if (!Ast::node_is_missing(error_node) && !Ast::is_jsx_text(error_node)) pos = skip_trivia(source_file->text(), pos);
    return Core::new_text_range(pos, error_node->end());
}

int compute_line_of_position(Slice<Core::TextPos> line_starts, int pos) {
    int low = 0;
    auto high = len(line_starts) - 1;
    while (low <= high) {
        auto middle = low + ((high - low) >> 1);
        if (auto value = int(line_starts[middle]); value < pos) low = middle + 1;
        else if (value > pos) high = middle - 1;
        else return middle;
    }
    return low - 1;
}

int get_ecma_line_of_position(Ast::SourceFile* source_file, int pos) {
    return compute_line_of_position(source_file->ecma_line_map(), pos);
}

Tup2<int, Core::UTF16Offset> get_ecma_line_and_utf16_character_of_position(Ast::SourceFile* source_file, int pos) {
    int line{};
    Core::UTF16Offset character{};
    auto line_map = source_file->ecma_line_map();
    line = compute_line_of_position(line_map, pos);
    character = Core::utf16_len(source_file->text().sub(line_map[line], pos));
    return {line, character};
}

int get_ecma_end_line_position(Ast::SourceFile* source_file, int line) {
    auto pos = int(source_file->ecma_line_map()[line]);
    while (true) {
        auto [ch, size] = Utf8::decode_rune_in_string(source_file->text().from(pos));
        if (size == 0 || StringUtil::is_line_break(ch)) return pos - 1;
        pos += size;
    }
}

int get_ecma_position_of_line_and_byte_offset(Ast::SourceFile* source_file, int line, int byte_offset) {
    return compute_position_of_line_and_byte_offset(source_file->ecma_line_map(), line, byte_offset);
}

int compute_position_of_line_and_byte_offset(Slice<Core::TextPos> line_starts, int line, int byte_offset) {
    if (line < 0 || line >= len(line_starts))
        panic(Fmt::sprintf("Bad line number. Line: %d, lineStarts.length: %d.", Args(line, len(line_starts))));
    return int(line_starts[line]) + byte_offset;
}

Iter::Seq<Ast::CommentRange> get_leading_comment_ranges(Ast::NodeFactory* f, Str text, int pos) {
    return iterate_comment_ranges(f, text, pos, false);
}

Iter::Seq<Ast::CommentRange> get_trailing_comment_ranges(Ast::NodeFactory* f, Str text, int pos) {
    return iterate_comment_ranges(f, text, pos, true);
}

Iter::Seq<Ast::CommentRange> iterate_comment_ranges(Ast::NodeFactory* f, Str text, int pos0, bool trailing) {
    int& pos = *alloc<int>(pos0);
    return own([=, &pos](Func<bool(Ast::CommentRange)> yield) mutable {
        auto collecting = trailing;
        if (pos == 0) {
            collecting = true;
            if (is_shebang_trivia(text, pos)) pos = scan_shebang_trivia(text, pos);
        }
        while (pos >= 0 && pos < len(text)) {
            auto [ch, size] = Utf8::decode_rune_in_string(text.from(pos));
            switch (ch) {
                case '\r':
                    if (pos + 1 < len(text) && text[pos + 1] == '\n') pos++;
                    [[fallthrough]];
                case '\n':
                    ++pos;
                    if (trailing) return;
                    collecting = true;
                    continue;
                case '\t':
                case 0xb:
                case 0xc:
                case ' ': pos++; continue;
                case '/': {
                    u8 next_char{};
                    if (pos + 1 < len(text)) next_char = text[pos + 1];
                    if (next_char == '/' || next_char == '*') {
                        Ast::Kind kind =
                            next_char == '/' ? Ast::KindSingleLineCommentTrivia : Ast::KindMultiLineCommentTrivia;
                        auto start_pos = pos;
                        pos += 2;
                        if (next_char == '/') {
                            while (pos < len(text)) {
                                auto [c, s] = Utf8::decode_rune_in_string(text.from(pos));
                                if (StringUtil::is_line_break(c)) break;
                                pos += s;
                            }
                        } else {
                            if (auto i = Strings::index(text.from(pos), "*/"); i >= 0) pos += i + 2;
                            else pos = len(text);
                        }
                        if (collecting && !yield(f->new_comment_range(kind, start_pos, pos))) return;
                        continue;
                    }
                    return;
                }
                default:
                    if (ch > Unicode::max_ascii && StringUtil::is_white_space_like(ch)) {
                        pos += size;
                        continue;
                    }
                    return;
            }
        }
    });
}

}
