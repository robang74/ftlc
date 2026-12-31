// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
SymbolTrackerImpl* new_symbol_tracker_impl(NodeBuilderContext* context, Nodebuilder::SymbolTracker* tracker) {
    while (tracker != nullptr) {
        auto [t, ok] = as_ok<SymbolTrackerImpl*>(tracker);
        if (!ok) break;
        tracker = t->inner;
    }
    return build<SymbolTrackerImpl>([&](SymbolTrackerImpl& o_) {
        o_.context = context;
        o_.inner = tracker;
        o_.disable_track_symbol = false;
    });
}

bool SymbolTrackerImpl::track_symbol(Ast::Symbol* symbol, Ast::Node* enclosing_declaration, Ast::SymbolFlags meaning) {
    if (!disable_track_symbol) {
        if (inner != nullptr && inner->track_symbol(symbol, enclosing_declaration, meaning)) {
            context->reported_diagnostic = true;
            return true;
        }
        if (!(symbol->flags() & Ast::SymbolFlagsTypeParameter)) {
            context->tracked_symbols.push(create(TrackedSymbolArgs{
                .symbol = symbol, .enclosing_declaration = enclosing_declaration, .meaning = meaning}));
        }
    }
    return false;
}

void SymbolTrackerImpl::report(Nodebuilder::Problem problem, Str name, Str symbol_name) {
    context->reported_diagnostic = true;
    if (inner) inner->report(problem, name, symbol_name);
}

void SymbolTrackerImpl::report_inference_fallback(Ast::Node* node) {
    if (inner) inner->report_inference_fallback(node);
}

Func<void()> clone_node_builder_context(NodeBuilderContext* context) {
    Func<void()> restore_names = context->type_parameter_names.enter_scope();
    Func<void()> restore_names_by_text = context->type_parameter_names_by_text.enter_scope();
    Func<void()> restore_names_by_text_next_name_count =
        context->type_parameter_names_by_text_next_name_count.enter_scope();
    Func<void()> restore_symbol_list = context->type_parameter_symbol_list.enter_scope();
    return own([=]() mutable {
        restore_names();
        restore_names_by_text();
        restore_names_by_text_next_name_count();
        restore_symbol_list();
    });
}

Func<void()> NodeBuilderImpl::add_symbol_type_to_context(Ast::Symbol* symbol, Type* t) {
    auto id = Ast::get_symbol_id(symbol);
    auto [old_type, old_type_exists] = ctx->enclosing_symbol_types.find(id);
    ctx->enclosing_symbol_types.set(id, t);
    return own([=, this]() mutable {
        if (old_type_exists) ctx->enclosing_symbol_types.set(id, old_type);
        else ctx->enclosing_symbol_types.del(id);
    });
}

Tup2<Slice<Ast::Symbol*>, Func<void()>> NodeBuilderImpl::enter_signature_scope(Signature* signature) {
    auto expanded_params = ch->get_expanded_parameters(signature, true)[0];
    return {expanded_params,
            enter_new_scope(signature->declaration_, expanded_params, signature->type_parameters(),
                            signature->parameters, signature->mapper)};
}

Func<void()> NodeBuilderImpl::enter_new_scope(Ast::Node* declaration, Slice<Ast::Symbol*> expanded_params,
                                              Slice<Type*> type_parameters, Slice<Ast::Symbol*> original_parameters,
                                              TypeMapper* mapper) {
    Func<void()> cleanup_context = clone_node_builder_context(ctx);
    Func<void()>& cleanup_params = *create<Func<void()>>();
    Func<void()>& cleanup_type_params = *create<Func<void()>>();
    auto old_enclosing_decl = ctx->enclosing_declaration;
    auto old_mapper = ctx->mapper;
    if (mapper) ctx->mapper = mapper;
    if (ctx->enclosing_declaration && declaration) {
        auto push_fake_scope = [&](Str kind0, Func<void(Func<void(Str, Ast::Symbol*)>)> add_all) -> Func<void()> {
            Str& kind = *alloc<Str>(kind0);
            Debug::assert(ctx->enclosing_declaration);
            Ast::Node*& existing_fake_scope = *create<Ast::Node*>();
            for (Ast::Node* node : {+ctx->enclosing_declaration, +ctx->enclosing_declaration->parent}) {
                auto links = node && !existing_fake_scope ? this->links.try_get(node) : nullptr;
                if (links && links->fake_scope_for_signature_declaration
                    && *links->fake_scope_for_signature_declaration == kind)
                    existing_fake_scope = node;
            }
            Debug::assert(!existing_fake_scope || Ast::is_block(existing_fake_scope));
            Ast::SymbolMap*& locals = *create<Ast::SymbolMap*>();
            if (existing_fake_scope) locals = existing_fake_scope->locals();
            if (!locals) locals = Ast::new_symbol_table();
            Slice<Str>& new_locals = *alloc<Slice<Str>>(slice_of<Str>());
            Slice<LocalsRecord>& old_locals = *alloc<Slice<LocalsRecord>>(slice_of<LocalsRecord>());
            add_all(own(
                [=, &existing_fake_scope, &locals, &new_locals, &old_locals](Str name, Ast::Symbol* symbol) mutable {
                    if (existing_fake_scope) {
                        auto [old_symbol, ok] = locals->lookup(name);
                        if (!ok || !old_symbol) new_locals.push(name);
                        else old_locals.push(LocalsRecord{.name = name, .old_symbol = old_symbol});
                    }
                    locals->set(name, symbol);
                }));
            if (!existing_fake_scope) {
                auto fake_scope = f->make<Ast::Block>(f->new_node_list(slice_of<Ast::Node*>()), false);
                this->links.get(fake_scope)->fake_scope_for_signature_declaration = &kind;
                fake_scope->locals_container_data()->locals = locals;
                fake_scope->parent = ctx->enclosing_declaration;
                ctx->enclosing_declaration = fake_scope;
                return nullptr;
            }
            return own([=, &new_locals, &locals, &old_locals]() mutable {
                for (auto s : new_locals) locals->delete_(s);
                for (auto s : old_locals) locals->set(s.name, s.old_symbol);
            });
        };
        if (Core::some(expanded_params, [&](Ast::Symbol* p) { return p != nullptr; })) {
            cleanup_params = push_fake_scope(
                "params", own([=, this](Func<void(Str, Ast::Symbol*)> add) mutable {
                    for (auto [p_index, param] : enumerate(expanded_params)) {
                        Ast::Symbol* original_param =
                            p_index < len(original_parameters) ? original_parameters[p_index] : nullptr;
                        if (original_parameters != nullptr && original_param != param) {
                            if (original_param) add(original_param->name(), original_param);
                        } else if (!Core::some(param->declarations(), [&](Ast::Node* d) -> bool {
                                       auto bind_names = [&](this auto& bind_names, Ast::Node* pattern) -> void {
                                           for (auto element : pattern->elements()) {
                                               if (Ast::is_omitted_expression(element)) continue;
                                               if (element->name() && Ast::is_binding_pattern(element->name()))
                                                   bind_names(element->name());
                                               else if (auto symbol = ch->get_symbol_of_declaration(element))
                                                   add(symbol->name(), symbol);
                                           }
                                       };
                                       if (!Ast::is_parameter_declaration(d) || !d->name()
                                           || !Ast::is_binding_pattern(d->name()))
                                           return false;
                                       bind_names(d->name());
                                       return true;
                                   })) {
                            add(param->name(), param);
                        }
                    }
                }));
        }
        if ((ctx->flags & Nodebuilder::FlagsGenerateNamesForShadowedTypeParams)
            && Core::some(type_parameters, [&](Type* p) { return p != nullptr; })) {
            cleanup_type_params =
                push_fake_scope("typeParams", own([=, this](Func<void(Str, Ast::Symbol*)> add) mutable {
                                    for (auto type_param : type_parameters)
                                        if (type_param)
                                            add(type_parameter_to_name(type_param)->text, type_param->symbol_);
                                }));
        }
    }
    return own([=, &cleanup_params, &cleanup_type_params, this]() mutable {
        if (cleanup_params != nullptr) cleanup_params();
        if (cleanup_type_params != nullptr) cleanup_type_params();
        cleanup_context();
        ctx->enclosing_declaration = old_enclosing_decl;
        ctx->mapper = old_mapper;
    });
}

NodeBuilderImpl* new_node_builder_impl(Checker* ch, Printer::EmitContext* e) {
    auto b = create(NodeBuilderImpl{
        .f = e->factory,
        .ch = ch,
        .e = e,
        .pc = PseudoChecker::new_pseudo_checker(ch->strict_null_checks, ch->exact_optional_property_types)});
    b->clone_binding_name_visitor =
        Ast::new_node_visitor(own([=](Ast::Node* a0) mutable -> Ast::Node* { return b->clone_binding_name(a0); }), b->f,
                              Ast::NodeVisitorHooks{});
    return b;
}

Func<void()> NodeBuilderImpl::save_restore_flags() {
    auto flags = ctx->flags;
    auto internal_flags = ctx->internal_flags;
    return own([=, this]() mutable {
        ctx->flags = flags;
        ctx->internal_flags = internal_flags;
    });
}

bool NodeBuilderImpl::check_truncation_length() {
    if (ctx->truncating) return ctx->truncating;
    int max_length = ctx->flags & Nodebuilder::FlagsNoTruncation ? no_truncation_maximum_truncation_length
                                                                 : default_maximum_truncation_length;
    ctx->truncating = ctx->approximate_length > max_length;
    return ctx->truncating;
}

Ast::Node* NodeBuilderImpl::append_reference_to_type(Ast::Node* root, Ast::Node* ref) {
    if (Ast::is_import_type_node(root)) {
        auto imprt = root->as_import_type_node();
        Ast::Node* qualifier = imprt->qualifier;
        for (auto id : get_access_stack(ref)) qualifier = qualifier ? f->make<Ast::QualifiedName>(qualifier, id) : +id;
        return f->update<Ast::ImportTypeNode>(imprt, imprt->is_type_of, imprt->argument, imprt->attributes, qualifier,
                                              ref->type_argument_list());
    } else if (Ast::is_type_reference_node(root)) {
        auto type_ref = root->as_type_reference_node();
        Ast::Node* type_name = type_ref->type_name;
        for (auto id : get_access_stack(ref)) type_name = f->make<Ast::QualifiedName>(type_name, id);
        return f->update<Ast::TypeReferenceNode>(type_ref, type_name, ref->type_argument_list());
    }
    Debug::fail_bad_syntax_kind(Any(root), nullptr);
    return nullptr;
}

Slice<Ast::Node*> get_access_stack(Ast::Node* ref) {
    Slice<Ast::Node*> ids{};
    auto visit = [&](this auto& visit, Ast::Node* name) -> void {
        if (Ast::is_qualified_name(name)) visit(name->as_qualified_name()->left);
        ids.push(get_last_identifier_of_entity_name(name));
    };
    visit(ref->as_type_reference_node()->type_name);
    return ids;
}

bool is_class_instance_side(Checker* c, Type* t) {
    return t->symbol_ && (t->symbol_->flags() & Ast::SymbolFlagsClass)
        && (t == c->get_declared_type_of_class_or_interface(t->symbol_)
            || (t->flags_ & TypeFlagsObject) && (t->object_flags_ & ObjectFlagsIsClassInstanceClone));
}

Ast::Node* NodeBuilderImpl::create_elided_information_placeholder() {
    ctx->approximate_length += 3;
    return create_elided_types(0);
}

Ast::Node* NodeBuilderImpl::create_elided_types(int count) {
    if (ctx->flags & Nodebuilder::FlagsNoTruncation) return f->new_token(Ast::KindAnyKeyword);
    auto text = count > 0 ? Fmt::sprintf("... %d more ...", Args(count)) : Str("...");
    return f->make<Ast::TypeReferenceNode>(f->new_identifier(text), nullptr);
}

Ast::NodeList* NodeBuilderImpl::map_to_type_nodes(Slice<Type*> list, bool is_bare_list) {
    if (len(list) == 0) return nullptr;
    if (check_truncation_length()) {
        if (!is_bare_list) {
            return f->new_node_list(slice_of<Ast::Node*>(create_elided_types(0)));
        } else if (len(list) > 2) {
            auto nodes =
                slice_of<Ast::Node*>(type_to_type_node(list[0]), nullptr, type_to_type_node(list[len(list) - 1]));
            nodes[1] = create_elided_types(len(list) - 2);
            return f->new_node_list(nodes);
        }
    }
    auto may_have_name_collisions = (ctx->flags & Nodebuilder::FlagsUseFullyQualifiedType) == Nodebuilder::Flags(0);
    struct SeenName {
        Type* t{};
        int i{};
    };
    Collections::MultiMap<Str, SeenName>* seen_names{};
    if (may_have_name_collisions) seen_names = create<Collections::MultiMap<Str, SeenName>>();
    auto result = make_slice<Ast::Node*>(0, len(list));
    for (auto [i, t] : enumerate(list)) {
        if (auto display_index = i + 1; check_truncation_length() && display_index + 2 < len(list) - 1) {
            result.push(create_elided_types(len(list) - display_index));
            if (auto type_node = type_to_type_node(list[len(list) - 1])) result.push(type_node);
            break;
        }
        ctx->approximate_length += 2;
        if (auto type_node = type_to_type_node(t)) {
            result.push(type_node);
            if (seen_names && is_identifier_type_reference(type_node))
                seen_names->add(type_node->as_type_reference_node()->type_name->text(),
                                SeenName{.t = t, .i = len(result) - 1});
        }
    }
    if (seen_names) {
        Func<void()> restore_flags = save_restore_flags();
        ctx->flags |= Nodebuilder::FlagsUseFullyQualifiedType;
        seen_names->values()([&](Slice<SeenName> types) -> bool {
            if (!Core::every(types, [&](SeenName seen) { return types_are_same_reference(types[0].t, seen.t); }))
                for (auto seen : types) result[seen.i] = type_to_type_node(seen.t);
            return true;
        });
        restore_flags();
    }
    return f->new_node_list(result);
}

Ast::Node* NodeBuilderImpl::serialize_type_name(Ast::Node* node, bool is_type_of, Ast::NodeList* type_arguments) {
    Ast::SymbolFlags meaning = is_type_of ? Ast::SymbolFlagsValue : Ast::SymbolFlagsType;
    auto symbol = ch->resolve_entity_name(node, meaning, true, false, node);
    if (!symbol) return nullptr;
    auto resolved_symbol = symbol->flags() & Ast::SymbolFlagsAlias ? ch->resolve_alias(symbol) : symbol;
    if (ch->is_symbol_accessible(symbol, ctx->enclosing_declaration, meaning, false).accessibility
        != Printer::SymbolAccessibilityAccessible)
        return nullptr;
    return symbol_to_type_node(resolved_symbol, meaning, type_arguments);
}

bool is_identifier_type_reference(Ast::Node* node) {
    return Ast::is_type_reference_node(node) && Ast::is_identifier(node->as_type_reference_node()->type_name);
}

bool types_are_same_reference(Type* a, Type* b) {
    return a == b || a->symbol_ && a->symbol_ == b->symbol_ || a->alias && a->alias == b->alias;
}

bool NodeBuilderImpl::type_node_is_equivalent_to_type(Ast::Node* annotated_declaration, Type* t,
                                                      Type* type_from_type_node) {
    if (type_from_type_node == t) return true;
    return annotated_declaration && is_optional_declaration(annotated_declaration)
        && ch->get_type_with_facts(t, TypeFactsNEUndefined) == type_from_type_node;
}

bool NodeBuilderImpl::can_reuse_existing_js_type_node(Ast::Node* existing, Type* t) {
    return !ch->get_intended_type_from_jsdoc_type_reference(existing)
        && existing_type_node_is_not_reference_or_is_reference_with_compatible_type_argument_count(existing, t);
}

Ast::Symbol* NodeBuilderImpl::try_get_resolved_symbol_from_type_node(Ast::Node* node) {
    if (!node || !node->parent) return nullptr;
    ch->get_type_from_type_node(node);
    auto links = ch->symbol_node_links.try_get(node);
    return links ? +links->resolved_symbol : nullptr;
}

bool NodeBuilderImpl::existing_type_node_is_not_reference_or_is_reference_with_compatible_type_argument_count(
    Ast::Node* existing, Type* t) {
    if (!(t->object_flags_ & ObjectFlagsReference) || !Ast::is_type_reference_node(existing)) return true;
    auto symbol = try_get_resolved_symbol_from_type_node(existing);
    if (!symbol) return true;
    auto existing_target = ch->get_declared_type_of_symbol(symbol);
    if (!existing_target || existing_target != t->as_type_reference()->target_) return true;
    return len(existing->type_arguments())
        >= ch->get_min_type_argument_count(t->as_type_reference()->target_->as_interface_type()->type_parameters());
}

Ast::Node* NodeBuilderImpl::try_reuse_existing_non_parameter_type_node(Ast::Node* existing, Type* t, Ast::Node* host,
                                                                       Type* annotation_type) {
    if (!host) host = ctx->enclosing_declaration;
    if (!annotation_type) annotation_type = get_type_from_type_node(existing, true);
    if (annotation_type && type_node_is_equivalent_to_type(host, t, annotation_type)
        && can_reuse_existing_js_type_node(existing, t))
        return try_reuse_existing_node_helper(existing);
    return nullptr;
}

Type* NodeBuilderImpl::get_resolved_type_without_abstract_construct_signatures(StructuredType* t) {
    if (len(t->construct_signatures()) == 0) return t->as_type();
    if (t->extra->object_type_without_abstract_construct_signatures)
        return t->extra->object_type_without_abstract_construct_signatures;
    auto construct_signatures = Core::filter(t->construct_signatures(), [&](Signature* signature) {
        return (signature->flags & SignatureFlagsAbstract) == SignatureFlags(0);
    });
    if (len(construct_signatures) == len(t->construct_signatures())) {
        t->extra->object_type_without_abstract_construct_signatures = t->as_type();
        return t->as_type();
    }
    Ast::Symbol* symbol_of_type = t->symbol_;
    Ast::SymbolMap* members = t->get_members();
    auto type_copy = ch->new_anonymous_type(
        symbol_of_type, members, t->call_signatures(),
        len(construct_signatures) > 0 ? construct_signatures : slice_of<Signature*>(), t->get_index_infos());
    t->extra->object_type_without_abstract_construct_signatures = type_copy;
    type_copy->as_structured_type()->ensure_extra()->object_type_without_abstract_construct_signatures = type_copy;
    return type_copy;
}

