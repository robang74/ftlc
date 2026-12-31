// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

namespace Emit {
static constexpr char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
void Output::number(int n) {
    u32 v = n < 0 ? u32(-n) << 1 | 1 : u32(n) << 1;
    do {
        mappings.write_byte(u8(digits[(v & 31) | (v > 31 ? 32 : 0)]));
        v >>= 5;
    } while (v);
}

void Output::map(int line, int source_column) {
    if (is_mapped) mappings.write_byte(',');
    is_mapped = true;
    number(column - mapped_column);
    number(0);
    number(line - mapped_line);
    number(source_column - mapped_source_column);
    mapped_column = column, mapped_line = line, mapped_source_column = source_column;
}

static int width(u8 c) { return c < 0x80 || c >= 0xC0 && c < 0xF0 ? 1 : c >= 0xF0 ? 2 : 0; }

void Output::put(Str s) {
    text.write_string(s);
    if (!len(lines)) return;
    for (int i = 0; i < s.n; ++i) {
        if (s[i] != '\n') {
            column += width(u8(s[i]));
            continue;
        }
        mappings.write_byte(';');
        column = mapped_column = 0;
        is_mapped = false;
    }
}

void Output::copy(int from, int to) {
    while (!text.len() && from < to && source[from] == '\n') from++;
    if (from >= to) return;
    if (!len(lines)) return text.write_string(source.sub(from, to));
    int line = int(std::upper_bound(lines.begin(), lines.end(), Core::TextPos(from)) - lines.begin()) - 1;
    int source_column = 0;
    for (int i = lines[line]; i < from; ++i) source_column += width(u8(source[i]));
    auto is_word = [](u8 c) { return isalnum(c) || c == '_' || c == '$' || c == '#' || c >= 0x80; };
    int copied = from;
    bool in_word = false;
    for (int i = from; i < to; ++i) {
        auto c = u8(source[i]);
        if (is_word(c) && !in_word || strchr("\"'`({[", c)) {
            put(source.sub(copied, i));
            copied = i;
            map(line, source_column);
        }
        in_word = is_word(c);
        source_column += width(c);
        if (c == '\n') line++, source_column = 0;
    }
    put(source.sub(copied, to));
}

void Edits::sort() {
    std::sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b) {
        if (a.from != b.from) return a.from < b.from;
        if (a.closes != b.closes) return a.closes;
        return a.closes ? a.order > b.order : a.order < b.order;
    });
}

void Edits::write(Output& out, const Piece& piece) {
    if (piece.to < 0) return out.put(piece.text);
    auto [_, from, to, order] = piece;
    if (from == to) return;
    int at = from, closed = -1, closed_order = 0;
    auto first =
        std::lower_bound(edits.begin(), edits.end(), from, [](const Edit& e, int from) { return e.from < from; });
    for (int i = int(first - edits.begin()); i < len(edits) && edits[i].from <= to; ++i) {
        auto& e = edits[i];
        if (e.from < at
            || (e.closes ? e.from == from && from < to || e.from == closed && e.order > closed_order
                         : e.from == to && from < to || e.to > to))
            continue;
        if (e.order < order && (e.closes ? e.from == to : e.from == from && (e.to == from || e.to == to))) continue;
        out.copy(at, e.from);
        at = max(at, e.to);
        if (e.to > e.from) closed = e.to, closed_order = e.order;
        auto pieces = e.pieces;
        for (auto p : pieces) {
            if (e.from <= p.from && p.to <= e.to && e.from < e.to)
                p.order = max(p.order, e.order + 1);
            write(out, p);
        }
    }
    out.copy(at, to);
}

Str SourceEdits::indent(Ast::Node* n) {
    int from = at(n);
    while (from > 0 && src[from - 1] != '\n') from--;
    int to = from;
    while (to < src.n && (src[to] == ' ' || src[to] == '\t')) to++;
    return src.sub(from, to);
}

Str SourceEdits::step(Ast::Node* n) {
    auto members = n->members();
    Str outer = indent(n), inner = len(members) ? indent(members[0]) : outer;
    return inner.n > outer.n && Strings::has_prefix(inner, outer) ? inner.from(outer.n) : Str("    ");
}

int SourceEdits::leading(Ast::Node* n) {
    int from = n->pos(), to = at(n);
    if (!from) return to;
    auto between = src.sub(from, to);
    int line = Strings::index_byte(between, '\n'), comment = Strings::index(between, "/*");
    return line >= 0 && (comment < 0 || comment > line) ? from + line : from;
}

