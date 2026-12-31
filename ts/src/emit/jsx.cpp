// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

namespace Emit {
static const char entity_table[] = {
#embed "../lib/entities.txt"
};

static Str decoded(Str s) {
    Strings::Builder b;
    for (int i = 0; i < s.n; ++i) {
        int end = s[i] == '&' ? Strings::index_byte(s.from(i), ';') : -1;
        Str name = end > 1 && end < 12 ? s.sub(i + 1, i + end) : Str();
        rune r = 0;
        if (name.n && name[0] == '#') {
            bool is_hex = name.n > 1 && name[1] == 'x';
            char* last;
            r = rune(strtol(name.p + 1 + is_hex, &last, is_hex ? 16 : 10));
            if (last != name.p + name.n) r = 0;
        } else if (name.n) {
            static const Str table(entity_table, sizeof entity_table);
            Str entry = "\n" + name + " ";
            if (Strings::has_prefix(table, name + " ")) r = '"';
            if (int at = Strings::index(table, entry); at >= 0) r = strtol(table.p + at + entry.n, nullptr, 10);
        }
        if (r) b.write_rune(r), i += end;
        else b.write_byte(s[i]);
    }
    return b.string();
}

static Str child_text(Str s) {
    Strings::Builder b;
    auto lines = Strings::split(s, "\n");
    bool is_first = true;
    for (int i = 0; i < len(lines); ++i) {
        Str line = Strings::trim_right(lines[i], "\r");
        if (i) line = Strings::trim_left(line, " \t\v\f");
        if (i + 1 < len(lines)) line = Strings::trim_right(line, " \t\v\f");
        if (!line.n) continue;
        if (!std::exchange(is_first, false)) b.write_byte(' ');
        b.write_string(decoded(line));
    }
    return b.string();
}

Str JavaScript::jsx_tag(Node* tag) {
    if (Ast::is_jsx_namespaced_name(tag))
        return quoted(tag->as_jsx_namespaced_name()->namespace_->text() + ":" + tag->name()->text());
    if (Ast::is_identifier(tag) && !Ast::is_property_access_expression(tag->parent)
        && Scanner::is_intrinsic_jsx_name(tag->text()))
        return quoted(tag->text());
    if (tag->kind == Ast::KindThisKeyword) return this_name == "" ? Str("this") : this_name;
    return Ast::is_property_access_expression(tag) ? jsx_tag(tag->expression()) + "." + tag->name()->text()
                                                   : entity(tag, tag);
}

Str JavaScript::jsx_function(Str name) {
    Str module = program->get_jsx_runtime_import_specifier(file->path_key()).a;
    if (name == "createElement") module = module.to(Strings::last_index_byte(module, '/'));
    jsx_functions.set(name, module);
    if (!is_commonjs) {
        if (!jsx_names.has(name)) jsx_names.set(name, own("_" + name));
        return jsx_names[name];
    }
    if (!jsx_modules.has(module))
        jsx_modules.set(module,
                        unique(Strings::replace_all(module.from(Strings::last_index_byte(module, '/') + 1), "-", "_")));
    Str place = jsx_modules[module] + "." + name;
    return name == "Fragment" ? place : "(0, " + place + ")";
}

Pieces JavaScript::jsx_attributes(Slice<Node*> attributes, Pieces children, bool is_classic) {
    Pieces objects, current;
    bool is_open = false, has_spread = false;
    int count = 0;
    auto entry = [&](Pieces p) {
        if (!std::exchange(is_open, true)) current = joined("{ ");
        else add(current, ", ");
        add(current, p);
    };
    auto close = [&] {
        if (!std::exchange(is_open, false)) return;
        add(current, " }");
        if (count++) add(objects, ", ");
        add(objects, current);
    };
    bool is_native = target >= Core::ScriptTargetES2018;
    for (auto a : attributes) {
        if (Ast::is_jsx_spread_attribute(a)) {
            auto e = a->expression();
            has_spread = true;
            auto properties = Ast::is_object_literal_expression(e) ? e->properties() : Slice<Node*>();
            if (Core::some(properties, [](Node* p) {
                    return p->name() && Ast::is_identifier(p->name()) && p->name()->text() == "__proto__";
                }))
                properties = nullptr;
            if (is_native && len(properties))
                entry(joined(range(at(properties[0]), properties[len(properties) - 1]->end())));
            else if (is_native) entry(joined("...", part(e)));
            else {
                close();
                if (!count++) add(objects, "{}, ");
                else add(objects, ", ");
                add(objects, part(e));
            }
            visit(e);
            continue;
        }
        auto name = a->name();
        auto value = a->initializer();
        Str key = Ast::is_jsx_namespaced_name(name)
            ? quoted(name->as_jsx_namespaced_name()->namespace_->text() + ":" + name->name()->text())
            : Scanner::is_identifier_text(name->text(), Core::LanguageVariantStandard) ? name->text()
                                                                                       : quoted(name->text());
        entry(joined(key + ": ", value ? jsx_value(value) : joined("true")));
    }
    if (len(children)) entry(joined("children: ", children));
    close();
    if (!count) return joined(is_classic ? Str("null") : Str("{}"));
    return has_spread && !is_native ? joined("Object.assign(", objects, ")") : objects;
}

Pieces JavaScript::jsx_value(Node* n) {
    if (Ast::is_jsx_text(n)) {
        Str s = child_text(src.sub(n->pos(), n->end()));
        return s == "" ? Pieces() : joined(quoted(s));
    }
    if (Ast::is_string_literal(n)) return joined(quoted(decoded(src.sub(at(n) + 1, n->end() - 1))));
    auto e = Ast::is_jsx_expression(n) ? n->expression() : n;
    if (!e) return nullptr;
    auto value = joined(part(e));
    if (Ast::is_jsx_expression(n) && n->as_jsx_expression()->dot_dot_dot_token) value = joined("...", value);
    visit(e);
    return value;
}

void JavaScript::visit_jsx(Node* n) {
    bool is_fragment = Ast::is_jsx_fragment(n);
    auto opening = is_fragment ? nullptr : Ast::is_jsx_element(n) ? n->as_jsx_element()->opening_element.get() : n;
    auto list = is_fragment      ? n->as_jsx_fragment()->children.get()
        : Ast::is_jsx_element(n) ? n->as_jsx_element()->children.get()
                                 : nullptr;
    if ((is_any<Core::JsxEmitNone, Core::JsxEmitPreserve, Core::JsxEmitReactNative>(options->jsx))) {
        if (auto factory = c->get_jsx_factory_entity(n)) entity(factory, n);
        if (auto fragment = is_fragment ? c->get_jsx_fragment_factory_entity(n) : nullptr) entity(fragment, n);
        if (opening) {
            auto root = opening->tag_name();
            while (Ast::is_property_access_expression(root)) root = root->expression();
            bool is_tag =
                root == opening->tag_name() && Ast::is_identifier(root) && Scanner::is_intrinsic_jsx_name(root->text());
            if (auto to = Ast::is_identifier(root) && !is_tag ? rename(root) : Str(); to != "") {
                replace(root, to);
                if (Ast::is_jsx_element(n))
                    change(at(n->as_jsx_element()->closing_element->tag_name()),
                           n->as_jsx_element()->closing_element->tag_name()->end(), jsx_tag(opening->tag_name()));
            }
            erase_types(opening->type_argument_list());
            for (Node* a : opening->attributes()->properties())
                visit(a->kind == Ast::KindJsxSpreadAttribute ? a->expression() : a);
        }
        return visit_all(list);
    }
    bool is_classic = program->get_jsx_runtime_import_specifier(file->path_key()).a == "";
    if (!is_classic && !c->get_jsx_namespace_container_for_implicit_import(n))
        current(c->get_jsx_namespace(n), n);
    int slot = change(at(n), n->end());
    auto attributes = opening ? opening->attributes()->properties() : Slice<Node*>();
    Node* key = nullptr;
    bool has_spread = false, has_late_key = false;
    for (auto a : attributes)
        if (Ast::is_jsx_spread_attribute(a)) has_spread = true;
        else if (!Ast::is_jsx_namespaced_name(a->name()) && a->name()->text() == "key")
            key = a, has_late_key = has_spread;
    bool creates = is_classic || has_late_key;
    Pieces children;
    int count = 0;
    bool is_spread = false;
    if (list)
        for (auto child : list->nodes) {
            auto value = jsx_value(child);
            if (!len(value)) continue;
            is_spread |= Ast::is_jsx_expression(child) && child->as_jsx_expression()->dot_dot_dot_token;
            if (count++) add(children, ", ");
            add(children, value);
        }
    Str tag;
    if (opening) tag = jsx_tag(opening->tag_name());
    else if (!is_classic) tag = jsx_function("Fragment");
    else {
        auto fragment = c->get_jsx_fragment_factory_entity(n);
        tag = fragment ? entity(fragment, n) : react(n) + ".Fragment";
    }
    Pieces all;
    if (creates) {
        auto factory = c->get_jsx_factory_entity(n);
        Str create = !is_classic ? jsx_function("createElement")
            : factory            ? entity(factory, n)
                                 : react(n) + ".createElement";
        if (factory && Ast::is_identifier(factory) && is_commonjs && Strings::contains(create, "."))
            create = "(0, " + create + ")";
        all = joined(create + "(" + tag + ", ", jsx_attributes(attributes, nullptr, true));
        if (count) add(all, joined(", ", children));
    } else {
        if (count > 1 || is_spread) children = joined("[", children, "]");
        bool is_dev = options->jsx == Core::JsxEmitReactJSXDev, is_static = count > 1 || is_spread;
        auto others = Core::filter(attributes, [&](Node* a) { return a != key; });
        all = joined(jsx_function(is_dev          ? Str("jsxDEV")
                                      : is_static ? Str("jsxs")
                                                  : Str("jsx"))
                         + "(" + tag + ", ",
                     jsx_attributes(others, children, false));
        if (key) add(all, joined(", ", key->initializer() ? jsx_value(key->initializer()) : joined("true")));
        else if (is_dev) add(all, ", void 0");
        if (is_dev) {
            if (jsx_file == "") jsx_file = own("_jsxFileName");
            auto [line, column] = Scanner::get_ecma_line_and_utf16_character_of_position(file, at(n));
            add(all,
                ", " + Str(is_static ? Str("true") : Str("false")) + ", { fileName: " + jsx_file + ", lineNumber: "
                    + Strconv::itoa(line + 1) + ", columnNumber: " + Strconv::itoa(int(column) + 1) + " }, this");
        }
    }
    add(all, ")");
    edits[slot].pieces = all;
}

Str JavaScript::react(Node* place) {
    Str name = options->react_namespace == "" ? Str("React") : options->react_namespace;
    return current(name, place);
}

}