Ast::Node* NodeBuilderImpl::create_entity_name_from_symbol_chain(Slice<Ast::Symbol*> chain, int index) {
    auto symbol = chain[index];
    if (index == 0) ctx->flags |= Nodebuilder::FlagsInInitialEntityName;
    auto symbol_name = get_name_of_symbol_as_written(symbol);
    if (index == 0) ctx->flags ^= Nodebuilder::FlagsInInitialEntityName;
    auto identifier = f->new_identifier(symbol_name);
    if (index > 0)
        return f->make<Ast::QualifiedName>(create_entity_name_from_symbol_chain(chain, index - 1), identifier);
    return identifier;
}

Ast::Node* NodeBuilderImpl::symbol_to_entity_name_node(Ast::Symbol* symbol) {
    auto identifier = f->new_identifier(symbol->name());
    if (symbol->parent()) return f->make<Ast::QualifiedName>(symbol_to_entity_name_node(symbol->parent()), identifier);
    return identifier;
}

Ast::Node* NodeBuilderImpl::symbol_to_type_node(Ast::Symbol* symbol, Ast::SymbolFlags mask,
                                                Ast::NodeList* type_arguments) {
    auto chain = lookup_symbol_chain(
        symbol, mask, ((ctx->flags & Nodebuilder::FlagsUseAliasDefinedOutsideCurrentScope) == Nodebuilder::Flags(0)));
    if (len(chain) == 0) return nullptr;
    auto is_type_of = mask == Ast::SymbolFlagsValue;
    if (Core::some(chain[0]->declarations(), has_non_global_augmentation_external_module_symbol)) {
        Ast::Node* non_root_parts{};
        if (len(chain) > 1) non_root_parts = create_access_from_symbol_chain(chain, len(chain) - 1, 1, type_arguments);
        auto type_parameter_nodes = type_arguments;
        if (!type_parameter_nodes) type_parameter_nodes = lookup_type_parameter_nodes(chain, 0);
        auto context_file = Ast::get_source_file_of_node(e->most_original(ctx->enclosing_declaration));
        auto target_file = Ast::get_source_file_of_module(chain[0]);
        ModuleSpecifierResult specifier_result{};
        Core::ModuleKind import_mode_override{};
        auto resolution_kind = ch->compiler_options->get_module_resolution_kind();
        auto has_import_modes = resolution_kind == Core::ModuleResolutionKindNode16
            || resolution_kind == Core::ModuleResolutionKindNodeNext;
        if (has_import_modes) {
            if (target_file && context_file
                && ch->program->get_emit_module_format_of_file(target_file) == Core::ModuleKindESNext
                && ch->program->get_emit_module_format_of_file(target_file)
                    != ch->program->get_emit_module_format_of_file(context_file)) {
                specifier_result = get_specifier_for_module_symbol(chain[0], Core::ModuleKindESNext);
                import_mode_override = Core::ModuleKindESNext;
            }
        }
        if (len(specifier_result.specifier) == 0)
            specifier_result = get_specifier_for_module_symbol(chain[0], Core::ResolutionModeNone);
        if (!(ctx->flags & Nodebuilder::FlagsAllowNodeModulesRelativePaths)
            && Strings::contains(specifier_result.specifier.as_string(), "/node_modules/")) {
            auto old_specifier_result = specifier_result;
            if (has_import_modes) {
                Core::ModuleKind swapped_mode = Core::ModuleKindESNext;
                if (ch->program->get_emit_module_format_of_file(context_file) == Core::ModuleKindESNext)
                    swapped_mode = Core::ModuleKindCommonJS;
                specifier_result = get_specifier_for_module_symbol(chain[0], swapped_mode);
                if (Strings::contains(specifier_result.specifier.as_string(), "/node_modules/"))
                    specifier_result = old_specifier_result;
                else import_mode_override = swapped_mode;
            }
            if (import_mode_override == Core::ResolutionModeNone) {
                ctx->encountered_error = true;
                ctx->tracker->report(Nodebuilder::ProblemUnsafeImport, old_specifier_result.specifier.as_string(),
                                     symbol->name());
            }
        }
        auto attributes = create_import_attributes_for_module_specifier(specifier_result, import_mode_override);
        auto lit = f->make<Ast::LiteralTypeNode>(new_string_literal(specifier_result.specifier.as_string()));
        ctx->approximate_length += len(specifier_result.specifier) + 10;
        if (!non_root_parts || Ast::is_entity_name(non_root_parts))
            return f->make<Ast::ImportTypeNode>(is_type_of, lit, attributes, non_root_parts, type_parameter_nodes);
        auto rebuild = [&](this auto& rebuild, Ast::Node* node) -> Ast::Node* {
            auto indexed_access = node->as_indexed_access_type_node();
            Ast::Node* object_type{};
            if (Ast::is_indexed_access_type_node(indexed_access->object_type)) {
                object_type = rebuild(indexed_access->object_type);
            } else if (Ast::is_parenthesized_type_node(indexed_access->object_type)) {
                auto qualifier = indexed_access->object_type->type()->as_type_query_node()->expr_name;
                object_type =
                    f->template make<Ast::ImportTypeNode>(true, lit, attributes, qualifier, type_parameter_nodes);
            } else {
                auto qualifier = indexed_access->object_type->as_type_reference_node()->type_name;
                object_type =
                    f->template make<Ast::ImportTypeNode>(is_type_of, lit, attributes, qualifier, type_parameter_nodes);
            }
            return f->template make<Ast::IndexedAccessTypeNode>(object_type, indexed_access->index_type);
        };
        return rebuild(non_root_parts);
    }
    auto entity_name = create_access_from_symbol_chain(chain, len(chain) - 1, 0, type_arguments);
    if (Ast::is_indexed_access_type_node(entity_name)) return entity_name;
    Debug::assert(Ast::is_entity_name(entity_name));
    if (is_type_of) return f->template make<Ast::TypeQueryNode>(entity_name, type_arguments);
    return f->make<Ast::TypeReferenceNode>(entity_name, type_arguments);
}

Ast::Node* NodeBuilderImpl::create_access_from_symbol_chain(Slice<Ast::Symbol*> chain, int index, int stopper,
                                                            Ast::NodeList* override_type_arguments) {
    auto type_parameter_nodes = override_type_arguments;
    if (index != (len(chain) - 1)) type_parameter_nodes = lookup_type_parameter_nodes(chain, index);
    auto symbol = chain[index];
    Ast::Symbol* parent = index > 0 ? chain[index - 1] : nullptr;
    Str symbol_name{};
    if (index == 0) {
        ctx->flags |= Nodebuilder::FlagsInInitialEntityName;
        symbol_name = get_name_of_symbol_as_written(symbol);
        ctx->approximate_length += len(symbol_name) + 1;
        ctx->flags ^= Nodebuilder::FlagsInInitialEntityName;
    } else if (parent) {
        if (auto exports = ch->get_exports_of_symbol(parent)) {
            auto [res, ok] = exports->lookup(symbol->name());
            if (symbol->name() != Ast::internal_symbol_name_export_equals && !is_late_bound_name(symbol->name()) && ok
                && res && ch->get_symbol_if_same_reference(res, symbol)) {
                symbol_name = symbol->name();
            } else {
                Ast::Symbol* first{};
                for (auto [name, ex] : Ast::SymbolMap::all(exports)) {
                    if (ch->get_symbol_if_same_reference(ex, symbol) && !is_late_bound_name(name)
                        && name != Ast::internal_symbol_name_export_equals
                        && (!first || ch->compare_symbols(ex, first) <= 0)) {
                        first = ex;
                        symbol_name = name;
                    }
                }
            }
        }
    }
    auto export_name = symbol_name;
    if (len(symbol_name) == 0) {
        auto name = Core::first_non_nil<Ast::Node*, Ast::Node*>(symbol->declarations(), Ast::get_name_of_declaration);
        if (name && Ast::is_computed_property_name(name) && Ast::is_entity_name(name->expression())) {
            auto lhs = create_access_from_symbol_chain(chain, index - 1, stopper, override_type_arguments);
            if (Ast::is_entity_name(lhs)) {
                Ast::Node* object_type = f->make<Ast::ParenthesizedTypeNode>(f->make<Ast::TypeQueryNode>(lhs, nullptr));
                Ast::Node* type_of_object = f->make<Ast::TypeQueryNode>(name->expression(), nullptr);
                return f->make<Ast::IndexedAccessTypeNode>(object_type, type_of_object);
            }
            return lhs;
        }
        symbol_name = get_name_of_symbol_as_written(symbol);
        export_name = symbol->name();
    }
    ctx->approximate_length += len(symbol_name) + 1;
    auto members = parent && !(ctx->flags & Nodebuilder::FlagsForbidIndexedAccessSymbolReferences)
        ? ch->get_members_of_symbol(parent)
        : nullptr;
    if (auto member = members ? members->get(symbol->name()) : nullptr;
        member && ch->get_symbol_if_same_reference(member, symbol)) {
        auto lhs = create_access_from_symbol_chain(chain, index - 1, stopper, override_type_arguments);
        if (Ast::is_indexed_access_type_node(lhs))
            return f->make<Ast::IndexedAccessTypeNode>(lhs,
                                                       f->make<Ast::LiteralTypeNode>(new_string_literal(symbol_name)));
        Ast::Node* type_of_object =
            f->make<Ast::TypeReferenceNode>(lhs, reference_type_arguments(lhs, type_parameter_nodes));
        Ast::Node* index_type = f->make<Ast::LiteralTypeNode>(new_string_literal(symbol_name));
        return f->make<Ast::IndexedAccessTypeNode>(type_of_object, index_type);
    }
    if (index > stopper && !Scanner::is_identifier_text(export_name, Core::LanguageVariantStandard)) {
        auto lhs = create_access_from_symbol_chain(chain, index - 1, stopper, override_type_arguments);
        if (!Ast::is_indexed_access_type_node(lhs))
            lhs = f->make<Ast::ParenthesizedTypeNode>(f->make<Ast::TypeQueryNode>(lhs, nullptr));
        return f->make<Ast::IndexedAccessTypeNode>(lhs, f->make<Ast::LiteralTypeNode>(new_string_literal(export_name)));
    }
    auto identifier = f->new_identifier(symbol_name);
    if (index > stopper) {
        auto lhs = create_access_from_symbol_chain(chain, index - 1, stopper, override_type_arguments);
        if (Ast::is_indexed_access_type_node(lhs))
            return f->make<Ast::IndexedAccessTypeNode>(lhs,
                                                       f->make<Ast::LiteralTypeNode>(new_string_literal(export_name)));
        return f->make<Ast::QualifiedName>(lhs, identifier);
    }
    return identifier;
}

Ast::Node* NodeBuilderImpl::symbol_to_expression(Ast::Symbol* symbol, Ast::SymbolFlags mask) {
    ctx->tracker->track_symbol(symbol, ctx->enclosing_declaration, mask);
    return symbol_to_expression_worker(symbol, mask);
}

Ast::Node* NodeBuilderImpl::symbol_to_expression_worker(Ast::Symbol* symbol, Ast::SymbolFlags mask) {
    auto chain = lookup_symbol_chain_worker(symbol, mask, false);
    return create_expression_from_symbol_chain(chain, len(chain) - 1);
}

Ast::Node* NodeBuilderImpl::create_expression_from_symbol_chain(Slice<Ast::Symbol*> chain, int index) {
    auto type_parameter_nodes = lookup_expression_chain_type_argument_nodes(chain, index);
    auto symbol = chain[index];
    if (index == 0) ctx->flags |= Nodebuilder::FlagsInInitialEntityName;
    auto symbol_name = get_name_of_symbol_as_written(symbol);
    if (index == 0) ctx->flags ^= Nodebuilder::FlagsInInitialEntityName;
    if (starts_with_single_or_double_quote(symbol_name)
        && Core::some(symbol->declarations(), has_non_global_augmentation_external_module_symbol)) {
        auto specifier_result = get_specifier_for_module_symbol(symbol, Core::ResolutionModeNone);
        ctx->approximate_length += 2 + len(specifier_result.specifier);
        return new_string_literal(specifier_result.specifier.as_string());
    }
    if (index == 0 || can_use_property_access(symbol_name)) {
        auto identifier = f->new_identifier(symbol_name);
        ctx->approximate_length += 1 + len(symbol_name);
        set_display_type_arguments_if_any(identifier, type_parameter_nodes);
        if (index > 0) {
            return f->make<Ast::PropertyAccessExpression>(create_expression_from_symbol_chain(chain, index - 1),
                                                          nullptr, identifier);
        }
        return identifier;
    }
    if (starts_with_square_bracket(symbol_name)) symbol_name = symbol_name.sub(1, len(symbol_name) - 1);
    Ast::Node* expression{};
    if (starts_with_single_or_double_quote(symbol_name) && !(symbol->flags() & Ast::SymbolFlagsEnumMember)) {
        auto literal_text = StringUtil::unquote_string(symbol_name);
        ctx->approximate_length += len(literal_text) + 2;
        expression = new_string_literal_ex(literal_text, symbol_name[0] == '\'');
    } else if (JsNum::is_numeric_literal_name(symbol_name)) {
        ctx->approximate_length += len(symbol_name);
        expression = f->new_numeric_literal(symbol_name, Ast::TokenFlagsNone);
    }
    if (!expression) {
        ctx->approximate_length += len(symbol_name);
        expression = f->new_identifier(symbol_name);
        set_display_type_arguments_if_any(expression, type_parameter_nodes);
    }
    ctx->approximate_length += 2;
    return f->make<Ast::ElementAccessExpression>(create_expression_from_symbol_chain(chain, index - 1), nullptr,
                                                 expression);
}

bool can_use_property_access(Str name) {
    if (len(name) == 0) return false;
    if (Strings::has_prefix(name, "#"))
        return len(name) > 1 && Scanner::is_identifier_text(name.from(1), Core::LanguageVariantStandard);
    return Scanner::is_identifier_text(name, Core::LanguageVariantStandard);
}

bool starts_with_single_or_double_quote(Str str) {
    return Strings::has_prefix(str, "'") || Strings::has_prefix(str, "\"");
}

bool starts_with_square_bracket(Str str) { return Strings::has_prefix(str, "["); }

bool is_default_binding_context(Ast::Node* location) {
    return location->kind == Ast::KindSourceFile || Ast::is_ambient_module(location);
}

Str NodeBuilderImpl::get_name_of_symbol_from_name_type(Ast::Symbol* symbol) {
    auto links = ch->value_symbol_links.try_get(symbol);
    if (auto name_type = links ? links->get_name_type() : nullptr) {
        if (name_type->flags_ & TypeFlagsStringOrNumberLiteral) {
            Str name = Evaluator::any_to_string(name_type->as_literal_type()->value);
            if (!Scanner::is_identifier_text(name, Core::LanguageVariantStandard)
                && !JsNum::is_numeric_literal_name(name))
                return ch->value_to_string(name_type->as_literal_type()->value);
            if (JsNum::is_numeric_literal_name(name) && Strings::has_prefix(name, "-"))
                return Fmt::sprintf("[%s]", Args(name));
            return name;
        }
        if (name_type->flags_ & TypeFlagsUniqueESSymbol)
            return Fmt::sprintf("[%s]",
                                Args(get_name_of_symbol_as_written(name_type->as_unique_es_symbol_type()->symbol_)));
    }
    return "";
}

Str NodeBuilderImpl::get_name_of_symbol_as_written(Ast::Symbol* symbol) {
    auto [result, ok] = ctx->remapped_symbol_references.find(Ast::get_symbol_id(symbol));
    if (ok) symbol = result;
    if (symbol->name() == Ast::internal_symbol_name_default
        && !(ctx->flags & Nodebuilder::FlagsUseAliasDefinedOutsideCurrentScope)
        && (!(ctx->flags & Nodebuilder::FlagsInInitialEntityName) || len(symbol->declarations()) == 0
            || ctx->enclosing_declaration
                && Ast::find_ancestor(symbol->declarations()[0], is_default_binding_context)
                    != Ast::find_ancestor(ctx->enclosing_declaration, is_default_binding_context))) {
        return "default";
    }
    if (len(symbol->declarations()) > 0) {
        auto name = Core::first_non_nil<Ast::Node*, Ast::Node*>(symbol->declarations(), Ast::get_name_of_declaration);
        if (name) {
            if (Ast::is_computed_property_name(name) && !(symbol->check_flags() & Ast::CheckFlagsLate)) {
                auto links = ch->value_symbol_links.try_get(symbol);
                if (links && links->get_name_type()
                    && (links->get_name_type()->flags_ & TypeFlagsStringOrNumberLiteral))
                    if (auto result = get_name_of_symbol_from_name_type(symbol); len(result) > 0) return result;
            }
            return Scanner::declaration_name_to_string(name);
        }
        auto declaration = symbol->declarations()[0];
        if (declaration->parent && declaration->parent->kind == Ast::KindVariableDeclaration)
            return Scanner::declaration_name_to_string(declaration->parent->as_variable_declaration()->name());
        if (Ast::is_class_expression(declaration) || Ast::is_function_expression(declaration)
            || Ast::is_arrow_function(declaration)) {
            if (!(ctx->flags & Nodebuilder::FlagsAllowAnonymousIdentifier)) ctx->encountered_error = true;
            return Ast::is_class_expression(declaration) ? Str("(Anonymous class)") : "(Anonymous function)";
        }
    }
    auto name = get_name_of_symbol_from_name_type(symbol);
    if (len(name) > 0) return name;
    return Ast::escape_internal_symbol_name(symbol->name());
}

Slice<Type*> NodeBuilderImpl::get_type_parameters_of_class_or_interface(Ast::Symbol* symbol) {
    auto result = make_slice<Type*>(0);
    result.push_all(ch->get_outer_type_parameters_of_class_or_interface(symbol));
    result.push_all(ch->get_local_type_parameters_of_class_or_interface_or_type_alias(symbol));
    return result;
}

Ast::NodeList* NodeBuilderImpl::lookup_type_parameter_nodes(Slice<Ast::Symbol*> chain, int index) {
    Debug::assert(chain != nullptr && 0 <= index && index < len(chain));
    auto symbol = chain[index];
    auto symbol_id = Ast::get_symbol_id(symbol);
    if (ctx->type_parameter_symbol_list.has(symbol_id)) return nullptr;
    ctx->type_parameter_symbol_list.add(symbol_id);
    if ((ctx->flags & Nodebuilder::FlagsWriteTypeParametersInQualifiedName) && index < (len(chain) - 1)) {
        if (auto type_argument_nodes = lookup_instantiated_type_argument_nodes(chain, index))
            return type_argument_nodes;
        auto type_parameter_nodes = type_parameters_to_type_parameter_declarations(symbol);
        if (len(type_parameter_nodes) > 0) return f->new_node_list(type_parameter_nodes);
    }
    return nullptr;
}

