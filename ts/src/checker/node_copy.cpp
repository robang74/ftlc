// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
Ast::Node* NodeBuilderImpl::reuse_node(Ast::Node* node) {
    return node ? try_reuse_existing_node_helper(node) : nullptr;
}

Ast::Node* NodeBuilderImpl::reuse_name(Ast::Node* node, bool is_method) {
    auto res = reuse_node(node);
    if (!res) return res;
    auto [text, ok] = Ast::try_get_text_of_property_name(res);
    if (!ok) return res;
    auto kind = classify_property_name(text, Ast::is_string_literal(res), is_method);
    if (Ast::is_identifier(res) && kind == PropertyNameNodeKindIdentifier) return res;
    if (Ast::is_string_literal(res) && kind == PropertyNameNodeKindStringLiteral) return res;
    Ast::Node* renamed{};
    switch (kind) {
        case PropertyNameNodeKindIdentifier: renamed = f->new_identifier(text); break;
        case PropertyNameNodeKindStringLiteral: renamed = f->new_string_literal(text, Ast::TokenFlagsNone); break;
        default: return res;
    }
    e->set_original(renamed, res);
    return set_text_range(renamed, res);
}

Ast::Node* NodeBuilderImpl::reuse_type_node(Ast::Node* node) {
    if (!node) return node;
    if (auto reused = reuse_node(node)) return reused;
    ctx->tracker->report_inference_fallback(node);
    return type_to_type_node(get_type_from_type_node(node, false));
}

struct RecoveryBoundary {
    P<NodeBuilderContext> ctx{};
    bool had_error{};
    Slice<Func<void()>> deferred_reports{};
    P<Nodebuilder::SymbolTracker> old_tracker{};
    Slice<TrackedSymbolArgs*> old_tracked_symbols{};
    Slice<TrackedSymbolArgs*> tracked_symbols{};
    bool old_encountered_error{};
    int old_approximate_length{};
    void mark_error(Func<void()> f) {
        had_error = true;
        if (f != nullptr) deferred_reports.push(f);
    }

    OriginalRecoveryScopeState start_recovery_scope() {
        return OriginalRecoveryScopeState{.tracked_symbols_top = len(ctx->tracked_symbols),
                                          .unreported_errors_top = len(deferred_reports),
                                          .had_error = had_error};
    }

    void end_recovery_scope(OriginalRecoveryScopeState state) {
        had_error = state.had_error;
        ctx->tracked_symbols = ctx->tracked_symbols.sub(0, state.tracked_symbols_top);
        deferred_reports = deferred_reports.sub(0, state.unreported_errors_top);
    }
};

struct WrappingTracker : Nodebuilder::SymbolTracker {
    P<Nodebuilder::SymbolTracker> wrapped{};
    P<RecoveryBoundary> bound{};
    void report_inference_fallback(Ast::Node* node) { wrapped->report_inference_fallback(node); }

    void report(Nodebuilder::Problem problem, Str name, Str symbol_name) {
        if (problem == Nodebuilder::ProblemTruncation) return wrapped->report(problem);
        bound->mark_error(own([=, this]() mutable { wrapped->report(problem, name, symbol_name); }));
    }

    bool track_symbol(Ast::Symbol* symbol, Ast::Node* enclosing_declaration, Ast::SymbolFlags meaning) {
        bound->tracked_symbols.push(create(
            TrackedSymbolArgs{.symbol = symbol, .enclosing_declaration = enclosing_declaration, .meaning = meaning}));
        return false;
    }
};

WrappingTracker* new_wrapping_tracker(Nodebuilder::SymbolTracker* inner, RecoveryBoundary* bound) {
    return build<WrappingTracker>([&](WrappingTracker& o_) {
        o_.wrapped = inner;
        o_.bound = bound;
    });
}

