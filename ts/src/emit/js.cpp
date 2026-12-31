// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

namespace Emit {
JavaScript::JavaScript(Compiler::Program* program, Checker::Checker* c, Ast::SourceFile* file)
    : SourceEdits(file),
      program(program),
      c(c),
      options(program->options()),
      target(options->get_emit_script_target()) {
    is_js = file->is_js();
    bool is_commonjs_format = program->get_emit_module_format_of_file(file) == Core::ModuleKindCommonJS;
    is_module = file->external_module_indicator && !(is_js && file->commonjs_module_indicator);
    is_commonjs = is_module && is_commonjs_format;
    has_require = is_commonjs_format && options->get_emit_module_kind() < Core::ModuleKindNode16;
    defines_fields = options->get_use_define_for_class_fields();
    keeps_fields = defines_fields && target >= Core::ScriptTargetES2022;
}

Str JavaScript::variable() {
    Str name = new_variable();
    scope->names.push(name);
    return name;
}

Pieces JavaScript::declarations(const Scope& s) {
    Pieces all;
    if (len(s.names)) add(all, " var " + Strings::join(s.names, ", ") + ";");
    for (auto& binding : s.bindings) add(all, joined(" var ", binding, ";"));
    return all;
}

Str JavaScript::prefix_of(Node* container) {
    if (auto [known, ok] = prefixes.find(container); ok) return known;
    return prefixes.ref(container) = container->name()->text();
}

static bool declares(Node* n, Str name) {
    switch (n->kind) {
        case Ast::KindVariableDeclaration:
        case Ast::KindParameter:
        case Ast::KindBindingElement:
        case Ast::KindFunctionDeclaration:
        case Ast::KindFunctionExpression:
        case Ast::KindClassDeclaration:
        case Ast::KindClassExpression:
        case Ast::KindEnumDeclaration:
            if (auto id = n->name(); id && Ast::is_identifier(id) && id->text() == name) return true;
            break;
        case Ast::KindImportEqualsDeclaration:
            if (n->name()->text() == name && !has_modifier(n, Ast::ModifierFlagsExport)) return true;
            break;
        case Ast::KindModuleDeclaration:
            if (n->name()->text() == name && Ast::is_instantiated_module(n, true)) return true;
            break;
        default: break;
    }
    return n->for_each_child([&](Node* child) { return declares(child, name); });
}

Str JavaScript::rename(Str name, Ast::Symbol* symbol, Node* place) {
    if (!symbol) return "";
    if (decorated
        && c->get_merged_symbol(symbol->flags() & Ast::SymbolFlagsExportValue ? symbol->export_symbol() : symbol)
            == decorated.get()) {
        if (decorated_name == "") decorated_name = unique(name);
        return decorated_name;
    }
    if (auto [import, ok] = imports.find(name);
        ok && c->get_merged_symbol(symbol) == c->get_symbol_of_declaration(import) && imports_value(import)) {
        if (metadata_place) metadata_import = import;
        else used.add(import);
        is_indirect = !Ast::is_import_equals_declaration(import) || Strings::has_prefix(places[import], "exports.");
        return places[import];
    }
    if (symbol->flags() & Ast::SymbolFlagsExportValue) {
        auto exported = c->get_merged_symbol(symbol->export_symbol());
        constexpr auto has_local =
            Ast::SymbolFlagsFunction | Ast::SymbolFlagsClass | Ast::SymbolFlagsEnum | Ast::SymbolFlagsValueModule;
        if (exported->flags() & has_local && !(exported->flags() & Ast::SymbolFlagsVariable)) return "";
        symbol = exported;
    }
    auto parent = c->get_parent_of_symbol(symbol);
    if (!parent) return "";
    is_indirect = parent->value_declaration() == file;
    if (is_indirect) return is_commonjs ? "exports." + name : Str();
    for (int i = len(containers) - 1; i >= 0; --i)
        if (c->get_symbol_of_declaration(containers[i]) == parent) return prefix_of(containers[i]) + "." + name;
    return "";
}

void JavaScript::reference(Node* id, bool is_called) {
    auto to = rename(id);
    if (to == "") return;
    replace(id, is_called && is_indirect && is_commonjs ? "(0, " + to + ")" : to);
}

Str JavaScript::entity(Node* name, Node* place) {
    if (!Ast::is_identifier(name)) {
        bool is_qualified = name->kind == Ast::KindQualifiedName;
        Node *left = is_qualified ? name->as_qualified_name()->left.get() : name->expression(),
             *right = is_qualified ? name->as_qualified_name()->right.get() : name->name();
        return entity(left, place) + "." + right->text();
    }
    return current(name->text(), place);
}

Str JavaScript::current(Str name, Node* place) {
    auto to = may_be_renamed(name) ? rename(name, find(name, place), place) : Str();
    return to == "" ? name : to;
}

bool JavaScript::imports_value(Node* declaration) {
    auto symbol = c->get_symbol_of_declaration(declaration);
    if (options->get_isolated_modules() || is_js || !(symbol->flags() & Ast::SymbolFlagsAlias)) return true;
    auto to = c->get_export_symbol_of_value_symbol_if_exported(c->resolve_alias(symbol));
    return to == c->unknown_symbol || c->get_symbol_flags(to) & Ast::SymbolFlagsValue;
}

bool JavaScript::is_value(Node* alias) {
    auto symbol = c->get_symbol_of_declaration(alias);
    if (!symbol || !(symbol->flags() & Ast::SymbolFlagsAlias)) return true;
    auto to = c->get_export_symbol_of_value_symbol_if_exported(c->resolve_alias(symbol));
    if (to == c->unknown_symbol) return true;
    if (!(c->get_symbol_flags(symbol) & Ast::SymbolFlagsValue) || c->get_type_only_alias_declaration(symbol))
        return false;
    return options->should_preserve_const_enums() || !Checker::is_const_enum_or_const_enum_only_module(to);
}

bool JavaScript::is_erased(Node* n) {
    switch (n->kind) {
        case Ast::KindInterfaceDeclaration:
        case Ast::KindTypeAliasDeclaration:
        case Ast::KindJSTypeAliasDeclaration:
        case Ast::KindJSImportDeclaration:
        case Ast::KindNamespaceExportDeclaration:
        case Ast::KindIndexSignature:
        case Ast::KindSemicolonClassElement: return true;
        case Ast::KindFunctionDeclaration:
        case Ast::KindMethodDeclaration:
        case Ast::KindConstructor:
            if (!n->body()) return true;
            break;
        case Ast::KindEnumDeclaration:
            if (has_modifier(n, Ast::ModifierFlagsConst) && !options->should_preserve_const_enums()) return true;
            break;
        case Ast::KindModuleDeclaration:
            if (!n->body() || !Ast::is_identifier(n->name())
                || !Ast::is_instantiated_module(n, options->should_preserve_const_enums()))
                return true;
            break;
        case Ast::KindImportDeclaration:
            if (n->import_clause() && n->import_clause()->is_type_only()) return true;
            break;
        default: break;
    }
    bool is_abstract = has_modifier(n, Ast::ModifierFlagsAbstract) && Ast::is_class_like(n->parent) && !n->body();
    return is_abstract || has_modifier(n, Ast::ModifierFlagsAmbient);
}

void JavaScript::erase_types(NodeList* list) {
    if (list && !is_js) remove(list->pos() - 1, closing(list));
}

void JavaScript::keep_imports(Node* erased) {
    if (Ast::is_computed_property_name(erased)) {
        Node* name = erased->expression();
        while (Ast::is_property_access_expression(name)) name = name->expression();
        auto symbol = Ast::is_identifier(name) ? c->get_resolved_symbol(name) : nullptr;
        bool is_inlined = !options->get_isolated_modules() && symbol && symbol->flags() & Ast::SymbolFlagsAlias
            && Checker::is_const_enum_or_const_enum_only_module(c->resolve_alias(symbol));
        if (symbol && !is_inlined) rename(name);
    }
    erased->for_each_child([&](Node* child) { return keep_imports(child), false; });
}

void JavaScript::visit_modifiers(Node* n, u32 keep) {
    constexpr u32 of_javascript = Ast::ModifierFlagsJavaScript;
    for (auto m : n->modifier_nodes())
        if (Ast::is_decorator(m))
            if (options->experimental_decorators == Core::TSTrue) remove(at(m), next(m->end()));
            else visit(m->expression());
        else if (!(Ast::modifier_to_flag(m->kind) & of_javascript & keep)) remove(at(m), next(m->end()));
}

Slice<Pieces> JavaScript::visit_parameters(NodeList* list) {
    Slice<Pieces> bindings;
    for (int i = 0; i < len(list->nodes); ++i) {
        Node* n = list->nodes[i];
        if (!is_written(n)) continue;
        auto p = n->as_parameter_declaration();
        if (n->name()->kind == Ast::KindIdentifier && n->name()->text() == "this") {
            remove(at(n), i + 1 < len(list->nodes) ? at(list->nodes[i + 1]) : closing(list) - 1);
            continue;
        }
        if (len(n->modifier_nodes())) remove(at(n), p->dot_dot_dot_token ? at(p->dot_dot_dot_token) : at(n->name()));
        if (len(bindings) && p->initializer) {
            Str whole = new_variable();
            int slot = change(at(n->name()), p->initializer->end());
            edits[slot].pieces = joined(whole);
            auto value = joined(whole + " === void 0 ? ", part(p->initializer), " : " + whole);
            if (has_rest(n->name()))
                bindings.push(joined(whole + " = ", value)), bindings.push(without_rest(n->name(), whole));
            else visit_name(n->name()), bindings.push(joined(part(n->name()), " = ", value));
            visit(p->initializer);
            continue;
        }
        if (has_rest(n->name())) {
            Str whole = new_variable();
            replace(n->name(), whole);
            bindings.push(without_rest(n->name(), whole));
        } else visit_name(n->name());
        if (Node* last = is_written(p->type) ? p->type : p->question_token; is_written(last))
            remove(n->name()->end(), last->end());
        visit(p->initializer);
    }
    return bindings;
}

void JavaScript::visit_body(Node* body, Slice<Pieces> bindings) {
    int from = at(body) + 1;
    for (auto s : body->statements())
        if (!Ast::is_prologue_directive(s)) break;
        else from = s->end();
    in_scope(from, [&] { visit_statements(body->statement_list()); }, bindings);
}

void JavaScript::visit_function(Node* n) {
    auto f = n->function_like_data();
    bool is_arrow = Ast::is_arrow_function(n);
    auto flags = Ast::get_function_flags(n);
    bool is_awaiter = flags & Ast::FunctionFlagsAsync && target < Core::ScriptTargetES2017;
    if (flags == Ast::FunctionFlagsAsyncGenerator && target < Core::ScriptTargetES2018)
        refuse(n, "async generators for a target before ES2018");
    visit_modifiers(n,
                    (is_exported(n) ? ~(Ast::ModifierFlagsExport | Ast::ModifierFlagsDefault) : ~0u)
                        & (is_awaiter ? ~Ast::ModifierFlagsAsync : ~0u));
    if (n->name() && !is_arrow) visit_name(n->name());
    if (auto token = n->postfix_token()) remove(at(token), token->end());
    erase_types(f->type_parameters);
    Awaiter own;
    auto* outer_awaiter = awaiter;
    bool was_awaited = is_awaited;
    if (!is_arrow) awaiter = is_awaiter ? &own : nullptr;
    is_awaited = is_awaiter || is_arrow && is_awaited;
    Pieces head = is_awaiter && n->body() ? open_awaiter(n) : Pieces();
    auto bindings = visit_parameters(f->parameters);
    if (is_written(f->type)) remove(closing(f->parameters), f->type->end());
    auto body = n->body();
    if (!body) return after(n->end() - (src[n->end() - 1] == ';'), " {}"), void();
    Str outer_this = this_name;
    if (!is_arrow) this_name = "";
    if (Ast::is_block(body)) {
        int open = before(at(body)), close = after(body->end());
        visit_body(body, bindings);
        Str lost;
        if (own.super != "")
            lost = "const " + own.super + " = Object.create(null, { "
                + Strings::join(Core::map<Str, Str>(
                                    own.used, [](Str name) { return name + ": { get: () => super." + name + " }"; }),
                                ", ")
                + " }); ";
        if (own.arguments != "") lost = lost + "var " + own.arguments + " = arguments; ";
        if (is_awaiter) edits[open].pieces = is_arrow ? head : joined("{ " + lost + "return ", head);
        if (is_awaiter) edits[close].pieces = joined(is_arrow ? Str(")") : Str("); }"));
    } else {
        Scope inner{0, nullptr, bindings};
        auto* outer = std::exchange(scope, &inner);
        int open = before(at(body)), close = after(body->end());
        visit(body);
        scope = outer;
        if ((is_awaiter || len(inner.names) || len(bindings))) {
            edits[open].pieces = joined(head, "{", declarations(inner), " return ");
            edits[close].pieces = joined(is_awaiter ? Str("; })") : Str("; }"));
        }
    }
    this_name = outer_this, awaiter = outer_awaiter, is_awaited = was_awaited;
}

void JavaScript::visit_name(Node* name) {
    if (Ast::is_computed_property_name(name)) visit(name->expression());
    else if (Ast::is_binding_pattern(name))
        for (auto e : name->elements()) {
            if (!Ast::is_binding_element(e) || !e->name()) continue;
            auto element = e->as_binding_element();
            if (element->dot_dot_dot_token && Ast::is_object_binding_pattern(name) && target < Core::ScriptTargetES2018)
                refuse(e, "such an object rest for a target before ES2018");
            if (element->property_name) visit_name(element->property_name);
            visit_name(e->name());
            visit(element->initializer);
        }
}

static bool ends_like_expression(Node* n) {
    while (true)
        if (Ast::is_if_statement(n))
            n = n->as_if_statement()->else_statement ? n->as_if_statement()->else_statement
                                                     : n->as_if_statement()->then_statement;
        else if (is_any<Ast::KindForStatement, Ast::KindForInStatement, Ast::KindForOfStatement,
                        Ast::KindWhileStatement, Ast::KindLabeledStatement, Ast::KindWithStatement>(n->kind))
            n = n->statement();
        else break;
    return is_any<Ast::KindVariableStatement, Ast::KindExpressionStatement, Ast::KindReturnStatement,
                  Ast::KindThrowStatement, Ast::KindBreakStatement, Ast::KindContinueStatement, Ast::KindDoStatement,
                  Ast::KindExportAssignment, Ast::KindExportDeclaration, Ast::KindImportDeclaration,
                  Ast::KindImportEqualsDeclaration>(n->kind);
}

void JavaScript::visit_statements(NodeList* list) {
    bool adds = is_commonjs || target < Core::ScriptTargetES2021, needs_end = false;
    Slice<bool> ends_early = make_slice<bool>(len(list->nodes));
    for (int i = len(list->nodes) - 1; i >= 0; --i) {
        Node* n = list->nodes[i];
        ends_early[i] = needs_end && src[n->end() - 1] != ';' && ends_like_expression(n);
        if (is_written(n) && !is_erased(n)) needs_end = adds || strchr("([`+-/*", src[at(n)]);
    }
    Str outer = environment;
    open_using(list);
    for (auto [i, n] : enumerate(list->nodes)) {
        if (!is_written(n)) continue;
        is_still_module |= n->parent == file && has_modifier(n, Ast::ModifierFlagsExport) && !is_erased(n)
            && !Ast::is_import_equals_declaration(n);
        if (ends_early[i]) after(n->end(), ";");
        visit(n);
    }
    environment = outer;
}

static bool is_first(JavaScript& js, Node* n) {
    for (auto d : js.c->get_symbol_of_declaration(n)->declarations())
        if (d->parent == n->parent && d->pos() < n->pos() && !js.is_erased(d)) return false;
    return true;
}

bool JavaScript::is_exported(Node* n) {
    return has_modifier(n, Ast::ModifierFlagsExport)
        && (len(containers) && n->parent == containers[len(containers) - 1]->body()
            || is_commonjs && n->parent == file);
}

Str JavaScript::open_container(Node* n) {
    Str name = n->name()->text();
    bool is_dotted = n->parent->kind == Ast::KindModuleDeclaration;
    Node* outer = n->parent;
    while (Ast::is_module_declaration(outer)) outer = outer->parent;
    bool is_top = n->parent == file;
    if (n->body() && declares(n->body(), name)) prefixes.set(n, unique(name));
    Str declaration;
    if (is_dotted || is_first(*this, n)) {
        declaration = (outer == file ? Str("var ") : Str("let ")) + name + ";\n" + indent(n);
        if (is_top && !is_commonjs && has_modifier(n, Ast::ModifierFlagsExport)) declaration = "export " + declaration;
    }
    return declaration + "(function (" + prefix_of(n) + ") {";
}

Str JavaScript::close_container(Node* n) {
    Str name = n->name()->text(), assigned = name + " = {}";
    bool is_inside = len(containers) > 0;
    if (n->parent->kind == Ast::KindModuleDeclaration || is_inside && is_exported(n)) {
        Str place = in_container(name);
        return "})(" + name + " = " + place + " || (" + place + " = {}));";
    }
    return "})(" + name + " || (" + exports_of(name, assigned) + "));";
}

void JavaScript::visit_enum(Node* n) {
    Pieces all = joined(open_container(n));
    Str name = prefix_of(n), line = "\n" + indent(n) + step(n);
    int from = at(n), slot = change(from, n->end());
    containers.push(n);
    for (auto m : n->members()) {
        auto id = m->name();
        if (Ast::is_computed_property_name(id)) id = id->expression();
        Str key = Ast::is_identifier(id) || Ast::is_string_literal_like(id) || Ast::is_numeric_literal(id)
            ? quoted(id->text())
            : text(id);
        auto value = c->get_enum_member_value(m);
        auto init = m->initializer();
        Pieces written;
        if (value.value != nullptr) {
            Str s = Evaluator::any_to_string(value.value);
            value.is_syntactically_string |= is<Str>(value.value);
            written = joined(is<Str>(value.value) ? quoted(s) : s);
        } else written = init ? joined(part(init)) : joined("void 0");
        auto from = init && Ast::is_property_access_expression(init) ? resolved(init) : nullptr;
        if (options->get_isolated_modules() || !from || !(from->flags() & Ast::SymbolFlagsEnumMember)) visit(init);
        if (value.is_syntactically_string) add(all, joined(line + name + "[" + key + "] = ", written, ";"));
        else add(all, joined(line + name + "[" + name + "[" + key + "] = ", written, "] = " + key + ";"));
    }
    containers.pop();
    add(all, "\n" + indent(n) + close_container(n));
    edits[slot].pieces = all;
}

void JavaScript::visit_namespace(Node* n) {
    Str open, close;
    int outer = len(containers);
    Node* inner = n;
    for (;; inner = inner->body()) {
        open = open + open_container(inner);
        close = close_container(inner) + close;
        containers.push(inner);
        if (inner->body()->kind != Ast::KindModuleDeclaration) break;
    }
    auto body = inner->body();
    change(at(n), at(body) + 1, open);
    change(body->end() - 1, body->end(), close);
    Str outer_this = std::exchange(this_name, Str());
    auto outer_imports = Maps::clone(imports);
    for (auto s : body->statements())
        if (Ast::is_import_equals_declaration(s)) {
            imports.set(s->name()->text(), s);
            if (is_exported(s)) places.set(s, prefix_of(inner) + "." + s->name()->text());
        }
    visit_body(body);
    finish_imports(body->statements());
    imports = outer_imports;
    this_name = outer_this;
    containers = containers.to(outer);
}

static void each_name(Node* name, const auto& f) {
    if (Ast::is_identifier(name)) f(name->text());
    else if (Ast::is_binding_pattern(name))
        for (auto e : name->elements())
            if (e->name()) each_name(e->name(), f);
}

static void assign_pattern(JavaScript& js, Node* name, Str prefix, Str key = "") {
    if (Ast::is_identifier(name)) return js.before(js.at(name), key + prefix), void();
    for (auto e : name->elements()) {
        if (!e->name()) continue;
        bool is_short = Ast::is_object_binding_pattern(name) && !e->as_binding_element()->property_name
            && !e->as_binding_element()->dot_dot_dot_token;
        assign_pattern(js, e->name(), prefix, is_short ? e->name()->text() + ": " : Str());
    }
}

void JavaScript::visit_variables(Node* n) {
    auto list = n->as_variable_statement()->declaration_list;
    auto declarations = list->as_variable_declaration_list()->declarations;
    if (!is_exported(n)) {
        visit_modifiers(n);
        visit(list);
        Slice<Str> declared;
        bool is_var = !(list->flags & Ast::NodeFlagsBlockScoped);
        if (is_commonjs && (n->parent == file || is_var && Ast::get_this_container(n, false, false) == file))
            for (auto d : declarations->nodes) each_name(d->name(), [&](Str name) { declared.push(name); });
        return export_after(n, declared);
    }
    Str prefix = len(containers) ? prefix_of(containers[len(containers) - 1]) + "." : Str("exports.");
    Pieces all;
    int slot = change(at(n), n->end());
    bool is_open = false;
    auto end = [&] {
        if (std::exchange(is_open, false)) add(all, ";\n" + indent(n));
    };
    for (auto d : declarations->nodes) {
        auto name = d->name();
        auto init = d->initializer();
        if (!init) continue;
        bool is_pattern = Ast::is_binding_pattern(name);
        auto inner = Ast::skip_outer_expressions(init, Ast::OEKAll);
        bool is_named = !is_pattern && !len(containers) && !(inner->name() && !Ast::is_arrow_function(inner))
            && (Ast::is_arrow_function(inner) || Ast::is_function_expression(inner) || Ast::is_class_expression(inner));
        if (is_named) {
            end();
            add(all, joined(keyword_of(list) + name->text() + " = ", part(init), ";\n" + indent(n)));
            add(all, exports_of(name->text(), name->text()) + ";\n" + indent(n));
        } else {
            if (is_open) add(all, ", ");
            is_open = true;
            if (is_pattern)
                add(all, joined("(", part(name), " = ", part(init), ")")), assign_pattern(*this, name, prefix);
            else if (len(containers)) add(all, joined(prefix + name->text() + " = ", part(init)));
            else {
                auto others = Core::filter(exports[name->text()], [&](Str as) { return as != name->text(); });
                add(all, joined(assign_to(others, "") + prefix + name->text() + " = ", part(init)));
            }
        }
        visit_name(name);
        visit(init);
    }
    end();
    if (len(all)) all[len(all) - 1].text = Strings::trim_right(all[len(all) - 1].text, " \t\n");
    edits[slot].pieces = all;
}

void JavaScript::visit(Node* n) {
    if (!n) return;
    switch (n->kind) {
        case Ast::KindIdentifier:
            if (!is_awaited || n->text() != "arguments") return reference(n);
            if (!awaiter) return refuse(n, "arguments in an async arrow function for a target before ES2017");
            if (awaiter->arguments == "") awaiter->arguments = unique("arguments");
            return replace(n, awaiter->arguments);
        case Ast::KindAwaitExpression:
            if (is_awaited) change(at(n), at(n->expression()), "(yield "), after(n->end(), ")");
            return visit(n->expression());
        case Ast::KindThisKeyword:
            if (this_name != "") replace(n, this_name);
            return;
        case Ast::KindSuperKeyword:
            if (loses_super) refuse(n, "super in a private method for a target before ES2022");
            if (this_name != "") refuse(n, "super in a static field for a target before ES2022");
            if (!is_awaited || Ast::is_call_expression(n->parent)) return;
            if (!awaiter || !Ast::is_property_access_expression(n->parent) || Ast::get_assignment_target(n->parent))
                return refuse(n, "such a super in an async function for a target before ES2017");
            if (awaiter->super == "") awaiter->super = unique("_super", 0);
            if (Str name = n->parent->name()->text(); !Slices::contains(awaiter->used, name)) awaiter->used.push(name);
            return replace(n, awaiter->super);
        case Ast::KindVariableStatement:
            if (is_erased(n)) return remove_node(n);
            return visit_variables(n);
        case Ast::KindVariableDeclarationList:
            if (n->flags & Ast::NodeFlagsUsing && target < Core::ScriptTargetESNext) return visit_using(n);
            return visit_all(n->as_variable_declaration_list()->declarations);
        case Ast::KindVariableDeclaration: {
            auto d = n->as_variable_declaration();
            if (has_rest(n->name()) && d->initializer) {
                bool is_name = Ast::is_identifier(d->initializer);
                Str value = is_name ? reserve(d->initializer) : new_variable();
                bool is_export = has_modifier(n->parent->parent, Ast::ModifierFlagsExport);
                int first = is_export ? before(at(n->parent->parent)) : 0, slot = change(at(n), n->end());
                auto init =
                    is_name ? Pieces() : joined(value + " = ", part(d->initializer), is_export ? Str("; ") : Str(", "));
                if (is_export && !is_name) edits[first].pieces = joined("const ", std::exchange(init, Pieces()));
                edits[slot].pieces = joined(init, without_rest(n->name(), value));
                return is_name ? reference(d->initializer) : visit(d->initializer);
            }
            visit_name(n->name());
            if (Node* last = d->type ? d->type : d->exclamation_token; is_written(last))
                remove(n->name()->end(), last->end());
            return visit(d->initializer);
        }
        case Ast::KindFunctionDeclaration:
        case Ast::KindClassDeclaration:
        case Ast::KindEnumDeclaration:
        case Ast::KindModuleDeclaration:
            if (is_erased(n)) return remove_node(n);
            if (Ast::is_function_declaration(n)) {
                bool is_default = is_exported(n) && !n->name();
                if (is_default) after(n->function_like_data()->parameters->pos() - 1, " default_1");
                if (len(containers) && is_exported(n)) export_after(n, slice_of<Str>(name_of(n)));
                return visit_function(n);
            }
            return Ast::is_class_declaration(n) ? visit_class(n)
                : Ast::is_enum_declaration(n)   ? visit_enum(n)
                                                : visit_namespace(n);
        case Ast::KindInterfaceDeclaration:
        case Ast::KindTypeAliasDeclaration: return keep_imports(n), remove_node(n);
        case Ast::KindJSTypeAliasDeclaration:
        case Ast::KindNamespaceExportDeclaration: return remove_node(n);
        case Ast::KindJSImportDeclaration: return;
        case Ast::KindImportDeclaration:
        case Ast::KindImportEqualsDeclaration: return;
        case Ast::KindExportDeclaration: return visit_export(n);
        case Ast::KindExportAssignment: return visit_export_assignment(n);
        case Ast::KindClassExpression: return visit_class(n);
        case Ast::KindFunctionExpression:
        case Ast::KindArrowFunction:
        case Ast::KindConstructor:
        case Ast::KindMethodDeclaration:
        case Ast::KindGetAccessor:
        case Ast::KindSetAccessor: return visit_function(n);
        case Ast::KindBlock: return visit_statements(n->statement_list());
        case Ast::KindLabeledStatement: return visit(n->statement());
        case Ast::KindBreakStatement:
        case Ast::KindContinueStatement:
        case Ast::KindMetaProperty: return;
        case Ast::KindCaseClause:
        case Ast::KindDefaultClause:
            if (Ast::is_case_clause(n)) visit(n->expression());
            return visit_statements(n->statement_list());
        case Ast::KindCatchClause:
            if (!n->as_catch_clause()->variable_declaration && target < Core::ScriptTargetES2019)
                after(at(n) + 5, " (" + unique("_error") + ")");
            break;
        case Ast::KindForOfStatement:
            if (n->as_for_in_or_of_statement()->await_modifier && target < Core::ScriptTargetES2018)
                refuse(n, "for await for a target before ES2018");
            if (auto list = n->initializer(); Ast::is_variable_declaration_list(list) && len(declarations_of(list))) {
                auto name = declarations_of(list)[0]->name(), body = n->statement();
                bool is_using = list->flags & Ast::NodeFlagsUsing && target < Core::ScriptTargetESNext;
                if (!is_using && !has_rest(name)) break;
                Str each = is_using ? unique(name->text()) : new_variable(), keyword = keyword_of(list),
                    outer = environment;
                change(at(list), list->end(), (is_using ? Str("const ") : Str("let ")) + each);
                bool is_block = Ast::is_block(body);
                int begin = is_block ? after(at(body) + 1) : before(at(body)),
                    end = is_block ? before(body->end() - 1) : after(body->end());
                Str open = is_block ? Str(" ") : Str("{ "), close = is_block ? Str() : Str(" }");
                auto [enter, leave] = is_using ? using_around(list->flags & Ast::NodeFlagsConst) : Tup2<Str, Str>();
                if (is_using) open = open + enter + " const " + name->text() + " = " + resource(list, each) + "; ";
                edits[begin].pieces = is_using ? joined(open) : joined(open + keyword, without_rest(name, each), "; ");
                edits[end].pieces = joined(leave + close);
                visit(n->expression());
                visit(body);
                environment = outer;
                return;
            }
            break;
        case Ast::KindPropertyAccessExpression:
        case Ast::KindElementAccessExpression:
        case Ast::KindCallExpression:
        case Ast::KindNewExpression:
        case Ast::KindTaggedTemplateExpression: return visit_call(n);
        case Ast::KindPropertyAssignment: visit_name(n->name()); return visit(n->initializer());
        case Ast::KindShorthandPropertyAssignment: {
            auto name = n->name();
            if (auto to = may_be_renamed(name->text()) ? rename(name->text(), find(name->text(), name), name) : Str();
                to != "")
                after(name->end(), ": " + to);
            return visit(n->as_shorthand_property_assignment()->object_assignment_initializer);
        }
        case Ast::KindObjectLiteralExpression: return visit_object(n);
        case Ast::KindBinaryExpression: return visit_assignment(n);
        case Ast::KindPrefixUnaryExpression:
        case Ast::KindPostfixUnaryExpression: return visit_update(n);
        case Ast::KindAsExpression:
        case Ast::KindSatisfiesExpression:
        case Ast::KindNonNullExpression: {
            auto e = n->expression();
            if (is_written(n)) remove(e->end(), n->end());
            return visit(e);
        }
        case Ast::KindTypeAssertionExpression: {
            auto e = n->expression();
            if (is_written(n) && src[at(e)] == '{') change(at(n), at(e), "("), after(n->end(), ")");
            else if (is_written(n)) remove(at(n), at(e));
            return visit(e);
        }
        case Ast::KindExpressionWithTypeArguments: erase_types(n->type_argument_list()); return visit(n->expression());
        case Ast::KindParenthesizedExpression: {
            auto e = n->expression(), inner = Ast::skip_outer_expressions(e, Ast::OEKAll);
            bool had_type = Ast::is_as_expression(e) || Ast::is_satisfies_expression(e)
                || Ast::is_non_null_expression(e) || e->kind == Ast::KindTypeAssertionExpression;
            if (!is_js && had_type && stands_alone(inner)) remove(at(n), at(e)), remove(e->end(), n->end());
            return visit(e);
        }
        case Ast::KindJsxElement:
        case Ast::KindJsxSelfClosingElement:
        case Ast::KindJsxFragment: return visit_jsx(n);
        case Ast::KindJsxAttribute: return visit(n->initializer());
        case Ast::KindJsxClosingElement:
        case Ast::KindJsxNamespacedName: return;
        case Ast::KindBigIntLiteral:
        case Ast::KindNumericLiteral:
            if (target < Core::ScriptTargetES2021 && Strings::contains(text(n), "_"))
                replace(n, Strings::replace_all(text(n), "_", ""));
            return;
        default: break;
    }
    visit_children(n);
}

void JavaScript::visit_children(Node* n) {
    n->for_each_child([&](Node* child) { return visit(child), false; });
}

}