Slice<Ast::Symbol*> NodeBuilderImpl::lookup_symbol_chain(Ast::Symbol* symbol, Ast::SymbolFlags meaning,
                                                         bool yield_module_symbol) {
    ctx->tracker->track_symbol(symbol, ctx->enclosing_declaration, meaning);
    return lookup_symbol_chain_worker(symbol, meaning, yield_module_symbol);
}

Slice<Ast::Symbol*> NodeBuilderImpl::lookup_symbol_chain_worker(Ast::Symbol* symbol, Ast::SymbolFlags meaning,
                                                                bool yield_module_symbol) {
    Slice<Ast::Symbol*> chain{};
    auto is_type_parameter = (symbol->flags() & Ast::SymbolFlagsTypeParameter) != Ast::SymbolFlags(0);
    if (!is_type_parameter && (ctx->enclosing_declaration || (ctx->flags & Nodebuilder::FlagsUseFullyQualifiedType))
        && !(ctx->internal_flags & Nodebuilder::InternalFlagsDoNotIncludeSymbolChain)) {
        chain = get_symbol_chain(symbol, meaning, true, yield_module_symbol);
        Debug::assert(len(chain) > 0);
    } else {
        chain.push(symbol);
    }
    return chain;
}

Slice<Ast::Symbol*> NodeBuilderImpl::get_symbol_chain(Ast::Symbol* symbol, Ast::SymbolFlags meaning, bool end_of_chain,
                                                      bool yield_module_symbol) {
    auto accessible_symbol_chain = ch->get_accessible_symbol_chain(symbol, ctx->enclosing_declaration, meaning);
    auto qualifier_meaning = meaning;
    if (len(accessible_symbol_chain) > 1) qualifier_meaning = get_qualified_left_meaning(meaning);
    if (len(accessible_symbol_chain) == 0
        || ch->needs_qualification(accessible_symbol_chain[0], ctx->enclosing_declaration, qualifier_meaning)) {
        auto root = symbol;
        if (len(accessible_symbol_chain) > 0) root = accessible_symbol_chain[0];
        if (auto parents = ch->get_containers_of_symbol(root, ctx->enclosing_declaration, meaning); len(parents) > 0) {
            auto parent_specifiers = Core::map<Ast::Symbol*, SortedSymbolNamePair>(
                parents, [&](Ast::Symbol* symbol) -> SortedSymbolNamePair {
                    if (!Core::some(symbol->declarations(), has_non_global_augmentation_external_module_symbol))
                        return {symbol};
                    return {symbol,
                            get_specifier_for_module_symbol(symbol, Core::ResolutionModeNone).specifier.as_string()};
                });
            Slices::sort_stable_func(
                parent_specifiers,
                [this](SortedSymbolNamePair a0, SortedSymbolNamePair a1) -> int { return sort_by_best_name(a0, a1); });
            for (auto pair : parent_specifiers) {
                auto parent = pair.sym;
                auto parent_chain =
                    get_symbol_chain(parent, get_qualified_left_meaning(meaning), false, yield_module_symbol);
                if (len(parent_chain) > 0) {
                    if (parent->exports()) {
                        auto [exported, ok] = parent->exports()->lookup(Ast::internal_symbol_name_export_equals);
                        if (ok && ch->get_symbol_if_same_reference(exported, symbol)) {
                            accessible_symbol_chain = parent_chain;
                            break;
                        }
                    }
                    auto next_syms = accessible_symbol_chain;
                    if (len(next_syms) == 0) {
                        auto fallback = ch->get_alias_for_symbol_in_container(parent, symbol);
                        if (!fallback) fallback = symbol;
                        next_syms.push(fallback);
                    }
                    accessible_symbol_chain = concat(parent_chain, next_syms);
                    break;
                }
            }
        }
    }
    if (len(accessible_symbol_chain) > 0) return accessible_symbol_chain;
    if (end_of_chain || !(symbol->flags() & (Ast::SymbolFlagsTypeLiteral | Ast::SymbolFlagsObjectLiteral))) {
        if (!end_of_chain && !yield_module_symbol
            && Core::some(symbol->declarations(), has_non_global_augmentation_external_module_symbol))
            return nullptr;
        return slice_of<Ast::Symbol*>(symbol);
    }
    return nullptr;
}

int NodeBuilderImpl::sort_by_best_name(SortedSymbolNamePair a, SortedSymbolNamePair b) {
    auto specifier_a = a.name;
    if (auto specifier_b = b.name; len(specifier_a) > 0 && len(specifier_b) > 0) {
        auto is_b_relative = TsPath::path_is_relative(specifier_b);
        if (TsPath::path_is_relative(specifier_a) == is_b_relative)
            return ModuleSpecifiers::count_path_components(specifier_a)
                - ModuleSpecifiers::count_path_components(specifier_b);
        return is_b_relative ? -1 : 1;
    }
    return ch->compare_symbols(a.sym, b.sym);
}

bool can_have_module_specifier(Ast::Node* node) {
    if (!node) return false;
    return is_any<Ast::KindVariableDeclaration, Ast::KindBindingElement, Ast::KindImportDeclaration,
                  Ast::KindExportDeclaration, Ast::KindImportEqualsDeclaration, Ast::KindImportClause,
                  Ast::KindNamespaceExport, Ast::KindNamespaceImport, Ast::KindExportSpecifier,
                  Ast::KindImportSpecifier, Ast::KindImportType>(node->kind);
}

Ast::Node* try_get_module_specifier_from_declaration(Ast::Node* node) {
    auto res = try_get_module_specifier_from_declaration_worker(node);
    if (!res || !Ast::is_string_literal(res)) return nullptr;
    return res;
}

Ast::Node* try_get_module_specifier_from_declaration_worker(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindVariableDeclaration:
        case Ast::KindBindingElement: {
            auto module_call = Ast::find_ancestor(node->initializer(), [&](Ast::Node* node) {
                return Ast::is_require_call(node, true) || Ast::is_import_call(node);
            });
            if (!module_call) return nullptr;
            return module_call->arguments()[0];
        }
        case Ast::KindImportDeclaration:
        case Ast::KindExportDeclaration:
        case Ast::KindJSDocImportTag: return node->module_specifier();
        case Ast::KindImportEqualsDeclaration: {
            auto ref = node->as_import_equals_declaration()->module_reference;
            if (ref->kind != Ast::KindExternalModuleReference) return nullptr;
            return ref->expression();
        }
        case Ast::KindImportClause:
        case Ast::KindNamespaceExport: return node->parent->module_specifier();
        case Ast::KindNamespaceImport:
        case Ast::KindExportSpecifier: return node->parent->parent->module_specifier();
        case Ast::KindImportSpecifier: return node->parent->parent->parent->module_specifier();
        case Ast::KindImportType:
            if (Ast::is_literal_import_type_node(node))
                return node->as_import_type_node()->argument->as_literal_type_node()->literal;
            return nullptr;
        default: Debug::assert_never(Any(node), nullptr); return nullptr;
    }
}

ModuleSpecifierResult NodeBuilderImpl::get_specifier_for_module_symbol(Ast::Symbol* symbol,
                                                                       Core::ModuleKind override_import_mode) {
    auto enclosing_declaration = e->most_original(ctx->enclosing_declaration);
    Ast::Node* original_module_specifier{};
    if (can_have_module_specifier(enclosing_declaration))
        original_module_specifier = try_get_module_specifier_from_declaration(enclosing_declaration);
    Type* original_import_attributes_type{};
    if (original_module_specifier)
        original_import_attributes_type =
            ch->get_import_attributes_type_for_module_specifier(original_module_specifier);
    auto file = Ast::get_declaration_of_kind(symbol, Ast::KindSourceFile);
    if (!file) {
        auto equivalent_symbol =
            Core::first_non_nil<Ast::Node*, Ast::Symbol*>(symbol->declarations(), [&](Ast::Node* d) -> Ast::Symbol* {
                return ch->get_file_symbol_if_file_symbol_export_equals_container(d, symbol);
            });
        if (equivalent_symbol) file = Ast::get_declaration_of_kind(equivalent_symbol, Ast::KindSourceFile);
    }
    if (!file) {
        if (auto declaration = Core::find(symbol->declarations(), Ast::is_module_with_string_literal_name);
            declaration) {
            auto specifier = declaration->name()->text();
            if (original_import_attributes_type
                && module_specifier_resolves_to_symbol(specifier, original_import_attributes_type, symbol))
                return ModuleSpecifierResult{.specifier = specifier,
                                             .import_attributes_type = original_import_attributes_type};
            return ModuleSpecifierResult{.specifier = specifier,
                                         .import_attributes_type = ch->get_type_of_module_import_attributes(symbol)};
        }
        if (auto [specifier, ok] = Ast::try_get_ambient_module_name_from_symbol_name(symbol->name()); ok)
            return ModuleSpecifierResult{.specifier = specifier};
    }
    if (!ctx->enclosing_file) {
        if (auto [specifier, ok] = Ast::try_get_ambient_module_name_from_symbol_name(symbol->name()); ok)
            return ModuleSpecifierResult{.specifier = specifier};
        return ModuleSpecifierResult{.specifier =
                                         Ast::get_source_file_of_module(symbol)->file_name().as_module_specifier()};
    }
    auto context_file = ctx->enclosing_file;
    auto resolution_mode = override_import_mode;
    if (resolution_mode == Core::ResolutionModeNone && original_module_specifier)
        resolution_mode = ch->program->get_mode_for_usage_location(context_file, original_module_specifier);
    else if (resolution_mode == Core::ResolutionModeNone && context_file)
        resolution_mode = ch->program->get_default_resolution_mode_for_file(context_file);
    auto cache_key = Module::ModeAwareCacheKey{.name = Str(context_file->path_key()), .mode = resolution_mode};
    auto links = symbol_links.get(symbol);
    if (links->specifier_cache == nullptr)
        links->specifier_cache = make_map<Module::ModeAwareCacheKey, ModuleSpecifierResult>();
    auto [result, ok] = links->specifier_cache.find(cache_key);
    if (ok) return module_specifier_result_for_symbol(result, original_import_attributes_type, symbol);
    auto module_specifiers_result =
        ModuleSpecifiers::get_module_specifiers(symbol, ch, ch->compiler_options, context_file, ctx->host,
                                                resolution_mode == Core::ResolutionModeESM, override_import_mode);
    Debug::assert(len(module_specifiers_result.specifiers) > 0);
    result = ModuleSpecifierResult{.specifier = module_specifiers_result.specifiers[0]};
    if (module_specifiers_result.ambient_module_symbol)
        result.import_attributes_type =
            ch->get_type_of_module_import_attributes(module_specifiers_result.ambient_module_symbol);
    links->specifier_cache.set(cache_key, result);
    return module_specifier_result_for_symbol(result, original_import_attributes_type, symbol);
}

ModuleSpecifierResult NodeBuilderImpl::module_specifier_result_for_symbol(ModuleSpecifierResult result,
                                                                          Type* import_attributes_type,
                                                                          Ast::Symbol* symbol) {
    if (import_attributes_type && module_specifier_resolves_to_symbol(result.specifier, import_attributes_type, symbol))
        result.import_attributes_type = import_attributes_type;
    return result;
}

bool NodeBuilderImpl::module_specifier_resolves_to_symbol(TsPath::ModuleSpecifier specifier,
                                                          Type* import_attributes_type, Ast::Symbol* symbol) {
    auto location = ctx->enclosing_declaration;
    if (!location && ctx->enclosing_file) location = ctx->enclosing_file->as_node();
    if (!location) return false;
    auto resolved =
        ch->resolve_external_module(location, specifier.as_string(), nullptr, nullptr, false, import_attributes_type);
    return resolved && ch->get_merged_symbol(resolved) == ch->get_merged_symbol(symbol);
}

Ast::Node* NodeBuilderImpl::create_import_attributes_for_module_specifier(ModuleSpecifierResult result,
                                                                          Core::ModuleKind import_mode_override) {
    auto is_empty_attributes_type =
        !result.import_attributes_type || ch->is_empty_object_type(result.import_attributes_type);
    if (is_empty_attributes_type && import_mode_override == Core::ResolutionModeNone) return nullptr;
    Slice<Ast::Symbol*> properties{};
    if (!is_empty_attributes_type)
        properties = Slices::clone(ch->get_properties_of_type(result.import_attributes_type));
    Slices::sort_func(properties,
                      [&](Ast::Symbol* a, Ast::Symbol* b) -> int { return Strings::compare(a->name(), b->name()); });
    auto attributes = make_slice<Ast::Node*>(0, len(properties) + 1);
    Str resolution_mode = "";
    if (import_mode_override != Core::ResolutionModeNone) {
        resolution_mode = import_mode_override == Core::ResolutionModeESM ? Str("import") : "require";
        Ast::Node* attribute_name = new_string_literal("resolution-mode");
        Ast::Node* attribute_value = new_string_literal(resolution_mode);
        attributes.push(f->make<Ast::ImportAttribute>(attribute_name, attribute_value));
        ctx->approximate_length += 15 + len(resolution_mode) + 6;
    }
    for (auto property : properties) {
        auto name = property->name();
        auto property_type = ch->get_type_of_symbol(property);
        if (!(property_type->flags_ & TypeFlagsStringLiteral)) continue;
        auto value = get_string_literal_value(property_type);
        Ast::Node* name_node{};
        if (Scanner::is_identifier_text(name, Core::LanguageVariantStandard)) {
            name_node = f->new_identifier(name);
        } else {
            name_node = new_string_literal(name);
            ctx->approximate_length += 2;
        }
        attributes.push(f->make<Ast::ImportAttribute>(name_node, new_string_literal(value)));
        ctx->approximate_length += len(name) + len(value) + 4;
    }
    if (len(attributes) == 0) return nullptr;
    ctx->approximate_length += 16 + 2 * (len(attributes) - 1);
    return f->make<Ast::ImportAttributes>(Ast::KindWithKeyword, f->new_node_list(attributes), false);
}

Ast::Node* NodeBuilderImpl::type_parameter_to_declaration_with_constraint(Type* type_parameter,
                                                                          Ast::Node* constraint_node) {
    Func<void()> restore_flags = save_restore_flags();
    ctx->flags &= ~Nodebuilder::FlagsWriteTypeParametersInQualifiedName;
    auto modifiers = Ast::create_modifiers_from_modifier_flags(
        ch->get_type_parameter_modifiers(type_parameter),
        own([=](Ast::Kind a0) mutable -> Ast::Node* { return f->new_token(a0); }));
    Ast::ModifierList* modifiers_list = len(modifiers) > 0 ? f->new_modifier_list(modifiers) : nullptr;
    auto name = type_parameter_to_name(type_parameter);
    auto default_parameter = ch->get_default_from_type_parameter(type_parameter);
    Ast::Node* default_parameter_declaration_node = default_parameter ? type_to_type_node(default_parameter) : nullptr;
    restore_flags();
    return f->make<Ast::TypeParameterDeclaration>(modifiers_list, name->as_node(), constraint_node, nullptr,
                                                  default_parameter_declaration_node);
}

Ast::Node* NodeBuilderImpl::set_text_range(Ast::Node* node, Ast::Node* location) {
    if (!node) return node;
    if (!Ast::node_is_synthesized(node) || !(node->flags & Ast::NodeFlagsSynthesized) || !ctx->enclosing_file
        || ctx->enclosing_file != Ast::get_source_file_of_node(e->most_original(node))) {
        node = node->clone(f);
        node->loc = Core::new_text_range(-1, -1);
    }
    if (node == location || !location) return node;
    auto original = e->original(node);
    while (original && original != location) original = e->original(original);
    if (!original) e->set_original(node, location, true);
    auto is_in_file =
        ctx->enclosing_file && ctx->enclosing_file == Ast::get_source_file_of_node(e->most_original(location));
    node->loc = is_in_file ? location->loc : Core::new_text_range(-1, -1);
    return node;
}

bool NodeBuilderImpl::type_parameter_shadows_other_type_parameter_in_scope(Str name, Type* type_parameter) {
    auto result = ch->resolve_name(ctx->enclosing_declaration, name, Ast::SymbolFlagsType, nullptr, false, false);
    return result && (result->flags() & Ast::SymbolFlagsTypeParameter) && result != type_parameter->symbol_;
}

Ast::Identifier* NodeBuilderImpl::type_parameter_to_name(Type* type_parameter) {
    if (ctx->flags & Nodebuilder::FlagsGenerateNamesForShadowedTypeParams) {
        if (auto [cached, ok] = ctx->type_parameter_names.get(type_parameter->id); ok) return cached;
    }
    auto chain = lookup_symbol_chain(type_parameter->symbol_, Ast::SymbolFlagsType, false);
    if (len(chain) != 1 && (ctx->flags & Nodebuilder::FlagsAllowQualifiedNameInPlaceOfIdentifier))
        ctx->encountered_error = true;
    auto result = create_entity_name_from_symbol_chain(chain, len(chain) - 1);
    if (!Ast::is_identifier(result)) return f->new_identifier("(Missing type parameter)")->as_identifier();
    if (type_parameter->symbol_ && len(type_parameter->symbol_->declarations()) > 0) {
        auto decl = type_parameter->symbol_->declarations()[0];
        if (decl && Ast::is_type_parameter_declaration(decl)) result = set_text_range(result, decl->name());
    }
    if (ctx->flags & Nodebuilder::FlagsGenerateNamesForShadowedTypeParams) {
        auto raw_text = result->text();
        auto [i, _1] = ctx->type_parameter_names_by_text_next_name_count.get(raw_text);
        auto text = raw_text;
        while (ctx->type_parameter_names_by_text.has(text)
               || type_parameter_shadows_other_type_parameter_in_scope(text, type_parameter))
            text = Fmt::sprintf("%s_%d", Args(raw_text, ++i));
        if (text != raw_text) result = f->new_identifier(text);
        ctx->type_parameter_names_by_text_next_name_count.set(raw_text, i);
        ctx->type_parameter_names.set(type_parameter->id, result->as_identifier());
        ctx->type_parameter_names_by_text.add(text);
    }
    return result->as_identifier();
}

bool NodeBuilderImpl::is_mapped_type_homomorphic(Type* mapped) {
    return ch->get_homomorphic_type_variable(mapped) != nullptr;
}