RecoveryBoundary* NodeBuilderImpl::create_recovery_boundary() {
    auto bound = create(RecoveryBoundary{.ctx = ctx,
                                         .old_tracker = ctx->tracker,
                                         .old_tracked_symbols = ctx->tracked_symbols,
                                         .old_encountered_error = ctx->encountered_error,
                                         .old_approximate_length = ctx->approximate_length});
    ctx->tracker = new_symbol_tracker_impl(ctx, new_wrapping_tracker(ctx->tracker, bound));
    ctx->tracked_symbols = nullptr;
    return bound;
}

bool NodeBuilderImpl::finalize_boundary(RecoveryBoundary* bound) {
    ctx->tracker = bound->old_tracker;
    ctx->tracked_symbols = bound->old_tracked_symbols;
    ctx->encountered_error = bound->old_encountered_error;
    ctx->approximate_length = bound->old_approximate_length;
    for (auto f : bound->deferred_reports) f();
    if (bound->had_error) return false;
    for (auto a : bound->tracked_symbols) ctx->tracker->track_symbol(a->symbol, a->enclosing_declaration, a->meaning);
    return true;
}

Ast::Node* NodeBuilderImpl::try_reuse_existing_node_helper(Ast::Node* existing) {
    auto bound = create_recovery_boundary();
    auto transformed = get_existing_node_tree_visitor(this, bound)->visit_node(existing);
    if (!finalize_boundary(bound)) return nullptr;
    ctx->approximate_length += existing->loc.end() - existing->loc.pos();
    return transformed;
}

Str NodeBuilderImpl::get_module_specifier_override(Ast::Node* parent, Ast::Node* lit) {
    if (ctx->enclosing_file != Ast::get_source_file_of_node(lit)) {
        Core::ModuleKind mode = Core::ResolutionModeNone;
        if (parent->as_import_type_node()->attributes)
            tie(mode, ignore) = Ast::Node::get_resolution_mode_override(
                parent->as_import_type_node()->attributes->as_import_attributes(), nullptr);
        auto name = lit->text();
        auto original_name = name;
        auto node_symbol = try_get_resolved_symbol_from_type_node(parent);
        Ast::SymbolFlags meaning =
            parent->as_import_type_node()->is_type_of ? Ast::SymbolFlagsValue : Ast::SymbolFlagsType;
        Ast::Symbol* parent_symbol{};
        if (node_symbol
            && ch->is_symbol_accessible(node_symbol, ctx->enclosing_declaration, meaning, false).accessibility
                == Printer::SymbolAccessibilityAccessible) {
            parent_symbol = lookup_symbol_chain(node_symbol, meaning, true)[0];
        }
        if (parent_symbol && is_external_module_symbol(parent_symbol)) {
            name = get_specifier_for_module_symbol(parent_symbol, mode).specifier.as_string();
        } else {
            auto target_file = ch->get_external_module_file_from_declaration(parent);
            if (target_file)
                name = get_specifier_for_module_symbol(target_file->Ast::DeclarationBase::symbol, mode)
                           .specifier.as_string();
        }
        if (len(name) > 0 && Strings::contains(name, "/node_modules/")) {
            ctx->encountered_error = true;
            ctx->tracker->report(Nodebuilder::ProblemUnsafeImport, name);
        }
        if (name != original_name) return name;
    }
    return "";
}

Ast::Node* NodeBuilderImpl::rewrite_module_specifier(Ast::Node* parent, Ast::Node* lit) {
    auto new_name = get_module_specifier_override(parent, lit);
    if (len(new_name) == 0) return lit;
    auto res = f->new_string_literal(new_name, Ast::TokenFlagsNone);
    e->set_original(res, lit);
    return res;
}

Ast::Node* NodeBuilderImpl::get_enclosing_declaration_ignoring_fake_scope() {
    auto enc = ctx->enclosing_declaration;
    while (enc && links.get(enc)->fake_scope_for_signature_declaration) enc = enc->parent;
    return enc;
}