void SourceEdits::remove_comments(Ast::Node* n, bool keeps_documentation) {
    auto remove_in = [&](int from, int to) {
        for (int i = from; i + 1 < to; ++i) {
            bool is_line = src[i + 1] == '/';
            if (src[i] != '/' || !is_line && src[i + 1] != '*') continue;
            int size = Strings::index(src.sub(i + 2, to), is_line ? Str("\n") : Str("*/"));
            int start = i, end = size < 0 ? to : i + 2 + size + (is_line ? 0 : 2);
            i = end - 1;
            char kind = start + 2 < to ? src[start + 2] : ' ';
            if (kind == '!' || is_line && kind == '/' || keeps_documentation && kind == '*') continue;
            while (start > from && (src[start - 1] == ' ' || src[start - 1] == '\t')) start--;
            bool has_line = start > from && src[start - 1] == '\n' && end < to && src[end] == '\n';
            bool is_break = !is_line && Strings::contains(src.sub(start, end), "\n");
            change(start - has_line, end, has_line || is_line ? Str() : is_break ? Str("\n") : Str(" "));
        }
    };
    if (keeps_documentation && Ast::is_block(n)) return;
    int at = n->pos();
    n->for_each_child([&](Ast::Node* child) {
        if (child->pos() < at || !is_written(child)) return false;
        remove_in(at, child->pos());
        remove_comments(child, keeps_documentation);
        at = child->end();
        return false;
    });
    if (n->kind != Ast::KindJsxText) remove_in(at, at == n->pos() ? this->at(n) : n->end());
}

bool SourceEdits::is_named(Str name) {
    auto is_part = [&](int i) { return i >= 0 && i < src.n && Scanner::is_identifier_part(u8(src[i])); };
    for (int from = 0, found; (found = Strings::index(src.from(from), name)) >= 0; from += found + 1)
        if (!is_part(from + found - 1) && !is_part(from + found + name.n)) return true;
    return false;
}

Str SourceEdits::unique(Str base, int from) {
    auto& i = numbers.ref(base);
    for (i = max(i, from);; ++i)
        if (Str name = i ? base + "_" + Strconv::itoa(i) : base; !is_named(name) && names.add_if_absent(name))
            return name;
}

Str SourceEdits::new_variable() {
    for (int i = letters++;; i = letters++) {
        char letter[] = {'_', char('a' + i % 26)};
        Str name = copy_str({letter, 2}) + (i < 26 ? Str() : Strconv::itoa(i / 26));
        if (!is_named(name) && names.add_if_absent(name)) return name;
    }
}

void SourceEdits::remove_node(Ast::Node* n) {
    if (is_any<Ast::KindIfStatement, Ast::KindForStatement, Ast::KindForInStatement, Ast::KindForOfStatement,
               Ast::KindWhileStatement, Ast::KindDoStatement, Ast::KindLabeledStatement, Ast::KindWithStatement>(
            n->parent->kind))
        return replace(n, ";");
    return remove(leading(n), n->end());
}

Str quoted(Str s) { return "\"" + Printer::escape_string(s, '"') + "\""; }

static Str base64(Str s) {
    Strings::Builder b;
    for (int i = 0; i < s.n; i += 3) {
        u32 bits = 0;
        for (int j = 0; j < 3; ++j) bits = bits << 8 | (i + j < s.n ? u8(s[i + j]) : 0);
        for (int j = 0; j < 4; ++j) b.write_byte(i + j > s.n ? '=' : digits[bits >> (18 - 6 * j) & 63]);
    }
    return b.string();
}

Str source_map(Output& out, Core::CompilerOptions* options, TsPath::RootedFilePath file, Str source) {
    Str root = TsPath::normalize_slashes(options->source_root);
    if (root != "") root = ",\"sourceRoot\":" + quoted(TsPath::ensure_trailing_directory_separator(root));
    Strings::Builder b;
    b.write_string("{\"version\":3,\"file\":" + quoted(file.base_name()) + root + ",\"sources\":[" + quoted(source)
                   + "],");
    if (options->inline_sources == Core::TSTrue) b.write_string("\"sourcesContent\":[" + quoted(out.source) + "],");
    b.write_string("\"names\":[],\"mappings\":" + quoted(out.mappings.string()) + "}");
    return b.string();
}

}