bool NodeBuilderImpl::is_homomorphic_mapped_type_with_non_homomorphic_instantiation(MappedType* mapped) {
    return mapped->target_ && !is_mapped_type_homomorphic(mapped->as_type())
        && is_mapped_type_homomorphic(mapped->target_);
}

Ast::Node* NodeBuilderImpl::create_mapped_type_node_from_type(Type* t) {
    Debug::assert(t->flags() & TypeFlagsObject);
    auto mapped = t->as_mapped_type();
    Ast::Node* readonly_token{};
    if (mapped->declaration->readonly_token) readonly_token = f->new_token(mapped->declaration->readonly_token->kind);
    Ast::Node* question_token{};
    if (mapped->declaration->question_token) question_token = f->new_token(mapped->declaration->question_token->kind);
    Ast::Node* appropriate_constraint_type_node{};
    Ast::Node* new_type_variable{};
    auto template_type = ch->get_template_type_from_mapped_type(t);
    auto type_parameter = ch->get_type_parameter_from_mapped_type(t);
    auto needs_modifier_preserving_wrapper = !ch->is_mapped_type_with_keyof_constraint_declaration(t)
        && !(ch->get_modifiers_type_from_mapped_type(t)->flags_ & TypeFlagsUnknown)
        && (ctx->flags & Nodebuilder::FlagsGenerateNamesForShadowedTypeParams)
        && !((ch->get_constraint_type_from_mapped_type(t)->flags_ & TypeFlagsTypeParameter)
             && (ch->get_constraint_of_type_parameter(ch->get_constraint_type_from_mapped_type(t))->flags_
                 & TypeFlagsIndex));
    if (ch->is_mapped_type_with_keyof_constraint_declaration(t)) {
        if ((ctx->flags & Nodebuilder::FlagsGenerateNamesForShadowedTypeParams)
            && is_homomorphic_mapped_type_with_non_homomorphic_instantiation(mapped)) {
            auto new_constraint_param = ch->new_type_parameter(ch->new_symbol(Ast::SymbolFlagsTypeParameter, "T"));
            auto name = type_parameter_to_name(new_constraint_param);
            auto target = t->target();
            new_type_variable = f->make<Ast::TypeReferenceNode>(name->as_node(), nullptr);
            Type* target_template = ch->get_template_type_from_mapped_type(target);
            TypeMapper* to_original_types =
                new_type_mapper(slice_of<Type*>(ch->get_type_parameter_from_mapped_type(target),
                                                ch->get_modifiers_type_from_mapped_type(target)),
                                slice_of<Type*>(type_parameter, new_constraint_param));
            template_type = ch->instantiate_type(target_template, to_original_types);
        }
        auto index_target = new_type_variable;
        if (!index_target) index_target = type_to_type_node(ch->get_modifiers_type_from_mapped_type(t));
        appropriate_constraint_type_node = f->make<Ast::TypeOperatorNode>(Ast::KindKeyOfKeyword, index_target);
    } else if (needs_modifier_preserving_wrapper) {
        auto new_param = ch->new_type_parameter(ch->new_symbol(Ast::SymbolFlagsTypeParameter, "T"));
        auto name = type_parameter_to_name(new_param);
        new_type_variable = f->make<Ast::TypeReferenceNode>(name->as_node(), nullptr);
        appropriate_constraint_type_node = new_type_variable;
    } else {
        appropriate_constraint_type_node = type_to_type_node(ch->get_constraint_type_from_mapped_type(t));
    }
    Func<void()> cleanup =
        enter_new_scope(mapped->declaration->as_node(), nullptr,
                        slice_of<Type*>(ch->get_type_parameter_from_mapped_type(t)), nullptr, nullptr);
    auto type_parameter_declaration_node =
        type_parameter_to_declaration_with_constraint(type_parameter, appropriate_constraint_type_node);
    Ast::Node* name_type_node =
        mapped->declaration->name_type ? type_to_type_node(ch->get_name_type_from_mapped_type(t)) : nullptr;
    auto template_type_node = type_to_type_node(ch->remove_missing_type(
        template_type, (get_mapped_type_modifiers(t) & MappedTypeModifiersIncludeOptional) != MappedTypeModifiers(0)));
    cleanup();
    auto result = f->make<Ast::MappedTypeNode>(readonly_token, type_parameter_declaration_node, name_type_node,
                                               question_token, template_type_node, nullptr);
    ctx->approximate_length += 10;
    if ((ctx->flags & Nodebuilder::FlagsGenerateNamesForShadowedTypeParams)
        && is_homomorphic_mapped_type_with_non_homomorphic_instantiation(mapped)) {
        auto raw_constraint_type_from_declaration = get_type_from_type_node(
            mapped->declaration->type_parameter->as_type_parameter_declaration()->constraint->type(), false);
        if (raw_constraint_type_from_declaration)
            raw_constraint_type_from_declaration =
                ch->get_constraint_of_type_parameter(raw_constraint_type_from_declaration);
        if (!raw_constraint_type_from_declaration) raw_constraint_type_from_declaration = ch->unknown_type;
        auto original_constraint = ch->instantiate_type(raw_constraint_type_from_declaration, mapped->mapper_);
        Ast::Node* original_constraint_node{};
        if (!(original_constraint->flags_ & TypeFlagsUnknown))
            original_constraint_node = type_to_type_node(original_constraint);
        Ast::Node* check_type = type_to_type_node(ch->get_modifiers_type_from_mapped_type(t));
        Ast::Node* extends_type = f->make<Ast::InferTypeNode>(f->make<Ast::TypeParameterDeclaration>(
            nullptr, new_type_variable->as_type_reference_node()->type_name->clone(f), original_constraint_node,
            nullptr, nullptr));
        Ast::Node* never_keyword = f->new_token(Ast::KindNeverKeyword);
        return f->make<Ast::ConditionalTypeNode>(check_type, extends_type, result, never_keyword);
    } else if (needs_modifier_preserving_wrapper) {
        Ast::Node* constraint_node = type_to_type_node(ch->get_constraint_type_from_mapped_type(t));
        Ast::Node* inferred_name = new_type_variable->as_type_reference_node()->type_name->clone(f);
        Ast::Node* inferred_constraint = f->make<Ast::TypeOperatorNode>(
            Ast::KindKeyOfKeyword, type_to_type_node(ch->get_modifiers_type_from_mapped_type(t)));
        Ast::Node* extends_node = f->make<Ast::InferTypeNode>(
            f->make<Ast::TypeParameterDeclaration>(nullptr, inferred_name, inferred_constraint, nullptr, nullptr));
        return f->make<Ast::ConditionalTypeNode>(constraint_node, extends_node, result,
                                                 f->new_token(Ast::KindNeverKeyword));
    }
    return result;
}

Ast::Node* NodeBuilderImpl::type_predicate_to_type_predicate_node(TypePredicate* predicate) {
    Ast::Node* asserts_modifier{};
    if (predicate->kind == TypePredicateKindAssertsIdentifier || predicate->kind == TypePredicateKindAssertsThis)
        asserts_modifier = f->new_token(Ast::KindAssertsKeyword);
    Ast::Node* parameter_name{};
    if (predicate->kind == TypePredicateKindIdentifier || predicate->kind == TypePredicateKindAssertsIdentifier)
        parameter_name = f->new_identifier(predicate->parameter_name);
    else parameter_name = f->make<Ast::ThisTypeNode>();
    Ast::Node* type_node = predicate->t ? type_to_type_node(predicate->t) : nullptr;
    return f->make<Ast::TypePredicateNode>(asserts_modifier, parameter_name, type_node);
}

Ast::Node* NodeBuilderImpl::type_to_type_node_helper_with_possible_reusable_type_node(Type* t, Ast::Node* type_node) {
    if (!t) return f->new_token(Ast::KindAnyKeyword);
    if (type_node && get_type_from_type_node(type_node, false) == t)
        if (auto reused = try_reuse_existing_node_helper(type_node)) return reused;
    return type_to_type_node(t);
}

Ast::Node* NodeBuilderImpl::type_parameter_to_declaration(Type* parameter) {
    auto constraint = ch->get_constraint_of_type_parameter(parameter);
    Ast::Node* constraint_node{};
    if (constraint)
        constraint_node = type_to_type_node_helper_with_possible_reusable_type_node(
            constraint, ch->get_constraint_declaration(parameter));
    return type_parameter_to_declaration_with_constraint(parameter, constraint_node);
}

Slice<Ast::Node*> NodeBuilderImpl::type_parameters_to_type_parameter_declarations(Ast::Symbol* symbol) {
    auto target_symbol = ch->get_target_symbol(symbol);
    Slice<Type*> params{};
    if (target_symbol->flags() & (Ast::SymbolFlagsClass | Ast::SymbolFlagsInterface | Ast::SymbolFlagsTypeAlias))
        params = ch->get_local_type_parameters_of_class_or_interface_or_type_alias(symbol);
    else if (target_symbol->flags() & Ast::SymbolFlagsFunction)
        params = ch->get_type_parameters_from_declaration(symbol->value_declaration());
    return Core::map<Type*, Ast::Node*>(params, [&](Type* param) { return type_parameter_to_declaration(param); });
}

Ast::Node* get_effective_parameter_declaration(Ast::Symbol* symbol) {
    if (auto parameter_declaration = Ast::get_declaration_of_kind(symbol, Ast::KindParameter))
        return parameter_declaration;
    if (!(symbol->flags() & Ast::SymbolFlagsTransient))
        return Ast::get_declaration_of_kind(symbol, Ast::KindJSDocParameterTag);
    return nullptr;
}

Ast::Node* NodeBuilderImpl::symbol_to_parameter_declaration(Ast::Symbol* parameter_symbol) {
    auto parameter_declaration = get_effective_parameter_declaration(parameter_symbol);
    auto parameter_type = ch->get_type_of_symbol(parameter_symbol);
    auto parameter_type_node =
        serialize_type_for_declaration(parameter_declaration, parameter_type, parameter_symbol, true);
    auto is_rest = parameter_declaration && is_rest_parameter(parameter_declaration)
        || (parameter_symbol->check_flags() & Ast::CheckFlagsRestParameter);
    Ast::Node* dot_dot_dot_token = is_rest ? f->new_token(Ast::KindDotDotDotToken) : nullptr;
    auto name = parameter_to_parameter_declaration_name(parameter_symbol, parameter_declaration);
    auto is_optional = parameter_declaration && ch->is_optional_parameter(parameter_declaration)
        || (parameter_symbol->check_flags() & Ast::CheckFlagsOptionalParameter);
    Ast::Node* question_token = is_optional ? f->new_token(Ast::KindQuestionToken) : nullptr;
    auto parameter_node = f->make<Ast::ParameterDeclaration>(nullptr, dot_dot_dot_token, name, question_token,
                                                             parameter_type_node, nullptr);
    ctx->approximate_length += len(parameter_symbol->name()) + 3;
    return parameter_node;
}

Ast::Node* NodeBuilderImpl::parameter_to_parameter_declaration_name(Ast::Symbol* parameter_symbol,
                                                                    Ast::Node* parameter_declaration) {
    if (!parameter_declaration || !parameter_declaration->name()) return f->new_identifier(parameter_symbol->name());
    auto name = parameter_declaration->name();
    switch (name->kind) {
        case Ast::KindIdentifier: return f->deep_clone_node(name);
        case Ast::KindQualifiedName: return f->deep_clone_node(name->as_qualified_name()->right);
        default: return clone_binding_name(name);
    }
}

Ast::Node* NodeBuilderImpl::clone_binding_name(Ast::Node* node) {
    if (Ast::is_computed_property_name(node) && ch->is_late_bindable_name(node))
        track_computed_name(node->expression(), ctx->enclosing_declaration);
    auto visited = clone_binding_name_visitor->visit_each_child(node);
    if (Ast::is_binding_element(visited)) {
        auto binding_element = visited->as_binding_element();
        visited = f->update<Ast::BindingElement>(binding_element, binding_element->dot_dot_dot_token,
                                                 binding_element->property_name, binding_element->name(), nullptr);
    }
    if (!Ast::node_is_synthesized(visited)) visited = f->deep_clone_node(visited);
    return visited;
}

Ast::Node* NodeBuilderImpl::serialize_type_for_expression(Ast::Node* expr) {
    return type_to_type_node(
        ch->instantiate_type(ch->get_widened_type(ch->get_regular_type_of_expression(expr)), ctx->mapper));
}

Ast::Node* NodeBuilderImpl::serialize_inferred_return_type_for_signature(Signature* signature, Type* return_type) {
    auto old_suppress_report_inference_fallback = ctx->suppress_report_inference_fallback;
    ctx->suppress_report_inference_fallback = true;
    auto type_predicate = ch->get_type_predicate_of_signature(signature);
    Ast::Node* return_type_node{};
    if (type_predicate) {
        TypePredicate* predicate =
            ctx->mapper ? ch->instantiate_type_predicate(type_predicate, ctx->mapper) : type_predicate;
        return_type_node = type_predicate_to_type_predicate_node(predicate);
    } else {
        return_type_node = type_to_type_node(return_type);
    }
    ctx->suppress_report_inference_fallback = old_suppress_report_inference_fallback;
    return return_type_node;
}

Ast::Node* NodeBuilderImpl::signature_to_signature_declaration_helper(Signature* signature, Ast::Kind kind,
                                                                      SignatureToSignatureDeclarationOptions* options) {
    auto [expanded_params, cleanup] = enter_signature_scope(signature);
    ctx->approximate_length += 3;
    auto type_parameters = Core::map<Type*, Ast::Node*>(
        signature->type_parameters(), [&](Type* parameter) { return type_parameter_to_declaration(parameter); });
    bool rest_is_not_last = Core::some(expanded_params, [&](Ast::Symbol* p) {
        return p != expanded_params[len(expanded_params) - 1] && (p->check_flags() & Ast::CheckFlagsRestParameter);
    });
    auto parameters = Core::map<Ast::Symbol*, Ast::Node*>(
        rest_is_not_last ? Slice<Ast::Symbol*>(signature->parameters) : expanded_params,
        [&](Ast::Symbol* parameter) -> Ast::Node* { return symbol_to_parameter_declaration(parameter); });
    if (auto this_parameter = try_get_this_parameter_declaration(signature); this_parameter)
        parameters = concat(slice_of<Ast::Node*>(this_parameter), parameters);
    auto return_type_node = serialize_return_type_for_signature(signature, true);
    Slice<Ast::Node*> modifiers{};
    if (options) modifiers = options->modifiers;
    if (kind == Ast::KindConstructorType && (signature->flags & SignatureFlagsAbstract)) {
        auto flags = Ast::modifiers_to_flags(modifiers);
        modifiers = Ast::create_modifiers_from_modifier_flags(
            flags | Ast::ModifierFlagsAbstract,
            own([=](Ast::Kind a0) mutable -> Ast::Node* { return f->new_token(a0); }));
    }
    auto param_list = f->new_node_list(parameters);
    Ast::NodeList* type_param_list = len(type_parameters) != 0 ? f->new_node_list(type_parameters) : nullptr;
    Ast::ModifierList* modifier_list = len(modifiers) > 0 ? f->new_modifier_list(modifiers) : nullptr;
    Ast::Node* name = options ? options->name : nullptr;
    if (!name) name = f->new_identifier("");
    Ast::Node* node{};
    if (kind == Ast::KindCallSignature) {
        node = f->make<Ast::CallSignatureDeclaration>(type_param_list, param_list, return_type_node);
    } else if (kind == Ast::KindConstructSignature) {
        node = f->make<Ast::ConstructSignatureDeclaration>(type_param_list, param_list, return_type_node);
    } else if (kind == Ast::KindMethodSignature) {
        Ast::Node* question_token = options ? options->question_token : nullptr;
        node = f->make<Ast::MethodSignatureDeclaration>(modifier_list, name, question_token, type_param_list,
                                                        param_list, return_type_node);
    } else if (kind == Ast::KindGetAccessor) {
        node = f->make<Ast::GetAccessorDeclaration>(modifier_list, name, nullptr, param_list, return_type_node, nullptr,
                                                    nullptr);
    } else if (kind == Ast::KindSetAccessor) {
        node =
            f->make<Ast::SetAccessorDeclaration>(modifier_list, name, nullptr, param_list, nullptr, nullptr, nullptr);
    } else if (kind == Ast::KindFunctionType) {
        if (!return_type_node) return_type_node = f->make<Ast::TypeReferenceNode>(f->new_identifier(""), nullptr);
        node = f->make<Ast::FunctionTypeNode>(type_param_list, param_list, return_type_node);
    } else if (kind == Ast::KindConstructorType) {
        if (!return_type_node) return_type_node = f->make<Ast::TypeReferenceNode>(f->new_identifier(""), nullptr);
        node = f->make<Ast::ConstructorTypeNode>(modifier_list, type_param_list, param_list, return_type_node);
    } else {
        panic(Str("Unhandled kind in signatureToSignatureDeclarationHelper"));
    }
    cleanup();
    return node;
}