Ast::NodeVisitor* get_existing_node_tree_visitor(NodeBuilderImpl* b, RecoveryBoundary* bound) {
    Ast::NodeVisitor*& visitor = *create<Ast::NodeVisitor*>();
    Func<Ast::Node*(Ast::Node*, Ast::Node*, Ast::Symbol*)> attach_symbol_to_leftmost_identifier =
        own([=](Ast::Node* leftmost, Ast::Node* node, Ast::Symbol* sym) mutable -> Ast::Node* {
            Ast::NodeVisitor*& vis = *create<Ast::NodeVisitor*>();
            Func<Ast::Node*(Ast::Node*)> visitor_func = own([=, &vis](Ast::Node* node) mutable -> Ast::Node* {
                if (node == leftmost) {
                    Ast::Node* name{};
                    if (sym) {
                        auto type = b->ch->get_declared_type_of_symbol(sym);
                        if (sym->flags() & Ast::SymbolFlagsTypeParameter)
                            name = b->type_parameter_to_name(type)->as_node();
                    }
                    if (!name) name = b->f->new_identifier(node->text());
                    name = b->set_text_range(name, node);
                    b->e->verbatim.add(name);
                    return name;
                }
                return b->set_text_range(node->visit_each_child(vis), node);
            });
            vis = Ast::new_node_visitor(visitor_func, b->f, Ast::NodeVisitorHooks{});
            return visitor_func(node);
        });
    Func<Tup2<bool, Ast::Node*>(Ast::Node*)> track_existing_entity_name =
        own([=](Ast::Node* node) mutable -> Tup2<bool, Ast::Node*> {
            auto enclosing_declaration = b->ctx->enclosing_declaration;
            bool introduces_error = false;
            auto leftmost = Ast::get_first_identifier(node);
            if (Ast::is_in_js_file(node)
                && (Ast::is_exports_identifier(leftmost) || Ast::is_module_exports_access_expression(leftmost->parent)
                    || Ast::is_qualified_name(leftmost->parent)
                        && Ast::is_module_identifier(leftmost->parent->as_qualified_name()->left)
                        && Ast::is_exports_identifier(leftmost->parent->as_qualified_name()->right))) {
                return {true, b->set_text_range(b->f->deep_clone_node(node), node)};
            }
            auto meaning = get_meaning_of_entity_name_reference(node);
            Ast::Symbol* sym{};
            if (Ast::is_this_identifier(leftmost)) {
                sym = b->ch->get_symbol_of_declaration(b->ch->get_this_container(leftmost, false, false));
                if (b->ch->is_symbol_accessible(sym, leftmost, meaning, false).accessibility
                    != Printer::SymbolAccessibilityAccessible) {
                    introduces_error = true;
                    b->ctx->tracker->report(Nodebuilder::ProblemInaccessibleThis);
                }
                return {introduces_error, attach_symbol_to_leftmost_identifier(leftmost, node, sym)};
            }
            sym = b->ch->resolve_entity_name(leftmost, meaning, true, true, nullptr);
            if (b->ctx->enclosing_declaration && !(sym && (sym->flags() & Ast::SymbolFlagsTypeParameter))) {
                sym = b->ch->get_export_symbol_of_value_symbol_if_exported(sym);
                auto sym_at_location =
                    b->ch->resolve_entity_name(leftmost, meaning, true, true, b->ctx->enclosing_declaration);
                if (sym_at_location == b->ch->unknown_symbol || !sym_at_location && sym
                    || sym_at_location && sym
                        && !b->ch->get_symbol_if_same_reference(
                            b->ch->get_export_symbol_of_value_symbol_if_exported(sym_at_location), sym)) {
                    if (sym_at_location != b->ch->unknown_symbol) b->ctx->tracker->report_inference_fallback(node);
                    return {true, b->set_text_range(b->f->deep_clone_node(node), node)};
                }
                sym = sym_at_location;
            }
            if (sym) {
                if ((sym->flags() & Ast::SymbolFlagsFunctionScopedVariable) && sym->value_declaration()) {
                    if (Ast::is_part_of_parameter_declaration(sym->value_declaration())
                        || Ast::is_jsdoc_parameter_tag(sym->value_declaration()))
                        return {introduces_error, attach_symbol_to_leftmost_identifier(leftmost, node, sym)};
                }
                if (!(sym->flags() & Ast::SymbolFlagsTypeParameter) && !Ast::is_declaration_name(node)
                    && b->ch->is_symbol_accessible(sym, enclosing_declaration, meaning, false).accessibility
                        != Printer::SymbolAccessibilityAccessible) {
                    b->ctx->tracker->report_inference_fallback(node);
                    introduces_error = true;
                } else {
                    b->ctx->tracker->track_symbol(sym, enclosing_declaration, meaning);
                }
                return {introduces_error, attach_symbol_to_leftmost_identifier(leftmost, node, sym)};
            }
            return {introduces_error, b->set_text_range(b->f->deep_clone_node(node), node)};
        });
    Func<Ast::Node*(Ast::Node*)>& try_visit_simple_type_node = *create<Func<Ast::Node*(Ast::Node*)>>();
    Func<Ast::Node*(Ast::Node*)> try_visit_indexed_access =
        own([=, &try_visit_simple_type_node, &visitor](Ast::Node* node) mutable -> Ast::Node* {
            auto result_object_type = try_visit_simple_type_node(node->as_indexed_access_type_node()->object_type);
            if (!result_object_type) return nullptr;
            return b->set_text_range(b->f->update<Ast::IndexedAccessTypeNode>(
                                         node->as_indexed_access_type_node(), result_object_type,
                                         visitor->visit_node(node->as_indexed_access_type_node()->index_type)),
                                     node);
        });
    Func<Ast::Node*(Ast::Node*)> try_visit_key_of =
        own([=, &try_visit_simple_type_node](Ast::Node* node) mutable -> Ast::Node* {
            auto to = node->as_type_operator_node();
            auto t = try_visit_simple_type_node(to->type);
            if (!t) return nullptr;
            return b->set_text_range(b->f->update<Ast::TypeOperatorNode>(to, to->operator_, t), node);
        });
    Func<Ast::Node*(Ast::Node*)> try_visit_type_query = own([=, &visitor](Ast::Node* node) mutable -> Ast::Node* {
        auto [introduces_error, expr_name] = track_existing_entity_name(node->as_type_query_node()->expr_name);
        if (!introduces_error) {
            return b->set_text_range(
                b->f->update<Ast::TypeQueryNode>(
                    node->as_type_query_node(), expr_name,
                    visitor->visit_nodes(+node->as_type_query_node()->Ast::NodeWithTypeArgumentsBase::type_arguments)),
                node);
        }
        auto serialized_name = b->serialize_type_name(
            node->as_type_query_node()->expr_name, true,
            visitor->visit_nodes(+node->as_type_query_node()->Ast::NodeWithTypeArgumentsBase::type_arguments));
        if (serialized_name) return b->set_text_range(serialized_name, node->as_type_query_node()->expr_name);
        return nullptr;
    });
    Func<Ast::Node*(Ast::Node*)> try_visit_type_reference = own([=, &visitor](Ast::Node* node) mutable -> Ast::Node* {
        if (Ast::is_const_type_reference(node)) return nullptr;
        auto s = b->try_get_resolved_symbol_from_type_node(node);
        if (!s) return nullptr;
        if (s->flags() & Ast::SymbolFlagsTypeParameter) {
            auto declared_type = b->ch->get_declared_type_of_symbol(s);
            if (b->ctx->mapper && get_mapped_type(declared_type, b->ctx->mapper) != declared_type) return nullptr;
        }
        if (!b->can_reuse_existing_js_type_node(node, b->get_type_from_type_node(node, false))) return nullptr;
        auto [introduces_error, new_name] = track_existing_entity_name(node->as_type_reference_node()->type_name);
        if (!introduces_error) {
            auto type_arguments =
                visitor->visit_nodes(+node->as_type_reference_node()->Ast::NodeWithTypeArgumentsBase::type_arguments);
            return b->set_text_range(
                b->f->update<Ast::TypeReferenceNode>(node->as_type_reference_node(), new_name, type_arguments), node);
        } else {
            auto serialized_name = b->serialize_type_name(
                node->as_type_reference_node()->type_name, false,
                visitor->visit_nodes(+node->as_type_reference_node()->Ast::NodeWithTypeArgumentsBase::type_arguments));
            if (serialized_name) return b->set_text_range(serialized_name, node->as_type_reference_node()->type_name);
            return nullptr;
        }
    });
    try_visit_simple_type_node = own([=, &visitor](Ast::Node* node) mutable -> Ast::Node* {
        auto inner_node = Ast::skip_parentheses(node);
        switch (inner_node->kind) {
            case Ast::KindTypeReference: return try_visit_type_reference(inner_node);
            case Ast::KindTypeQuery: return try_visit_type_query(inner_node);
            case Ast::KindIndexedAccessType: return try_visit_indexed_access(inner_node);
            case Ast::KindTypeOperator:
                if (inner_node->as_type_operator_node()->operator_ == Ast::KindKeyOfKeyword)
                    return try_visit_key_of(inner_node);
                break;
        }
        return visitor->visit_node(node);
    });
    Func<Ast::Node*(Ast::Node*)> visit_existing_node_tree_symbols_worker = own([=, &visitor](Ast::Node* node) mutable
                                                                               -> Ast::Node* {
        auto factory = b->f;
        auto fail = [&](Ast::Node* node) {
            bound->mark_error(nullptr);
            return node;
        };
        if (node->kind == Ast::KindJSDocTypeExpression)
            return visitor->visit_node(node->as_jsdoc_type_expression()->type);
        if (node->kind == Ast::KindJSDocAllType) return factory->new_token(Ast::KindAnyKeyword);
        if (node->kind == Ast::KindJSDocNullableType) {
            auto union_members =
                slice_of<Ast::Node*>(visitor->visit_node(node->as_jsdoc_nullable_type()->type),
                                     factory->make<Ast::LiteralTypeNode>(factory->new_token(Ast::KindNullKeyword)));
            return factory->make<Ast::UnionTypeNode>(factory->new_node_list(union_members));
        }
        if (node->kind == Ast::KindJSDocOptionalType) {
            auto union_members = slice_of<Ast::Node*>(visitor->visit_node(node->as_jsdoc_optional_type()->type),
                                                      factory->new_token(Ast::KindUndefinedKeyword));
            return factory->make<Ast::UnionTypeNode>(factory->new_node_list(union_members));
        }
        if (node->kind == Ast::KindJSDocNonNullableType)
            return visitor->visit_node(node->as_jsdoc_non_nullable_type()->type);
        if (node->kind == Ast::KindJSDocVariadicType)
            return factory->make<Ast::ArrayTypeNode>(visitor->visit_node(node->as_jsdoc_variadic_type()->type));
        if (node->kind == Ast::KindJSDocTypeLiteral) {
            Slice<Ast::Node*> members{};
            for (auto t : node->as_jsdoc_type_literal()->jsdoc_property_tags) {
                if (t->kind != Ast::KindJSDocPropertyTag && t->kind != Ast::KindJSDocParameterTag) continue;
                auto n = t->name();
                auto name = visitor->visit_node(get_last_identifier_of_entity_name(n));
                auto should_be_optional = t->as_jsdoc_parameter_or_property_tag()->is_bracketed
                    || t->type_expression() && t->type_expression()->kind == Ast::KindJSDocOptionalType;
                Ast::Node* question = should_be_optional ? factory->new_token(Ast::KindQuestionToken) : nullptr;
                auto ty = visitor->visit_node(t->type_expression());
                members.push(factory->make<Ast::PropertySignatureDeclaration>(nullptr, name, question, ty, nullptr));
            }
            return factory->make<Ast::TypeLiteralNode>(factory->new_node_list(members));
        }
        if (Ast::is_type_reference_node(node) && Ast::is_identifier(node->as_type_reference_node()->type_name)
            && node->as_type_reference_node()->type_name->as_identifier()->text == "") {
            auto replacement = factory->new_token(Ast::KindAnyKeyword);
            b->e->set_original(replacement, node);
            return replacement;
        }
        if (Ast::is_this_type_node(node)) return node;
        if (Ast::is_type_parameter_declaration(node)) {
            auto [_1, new_name] = track_existing_entity_name(node->name());
            Ast::ModifierList* modifiers = visitor->visit_nodes(node->modifiers());
            Ast::Node* constraint = visitor->visit_node(node->as_type_parameter_declaration()->constraint);
            Ast::Node* expression = visitor->visit_node(node->as_type_parameter_declaration()->expression);
            Ast::Node* default_type = visitor->visit_node(node->as_type_parameter_declaration()->default_type);
            return factory->update<Ast::TypeParameterDeclaration>(node->as_type_parameter_declaration(), modifiers,
                                                                  new_name, constraint, expression, default_type);
        }
        if (Ast::is_indexed_access_type_node(node)) {
            auto result = try_visit_indexed_access(node);
            return result ? result : fail(node);
        }
        if (Ast::is_type_reference_node(node)) {
            auto result = try_visit_type_reference(node);
            return result ? result : fail(node);
        }
        if (Ast::is_type_query_node(node)) {
            auto result = try_visit_type_query(node);
            return result ? result : fail(node);
        }
        if (Ast::is_type_operator_node(node)) {
            if (node->as_type_operator_node()->operator_ == Ast::KindUniqueKeyword
                && node->as_type_operator_node()->type->kind == Ast::KindSymbolKeyword) {
                auto non_fake_enclosing = b->get_enclosing_declaration_ignoring_fake_scope();
                auto same_scope = Ast::find_ancestor(node, [&](Ast::Node* a) { return a == non_fake_enclosing; });
                if (!same_scope) {
                    bound->mark_error(nullptr);
                    return node;
                }
            } else if (node->as_type_operator_node()->operator_ == Ast::KindKeyOfKeyword) {
                auto result = try_visit_key_of(node);
                return result ? result : fail(node);
            }
        }
        if (Ast::is_literal_import_type_node(node)) {
            if (node->as_import_type_node()->attributes
                && node->as_import_type_node()->attributes->as_import_attributes()->token == Ast::KindAssertKeyword) {
                return fail(node);
            }
            if (auto t = b->get_type_from_type_node(node, true); !t) return fail(node);
            auto original_spec = node->as_import_type_node()->argument->as_literal_type_node()->literal;
            auto specifier = b->rewrite_module_specifier(node, original_spec);
            if (original_spec == specifier) specifier = visitor->visit_node(specifier);
            auto arg = node->as_import_type_node()->argument;
            if (specifier != original_spec) arg = factory->make<Ast::LiteralTypeNode>(specifier);
            Ast::Node* attributes = visitor->visit_node(node->as_import_type_node()->attributes);
            Ast::Node* qualifier = visitor->visit_node(node->as_import_type_node()->qualifier);
            Ast::NodeList* new_type_arguments =
                visitor->visit_nodes(+node->as_import_type_node()->Ast::NodeWithTypeArgumentsBase::type_arguments);
            return factory->update<Ast::ImportTypeNode>(node->as_import_type_node(),
                                                        node->as_import_type_node()->is_type_of, arg, attributes,
                                                        qualifier, new_type_arguments);
        }
        if (node->name() && node->name()->kind == Ast::KindComputedPropertyName
            && !b->ch->has_late_bindable_name(node)) {
            if (!Ast::has_dynamic_name(node)) return visitor->visit_each_child(node);
            auto should_remove_declaration =
                !((b->ctx->internal_flags & Nodebuilder::InternalFlagsAllowUnresolvedNames)
                  && Ast::is_entity_name_expression(node->name()->as_computed_property_name()->expression)
                  && (b->ch->check_computed_property_name(node->name())->flags_ & TypeFlagsAny));
            if (should_remove_declaration) return nullptr;
        }
        if ((Ast::is_function_like(node)
             || (Ast::is_property_declaration(node) || Ast::is_property_signature_declaration(node)
                 || Ast::is_parameter_declaration(node))
                 && !node->initializer())
            && !node->type()) {
            auto visited = visitor->visit_each_child(node);
            if (visited == node) visited = b->set_text_range(node->clone(factory), node);
            node = visited;
            auto new_type = factory->new_token(Ast::KindAnyKeyword);
            switch (node->kind) {
                case Ast::KindPropertyDeclaration:
                    return factory->update<Ast::PropertyDeclaration>(node->as_property_declaration(), node->modifiers(),
                                                                     node->name(), node->postfix_token(), new_type,
                                                                     nullptr);
                case Ast::KindPropertySignature:
                    return factory->update<Ast::PropertySignatureDeclaration>(node->as_property_signature_declaration(),
                                                                              node->modifiers(), node->name(),
                                                                              node->postfix_token(), new_type, nullptr);
                case Ast::KindParameter:
                    return factory->update<Ast::ParameterDeclaration>(
                        node->as_parameter_declaration(), nullptr, node->as_parameter_declaration()->dot_dot_dot_token,
                        node->name(), node->as_parameter_declaration()->question_token, new_type, nullptr);
                case Ast::KindMethodSignature:
                    return factory->update<Ast::MethodSignatureDeclaration>(
                        node->as_method_signature_declaration(), node->modifiers(), node->name(),
                        node->as_method_signature_declaration()->Ast::NamedMemberBase::postfix_token,
                        node->as_method_signature_declaration()->Ast::FunctionLikeBase::type_parameters,
                        node->as_method_signature_declaration()->Ast::FunctionLikeBase::parameters, new_type);
                case Ast::KindCallSignature:
                    return factory->update<Ast::CallSignatureDeclaration>(
                        node->as_call_signature_declaration(),
                        node->as_call_signature_declaration()->Ast::FunctionLikeBase::type_parameters,
                        node->as_call_signature_declaration()->Ast::FunctionLikeBase::parameters, new_type);
                case Ast::KindJSDocSignature:
                    return factory->update<Ast::JSDocSignature>(node->as_jsdoc_signature(),
                                                                node->as_jsdoc_signature()->type_parameters,
                                                                node->as_jsdoc_signature()->parameters, new_type);
                case Ast::KindConstructSignature:
                    return factory->update<Ast::ConstructSignatureDeclaration>(
                        node->as_construct_signature_declaration(),
                        node->as_construct_signature_declaration()->Ast::FunctionLikeBase::type_parameters,
                        node->as_construct_signature_declaration()->Ast::FunctionLikeBase::parameters, new_type);
                case Ast::KindIndexSignature:
                    return factory->update<Ast::IndexSignatureDeclaration>(
                        node->as_index_signature_declaration(), node->modifiers(),
                        node->as_index_signature_declaration()->Ast::FunctionLikeBase::parameters, new_type);
                case Ast::KindFunctionType:
                    return factory->update<Ast::FunctionTypeNode>(
                        node->as_function_type_node(),
                        node->as_function_type_node()->Ast::FunctionLikeBase::type_parameters,
                        node->as_function_type_node()->Ast::FunctionLikeBase::parameters, new_type);
                case Ast::KindConstructorType:
                    return factory->update<Ast::ConstructorTypeNode>(
                        node->as_constructor_type_node(), node->modifiers(),
                        node->as_constructor_type_node()->Ast::FunctionLikeBase::type_parameters,
                        node->as_constructor_type_node()->Ast::FunctionLikeBase::parameters, new_type);
            }
        }
        if (Ast::is_computed_property_name(node)
            && Ast::is_entity_name_expression(node->as_computed_property_name()->expression)) {
            auto [introduces_error, result] = track_existing_entity_name(node->as_computed_property_name()->expression);
            if (introduces_error) return visitor->visit_each_child(fail(node));
            return factory->update<Ast::ComputedPropertyName>(node->as_computed_property_name(), result);
        }
        if (Ast::is_type_predicate_node(node)) {
            Ast::Node* parameter_name{};
            if (Ast::is_identifier(node->as_type_predicate_node()->parameter_name)) {
                auto [introduces_error, result] =
                    track_existing_entity_name(node->as_type_predicate_node()->parameter_name);
                if (introduces_error) bound->mark_error(nullptr);
                parameter_name = result;
            } else {
                parameter_name = node->as_type_predicate_node()->parameter_name->clone(factory);
            }
            Ast::Node* asserts_modifier = visitor->visit_node(node->as_type_predicate_node()->asserts_modifier);
            Ast::Node* type = visitor->visit_node(node->as_type_predicate_node()->type);
            return factory->update<Ast::TypePredicateNode>(node->as_type_predicate_node(), asserts_modifier,
                                                           parameter_name, type);
        }
        if (Ast::is_conditional_type_node(node)) {
            auto check_type = visitor->visit_node(node->as_conditional_type_node()->check_type);
            Func<void()> dispose =
                b->enter_new_scope(node, nullptr, b->ch->get_infer_type_parameters(node), nullptr, nullptr);
            auto extends_type = visitor->visit_node(node->as_conditional_type_node()->extends_type);
            auto true_type = visitor->visit_node(node->as_conditional_type_node()->true_type);
            dispose();
            auto false_type = visitor->visit_node(node->as_conditional_type_node()->false_type);
            return factory->update<Ast::ConditionalTypeNode>(node->as_conditional_type_node(), check_type, extends_type,
                                                             true_type, false_type);
        }
        if (Ast::is_tuple_type_node(node)
            || !(b->ctx->flags & Nodebuilder::FlagsMultilineObjectLiterals) && Ast::is_type_literal_node(node)
            || Ast::is_mapped_type_node(node)) {
            auto res = visitor->visit_each_child(node);
            return res == node ? b->set_text_range(node->clone(factory), node) : res;
        }
        if (Ast::is_string_literal_like(node)) {
            auto c = node->clone(b->f);
            b->e->verbatim.add(c);
            return c;
        }
        return visitor->visit_each_child(node);
    });
    bool& non_local_node = *alloc<bool>(true);
    visitor = Ast::new_node_visitor(
        own([=](Ast::Node* node) mutable -> Ast::Node* {
            if (bound->had_error) return node;
            auto scope_before = bound->start_recovery_scope();
            Func<void()> exit{};
            if (Ast::is_function_like(node)) {
                auto sig = b->ch->get_signature_from_declaration(node);
                exit = b->enter_new_scope(node, sig->parameters, sig->type_parameters(), nullptr, nullptr);
            } else if (Ast::is_mapped_type_node(node)) {
                auto type_param = b->ch->get_declared_type_of_type_parameter(
                    b->ch->get_symbol_of_declaration(node->as_mapped_type_node()->type_parameter));
                exit = b->enter_new_scope(node, nullptr, slice_of<Type*>(type_param), nullptr, nullptr);
            }
            auto result = visit_existing_node_tree_symbols_worker(node);
            if (exit != nullptr) exit();
            if (result == node && !Ast::node_is_synthesized(node)) result = b->f->deep_clone_node(node);
            result = b->set_text_range(result, node);
            if (bound->had_error) {
                if (Ast::is_type_node(node) && !Ast::is_type_predicate_node(node)) {
                    bound->end_recovery_scope(scope_before);
                    return b->type_to_type_node(b->get_type_from_type_node(node, false));
                }
                return b->set_text_range(node->clone(b->f), node);
            }
            return result;
        }),
        b->f,
        Ast::NodeVisitorHooks{
            .visit_node = own([=, &non_local_node](Ast::Node* node, Ast::NodeVisitor* v) mutable -> Ast::Node* {
                auto old_non_local_node = non_local_node;
                non_local_node = !b->ctx->enclosing_file
                    || b->ctx->enclosing_file != Ast::get_source_file_of_node(b->e->most_original(node));
                auto res = v->visit_node(node);
                non_local_node = old_non_local_node;
                return res;
            }),
            .visit_nodes =
                own([=, &non_local_node](Ast::NodeList* nodes, Ast::NodeVisitor* v) mutable -> Ast::NodeList* {
                    auto res = v->visit_nodes(nodes);
                    if (non_local_node && res) {
                        if (res == nodes) res = nodes->clone(b->f);
                        res->loc = Core::new_text_range(-1, -1);
                    }
                    return res;
                })});
    return visitor;
}

}
