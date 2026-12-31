// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Compiler {
Collections::Set<i32>* plain_js_errors = Collections::new_set_from_items<i32>(slice_of<i32>(
    Diagnostics::Cannot_redeclare_block_scoped_variable_0->code(),
    Diagnostics::A_module_cannot_have_multiple_default_exports->code(),
    Diagnostics::Another_export_default_is_here->code(), Diagnostics::The_first_export_default_is_here->code(),
    Diagnostics::Identifier_expected_0_is_a_reserved_word_at_the_top_level_of_a_module->code(),
    Diagnostics::Identifier_expected_0_is_a_reserved_word_in_strict_mode_Modules_are_automatically_in_strict_mode
        ->code(),
    Diagnostics::Identifier_expected_0_is_a_reserved_word_that_cannot_be_used_here->code(),
    Diagnostics::X_constructor_is_a_reserved_word->code(),
    Diagnostics::X_delete_cannot_be_called_on_an_identifier_in_strict_mode->code(),
    Diagnostics::
        Code_contained_in_a_class_is_evaluated_in_JavaScript_s_strict_mode_which_does_not_allow_this_use_of_0_For_more_information_see_https_Colon_Slash_Slashdeveloper_mozilla_org_Slashen_US_Slashdocs_SlashWeb_SlashJavaScript_SlashReference_SlashStrict_mode
            ->code(),
    Diagnostics::Invalid_use_of_0_Modules_are_automatically_in_strict_mode->code(),
    Diagnostics::Invalid_use_of_0_in_strict_mode->code(), Diagnostics::A_label_is_not_allowed_here->code(),
    Diagnostics::X_with_statements_are_not_allowed_in_strict_mode->code(),
    Diagnostics::A_break_statement_can_only_be_used_within_an_enclosing_iteration_or_switch_statement->code(),
    Diagnostics::A_break_statement_can_only_jump_to_a_label_of_an_enclosing_statement->code(),
    Diagnostics::A_class_declaration_without_the_default_modifier_must_have_a_name->code(),
    Diagnostics::A_class_member_cannot_have_the_0_keyword->code(),
    Diagnostics::A_comma_expression_is_not_allowed_in_a_computed_property_name->code(),
    Diagnostics::A_continue_statement_can_only_be_used_within_an_enclosing_iteration_statement->code(),
    Diagnostics::A_continue_statement_can_only_jump_to_a_label_of_an_enclosing_iteration_statement->code(),
    Diagnostics::A_default_clause_cannot_appear_more_than_once_in_a_switch_statement->code(),
    Diagnostics::A_default_export_must_be_at_the_top_level_of_a_file_or_module_declaration->code(),
    Diagnostics::A_deferred_import_must_specify_a_namespace_binding->code(),
    Diagnostics::A_definite_assignment_assertion_is_not_permitted_in_this_context->code(),
    Diagnostics::A_destructuring_declaration_must_have_an_initializer->code(),
    Diagnostics::A_get_accessor_cannot_have_parameters->code(),
    Diagnostics::A_rest_element_cannot_contain_a_binding_pattern->code(),
    Diagnostics::A_rest_element_cannot_have_a_property_name->code(),
    Diagnostics::A_rest_element_cannot_have_an_initializer->code(),
    Diagnostics::A_rest_element_must_be_last_in_a_destructuring_pattern->code(),
    Diagnostics::A_rest_parameter_cannot_have_an_initializer->code(),
    Diagnostics::A_rest_parameter_must_be_last_in_a_parameter_list->code(),
    Diagnostics::A_rest_parameter_or_binding_pattern_may_not_have_a_trailing_comma->code(),
    Diagnostics::A_return_statement_cannot_be_used_inside_a_class_static_block->code(),
    Diagnostics::A_set_accessor_cannot_have_rest_parameter->code(),
    Diagnostics::A_set_accessor_must_have_exactly_one_parameter->code(),
    Diagnostics::A_source_phase_import_must_specify_a_local_binding->code(),
    Diagnostics::An_export_declaration_can_only_be_used_at_the_top_level_of_a_module->code(),
    Diagnostics::An_export_declaration_cannot_have_modifiers->code(),
    Diagnostics::An_import_declaration_can_only_be_used_at_the_top_level_of_a_module->code(),
    Diagnostics::An_import_declaration_cannot_have_modifiers->code(),
    Diagnostics::An_object_member_cannot_be_declared_optional->code(),
    Diagnostics::Argument_of_dynamic_import_cannot_be_spread_element->code(),
    Diagnostics::Cannot_assign_to_private_method_0_Private_methods_are_not_writable->code(),
    Diagnostics::Cannot_redeclare_identifier_0_in_catch_clause->code(),
    Diagnostics::Catch_clause_variable_cannot_have_an_initializer->code(),
    Diagnostics::
        Class_decorators_can_t_be_used_with_static_private_identifier_Consider_removing_the_experimental_decorator
            ->code(),
    Diagnostics::Classes_can_only_extend_a_single_class->code(),
    Diagnostics::Classes_may_not_have_a_field_named_constructor->code(),
    Diagnostics::
        Did_you_mean_to_use_a_Colon_An_can_only_follow_a_property_name_when_the_containing_object_literal_is_part_of_a_destructuring_pattern
            ->code(),
    Diagnostics::Duplicate_label_0->code(),
    Diagnostics::Dynamic_imports_can_only_accept_a_module_specifier_and_an_optional_set_of_attributes_as_arguments
        ->code(),
    Diagnostics::X_for_await_loops_cannot_be_used_inside_a_class_static_block->code(),
    Diagnostics::JSX_attributes_must_only_be_assigned_a_non_empty_expression->code(),
    Diagnostics::JSX_elements_cannot_have_multiple_attributes_with_the_same_name->code(),
    Diagnostics::JSX_expressions_may_not_use_the_comma_operator_Did_you_mean_to_write_an_array->code(),
    Diagnostics::JSX_property_access_expressions_cannot_include_JSX_namespace_names->code(),
    Diagnostics::Jump_target_cannot_cross_function_boundary->code(),
    Diagnostics::Line_terminator_not_permitted_before_arrow->code(), Diagnostics::Modifiers_cannot_appear_here->code(),
    Diagnostics::Named_and_namespace_imports_are_not_allowed_in_a_source_phase_import->code(),
    Diagnostics::Only_a_single_variable_declaration_is_allowed_in_a_for_in_statement->code(),
    Diagnostics::Only_a_single_variable_declaration_is_allowed_in_a_for_of_statement->code(),
    Diagnostics::Optional_chaining_cannot_be_used_with_import_source->code(),
    Diagnostics::Private_identifiers_are_not_allowed_outside_class_bodies->code(),
    Diagnostics::
        Private_identifiers_are_only_allowed_in_class_bodies_and_may_only_be_used_as_part_of_a_class_member_declaration_property_access_or_on_the_left_hand_side_of_an_in_expression
            ->code(),
    Diagnostics::Property_0_is_not_accessible_outside_class_1_because_it_has_a_private_identifier->code(),
    Diagnostics::Source_phase_imports_are_not_allowed_on_statements_that_compile_to_CommonJS_require_calls->code(),
    Diagnostics::Source_phase_imports_are_only_supported_when_the_module_option_is_set_to_esnext_nodenext_or_preserve
        ->code(),
    Diagnostics::Tagged_template_expressions_are_not_permitted_in_an_optional_chain->code(),
    Diagnostics::The_left_hand_side_of_a_for_of_statement_may_not_be_async->code(),
    Diagnostics::The_variable_declaration_of_a_for_in_statement_cannot_have_an_initializer->code(),
    Diagnostics::The_variable_declaration_of_a_for_of_statement_cannot_have_an_initializer->code(),
    Diagnostics::Trailing_comma_not_allowed->code(), Diagnostics::Variable_declaration_list_cannot_be_empty->code(),
    Diagnostics::X_0_and_1_operations_cannot_be_mixed_without_parentheses->code(), Diagnostics::X_0_expected->code(),
    Diagnostics::X_0_is_not_a_valid_meta_property_for_keyword_import_Did_you_mean_meta_defer_or_source->code(),
    Diagnostics::X_0_is_not_a_valid_meta_property_for_keyword_1_Did_you_mean_2->code(),
    Diagnostics::X_0_list_cannot_be_empty->code(), Diagnostics::X_0_modifier_already_seen->code(),
    Diagnostics::X_0_modifier_cannot_appear_on_a_constructor_declaration->code(),
    Diagnostics::X_0_modifier_cannot_appear_on_a_module_or_namespace_element->code(),
    Diagnostics::X_0_modifier_cannot_appear_on_a_parameter->code(),
    Diagnostics::X_0_modifier_cannot_appear_on_class_elements_of_this_kind->code(),
    Diagnostics::X_0_modifier_cannot_be_used_here->code(), Diagnostics::X_0_modifier_must_precede_1_modifier->code(),
    Diagnostics::X_0_declarations_can_only_be_declared_inside_a_block->code(),
    Diagnostics::X_0_declarations_must_be_initialized->code(), Diagnostics::X_extends_clause_already_seen->code(),
    Diagnostics::X_let_is_not_allowed_to_be_used_as_a_name_in_let_or_const_declarations->code(),
    Diagnostics::Class_constructor_may_not_be_a_generator->code(),
    Diagnostics::Class_constructor_may_not_be_an_accessor->code(),
    Diagnostics::X_await_expressions_are_only_allowed_within_async_functions_and_at_the_top_levels_of_modules->code(),
    Diagnostics::X_await_using_statements_are_only_allowed_within_async_functions_and_at_the_top_levels_of_modules
        ->code(),
    Diagnostics::Private_field_0_must_be_declared_in_an_enclosing_class->code(),
    Diagnostics::This_condition_will_always_return_0_since_JavaScript_compares_objects_by_reference_not_value->code()));

}