Slice<Slice<Ast::Symbol*>> Checker::get_expanded_parameters(Signature* sig, bool skip_union_expanding) {
    if (signature_has_rest_parameter(sig)) {
        auto rest_index = len(sig->parameters) - 1;
        auto rest_symbol = sig->parameters[rest_index];
        auto rest_type = get_type_of_symbol(rest_symbol);
        auto get_uniq_associated_names_from_tuple_type = [&](Type* t, Ast::Symbol* rest_symbol) -> Slice<Str> {
            auto names = Core::map_index<TupleElementInfo, Str>(
                t->target()->as_tuple_type()->element_infos,
                [&](TupleElementInfo info, int i) -> Str { return get_tuple_element_label(info, rest_symbol, i); });
            if (len(names) > 0) {
                auto duplicates = slice_of<int>();
                auto unique_names = make_map<Str, bool>();
                for (auto [i, name] : enumerate(names))
                    if (unique_names.has(name)) duplicates.push(i);
                    else unique_names.set(name, true);
                auto counters = make_map<Str, int>();
                for (auto i : duplicates) {
                    auto [counter, ok] = counters.find(names[i]);
                    if (!ok) counter = 1;
                    auto name = Fmt::sprintf("%s_%d", Args(names[i], counter));
                    while (unique_names.has(name)) name = Fmt::sprintf("%s_%d", Args(names[i], ++counter));
                    unique_names.set(name, true);
                    names[i] = name;
                    counters.set(names[i], counter + 1);
                }
            }
            return names;
        };
        auto expand_signature_parameters_with_tuple_members = [&](Type* rest_type, int rest_index,
                                                                  Ast::Symbol* rest_symbol) -> Slice<Ast::Symbol*> {
            auto element_types = get_type_arguments(rest_type);
            auto associated_names = get_uniq_associated_names_from_tuple_type(rest_type, rest_symbol);
            auto rest_params = Core::map_index<Type*, Ast::Symbol*>(element_types, [&](Type* t, int i) -> Ast::Symbol* {
                auto name = associated_names[i];
                auto flags = rest_type->target()->as_tuple_type()->element_infos[i].flags;
                Ast::CheckFlags check_flags{};
                if (flags & ElementFlagsVariable) check_flags = Ast::CheckFlagsRestParameter;
                else if (flags & ElementFlagsOptional) check_flags = Ast::CheckFlagsOptionalParameter;
                auto symbol = new_symbol_ex(Ast::SymbolFlagsFunctionScopedVariable, name, check_flags);
                auto links = value_symbol_links.get(symbol);
                links->resolved_type = flags & ElementFlagsRest ? create_array_type(t) : t;
                return symbol;
            });
            return Core::concatenate(sig->parameters.sub(0, rest_index), rest_params);
        };
        if (is_tuple_type(rest_type)) {
            return slice_of<Slice<Ast::Symbol*>>(
                expand_signature_parameters_with_tuple_members(rest_type, rest_index, rest_symbol));
        } else if (!skip_union_expanding && (rest_type->flags_ & TypeFlagsUnion)
                   && Core::every<Type*>(rest_type->as_union_type()->types_, is_tuple_type)) {
            return Core::map<Type*, Slice<Ast::Symbol*>>(
                rest_type->as_union_type()->types_, [&](Type* t) -> Slice<Ast::Symbol*> {
                    return expand_signature_parameters_with_tuple_members(t, rest_index, rest_symbol);
                });
        }
    }
    return slice_of<Slice<Ast::Symbol*>>(sig->parameters);
}

Ast::Node* NodeBuilderImpl::try_get_this_parameter_declaration(Signature* signature) {
    return signature->this_parameter() ? symbol_to_parameter_declaration(signature->this_parameter()) : nullptr;
}

Ast::Node* NodeBuilderImpl::serialize_return_type_for_signature(Signature* signature, bool try_reuse) {
    Func<void()> restore_flags = save_restore_flags();
    Ast::Node* return_type_node{};
    Type* return_type{};
    if (signature->declaration_ && !Ast::node_is_synthesized(signature->declaration_)) {
        auto symbol = ch->get_symbol_of_declaration(signature->declaration_);
        bool ok{};
        tie(return_type, ok) = ctx->enclosing_symbol_types.find(Ast::get_symbol_id(symbol));
        if (!ok || !return_type)
            return_type = ch->instantiate_type(ch->get_return_type_of_signature(signature), ctx->mapper);
    } else {
        return_type = ch->get_return_type_of_signature(signature);
    }
    if (try_reuse && ctx->enclosing_declaration && signature->declaration_
        && !Ast::node_is_synthesized(signature->declaration_)) {
        auto declaration_symbol = ch->get_symbol_of_declaration(signature->declaration_);
        Func<void()> restore = add_symbol_type_to_context(declaration_symbol, return_type);
        auto pt = pc->get_return_type_of_signature(signature->declaration_);
        if (pseudo_type_equivalent_to_type(pt, return_type, false, !ctx->suppress_report_inference_fallback)) {
            auto type_predicate = ch->get_type_predicate_of_signature(signature);
            if (type_predicate && !pseudo_return_type_matches_predicate(pt, type_predicate)) {
                if (!ctx->suppress_report_inference_fallback)
                    ctx->tracker->report_inference_fallback(signature->declaration_);
                pt = nullptr;
            }
            if (pt) return_type_node = pseudo_type_to_node_with_checker_fallback(pt, return_type);
        }
        restore();
    }
    if (!return_type_node) return_type_node = serialize_inferred_return_type_for_signature(signature, return_type);
    if (!return_type_node) return_type_node = f->new_token(Ast::KindAnyKeyword);
    restore_flags();
    return return_type_node;
}

bool NodeBuilderImpl::is_trivially_serializable_computed_name(Ast::Node* e) {
    auto shape_good = e && e->name() && Ast::is_computed_property_name(e->name())
        && Ast::is_entity_name_expression(e->name()->expression());
    if (!shape_good) return false;
    return ch->is_entity_name_visible(e->name()->expression(), ctx->enclosing_declaration, false).accessibility
        == Printer::SymbolAccessibilityAccessible;
}

Slice<Ast::Node*> NodeBuilderImpl::index_info_to_object_computed_names_or_signature_declaration(IndexInfo* index_info,
                                                                                                Ast::Node* type_node) {
    if (len(index_info->components) > 0) {
        auto all_component_computed_names_serializable = ctx->enclosing_declaration
            && Core::every(index_info->components,
                           [this](Ast::Node* a0) { return is_trivially_serializable_computed_name(a0); });
        if (all_component_computed_names_serializable) {
            auto new_components =
                Core::filter(index_info->components, [&](Ast::Node* c) { return !ch->has_late_bindable_name(c); });
            bool bailed = false;
            auto results = Core::map<Ast::Node*, Ast::Node*>(new_components, [&](Ast::Node* e) -> Ast::Node* {
                auto name = reuse_node(e->name());
                if (name) {
                    track_computed_name(e->name()->expression(), ctx->enclosing_declaration);
                    Ast::ModifierList* mods{};
                    if (index_info->is_readonly)
                        mods = f->new_modifier_list(slice_of<Ast::Node*>(f->new_token(Ast::KindReadonlyKeyword)));
                    Ast::Node* postfix_token = e->postfix_token() ? e->postfix_token()->clone(f) : nullptr;
                    auto current_type_node = type_node ? f->deep_clone_node(type_node)
                                                       : type_to_type_node(ch->get_type_of_symbol(e->symbol()));
                    auto sig = f->make<Ast::PropertySignatureDeclaration>(mods, name, postfix_token, current_type_node,
                                                                          nullptr);
                    sig->loc = e->loc;
                    return sig;
                }
                bailed = true;
                return nullptr;
            });
            if (!bailed) return results;
        }
    }
    return slice_of<Ast::Node*>(index_info_to_index_signature_declaration_helper(index_info, type_node));
}

Ast::Node* NodeBuilderImpl::index_info_to_index_signature_declaration_helper(IndexInfo* index_info,
                                                                             Ast::Node* type_node) {
    auto name = get_name_from_index_info(index_info);
    auto indexer_type_node = type_to_type_node(index_info->key_type);
    auto indexing_parameter = f->make<Ast::ParameterDeclaration>(nullptr, nullptr, f->new_identifier(name), nullptr,
                                                                 indexer_type_node, nullptr);
    if (!type_node)
        type_node =
            !index_info->value_type ? f->new_token(Ast::KindAnyKeyword) : type_to_type_node(index_info->value_type);
    if (!index_info->value_type && !(ctx->flags & Nodebuilder::FlagsAllowEmptyIndexInfoType))
        ctx->encountered_error = true;
    ctx->approximate_length += len(name) + 4;
    Ast::ModifierList* modifiers{};
    if (index_info->is_readonly) {
        ctx->approximate_length += 9;
        modifiers = f->new_modifier_list(slice_of<Ast::Node*>(f->new_token(Ast::KindReadonlyKeyword)));
    }
    return f->make<Ast::IndexSignatureDeclaration>(
        modifiers, f->new_node_list(slice_of<Ast::Node*>(indexing_parameter)), type_node);
}

bool has_type_annotation(Ast::Node* declaration) {
    return declaration && declaration->type() && !Ast::is_type_or_js_type_alias_declaration(declaration);
}

Ast::Node* NodeBuilderImpl::serialize_type_for_declaration(Ast::Node* declaration, Type* t, Ast::Symbol* symbol,
                                                           bool try_reuse) {
    if (!declaration && symbol) {
        declaration = symbol->value_declaration();
        if (!declaration) declaration = Core::first_or_nil(symbol->declarations());
    }
    if (!symbol) symbol = ch->get_symbol_of_declaration(declaration);
    if (!t) {
        if (!symbol) {
            if (Ast::is_variable_like(declaration))
                t = ch->get_type_for_variable_like_declaration(declaration, false, CheckModeNormal);
            else t = ch->error_type;
        } else {
            t = ctx->enclosing_symbol_types[Ast::get_symbol_id(symbol)];
            if (!t) {
                if ((symbol->flags() & Ast::SymbolFlagsAccessor) && declaration->kind == Ast::KindSetAccessor)
                    t = ch->instantiate_type(ch->get_write_type_of_symbol(symbol), ctx->mapper);
                else if (symbol && !(symbol->flags() & (Ast::SymbolFlagsTypeLiteral | Ast::SymbolFlagsSignature)))
                    t = ch->instantiate_type(ch->get_widened_literal_type(ch->get_type_of_symbol(symbol)), ctx->mapper);
                else t = ch->error_type;
            }
        }
    }
    auto is_parameter_or_property = declaration
        && (Ast::is_parameter_declaration(declaration) || Ast::is_property_signature_declaration(declaration)
            || Ast::is_property_declaration(declaration));
    auto requires_adding_undefined = is_parameter_or_property
        && ch->requires_adding_implicit_undefined(declaration, symbol, ctx->enclosing_declaration);
    if (auto add_undefined_for_parameter = requires_adding_undefined && Ast::is_parameter_declaration(declaration))
        t = ch->get_optional_type(t, false);
    Func<void()> restore_flags = save_restore_flags();
    if ((t->flags_ & TypeFlagsUniqueESSymbol) && t->symbol_ == symbol
        && (!ctx->enclosing_declaration || Core::some(symbol->declarations(), [&](Ast::Node* d) {
               return Ast::get_source_file_of_node(d) == ctx->enclosing_file;
           }))) {
        ctx->flags |= Nodebuilder::FlagsAllowUniqueESSymbolType;
    }
    Ast::Node* result{};
    bool reported_inference_fallback{};
    if (try_reuse && ctx->enclosing_declaration && declaration
        && (Ast::is_accessor(declaration)
            || Ast::has_inferred_type(declaration) && !Ast::node_is_synthesized(declaration)
                && !(t->object_flags() & ObjectFlagsRequiresWidening))) {
        Func<void()> remove{};
        if (symbol) remove = add_symbol_type_to_context(symbol, t);
        auto pt = Ast::is_accessor(declaration) ? pc->get_type_of_accessor(declaration)
                                                : pc->get_type_of_declaration(declaration);
        if ((!pt || pt->kind == PseudoChecker::PseudoTypeKindNoResult) && Ast::is_binary_expression(declaration)
            && symbol) {
            if (auto decl = Core::find(symbol->declarations(), has_type_annotation); decl)
                pt = pc->get_type_of_declaration(decl);
        }
        auto report_errors = !ctx->suppress_report_inference_fallback;
        if (pseudo_type_equivalent_to_type(
                pt, t, !requires_adding_undefined && is_parameter_or_property && is_optional_declaration(declaration),
                report_errors)) {
            auto ptt = pseudo_type_to_type(pt);
            if (ptt && requires_adding_undefined && contains_non_missing_undefined_type(ch, t)
                && !contains_non_missing_undefined_type(ch, ptt))
                pt = PseudoChecker::new_pseudo_type_union(
                    slice_of<PseudoChecker::PseudoType*>(pt, PseudoChecker::pseudo_type_undefined));
            result = pseudo_type_to_node_with_checker_fallback(pt, t);
        } else {
            reported_inference_fallback = report_errors && pt->kind == PseudoChecker::PseudoTypeKindInferred
                && len(pt->as<PseudoChecker::PseudoTypeInferred>()->error_nodes) > 0;
            bool should_add_undefined = false;
            if (requires_adding_undefined) {
                if (auto ptt = pseudo_type_to_type(pt); ptt)
                    should_add_undefined = !contains_non_missing_undefined_type(ch, ptt);
                else should_add_undefined = !PseudoChecker::could_already_refer_to_undefined_type(pt);
            }
            if (should_add_undefined) {
                pt = PseudoChecker::new_pseudo_type_union(
                    slice_of<PseudoChecker::PseudoType*>(pt, PseudoChecker::pseudo_type_undefined));
                if (pseudo_type_equivalent_to_type(pt, t, false, report_errors)) {
                    result = pseudo_type_to_node_with_checker_fallback(pt, t);
                    reported_inference_fallback = false;
                }
            }
        }
        if (remove != nullptr) remove();
    }
    if (!result) result = reported_inference_fallback ? type_to_type_node_without_reports(t) : type_to_type_node(t);
    restore_flags();
    if (!result) return f->new_token(Ast::KindAnyKeyword);
    return result;
}

Ast::Node* NodeBuilderImpl::type_to_type_node_without_reports(Type* t) {
    auto old_suppress = ctx->suppress_report_inference_fallback;
    ctx->suppress_report_inference_fallback = true;
    auto result = type_to_type_node(t);
    ctx->suppress_report_inference_fallback = old_suppress;
    return result;
}

bool NodeBuilderImpl::should_use_placeholder_for_property(Ast::Symbol* property_symbol) {
    if (!(ctx->flags & Nodebuilder::FlagsAllowAnonymousIdentifier)) return false;
    if (!(property_symbol->check_flags() & Ast::CheckFlagsReverseMapped)) return false;
    if (Slices::contains(ctx->reverse_mapped_stack, property_symbol)) return true;
    if (len(ctx->reverse_mapped_stack) > 0) {
        auto last = ctx->reverse_mapped_stack[len(ctx->reverse_mapped_stack) - 1];
        if (auto links = ch->reverse_mapped_symbol_links.try_get(last)) {
            auto property_type = links->property_type;
            if (property_type && !(property_type->object_flags_ & ObjectFlagsAnonymous)) return true;
        }
    }
    if (len(ctx->reverse_mapped_stack) < MAX_REVERSE_MAPPED_NESTING_INSPECTION_DEPTH) return false;
    auto property_links = ch->reverse_mapped_symbol_links.try_get(property_symbol);
    if (!property_links) return false;
    auto prop_mapped_type = property_links->mapped_type;
    if (!prop_mapped_type || !prop_mapped_type->symbol_) return false;
    for (int i = 0; i < len(ctx->reverse_mapped_stack); ++i) {
        if (i > MAX_REVERSE_MAPPED_NESTING_INSPECTION_DEPTH) break;
        auto prop = ctx->reverse_mapped_stack[len(ctx->reverse_mapped_stack) - 1 - i];
        if (auto links = ch->reverse_mapped_symbol_links.try_get(prop)) {
            auto mapped_type = links->mapped_type;
            if (mapped_type && mapped_type->symbol_ == prop_mapped_type->symbol_) return true;
        }
    }
    return false;
}

void NodeBuilderImpl::track_computed_name(Ast::Node* access_expression, Ast::Node* enclosing_declaration) {
    auto first_identifier = Ast::get_first_identifier(access_expression);
    auto name = ch->resolve_name(enclosing_declaration, first_identifier->text(),
                                 Ast::SymbolFlagsValue | Ast::SymbolFlagsExportValue, nullptr, true, false);
    if (!name)
        name = ch->resolve_name(first_identifier, first_identifier->text(),
                                Ast::SymbolFlagsValue | Ast::SymbolFlagsExportValue, nullptr, true, false);
    if (name) ctx->tracker->track_symbol(name, enclosing_declaration, Ast::SymbolFlagsValue);
}

PropertyNameNodeKind classify_property_name(Str name, bool string_named, bool is_method) {
    if (is_method && name == "new") return PropertyNameNodeKindStringLiteral;
    if (Scanner::is_identifier_text(name, Core::LanguageVariantStandard)) return PropertyNameNodeKindIdentifier;
    return !string_named && JsNum::is_numeric_literal_name(name) && JsNum::from_string(name) >= 0
        ? PropertyNameNodeKindNumericLiteral
        : PropertyNameNodeKindStringLiteral;
}

Ast::Node* NodeBuilderImpl::create_property_name_node_for_identifier_or_literal(Str name, bool single_quote,
                                                                                bool string_named, bool is_method,
                                                                                Ast::Symbol* symbol) {
    switch (classify_property_name(name, string_named, is_method)) {
        case PropertyNameNodeKindIdentifier: return f->new_identifier(name);
        case PropertyNameNodeKindNumericLiteral: return f->new_numeric_literal(name, Ast::TokenFlagsNone);
        default: return f->new_string_literal(name, single_quote ? Ast::TokenFlagsSingleQuote : Ast::TokenFlagsNone);
    }
}

bool NodeBuilderImpl::is_string_named(Ast::Node* d) {
    auto name = Ast::get_name_of_declaration(d);
    if (!name) return false;
    if (Ast::is_computed_property_name(name))
        return bool(ch->check_expression(name->expression())->flags_ & TypeFlagsStringLike);
    if (Ast::is_element_access_expression(name))
        return bool(ch->check_expression(name->as_element_access_expression()->argument_expression)->flags_
                    & TypeFlagsStringLike);
    return Ast::is_string_literal(name);
}

bool NodeBuilderImpl::is_single_quoted_string_named(Ast::Node* d) {
    auto name = Ast::get_name_of_declaration(d);
    return name && Ast::is_string_literal(name)
        && (name->as_string_literal()->token_flags & Ast::TokenFlagsSingleQuote);
}

Ast::Node* NodeBuilderImpl::get_property_name_node_for_symbol(Ast::Symbol* symbol, Ast::Node* enclosing_declaration) {
    if (symbol->value_declaration()) {
        auto decl_name = symbol->value_declaration()->name();
        if (decl_name && Ast::is_private_identifier(decl_name)) return f->deep_clone_node(decl_name);
    }
    auto string_named = len(symbol->declarations()) != 0
        && Core::every(symbol->declarations(), [this](Ast::Node* a0) { return is_string_named(a0); });
    auto single_quote = len(symbol->declarations()) != 0
        && Core::every(symbol->declarations(), [this](Ast::Node* a0) { return is_single_quoted_string_named(a0); });
    auto is_method = (symbol->flags() & Ast::SymbolFlagsMethod) != Ast::SymbolFlags(0);
    auto from_name_type = get_property_name_node_for_symbol_from_name_type(symbol, enclosing_declaration, single_quote,
                                                                           string_named, is_method);
    if (from_name_type) return from_name_type;
    auto name = symbol->name();
    constexpr Str private_name_prefix = "\376#";
    if (Strings::has_prefix(name, private_name_prefix))
        name = Str("__#private") + Strings::trim_left_func(name.from(2), StringUtil::is_digit);
    return create_property_name_node_for_identifier_or_literal(name, single_quote, string_named, is_method, symbol);
}

