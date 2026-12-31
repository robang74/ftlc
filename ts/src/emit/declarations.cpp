// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

namespace Emit {
int Declarations::modifiers(Ast::Node* n, u32 dropped) {
    int from = at(n);
    for (auto m : n->modifier_nodes())
        if (!is_written(m) && !(Ast::modifier_to_flag(m->kind) & dropped))
            before(from, Str(Scanner::token_to_string(m->kind)) + " ");
    for (auto m : n->modifier_nodes()) {
        if (!is_written(m)) continue;
        int end = next(m->end());
        if (Ast::is_decorator(m) || Ast::modifier_to_flag(m->kind) & dropped) remove(at(m), end);
        from = end;
    }
    return from;
}

int Declarations::type(Ast::Node* n, int at) {
    auto written = n->type();
    int end = is_written(written) ? written->end() : at;
    if (auto [inferred, ok] = found.types.find(n); ok) change(at, end, ": " + inferred);
    else visit(written);
    return end;
}

Pieces Declarations::type_parameters(Ast::Node* n) {
    auto list = n->type_parameter_list();
    Pieces all;
    if (!list || !len(list->nodes)) return all;
    if (is_written(list->nodes[0])) all = joined(range(list->pos() - 1, closing(list)));
    else
        for (auto n : list->nodes) {
            auto p = n->as_type_parameter_declaration();
            add(all, len(all) ? ", " : "<");
            add(all, (has_modifier(n, Ast::ModifierFlagsConst) ? Str("const ") : Str()) + n->name()->text());
            if (p->constraint) add(all, joined(" extends ", part(p->constraint)));
            if (p->default_type) add(all, joined(" = ", part(p->default_type)));
        }
    if (!is_written(list->nodes[0])) add(all, ">");
    for (auto p : list->nodes) visit(p);
    return all;
}

void Declarations::visit(Ast::Node* n) {
    if (!n) return;
    if (Ast::is_parameter_declaration(n)) return parameter(n);
    if (Ast::is_class_element(n)
        || is_any<Ast::KindPropertySignature, Ast::KindMethodSignature, Ast::KindCallSignature,
                  Ast::KindConstructSignature>(n->kind))
        return member(n);
    n->for_each_child([&](Ast::Node* child) { return visit(child), false; });
}

void Declarations::pattern(Ast::Node* name) {
    if (!Ast::is_binding_pattern(name)) return;
    for (auto e : name->elements()) {
        if (!e->name()) continue;
        pattern(e->name());
        if (e->initializer()) remove(e->name()->end(), e->end());
    }
}

void Declarations::parameter(Ast::Node* n) {
    auto p = n->as_parameter_declaration();
    if (!is_written(n)) {
        auto list = n->parent->parameter_list();
        after(next(list->nodes.n > 1 ? list->nodes[1]->pos() : list->end()),
              joined("this: ", part(n->type()), list->nodes.n > 1 ? Str(", ") : Str()));
        return;
    }
    if (len(n->modifier_nodes())) remove(at(n), p->dot_dot_dot_token ? at(p->dot_dot_dot_token) : at(n->name()));
    pattern(n->name());
    auto init = n->initializer();
    auto [inferred, has_inferred] = found.types.find(n);
    if (!init && !has_inferred) return visit(n->type());
    Str optional = c->is_optional_parameter(n) ? Str("?") : Str();
    Pieces type = has_inferred ? joined(": " + inferred) : n->type() ? joined(": ", part(n->type())) : Pieces();
    change(n->name()->end(), n->end(), optional, type);
    if (!has_inferred) visit(n->type());
}

void Declarations::member(Ast::Node* n) {
    if (n->kind == Ast::KindSemicolonClassElement) return remove(at(n), n->end());
    if (found.dropped.has(n)) return remove_node(n);
    bool is_in_class = Ast::is_class_like(n->parent);
    auto name = n->name();
    if (is_in_class)
        modifiers(n,
                  Ast::ModifierFlagsPublic | Ast::ModifierFlagsAsync | Ast::ModifierFlagsOverride
                      | Ast::ModifierFlagsAmbient);
    if (Ast::is_method_declaration(n) && n->as_method_declaration()->asterisk_token)
        remove(at(n->as_method_declaration()->asterisk_token), at(name));
    if (name && Ast::is_computed_property_name(name)) visit(name);
    int end = name ? name->end() : 0;
    if (auto token = n->postfix_token(); token && token->kind == Ast::KindExclamationToken)
        remove(end, token->end()), end = token->end();
    else if (token) end = token->end();
    bool is_private = has_modifier(n, Ast::ModifierFlagsPrivate);
    if (Ast::is_property_declaration(n) || Ast::is_property_signature_declaration(n)) {
        if (!is_private) end = type(n, end);
        if (auto [value, ok] = found.values.find(n); ok) return change(end, n->end(), " = " + value + ";"), void();
    } else {
        auto f = n->function_like_data();
        if (!is_private) type_parameters(n, end ? end : at(n));
        if (is_private) {
            if (!Ast::is_method_declaration(n)) end = closing(f->parameters), remove(f->parameters->pos(), end - 1);
            if (Ast::is_set_accessor_declaration(n)) before(end - 1, "value");
        } else {
            for (auto p : f->parameters->nodes) parameter(p);
            end = closing(f->parameters);
            if (!Ast::is_constructor_declaration(n) && !Ast::is_set_accessor_declaration(n)) end = type(n, end);
        }
    }
    if (is_in_class) change(end, n->end(), ";");
}

void Declarations::members(Ast::Node* n) {
    auto list = n->member_list();
    Str line = "\n" + indent(n) + step(n);
    Pieces first;
    bool has_private = Core::some<Ast::Node*>(
        list->nodes, [](Ast::Node* m) { return m->name() && Ast::is_private_identifier(m->name()); });
    if (has_private) add(first, line + "#private;");
    for (auto signature : found.signatures[n]) add(first, line + signature + ";");
    auto constructor = Ast::find_constructor_declaration(n);
    if (constructor)
        for (auto p : constructor->parameters()) {
            if (!Ast::is_parameter_property_declaration(p, constructor) || !Ast::is_identifier(p->name())
                || checker.is_internal(p))
                continue;
            add(first, line);
            for (auto m : p->modifier_nodes())
                if (!Ast::is_decorator(m) && m->kind != Ast::KindPublicKeyword && m->kind != Ast::KindOverrideKeyword)
                    add(first, text(m) + " ");
            add(first, p->name()->text() + (p->question_token() ? Str("?") : Str()));
            if (has_modifier(p, Ast::ModifierFlagsPrivate)) void();
            else if (auto [type, ok] = found.properties.find(p); ok) add(first, ": " + type);
            else if (p->type()) add(first, joined(": ", part(p->type())));
            add(first, ";");
        }
    if (len(first)) after(list->pos(), first);
    for (auto m : list->nodes) member(m);
}

bool Declarations::is_kept(Ast::Node* n) {
    if (!is_written(n) || checker.is_internal(n)) return false;
    return Ast::is_export_declaration(n) || Ast::is_export_assignment(n)
        || n->kind == Ast::KindNamespaceExportDeclaration || checker.checked_statements.has(n);
}

bool Declarations::has_base(Ast::Node* n) {
    auto base = Ast::is_class_declaration(n) ? Ast::get_class_extends_heritage_element(n) : nullptr;
    return base && found.types.has(base);
}

void Declarations::statements(Ast::NodeList* list, Ast::Node* container) {
    bool is_top = container == file, is_ambient = container->flags & Ast::NodeFlagsAmbient;
    bool is_global = Ast::is_module_declaration(container) && Ast::is_global_scope_augmentation(container);
    int end = is_top ? src.n : container->end() - 1, slot = after(end);
    bool has_marker = false, has_hidden = false, is_module = false;
    for (auto n : list->nodes) {
        if (!is_kept(n)) continue;
        bool is_export = Ast::is_export_declaration(n) || Ast::is_export_assignment(n);
        bool is_exported = has_modifier(n, Ast::ModifierFlagsExport);
        has_marker |= is_export;
        is_module |= is_export || is_exported || Ast::is_any_import_syntax(n);
        bool is_ambient_module = Ast::is_module_declaration(n) && Ast::is_ambient_module(n);
        has_hidden |= !is_export && !is_exported && !Ast::is_any_import_syntax(n) && !is_ambient_module || has_base(n);
    }
    Pieces comments;
    for (auto n : list->nodes) {
        if (!is_written(n)) {
            if (!checker.checked_statements.has(n)) continue;
            auto written = from_comment(n);
            add(comments, written), is_module |= len(written) && !Ast::is_function_declaration(n);
            continue;
        }
        if (len(comments)) before(n->pos(), n->pos() ? Str("\n") : Str(), std::exchange(comments, Pieces()));
        if (!is_kept(n)) {
            remove_node(n);
            continue;
        }
        if (n->kind == Ast::KindNamespaceExportDeclaration || Ast::is_export_declaration(n)) continue;
        if (Ast::is_export_assignment(n)) {
            export_assignment(n);
            continue;
        }
        if (Ast::is_any_import_syntax(n)) {
            imports(n);
            continue;
        }
        drops_exports = !is_top && !is_global && !has_marker && (is_ambient || !has_hidden);
        bool drops_export = drops_exports && !has_modifier(n, Ast::ModifierFlagsDefault);
        if (Ast::is_class_declaration(n)) heritage(n);
        bool is_default = has_modifier(n, Ast::ModifierFlagsDefault), is_late = is_default && found.expandos.has(n);
        int from = modifiers(n,
                             Ast::ModifierFlagsAsync | (is_top ? 0 : Ast::ModifierFlagsAmbient)
                                 | (drops_export ? Ast::ModifierFlagsExport : 0)
                                 | (is_late ? Ast::ModifierFlagsExportDefault : 0));
        bool is_type = n->kind == Ast::KindInterfaceDeclaration || n->kind == Ast::KindTypeAliasDeclaration;
        if (is_top && !is_type && !has_modifier(n, Ast::ModifierFlagsAmbient) && (!is_default || is_late)) {
            for (auto m : n->modifier_nodes())
                if (m->kind != Ast::KindExportKeyword && m->kind != Ast::KindAsyncKeyword
                    && m->kind != Ast::KindDefaultKeyword && !Ast::is_decorator(m)) {
                    from = at(m);
                    break;
                }
            before(from, "declare ");
        }
        statement(n);
    }
    bool is_file_module = is_top && Ast::is_external_module(file);
    if (is_file_module ? !is_module || has_hidden && !has_marker
                       : !is_top && !is_global && !is_ambient && has_hidden && !has_marker)
        add(comments, "export {};\n");
    if (len(comments)) edits[slot].pieces = joined(end && src[end - 1] != '\n' ? Str("\n") : Str(), comments);
}

void Declarations::statement(Ast::Node* n) {
    switch (n->kind) {
        case Ast::KindFunctionDeclaration: {
            auto f = n->as_function_declaration();
            if (f->asterisk_token)
                change(at(f->asterisk_token), n->name() ? at(n->name()) : f->asterisk_token->end(), " ");
            if (found.expandos.has(n)) after(n->end(), expandos(n, n->name()->text()));
            type_parameters(n, n->name() ? n->name()->end() : n->parameter_list()->pos() - 1);
            for (auto p : n->parameters()) parameter(p);
            int end = type(n, closing(n->parameter_list()));
            change(end, n->end(), ";");
            return;
        }
        case Ast::KindVariableStatement: return variables(n);
        case Ast::KindClassDeclaration:
            if (found.expandos.has(n)) after(n->end(), expandos(n, n->name()->text()));
            members(n);
            return type_parameters(n, n->name() ? n->name()->end() : at(n));
        case Ast::KindEnumDeclaration: return enumeration(n);
        case Ast::KindModuleDeclaration: {
            auto body = n->body();
            if (!body) return;
            if (body->kind == Ast::KindModuleDeclaration) return statement(body);
            return statements(body->statement_list(), n);
        }
        default: visit(n);
    }
}

Str Declarations::expandos(Ast::Node* n, Str name) {
    auto list = found.expandos[n];
    Str line = "\n" + indent(n), all = line, renamed;
    bool is_default = has_modifier(n, Ast::ModifierFlagsDefault);
    if (has_modifier(n, Ast::ModifierFlagsExport) && !is_default && (n->parent == file || !drops_exports))
        all = all + "export ";
    if (is_default) all = all + "export default " + name + ";" + line;
    if (n->parent == file) all = all + "declare ";
    all = all + "namespace " + name + " {";
    bool has_list = Core::some(list, [](::Declarations::Expando e) { return e.is_alias || e.is_reserved; });
    for (auto [property, type, is_alias, is_reserved] : list) {
        Str local = is_alias ? type : is_reserved ? new_variable() : property;
        if (!is_alias)
            all = all + line + "    " + (has_list && !is_reserved ? Str("export ") : Str()) + "var " + local + ": "
                + type + ";";
        if (is_alias || is_reserved)
            all = all + line + "    export { " + (local == property ? local : local + " as " + property) + " };";
    }
    return all + line + "}";
}

void Declarations::heritage(Ast::Node* n) {
    auto clauses = n->class_like_data()->heritage_clauses;
    if (!clauses) return;
    for (auto clause : clauses->nodes) {
        auto types = clause->as_heritage_clause()->types->nodes;
        if (!len(types)) continue;
        if (!is_written(types[0])) {
            auto last = clause == clauses->nodes[0] ? n->name() : clauses->nodes[0].get();
            if (last) after(last->end(), " implements ", part(types[0]));
            continue;
        }
        if (auto list = types[0]->type_argument_list();
            list && len(list->nodes) && !is_written(list->nodes[0]))
            after(types[0]->end(), joined("<", range(at(list->nodes[0]), list->end()), ">"));
        if (auto base = types[0].get(); found.types.has(base)) {
            Str name = unique((n->name() ? n->name()->text() : Str("default")) + "_base", 0);
            before(at(n),
                   (n->parent == file ? Str("declare const ") : Str("const ")) + name + ": " + found.types[base] + ";\n"
                       + indent(n));
            replace(base->expression(), name);
            continue;
        }
        Slice<Ast::Node*> kept = Core::filter<Ast::Node*>(types, [](Ast::Node* t) {
            auto name = Ast::get_heritage_clause_element_name(t);
            return Ast::is_entity_name(name) || Ast::is_entity_name_expression(name)
                || name->kind == Ast::KindNullKeyword;
        });
        if (!len(kept)) remove(clause->pos(), clause->end());
        else visit(clause);
    }
}

void Declarations::enumeration(Ast::Node* n) {
    for (auto m : n->members()) {
        if (checker.is_internal(m)) {
            remove_node(m);
            if (src[next(m->end())] == ',') remove(next(m->end()), next(m->end()) + 1);
            continue;
        }
        auto value = c->get_enum_member_value(m).value;
        Str written;
        if (value != nullptr)
            written = is<Str>(value) ? " = " + quoted(as<Str>(value)) : " = " + Evaluator::any_to_string(value);
        change(m->name()->end(), m->end(), written);
    }
}

void Declarations::variable(Ast::Node* n, Pieces& all) {
    auto name = n->name();
    if (!name || !checker.is_binding_visible(n)) return;
    auto [inferred, has_inferred] = found.types.find(n);
    auto [value, has_value] = found.values.find(n);
    if (Ast::is_binding_pattern(name) && (!has_inferred && !n->type() || ::Declarations::has_initializers(name))) {
        for (auto e : name->elements()) variable(e, all);
        return;
    }
    if (len(all)) add(all, ", ");
    add(all, part(name));
    pattern(name);
    if (has_inferred) add(all, ": " + inferred);
    else if (has_value) add(all, " = " + value);
    else if (n->type()) add(all, joined(": ", part(n->type()))), visit(n->type());
}

Pieces Declarations::signature(Ast::Node* f) {
    auto all = type_parameters(f);
    add(all, joined("(", range(f->parameter_list()->pos(), f->parameter_list()->end()), ")"));
    if (found.types.has(f)) add(all, ": " + found.types[f]);
    else if (f->type()) add(all, joined(": ", part(f->type())));
    for (auto p : f->parameters()) parameter(p);
    visit(f->type());
    return all;
}

void Declarations::variables(Ast::Node* n) {
    auto list = n->as_variable_statement()->declaration_list;
    Pieces all;
    int slot = change(at(list), n->end());
    if (found.expandos.has(n)) {
        auto d = list->as_variable_declaration_list()->declarations->nodes[0];
        auto f = d->initializer();
        edits[slot].pieces =
            joined("function " + d->name()->text(), signature(f), ";" + expandos(n, d->name()->text()));
        return;
    }
    for (auto d : list->as_variable_declaration_list()->declarations->nodes) variable(d, all);
    edits[slot].pieces = joined(keyword_of(list), all, ";");
}

void Declarations::imports(Ast::Node* n) {
    auto clause = Ast::is_import_declaration(n) ? n->import_clause() : nullptr;
    if (!clause) return;
    auto bindings = clause->as_import_clause()->named_bindings;
    auto parts = imported_names(clause);
    if (!len(parts)) return change(at(clause), at(n->module_specifier())), void();
    auto is_hidden = [&](Ast::Node* e) { return !checker.is_visible(e); };
    if (len(parts) < (clause->name() != nullptr) + (bindings != nullptr)
        || bindings && !Ast::is_namespace_import(bindings) && Core::some(bindings->elements(), is_hidden))
        change(clause->name() ? at(clause->name()) : at(bindings), clause->end(), Strings::join(parts, ", "));
}

Slice<Str> Declarations::imported_names(Ast::Node* clause) {
    auto bindings = clause->as_import_clause()->named_bindings;
    Slice<Str> parts, kept;
    if (clause->name() && checker.is_visible(clause)) parts.push(clause->name()->text());
    if (bindings && Ast::is_namespace_import(bindings)) {
        if (checker.is_visible(bindings)) parts.push(text(bindings));
    } else if (bindings) {
        for (auto e : bindings->elements())
            if (checker.is_visible(e)) kept.push(text(e));
        if (len(kept)) parts.push("{ " + Strings::join(kept, ", ") + " }");
    }
    return parts;
}

Pieces Declarations::from_comment(Ast::Node* n) {
    if (n->kind == Ast::KindJSImportDeclaration) {
        Str names = Strings::join(imported_names(n->import_clause()), ", ");
        auto from = n->module_specifier(), attributes = n->attributes();
        Str source = src.sub(at(from), attributes ? attributes->end() : from->end());
        return names == "" ? Pieces() : joined("import type " + names + " from " + source + ";\n");
    }
    auto written = [&](Ast::Node* type) {
        auto node = checker.node_builder->build(n, ::Declarations::node_builder_flags,
                                                ::Declarations::internal_node_builder_flags, &checker,
                                                [&](auto* b) { return b->reuse_node(type); });
        return checker.node_builder->text(node ? node : type, n);
    };
    bool is_function = Ast::is_function_declaration(n);
    bool is_export = is_function ? has_modifier(n, Ast::ModifierFlagsExport) : Ast::is_external_module(file);
    Str start = is_export ? Str("export ") : Str();
    if (!is_function)
        return joined(start + "type " + n->name()->text(), type_parameters(n), " = " + written(n->type()) + ";\n");
    auto parameters = Core::map<Ast::Node*, Str>(n->parameters(), [&](Ast::Node* p) {
        Str name = (p->as_parameter_declaration()->dot_dot_dot_token ? Str("...") : Str()) + p->name()->text();
        return name + (p->question_token() ? Str("?: ") : Str(": ")) + (p->type() ? written(p->type()) : Str("any"));
    });
    return joined(
        start + "declare function " + n->name()->text(), type_parameters(n),
        "(" + Strings::join(parameters, ", ") + "): " + (n->type() ? written(n->type()) : Str("any")) + ";\n");
}

Str Declarations::default_name(Ast::Node* e) {
    auto value = Ast::skip_outer_expressions(e, Ast::OEKExpressionTypePassthrough);
    bool has_name = (Ast::is_class_expression(value) || Ast::is_function_expression(value)) && value->name();
    return has_name ? value->name()->text() : unique("_default", 0);
}

void Declarations::export_assignment(Ast::Node* n) {
    auto e = n->expression();
    auto [inferred, has_type] = found.types.find(n);
    auto [value, has_value] = found.values.find(n);
    if (!has_type && !has_value) return;
    Str name = default_name(e), keyword = n->parent == file ? Str("declare ") : Str(), line = "\n" + indent(n);
    if (auto value = Ast::skip_outer_expressions(e, Ast::OEKExpressionTypePassthrough);
        Ast::is_class_expression(value)) {
        heritage(value);
        change(at(e), at(value), name + ";" + line + keyword);
        int start = len(value->modifier_nodes())
            ? next(value->modifier_nodes()[len(value->modifier_nodes()) - 1]->end())
            : at(value);
        if (value->name()) replace(value->name(), name);
        else after(start + 5, " " + name);
        members(value);
        change(value->end(), n->end());
        return;
    } else if (Ast::is_function_like(value)) {
        int slot = change(at(e), n->end());
        edits[slot].pieces = joined(name + ";" + line + keyword + "function " + name, signature(value), ";");
        return;
    }
    before(at(n),
           (n->parent == file ? Str("declare const ") : Str("const ")) + name
               + (has_type ? ": " + inferred : " = " + value) + ";\n" + indent(n));
    change(at(e), n->end(), name + ";");
}

void Declarations::write(Output& out) {
    for (auto& list : {file->referenced_files, file->type_reference_directives, file->lib_reference_directives})
        for (auto reference : list) {
            int from = Strings::last_index_byte(src.to(reference->pos()), '\n') + 1,
                to = Strings::index_byte(src.from(from), '\n');
            to = to < 0 ? src.n : from + to + 1;
            if (!Strings::contains(src.sub(from, to), "preserve=\"true\"")) remove(from, to);
        }
    for (auto types : {&found.types, &found.properties})
        for (auto [n, text] : *types)
            if (Strings::contains(text, "\n")) types->set(n, Strings::replace_all(text, "\n", "\n" + indent(n)));
    statements(file->statements, file);
    remove_comments(file, !drops_comments && c->compiler_options->remove_comments != Core::TSTrue);
    sort();
    Edits::write(out, Piece(0, src.n, 0));
}

}