Ast::Node* NodeBuilderImpl::get_property_name_node_for_symbol_from_name_type(Ast::Symbol* symbol,
                                                                             Ast::Node* enclosing_declaration,
                                                                             bool single_quote, bool string_named,
                                                                             bool is_method) {
    auto links = ch->value_symbol_links.try_get(symbol);
    auto name_type = links ? links->get_name_type() : nullptr;
    if (!name_type) return nullptr;
    auto enum_enclosing_declaration = enclosing_declaration;
    if (!enum_enclosing_declaration && ctx->enclosing_file) enum_enclosing_declaration = ctx->enclosing_file->as_node();
    if (name_type->flags_ & TypeFlagsEnumLiteral) {
        auto enum_symbol = name_type->symbol_->parent();
        if (!enum_symbol) enum_symbol = name_type->symbol_;
        if (enum_enclosing_declaration
            && ch->is_symbol_accessible_by_flags(enum_symbol, enum_enclosing_declaration, Ast::SymbolFlagsValue)) {
            auto save_enclosing_declaration = ctx->enclosing_declaration;
            ctx->enclosing_declaration = enum_enclosing_declaration;
            auto result =
                f->make<Ast::ComputedPropertyName>(symbol_to_expression(name_type->symbol_, Ast::SymbolFlagsValue));
            ctx->enclosing_declaration = save_enclosing_declaration;
            return result;
        }
    }
    if (name_type->flags_ & TypeFlagsStringOrNumberLiteral) {
        Str name = Evaluator::any_to_string(name_type->as_literal_type()->value);
        if (!Scanner::is_identifier_text(name, Core::LanguageVariantStandard)
            && (string_named || !JsNum::is_numeric_literal_name(name))) {
            return f->new_string_literal(name, single_quote ? Ast::TokenFlagsSingleQuote : Ast::TokenFlagsNone);
        }
        if (JsNum::is_numeric_literal_name(name) && name[0] == '-') {
            return f->make<Ast::ComputedPropertyName>(f->make<Ast::PrefixUnaryExpression>(
                Ast::KindMinusToken, f->new_numeric_literal(name.from(1), Ast::TokenFlagsNone)));
        }
        return create_property_name_node_for_identifier_or_literal(name, single_quote, string_named, is_method, symbol);
    }
    if (name_type->flags_ & TypeFlagsUniqueESSymbol)
        return f->make<Ast::ComputedPropertyName>(
            symbol_to_expression_worker(name_type->as_unique_es_symbol_type()->symbol_, Ast::SymbolFlagsValue));
    return nullptr;
}

Slice<Ast::Node*> NodeBuilderImpl::add_property_to_element_list(Ast::Symbol* property_symbol,
                                                                Slice<Ast::Node*> type_elements) {
    auto property_is_reverse_mapped =
        (property_symbol->check_flags() & Ast::CheckFlagsReverseMapped) != Ast::CheckFlags(0);
    Type* property_type = should_use_placeholder_for_property(property_symbol)
        ? ch->any_type.get()
        : ch->get_non_missing_type_of_symbol(property_symbol);
    auto save_enclosing_declaration = ctx->enclosing_declaration;
    ctx->enclosing_declaration = nullptr;
    if (is_late_bound_name(property_symbol->name())) {
        if (len(property_symbol->declarations()) > 0) {
            if (auto decl = property_symbol->declarations()[0]; ch->has_late_bindable_name(decl)) {
                if (Ast::is_binary_expression(decl)) {
                    auto name = Ast::get_name_of_declaration(decl);
                    if (name && Ast::is_element_access_expression(name)
                        && Ast::is_property_access_entity_name_expression(
                            name->as_element_access_expression()->argument_expression, false)) {
                        track_computed_name(name->as_element_access_expression()->argument_expression,
                                            save_enclosing_declaration);
                    }
                } else {
                    track_computed_name(decl->name()->expression(), save_enclosing_declaration);
                }
            }
        } else {
            ctx->tracker->report(Nodebuilder::ProblemNonSerializableProperty, ch->symbol_to_string(property_symbol));
        }
    }
    if (property_symbol->value_declaration()) ctx->enclosing_declaration = property_symbol->value_declaration();
    else if (len(property_symbol->declarations()) > 0 && property_symbol->declarations()[0])
        ctx->enclosing_declaration = property_symbol->declarations()[0];
    else ctx->enclosing_declaration = save_enclosing_declaration;
    auto property_name = get_property_name_node_for_symbol(property_symbol, save_enclosing_declaration);
    ctx->enclosing_declaration = save_enclosing_declaration;
    ctx->approximate_length += len(Ast::symbol_name(property_symbol)) + 1;
    if (property_symbol->flags() & Ast::SymbolFlagsAccessor) {
        auto write_type = ch->get_write_type_of_symbol(property_symbol);
        if (!ch->is_error_type(property_type) && !ch->is_error_type(write_type)) {
            auto prop_declaration = Ast::get_declaration_of_kind(property_symbol, Ast::KindPropertyDeclaration);
            if (property_type != write_type
                || property_symbol->parent() && (property_symbol->parent()->flags() & Ast::SymbolFlagsClass)
                    && !prop_declaration) {
                auto symbol_mapper = ch->value_symbol_links.get(property_symbol)->mapper;
                for (auto kind : {Ast::KindGetAccessor, Ast::KindSetAccessor}) {
                    auto declaration = Ast::get_declaration_of_kind(property_symbol, kind);
                    if (!declaration) continue;
                    auto signature = ch->get_signature_from_declaration(declaration);
                    if (symbol_mapper) signature = ch->instantiate_signature(signature, symbol_mapper);
                    type_elements.push(signature_to_signature_declaration_helper(
                        signature, kind, create(SignatureToSignatureDeclarationOptions{.name = property_name})));
                }
                return type_elements;
            } else if (property_symbol->parent() && (property_symbol->parent()->flags() & Ast::SymbolFlagsClass)
                       && prop_declaration && Core::find(prop_declaration->modifier_nodes(), [&](Ast::Node* m) {
                              return m->kind == Ast::KindAccessorKeyword;
                          })) {
                auto fake_getter_signature = ch->new_signature(SignatureFlagsNone, nullptr, nullptr, nullptr, nullptr,
                                                               property_type, nullptr, 0);
                auto fake_getter_declaration = signature_to_signature_declaration_helper(
                    fake_getter_signature, Ast::KindGetAccessor,
                    create(SignatureToSignatureDeclarationOptions{.name = property_name}));
                type_elements.push(fake_getter_declaration);
                auto setter_param = ch->new_symbol(Ast::SymbolFlagsFunctionScopedVariable, "arg");
                ch->value_symbol_links.get(setter_param)->resolved_type = write_type;
                auto fake_setter_signature =
                    ch->new_signature(SignatureFlagsNone, nullptr, nullptr, nullptr,
                                      slice_of<Ast::Symbol*>(setter_param), ch->void_type, nullptr, 0);
                auto fake_setter_declaration = signature_to_signature_declaration_helper(
                    fake_setter_signature, Ast::KindSetAccessor,
                    create(SignatureToSignatureDeclarationOptions{.name = property_name}));
                type_elements.push(fake_setter_declaration);
                return type_elements;
            }
        }
    }
    Ast::Node* optional_token{};
    optional_token =
        property_symbol->flags() & Ast::SymbolFlagsOptional ? f->new_token(Ast::KindQuestionToken) : nullptr;
    if ((property_symbol->flags() & (Ast::SymbolFlagsFunction | Ast::SymbolFlagsMethod))
        && len(ch->get_properties_of_object_type(property_type)) == 0 && !ch->is_readonly_symbol(property_symbol)) {
        auto signatures = ch->get_signatures_of_type(
            ch->filter_type(property_type, [&](Type* t) { return (t->flags_ & TypeFlagsUndefined) == TypeFlags(0); }),
            SignatureKindCall);
        for (auto signature : signatures) {
            auto method_declaration = signature_to_signature_declaration_helper(
                signature, Ast::KindMethodSignature,
                create(
                    SignatureToSignatureDeclarationOptions{.name = property_name, .question_token = optional_token}));
            type_elements.push(method_declaration);
        }
        if (len(signatures) != 0 || !optional_token) return type_elements;
    }
    Ast::Node* property_type_node{};
    if (should_use_placeholder_for_property(property_symbol)) {
        property_type_node = create_elided_information_placeholder();
    } else {
        if (property_is_reverse_mapped) ctx->reverse_mapped_stack.push(property_symbol);
        if (property_type)
            property_type_node = serialize_type_for_declaration(nullptr, property_type, property_symbol, true);
        else property_type_node = f->new_token(Ast::KindAnyKeyword);
        if (property_is_reverse_mapped) ctx->reverse_mapped_stack.pop();
    }
    Ast::ModifierList* modifiers{};
    if (ch->is_readonly_symbol(property_symbol)) {
        modifiers = f->new_modifier_list(slice_of<Ast::Node*>(f->new_token(Ast::KindReadonlyKeyword)));
        ctx->approximate_length += 9;
    }
    auto property_signature = f->make<Ast::PropertySignatureDeclaration>(modifiers, property_name, optional_token,
                                                                         property_type_node, nullptr);
    type_elements.push(property_signature);
    return type_elements;
}

Ast::NodeList* NodeBuilderImpl::create_type_nodes_from_resolved_type(StructuredType* resolved_type) {
    if (check_truncation_length()) {
        if (ctx->flags & Nodebuilder::FlagsNoTruncation) return f->new_node_list(nullptr);
        return f->new_node_list(slice_of<Ast::Node*>(
            f->make<Ast::PropertySignatureDeclaration>(nullptr, f->new_identifier("..."), nullptr, nullptr, nullptr)));
    }
    Slice<Ast::Node*> type_elements{};
    for (auto signature : resolved_type->call_signatures())
        type_elements.push(signature_to_signature_declaration_helper(signature, Ast::KindCallSignature, nullptr));
    for (auto signature : resolved_type->construct_signatures()) {
        if (signature->flags & SignatureFlagsAbstract) continue;
        type_elements.push(signature_to_signature_declaration_helper(signature, Ast::KindConstructSignature, nullptr));
    }
    for (auto info : resolved_type->get_index_infos()) {
        Ast::Node* type_node{};
        if ((resolved_type->object_flags_ & ObjectFlagsReverseMapped)
            && (ctx->flags & Nodebuilder::FlagsAllowAnonymousIdentifier))
            type_node = create_elided_information_placeholder();
        type_elements = Slices::concat(slice_of<Slice<Ast::Node*>>(
            type_elements, index_info_to_object_computed_names_or_signature_declaration(info, type_node)));
    }
    auto properties = resolved_type->get_properties();
    if (len(properties) == 0) return f->new_node_list(type_elements);
    int i = 0;
    for (auto property_symbol : properties) {
        ++i;
        if (ctx->flags & Nodebuilder::FlagsWriteClassExpressionAsTypeLiteral) {
            if (property_symbol->flags() & Ast::SymbolFlagsPrototype) continue;
            if (get_declaration_modifier_flags_from_symbol(property_symbol)
                & (Ast::ModifierFlagsPrivate | Ast::ModifierFlagsProtected))
                ctx->tracker->report(Nodebuilder::ProblemPrivateInClassExpression, property_symbol->name());
            if (is_private_identifier_symbol(property_symbol))
                ctx->tracker->report(Nodebuilder::ProblemPrivateInClassExpression, Ast::symbol_name(property_symbol));
        }
        if (check_truncation_length() && i + 2 < len(properties) - 1) {
            if (!(ctx->flags & Nodebuilder::FlagsNoTruncation)) {
                auto text = Fmt::sprintf("... %d more ...", Args(len(properties) - i));
                type_elements.push(f->make<Ast::PropertySignatureDeclaration>(nullptr, f->new_identifier(text), nullptr,
                                                                              nullptr, nullptr));
            }
            type_elements = add_property_to_element_list(properties[len(properties) - 1], type_elements);
            break;
        }
        type_elements = add_property_to_element_list(property_symbol, type_elements);
    }
    return len(type_elements) != 0 ? f->new_node_list(type_elements) : nullptr;
}

Ast::Node* NodeBuilderImpl::create_type_node_from_object_type(Type* t) {
    if (ch->is_generic_mapped_type(t) || (t->object_flags_ & ObjectFlagsMapped) && t->as_mapped_type()->contains_error)
        return create_mapped_type_node_from_type(t);
    auto resolved = ch->resolve_structured_type_members(t);
    auto call_sigs = resolved->call_signatures();
    auto ctor_sigs = resolved->construct_signatures();
    if (len(resolved->get_properties()) == 0 && len(resolved->get_index_infos()) == 0) {
        if (len(call_sigs) == 0 && len(ctor_sigs) == 0) {
            ctx->approximate_length += 2;
            return f->make<Ast::TypeLiteralNode>(f->new_node_list(slice_of<Ast::Node*>()));
        }
        if (len(call_sigs) == 1 && len(ctor_sigs) == 0)
            return signature_to_signature_declaration_helper(call_sigs[0], Ast::KindFunctionType, nullptr);
        if (len(ctor_sigs) == 1 && len(call_sigs) == 0)
            return signature_to_signature_declaration_helper(ctor_sigs[0], Ast::KindConstructorType, nullptr);
    }
    auto abstract_signatures = Core::filter(ctor_sigs, [&](Signature* signature) {
        return (signature->flags & SignatureFlagsAbstract) != SignatureFlags(0);
    });
    if (len(abstract_signatures) > 0) {
        auto types = Core::map<Signature*, Type*>(
            abstract_signatures, [&](Signature* s) -> Type* { return ch->get_or_create_type_from_signature(s); });
        int prototypes = Core::count_where(resolved->get_properties(), [&](Ast::Symbol* p) {
            return (p->flags() & Ast::SymbolFlagsPrototype) == Ast::SymbolFlags(0);
        });
        int property_count = len(resolved->get_properties());
        auto type_element_count = len(call_sigs) + (len(ctor_sigs) - len(abstract_signatures))
            + len(resolved->get_index_infos())
            + ((ctx->flags & Nodebuilder::FlagsWriteClassExpressionAsTypeLiteral) != Nodebuilder::Flags(0)
                   ? prototypes
                   : property_count);
        if (type_element_count != 0) types.push(get_resolved_type_without_abstract_construct_signatures(resolved));
        return type_to_type_node(ch->get_intersection_type(types));
    }
    Func<void()> restore_flags = save_restore_flags();
    ctx->flags |= Nodebuilder::FlagsInObjectTypeLiteral;
    auto members = create_type_nodes_from_resolved_type(resolved);
    restore_flags();
    auto type_literal_node = f->make<Ast::TypeLiteralNode>(members);
    ctx->approximate_length += 2;
    return type_literal_node;
}

Ast::Symbol* get_type_alias_for_type_literal(Checker* c, Type* t) {
    if (t->symbol_ && (t->symbol_->flags() & Ast::SymbolFlagsTypeLiteral) && t->symbol_->declarations() != nullptr) {
        auto node = Ast::walk_up_parenthesized_types(t->symbol_->declarations()[0]->parent);
        if (Ast::is_type_alias_declaration(node)) return c->get_symbol_of_declaration(node);
    }
    return nullptr;
}

Tup2<bool, Ast::Symbol*> NodeBuilderImpl::should_write_type_of_function_symbol(Ast::Symbol* symbol, TypeId type_id) {
    auto is_static_method_symbol =
        (symbol->flags() & Ast::SymbolFlagsMethod)
        && Scanner::is_identifier_text(symbol->name(), Core::LanguageVariantStandard)
        && Core::some(symbol->declarations(), [&](Ast::Node* declaration) {
               return Ast::is_static(declaration)
                   && !ch->is_late_bindable_index_signature(Ast::get_name_of_declaration(declaration));
           });
    bool is_non_local_function_symbol = false;
    bool is_function_expression_symbol = false;
    if (symbol->flags() & Ast::SymbolFlagsFunction) {
        if (symbol->parent()) {
            is_non_local_function_symbol = true;
        } else {
            for (auto declaration : symbol->declarations()) {
                if (declaration->parent->kind == Ast::KindSourceFile
                    || declaration->parent->kind == Ast::KindModuleBlock) {
                    is_non_local_function_symbol = true;
                    break;
                }
                if (Ast::is_function_expression_or_arrow_function(declaration)
                    && Ast::is_variable_declaration(declaration->parent)
                    && Ast::is_variable_declaration_list(declaration->parent->parent)
                    && Ast::is_variable_statement(declaration->parent->parent->parent)
                    && declaration->parent->parent->parent->parent
                    && (declaration->parent->parent->parent->parent->kind == Ast::KindSourceFile
                        || declaration->parent->parent->parent->parent->kind == Ast::KindModuleBlock)) {
                    is_non_local_function_symbol = true;
                    is_function_expression_symbol = true;
                    break;
                }
            }
        }
    }
    if (is_static_method_symbol || is_non_local_function_symbol) {
        if (is_function_expression_symbol && symbol->value_declaration() && symbol->value_declaration()->parent
            && symbol->value_declaration()->parent != ctx->enclosing_declaration) {
            symbol = ch->get_merged_symbol(symbol->value_declaration()->parent->symbol());
        }
        return {((ctx->flags & Nodebuilder::FlagsUseTypeOfFunction) || ctx->visited_types.has(type_id))
                    && (!(ctx->flags & Nodebuilder::FlagsUseStructuralFallback)
                        || ch->is_value_symbol_accessible(symbol, ctx->enclosing_declaration)),
                symbol};
    }
    return {false, symbol};
}

Tup2<bool, Ast::Symbol*> NodeBuilderImpl::should_emit_type_of_symbol(Ast::SymbolFlags is_instance_type,
                                                                     Ast::Symbol* symbol, TypeId type_id) {
    auto non_function_result = (symbol->flags() & Ast::SymbolFlagsClass) && !ch->get_base_type_variable_of_class(symbol)
            && !(symbol->value_declaration() && Ast::is_class_like(symbol->value_declaration())
                 && (ctx->flags & Nodebuilder::FlagsWriteClassExpressionAsTypeLiteral)
                 && (!Ast::is_class_declaration(symbol->value_declaration())
                     || ch->is_symbol_accessible(symbol, ctx->enclosing_declaration, is_instance_type, false)
                             .accessibility
                         != Printer::SymbolAccessibilityAccessible))
        || (symbol->flags() & (Ast::SymbolFlagsEnum | Ast::SymbolFlagsValueModule));
    if (non_function_result) return {true, symbol};
    return should_write_type_of_function_symbol(symbol, type_id);
}

Ast::Node* NodeBuilderImpl::create_anonymous_type_node(Type* t) {
    auto type_id = t->id;
    auto visit_object_type = [&] {
        return visit_and_transform_type(
            t, [](NodeBuilderImpl* b, Type* t) -> Ast::Node* { return b->create_type_node_from_object_type(t); });
    };
    if (auto symbol = t->symbol_) {
        if (t->object_flags_ & ObjectFlagsInstantiationExpressionType) {
            auto existing = t->as_instantiation_expression_type()->node;
            if (Ast::is_type_query_node(existing) && get_type_from_type_node(existing, false) == t) {
                if (ctx->visited_types.has(type_id)) return create_elided_information_placeholder();
                ctx->visited_types.add(type_id);
                auto type_node = try_reuse_existing_non_parameter_type_node(existing, t, nullptr, nullptr);
                ctx->visited_types.delete_(type_id);
                if (type_node) return type_node;
            }
            if (ctx->visited_types.has(type_id)) return create_elided_information_placeholder();
            return visit_object_type();
        }
        Ast::SymbolFlags is_instance_type =
            is_class_instance_side(ch, t) ? Ast::SymbolFlagsType : Ast::SymbolFlagsValue;
        if (auto [ok, symbol2] = should_emit_type_of_symbol(is_instance_type, symbol, type_id); ok)
            return symbol_to_type_node(symbol2, is_instance_type, nullptr);
        if (!ctx->visited_types.has(type_id)) return visit_object_type();
        auto type_alias = get_type_alias_for_type_literal(ch, t);
        return type_alias ? symbol_to_type_node(type_alias, Ast::SymbolFlagsType, nullptr)
                          : create_elided_information_placeholder();
    } else if ((t->object_flags_ & ObjectFlagsReverseMapped)
               && !(ctx->flags & Nodebuilder::FlagsAllowAnonymousIdentifier)) {
        if (ctx->visited_types.has(type_id)) return create_elided_information_placeholder();
        return visit_object_type();
    } else {
        return create_type_node_from_object_type(t);
    }
}

Type* NodeBuilderImpl::get_type_from_type_node(Ast::Node* node, bool no_mapped_types) {
    if (!node->parent) return ch->error_type;
    auto t = ch->get_type_from_type_node(node);
    if (!ctx->mapper) return t;
    auto instantiated = ch->instantiate_type(t, ctx->mapper);
    if (no_mapped_types && instantiated != t) return nullptr;
    return instantiated;
}

Ast::Node* NodeBuilderImpl::type_to_type_node_or_circularity_elision(Type* t) {
    if (t->flags_ & TypeFlagsUnion) {
        if (ctx->visited_types.has(t->id)) {
            if (!(ctx->flags & Nodebuilder::FlagsAllowAnonymousIdentifier)) {
                ctx->encountered_error = true;
                ctx->tracker->report(Nodebuilder::ProblemCyclicStructure);
            }
            return create_elided_information_placeholder();
        }
        return visit_and_transform_type(
            t, [](NodeBuilderImpl* s_, Type* a0) -> Ast::Node* { return s_->type_to_type_node(a0); });
    }
    return type_to_type_node(t);
}

Ast::Node* NodeBuilderImpl::conditional_type_to_type_node(Type* _t) {
    if (check_truncation_length()) return create_elided_information_placeholder();
    auto t = _t->as_conditional_type();
    auto check_type_node = type_to_type_node(t->check_type);
    ctx->approximate_length += 15;
    if ((ctx->flags & Nodebuilder::FlagsGenerateNamesForShadowedTypeParams) && t->root->is_distributive
        && !(t->check_type->flags_ & TypeFlagsTypeParameter)) {
        auto new_param = ch->new_type_parameter(ch->new_symbol(Ast::SymbolFlagsTypeParameter, "T"));
        auto name = type_parameter_to_name(new_param);
        auto new_type_variable = f->make<Ast::TypeReferenceNode>(name->as_node(), nullptr);
        ctx->approximate_length += 37;
        auto new_mapper = prepend_type_mapping(t->root->check_type, new_param, t->mapper_);
        auto save_infer_type_parameters = ctx->infer_type_parameters;
        ctx->infer_type_parameters = t->root->infer_type_parameters;
        auto extends_type_node = type_to_type_node(ch->instantiate_type(t->root->extends_type, new_mapper));
        ctx->infer_type_parameters = save_infer_type_parameters;
        auto true_type_node = type_to_type_node_or_circularity_elision(
            ch->instantiate_type(get_type_from_type_node(t->root->node->true_type, false), new_mapper));
        auto false_type_node = type_to_type_node_or_circularity_elision(
            ch->instantiate_type(get_type_from_type_node(t->root->node->false_type, false), new_mapper));
        auto new_id = new_type_variable->as_type_reference_node()->type_name->as_identifier()->clone(f);
        auto synthetic_extends_node = f->make<Ast::InferTypeNode>(
            f->make<Ast::TypeParameterDeclaration>(nullptr, new_id, nullptr, nullptr, nullptr));
        auto inner_check_conditional_node =
            f->make<Ast::ConditionalTypeNode>(new_type_variable, extends_type_node, true_type_node, false_type_node);
        Ast::Node* checked_type = f->make<Ast::TypeReferenceNode>(name->clone(f), nullptr);
        Ast::Node* extends_node = f->deep_clone_node(check_type_node);
        Ast::Node* never_keyword = f->new_token(Ast::KindNeverKeyword);
        auto synthetic_true_node =
            f->make<Ast::ConditionalTypeNode>(checked_type, extends_node, inner_check_conditional_node, never_keyword);
        return f->make<Ast::ConditionalTypeNode>(check_type_node, synthetic_extends_node, synthetic_true_node,
                                                 f->new_token(Ast::KindNeverKeyword));
    }
    auto save_infer_type_parameters = ctx->infer_type_parameters;
    ctx->infer_type_parameters = t->root->infer_type_parameters;
    auto extends_type_node = type_to_type_node(t->extends_type);
    ctx->infer_type_parameters = save_infer_type_parameters;
    auto true_type_node = type_to_type_node_or_circularity_elision(ch->get_true_type_from_conditional_type(_t));
    auto false_type_node = type_to_type_node_or_circularity_elision(ch->get_false_type_from_conditional_type(_t));
    return f->make<Ast::ConditionalTypeNode>(check_type_node, extends_type_node, true_type_node, false_type_node);
}

Ast::Symbol* NodeBuilderImpl::get_parent_symbol_of_type_parameter(TypeParameter* type_parameter) {
    auto tp = Ast::get_declaration_of_kind(type_parameter->symbol_, Ast::KindTypeParameter);
    return tp->parent ? ch->get_symbol_of_node(tp->parent) : nullptr;
}

Ast::Node* NodeBuilderImpl::array_or_tuple_type_to_node(Type* t) {
    Slice<Type*> type_arguments = ch->get_type_arguments(t);
    if (t->target() == ch->global_array_type || t->target() == ch->global_readonly_array_type) {
        if (ctx->flags & Nodebuilder::FlagsWriteArrayAsGenericType) {
            auto type_argument_node = type_to_type_node(type_arguments[0]);
            Ast::Node* array_name =
                f->new_identifier(t->target() == ch->global_array_type ? Str("Array") : "ReadonlyArray");
            Ast::NodeList* element_types = f->new_node_list(slice_of<Ast::Node*>(type_argument_node));
            return f->make<Ast::TypeReferenceNode>(array_name, element_types);
        }
        auto element_type = type_to_type_node(type_arguments[0]);
        auto array_type = f->make<Ast::ArrayTypeNode>(element_type);
        return t->target() == ch->global_array_type
            ? array_type
            : f->make<Ast::TypeOperatorNode>(Ast::KindReadonlyKeyword, array_type);
    } else {
        Debug::assert(t->target()->object_flags_ & ObjectFlagsTuple);
        auto tuple = t->target()->as_tuple_type();
        type_arguments = Core::same_map_index(type_arguments, [&](Type* arg, int i) -> Type* {
            bool is_optional = i < len(tuple->element_infos) && (tuple->element_infos[i].flags & ElementFlagsOptional);
            return ch->remove_missing_type(arg, is_optional);
        });
        auto elements = map_to_type_nodes(type_arguments.sub(0, ch->get_type_reference_arity(t)), false);
        if (elements) {
            for (int i = 0; i < len(elements->nodes); ++i) {
                auto info = tuple->element_infos[i];
                Ast::Node* element = elements->nodes[i];
                if (info.flags & ElementFlagsRest) element = f->make<Ast::ArrayTypeNode>(element);
                if (info.labeled_declaration) {
                    Ast::Node* dot_dot_dot_token =
                        info.flags & ElementFlagsVariable ? f->new_token(Ast::KindDotDotDotToken) : nullptr;
                    Ast::Node* label = f->new_identifier(ch->get_tuple_element_label(info, nullptr, i));
                    Ast::Node* question_token =
                        info.flags & ElementFlagsOptional ? f->new_token(Ast::KindQuestionToken) : nullptr;
                    element = f->make<Ast::NamedTupleMember>(dot_dot_dot_token, label, question_token, element);
                } else if (info.flags & ElementFlagsVariable) {
                    element = f->make<Ast::RestTypeNode>(element);
                } else if (info.flags & ElementFlagsOptional) {
                    element = f->make<Ast::OptionalTypeNode>(element);
                }
                elements->nodes[i] = element;
            }
        } else if (ctx->encountered_error || (ctx->flags & Nodebuilder::FlagsAllowEmptyTuple)) {
            elements = f->new_node_list(slice_of<Ast::Node*>());
        } else {
            ctx->encountered_error = true;
            return nullptr;
        }
        auto tuple_type_node = f->make<Ast::TupleTypeNode>(elements);
        return tuple->readonly ? f->make<Ast::TypeOperatorNode>(Ast::KindReadonlyKeyword, tuple_type_node)
                               : tuple_type_node;
    }
}

Ast::Node* NodeBuilderImpl::type_reference_to_type_node(Type* t) {
    Slice<Type*> type_arguments = ch->get_type_arguments(t);
    if ((ctx->flags & Nodebuilder::FlagsWriteClassExpressionAsTypeLiteral) && t->symbol_->value_declaration()
        && Ast::is_class_like(t->symbol_->value_declaration())
        && !ch->is_value_symbol_accessible(t->symbol_, ctx->enclosing_declaration)) {
        return create_anonymous_type_node(t);
    }
    auto outer_type_parameters = t->target()->as_interface_type()->outer_type_parameters();
    int i = 0;
    Ast::Node* result_type{};
    if (outer_type_parameters != nullptr) {
        auto length = len(outer_type_parameters);
        while (i < length) {
            auto start = i;
            auto parent = get_parent_symbol_of_type_parameter(outer_type_parameters[i]->as_type_parameter());
            for (bool ok = true; ok; ok = i < length
                     && get_parent_symbol_of_type_parameter(outer_type_parameters[i]->as_type_parameter()) == parent)
                ++i;
            if (!Slices::equal(outer_type_parameters.sub(start, i), type_arguments.sub(start, i))) {
                auto type_argument_slice = map_to_type_nodes(type_arguments.sub(start, i), false);
                Func<void()> restore_flags = save_restore_flags();
                ctx->flags |= Nodebuilder::FlagsForbidIndexedAccessSymbolReferences;
                auto ref = symbol_to_type_node(parent, Ast::SymbolFlagsType, type_argument_slice);
                restore_flags();
                result_type = !result_type ? ref : append_reference_to_type(result_type, ref);
            }
        }
    }
    Ast::NodeList* type_argument_nodes{};
    if (len(type_arguments) > 0) {
        int type_parameter_count = 0;
        if (auto type_params = t->target()->as_interface_type()->type_parameters(); type_params != nullptr) {
            type_parameter_count = min<int>(len(type_params), len(type_arguments));
            if (ch->is_reference_to_type(t, ch->get_global_iterable_type())
                || ch->is_reference_to_type(t, ch->get_global_iterable_iterator_type())
                || ch->is_reference_to_type(t, ch->get_global_async_iterable_type())
                || ch->is_reference_to_type(t, ch->get_global_async_iterable_iterator_type())) {
                if (!t->as_type_reference()->node || !Ast::is_type_reference_node(t->as_type_reference()->node)
                    || t->as_type_reference()->node->type_arguments() == nullptr
                    || len(t->as_type_reference()->node->type_arguments()) < type_parameter_count) {
                    while (type_parameter_count > 0) {
                        auto type_argument = type_arguments[type_parameter_count - 1];
                        auto type_parameter =
                            t->target()->as_interface_type()->type_parameters()[type_parameter_count - 1];
                        auto default_type = ch->get_default_from_type_parameter(type_parameter);
                        if (!default_type || !ch->is_type_identical_to(type_argument, default_type)) break;
                        --type_parameter_count;
                    }
                }
            }
        }
        type_argument_nodes = map_to_type_nodes(type_arguments.sub(i, type_parameter_count), false);
    }
    Func<void()> restore_flags = save_restore_flags();
    ctx->flags |= Nodebuilder::FlagsForbidIndexedAccessSymbolReferences;
    auto final_ref = symbol_to_type_node(t->symbol_, Ast::SymbolFlagsType, type_argument_nodes);
    restore_flags();
    return result_type ? append_reference_to_type(result_type, final_ref) : final_ref;
}

Ast::Node* NodeBuilderImpl::visit_and_transform_type(Type* t, Func<Ast::Node*(NodeBuilderImpl*, Type*)> transform) {
    Later restore_depth;
    if (check_truncation_length()) return create_elided_information_placeholder();
    auto type_id = t->id;
    auto is_array_or_tuple = ch->is_array_or_tuple_type(t);
    if (is_array_or_tuple) type_id = ch->create_type_reference(t->target(), ch->get_type_arguments(t))->id;
    if (ctx->visited_types.has(type_id)) return create_elided_information_placeholder();
    auto is_constructor_object =
        (t->object_flags_ & ObjectFlagsAnonymous) && t->symbol_ && (t->symbol_->flags() & Ast::SymbolFlagsClass);
    CompositeSymbolIdentity* id{};
    if ((t->object_flags_ & ObjectFlagsReference) && t->as_type_reference()->node) {
        id = create(CompositeSymbolIdentity{
            .is_constructor_node = false, .symbol_id = 0, .node_id = Ast::get_node_id(t->as_type_reference()->node)});
    } else if (t->flags_ & TypeFlagsConditional) {
        id = create(
            CompositeSymbolIdentity{.is_constructor_node = false,
                                    .symbol_id = 0,
                                    .node_id = Ast::get_node_id(t->as_conditional_type()->root->node->as_node())});
    } else if (!is_array_or_tuple && t->symbol_) {
        id = create(CompositeSymbolIdentity{
            .is_constructor_node = is_constructor_object, .symbol_id = Ast::get_symbol_id(t->symbol_), .node_id = 0});
    }
    auto key =
        CompositeTypeCacheIdentity{.type_id = type_id, .flags = ctx->flags, .internal_flags = ctx->internal_flags};
    if (len(ctx->infer_type_parameters) != 0) key.infer_type_parameters = get_type_list_key(ctx->infer_type_parameters);
    auto can_use_cache = !(ctx->flags & Nodebuilder::FlagsWriteTypeParametersInQualifiedName);
    if (can_use_cache && ctx->enclosing_declaration && this->links.has(ctx->enclosing_declaration)) {
        auto links = this->links.get(ctx->enclosing_declaration);
        auto [cached_result, ok] = links->serialized_types.find(key);
        if (ok) {
            for (auto arg : cached_result->tracked_symbols)
                ctx->tracker->track_symbol(arg->symbol, arg->enclosing_declaration, arg->meaning);
            if (cached_result->truncating) ctx->truncating = true;
            ctx->approximate_length += cached_result->added_length;
            return f->deep_clone_node(cached_result->node);
        }
    }
    if (t->object_flags_ & ObjectFlagsReverseMapped) {
        auto origin = CompositeSymbolIdentity{
            .node_id =
                Ast::get_node_id(t->as_reverse_mapped_type()->mapped_type->as_mapped_type()->declaration->as_node())};
        auto depth = ctx->symbol_depth[origin];
        if (depth >= 100) {
            ctx->truncating = true;
            return create_elided_information_placeholder();
        }
        ctx->symbol_depth.set(origin, depth + 1);
        restore_depth.set([=, this]() mutable { ctx->symbol_depth.set(origin, depth); });
    }
    int depth{};
    if (id) {
        depth = ctx->symbol_depth[*id];
        if (depth > 10) return create_elided_information_placeholder();
        ctx->symbol_depth.set(*id, depth + 1);
    }
    ctx->visited_types.add(type_id);
    auto prev_tracked_symbols = ctx->tracked_symbols;
    ctx->tracked_symbols = nullptr;
    auto start_length = ctx->approximate_length;
    auto result = transform(this, t);
    auto added_length = ctx->approximate_length - start_length;
    if (can_use_cache && ctx->enclosing_declaration && !ctx->reported_diagnostic && !ctx->encountered_error) {
        auto links = this->links.get(ctx->enclosing_declaration);
        if (links->serialized_types == nullptr)
            links->serialized_types = make_map<CompositeTypeCacheIdentity, SerializedTypeEntry*>();
        links->serialized_types.set(key,
                                    create(SerializedTypeEntry{.node = result,
                                                               .truncating = ctx->truncating,
                                                               .added_length = added_length,
                                                               .tracked_symbols = ctx->tracked_symbols}));
    }
    ctx->visited_types.delete_(type_id);
    if (id) ctx->symbol_depth.set(*id, depth);
    ctx->tracked_symbols = prev_tracked_symbols;
    return result;
}

Ast::Node* NodeBuilderImpl::type_to_type_node(Type* t) {
    if (!t) {
        if (!(ctx->flags & Nodebuilder::FlagsAllowEmptyUnionOrIntersection)) {
            ctx->encountered_error = true;
            return nullptr;
        }
        ctx->approximate_length += 3;
        return f->new_token(Ast::KindAnyKeyword);
    }
    auto keyword = [&](Ast::Kind kind) {
        ctx->approximate_length += len(Scanner::token_to_string(kind));
        return f->new_token(kind);
    };
    t = get_non_distributed_type_parameter(t);
    if (!(ctx->flags & Nodebuilder::FlagsNoTypeReduction)) t = ch->get_reduced_type(t);
    if (t->flags_ & TypeFlagsAny) {
        if (t->alias) return t->alias->to_type_reference_node(this);
        ctx->approximate_length += 3;
        return f->new_token(t == ch->intrinsic_marker_type ? Ast::KindIntrinsicKeyword : Ast::KindAnyKeyword);
    }
    if (t->flags_ & TypeFlagsUnknown) return f->new_token(Ast::KindUnknownKeyword);
    if (t->flags_ & TypeFlagsString) return keyword(Ast::KindStringKeyword);
    if (t->flags_ & TypeFlagsNumber) return keyword(Ast::KindNumberKeyword);
    if (t->flags_ & TypeFlagsBigInt) return keyword(Ast::KindBigIntKeyword);
    if ((t->flags_ & TypeFlagsBoolean) && !t->alias) return keyword(Ast::KindBooleanKeyword);
    if (t->flags_ & TypeFlagsEnumLike) {
        if (t->symbol_->flags() & Ast::SymbolFlagsEnumMember) {
            auto parent_symbol = ch->get_parent_of_symbol(t->symbol_);
            auto parent_name = symbol_to_type_node(parent_symbol, Ast::SymbolFlagsType, nullptr);
            if (ch->get_declared_type_of_symbol(parent_symbol) == t) return parent_name;
            auto member_name = Ast::symbol_name(t->symbol_);
            if (Scanner::is_identifier_text(member_name, Core::LanguageVariantStandard))
                return append_reference_to_type(
                    parent_name, f->make<Ast::TypeReferenceNode>(f->new_identifier(member_name), nullptr));
            if (Ast::is_import_type_node(parent_name)) {
                parent_name->as_import_type_node()->is_type_of = true;
                return f->make<Ast::IndexedAccessTypeNode>(
                    parent_name, f->make<Ast::LiteralTypeNode>(new_string_literal(member_name)));
            } else if (Ast::is_type_reference_node(parent_name)) {
                Ast::Node* type_query_node =
                    f->make<Ast::TypeQueryNode>(parent_name->as_type_reference_node()->type_name, nullptr);
                Ast::Node* literal_type_node = f->make<Ast::LiteralTypeNode>(new_string_literal(member_name));
                return f->make<Ast::IndexedAccessTypeNode>(type_query_node, literal_type_node);
            } else {
                panic(Str("Unhandled type node kind returned from `symbolToTypeNode`."));
            }
        }
        return symbol_to_type_node(t->symbol_, Ast::SymbolFlagsType, nullptr);
    }
    if (t->flags_ & TypeFlagsStringLiteral) {
        ctx->approximate_length += len(as<Str>(t->as_literal_type()->value)) + 2;
        auto lit = new_string_literal(as<Str>(t->as_literal_type()->value));
        e->verbatim.add(lit);
        return f->make<Ast::LiteralTypeNode>(lit);
    }
    if (t->flags_ & TypeFlagsNumberLiteral) {
        auto value = as<JsNum::Number>(t->as_literal_type()->value);
        auto text = JsNum::number_string(value);
        ctx->approximate_length += len(text);
        if (value >= 0 || JsNum::number_is_na_n(value))
            return f->make<Ast::LiteralTypeNode>(f->new_numeric_literal(text, Ast::TokenFlagsNone));
        return f->make<Ast::LiteralTypeNode>(f->make<Ast::PrefixUnaryExpression>(
            Ast::KindMinusToken, f->new_numeric_literal(text.from(1), Ast::TokenFlagsNone)));
    }
    if (t->flags_ & TypeFlagsBigIntLiteral) {
        auto text = pseudo_big_int_to_string(get_big_int_literal_value(t)) + "n";
        ctx->approximate_length += len(text);
        return f->make<Ast::LiteralTypeNode>(f->make<Ast::BigIntLiteral>(text, Ast::TokenFlagsNone));
    }
    if (t->flags_ & TypeFlagsBooleanLiteral) {
        auto is_true = as<bool>(t->as_literal_type()->value);
        return f->make<Ast::LiteralTypeNode>(keyword(is_true ? Ast::KindTrueKeyword : Ast::KindFalseKeyword));
    }
    if (t->flags_ & TypeFlagsUniqueESSymbol) {
        if (!(ctx->flags & Nodebuilder::FlagsAllowUniqueESSymbolType)) {
            if (ch->is_value_symbol_accessible(t->symbol_, ctx->enclosing_declaration)) {
                ctx->approximate_length += 6;
                return symbol_to_type_node(t->symbol_, Ast::SymbolFlagsValue, nullptr);
            }
            ctx->tracker->report(Nodebuilder::ProblemInaccessibleUniqueSymbol);
        }
        ctx->approximate_length += 13;
        return f->make<Ast::TypeOperatorNode>(Ast::KindUniqueKeyword, f->new_token(Ast::KindSymbolKeyword));
    }
    if (t->flags_ & TypeFlagsVoid) return keyword(Ast::KindVoidKeyword);
    if (t->flags_ & TypeFlagsUndefined) return keyword(Ast::KindUndefinedKeyword);
    if (t->flags_ & TypeFlagsNull) return f->make<Ast::LiteralTypeNode>(keyword(Ast::KindNullKeyword));
    if (t->flags_ & TypeFlagsNever) return keyword(Ast::KindNeverKeyword);
    if (t->flags_ & TypeFlagsESSymbol) return keyword(Ast::KindSymbolKeyword);
    if (t->flags_ & TypeFlagsNonPrimitive) return keyword(Ast::KindObjectKeyword);
    if (is_this_type_parameter(t)) {
        if (ctx->flags & Nodebuilder::FlagsInObjectTypeLiteral) {
            if (!ctx->encountered_error && !(ctx->flags & Nodebuilder::FlagsAllowThisInObjectLiteral))
                ctx->encountered_error = true;
            ctx->tracker->report(Nodebuilder::ProblemInaccessibleThis);
        }
        ctx->approximate_length += 4;
        return f->make<Ast::ThisTypeNode>();
    }
    if (t->alias
        && ((ctx->flags & Nodebuilder::FlagsUseAliasDefinedOutsideCurrentScope)
            || ch->is_type_symbol_accessible(TypeAlias::symbol(t->alias), ctx->enclosing_declaration))) {
        auto sym = TypeAlias::symbol(t->alias);
        auto type_argument_nodes = map_to_type_nodes(TypeAlias::type_arguments(t->alias), false);
        if (is_reserved_member_name(sym->name()) && !(sym->flags() & Ast::SymbolFlagsClass))
            return f->make<Ast::TypeReferenceNode>(f->new_identifier(""), type_argument_nodes);
        if (type_argument_nodes && len(type_argument_nodes->nodes) == 1 && sym == ch->global_array_type->symbol_)
            return f->make<Ast::ArrayTypeNode>(type_argument_nodes->nodes[0]);
        return symbol_to_type_node(sym, Ast::SymbolFlagsType, type_argument_nodes);
    }
    auto object_flags = t->object_flags_;
    if (object_flags & ObjectFlagsReference) {
        Debug::assert(t->flags() & TypeFlagsObject);
        if (ch->is_array_or_tuple_type(t))
            return visit_and_transform_type(
                t, [](NodeBuilderImpl* s_, Type* a0) -> Ast::Node* { return s_->array_or_tuple_type_to_node(a0); });
        else if (t->as_type_reference()->node)
            return visit_and_transform_type(
                t, [](NodeBuilderImpl* s_, Type* a0) -> Ast::Node* { return s_->type_reference_to_type_node(a0); });
        else return type_reference_to_type_node(t);
    }
    if ((t->flags_ & TypeFlagsTypeParameter) || (object_flags & ObjectFlagsClassOrInterface)) {
        if ((t->flags_ & TypeFlagsTypeParameter) && Slices::contains(ctx->infer_type_parameters, t)) {
            ctx->approximate_length += len(Ast::symbol_name(t->symbol_)) + 6;
            Ast::Node* constraint_node{};
            if (auto constraint = ch->get_constraint_of_type_parameter(t)) {
                auto inferred_constraint = ch->get_inferred_type_parameter_constraint(t, true);
                if (!(inferred_constraint && ch->is_type_identical_to(constraint, inferred_constraint))) {
                    ctx->approximate_length += 9;
                    constraint_node = type_to_type_node(constraint);
                }
            }
            return f->make<Ast::InferTypeNode>(type_parameter_to_declaration_with_constraint(t, constraint_node));
        }
        if ((ctx->flags & Nodebuilder::FlagsGenerateNamesForShadowedTypeParams)
            && (t->flags_ & TypeFlagsTypeParameter)) {
            auto name = type_parameter_to_name(t);
            ctx->approximate_length += len(name->text);
            return f->make<Ast::TypeReferenceNode>(f->new_identifier(name->text), nullptr);
        }
        if (t->symbol_) return symbol_to_type_node(t->symbol_, Ast::SymbolFlagsType, nullptr);
        Str name{};
        if ((t == ch->marker_super_type_for_check || t == ch->marker_sub_type_for_check) && ch->variance_type_parameter
            && ch->variance_type_parameter->symbol_) {
            name = (t == ch->marker_sub_type_for_check ? Str("sub-") : "super-")
                + Ast::symbol_name(ch->variance_type_parameter->symbol_);
        } else {
            name = "?";
        }
        return f->make<Ast::TypeReferenceNode>(f->new_identifier(name), nullptr);
    }
    if ((t->flags_ & TypeFlagsUnion) && t->as_union_type()->origin) t = t->as_union_type()->origin;
    if (t->flags_ & (TypeFlagsUnion | TypeFlagsIntersection)) {
        Slice<Type*> types{};
        if (t->flags_ & TypeFlagsUnion) types = ch->format_union_types(t->as_union_type()->types_);
        else types = t->as_intersection_type()->types_;
        if (len(types) == 1) return type_to_type_node(types[0]);
        if (auto type_nodes = map_to_type_nodes(types, true); type_nodes && len(type_nodes->nodes) > 0) {
            if (t->flags_ & TypeFlagsUnion) return f->make<Ast::UnionTypeNode>(type_nodes);
            else return f->make<Ast::IntersectionTypeNode>(type_nodes);
        } else {
            if (!ctx->encountered_error && !(ctx->flags & Nodebuilder::FlagsAllowEmptyUnionOrIntersection))
                ctx->encountered_error = true;
            return nullptr;
        }
    }
    if (object_flags & (ObjectFlagsAnonymous | ObjectFlagsMapped)) {
        Debug::assert(t->flags() & TypeFlagsObject);
        return create_anonymous_type_node(t);
    }
    if (t->flags_ & TypeFlagsIndex) {
        auto indexed_type = t->target();
        ctx->approximate_length += 6;
        return f->make<Ast::TypeOperatorNode>(Ast::KindKeyOfKeyword, type_to_type_node(indexed_type));
    }
    if (t->flags_ & TypeFlagsTemplateLiteral) {
        auto texts = t->as_template_literal_type()->texts;
        auto types = t->as_template_literal_type()->types_;
        auto template_head = f->make<Ast::TemplateHead>(texts[0], Str(""), Ast::TokenFlagsNone);
        e->verbatim.add(template_head);
        auto template_spans =
            f->new_node_list(Core::map_index<Type*, Ast::Node*>(types, [&](Type* t, int i) -> Ast::Node* {
                Ast::Node* res = i < len(types) - 1
                    ? f->make<Ast::TemplateMiddle>(texts[i + 1], Str(""), Ast::TokenFlagsNone)
                    : f->make<Ast::TemplateTail>(texts[i + 1], Str(""), Ast::TokenFlagsNone);
                e->verbatim.add(res);
                return f->make<Ast::TemplateLiteralTypeSpan>(type_to_type_node(t), res);
            }));
        ctx->approximate_length += 2;
        return f->make<Ast::TemplateLiteralTypeNode>(template_head, template_spans);
    }
    if (t->flags_ & TypeFlagsStringMapping) {
        auto type_node = type_to_type_node(t->target());
        return symbol_to_type_node(t->as_string_mapping_type()->symbol_, Ast::SymbolFlagsType,
                                   f->new_node_list(slice_of<Ast::Node*>(type_node)));
    }
    if (t->flags_ & TypeFlagsIndexedAccess) {
        auto object_type_node = type_to_type_node(t->as_indexed_access_type()->object_type);
        auto index_type_node = type_to_type_node(t->as_indexed_access_type()->index_type);
        ctx->approximate_length += 2;
        return f->make<Ast::IndexedAccessTypeNode>(object_type_node, index_type_node);
    }
    if (t->flags_ & TypeFlagsConditional)
        return visit_and_transform_type(
            t, [](NodeBuilderImpl* s_, Type* a0) -> Ast::Node* { return s_->conditional_type_to_type_node(a0); });
    if (t->flags_ & TypeFlagsSubstitution) {
        auto type_node = type_to_type_node(t->as_substitution_type()->base_type);
        if (!ch->is_no_infer_type(t)) return type_node;
        auto no_infer_symbol = ch->get_global_type_alias_symbol("NoInfer", 1, false);
        if (no_infer_symbol)
            return symbol_to_type_node(no_infer_symbol, Ast::SymbolFlagsType,
                                       f->new_node_list(slice_of<Ast::Node*>(type_node)));
        else return type_node;
    }
    panic(Str("Should be unreachable."));
}

Ast::Node* NodeBuilderImpl::new_string_literal(Str text) { return new_string_literal_ex(text, false); }

Ast::Node* NodeBuilderImpl::new_string_literal_ex(Str text, bool is_single_quote) {
    return f->new_string_literal(text, is_single_quote ? Ast::TokenFlagsSingleQuote : Ast::TokenFlagsNone);
}

Ast::Node* TypeAlias::to_type_reference_node(NodeBuilderImpl* b) {
    Ast::Node* alias_name = b->symbol_to_entity_name_node(TypeAlias::symbol(this));
    Ast::NodeList* type_arguments = b->map_to_type_nodes(TypeAlias::type_arguments(this), false);
    return b->f->make<Ast::TypeReferenceNode>(alias_name, type_arguments);
}

void NodeBuilderImpl::set_display_type_arguments_if_any(Ast::Node* node, Ast::NodeList* type_arguments) {
    if (type_arguments && len(type_arguments->nodes) != 0) e->display.set(node, type_arguments);
}

Ast::NodeList* NodeBuilderImpl::reference_type_arguments(Ast::Node* name, Ast::NodeList* type_arguments) {
    if (!type_arguments || !Core::some<Ast::Node*>(type_arguments->nodes, Ast::is_type_parameter_declaration))
        return type_arguments;
    e->display.set(get_last_identifier_of_entity_name(name), type_arguments);
    return nullptr;
}

Ast::NodeList* NodeBuilderImpl::lookup_instantiated_type_argument_nodes(Slice<Ast::Symbol*> chain, int index) {
    if (should_write_type_parameters_in_qualified_name(chain, index)) {
        auto symbol = chain[index];
        auto next_symbol = chain[index + 1];
        if (!(next_symbol->check_flags() & Ast::CheckFlagsInstantiated)) return nullptr;
        auto target_symbol = symbol;
        if ((symbol->flags() & Ast::SymbolFlagsAlias) && !ch->can_get_type_parameters_of_class_or_interface(symbol))
            target_symbol = ch->resolve_alias(symbol);
        if (!ch->can_get_type_parameters_of_class_or_interface(target_symbol)) return nullptr;
        auto params = get_type_parameters_of_class_or_interface(target_symbol);
        auto target_mapper = ch->value_symbol_links.get(next_symbol)->mapper;
        if (target_mapper)
            params = Core::map<Type*, Type*>(params, [=](Type* a0) -> Type* { return target_mapper->map(a0); });
        return map_to_type_nodes(params, false);
    }
    return nullptr;
}

Ast::NodeList* NodeBuilderImpl::lookup_expression_chain_type_argument_nodes(Slice<Ast::Symbol*> chain, int index) {
    if (should_write_type_parameters_in_qualified_name(chain, index)) {
        auto symbol = chain[index];
        auto symbol_id = Ast::get_symbol_id(symbol);
        if (ctx->type_parameter_symbol_list.has(symbol_id)) return nullptr;
        ctx->type_parameter_symbol_list.add(symbol_id);
        if (auto type_argument_nodes = lookup_instantiated_type_argument_nodes(chain, index); type_argument_nodes)
            return type_argument_nodes;
        auto type_parameter_nodes = type_parameters_to_type_parameter_declarations(symbol);
        if (len(type_parameter_nodes) > 0) return f->new_node_list(type_parameter_nodes);
    }
    return nullptr;
}

bool NodeBuilderImpl::should_write_type_parameters_in_qualified_name(Slice<Ast::Symbol*> chain, int index) {
    return (ctx->flags & Nodebuilder::FlagsWriteTypeParametersInQualifiedName) && index < len(chain) - 1;
}

void NodeBuilder::enter_context(Ast::Node* enclosing_declaration, Nodebuilder::Flags flags,
                                Nodebuilder::InternalFlags internal_flags, Nodebuilder::SymbolTracker* tracker) {
    ctx_stack.push(impl->ctx);
    impl->ctx = create(NodeBuilderContext{.host = impl->ch->program,
                                          .flags = flags,
                                          .internal_flags = internal_flags,
                                          .enclosing_declaration = enclosing_declaration,
                                          .enclosing_file = Ast::get_source_file_of_node(enclosing_declaration),
                                          .infer_type_parameters = make_slice<Type*>(0),
                                          .symbol_depth = make_map<CompositeSymbolIdentity, int>(),
                                          .tracked_symbols = make_slice<TrackedSymbolArgs*>(0),
                                          .reverse_mapped_stack = make_slice<Ast::Symbol*>(0),
                                          .enclosing_symbol_types = make_map<Ast::SymbolId, Type*>(),
                                          .remapped_symbol_references = make_map<Ast::SymbolId, Ast::Symbol*>()});
    impl->ctx->tracker = new_symbol_tracker_impl(impl->ctx, tracker);
}

bool NodeBuilder::exit_context() {
    if (impl->ctx->truncating && (impl->ctx->flags & Nodebuilder::FlagsNoTruncation))
        impl->ctx->tracker->report(Nodebuilder::ProblemTruncation);
    auto failed = impl->ctx->encountered_error;
    impl->ctx = ctx_stack[len(ctx_stack) - 1];
    ctx_stack.pop();
    return !failed;
}

NodeBuilder* new_node_builder(Checker* ch) {
    return create(NodeBuilder{.impl = new_node_builder_impl(ch, Printer::new_emit_context())});
}

}
