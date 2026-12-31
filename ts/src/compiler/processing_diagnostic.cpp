// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Compiler {
Ast::Diagnostic* ProcessingDiagnostic::to_diagnostic(Program* program) {
    return message ? create_diagnostic_explaining_file(program) : explain_unknown_reference(program);
}

Ast::Diagnostic* ProcessingDiagnostic::explain_unknown_reference(Program* program) {
    auto loc = diagnostic_reason->get_referenced_location(program);
    if (diagnostic_reason->kind == file_include_kind_type_reference_directive)
        return loc->diagnostic_at(Diagnostics::Cannot_find_type_definition_file_for_0, Args(loc->ref->file_name));
    auto lib_name = TsPath::to_file_name_lower_case(loc->ref->file_name);
    auto unqualified_lib_name = Strings::trim_suffix(Strings::trim_prefix(lib_name, "lib."), ".d.ts");
    auto suggestion = Core::get_spelling_suggestion_for_strings(unqualified_lib_name, Slices::values(TsOptions::libs));
    return loc->diagnostic_at(suggestion != "" ? Diagnostics::Cannot_find_lib_definition_for_0_Did_you_mean_1
                                               : Diagnostics::Cannot_find_lib_definition_for_0,
                              Args(lib_name, suggestion));
}

Ast::Diagnostic* ProcessingDiagnostic::create_diagnostic_explaining_file(Program* program) {
    Slice<Ast::Diagnostic*> include_details{};
    Slice<Ast::Diagnostic*> related_info{};
    Slice<Ast::Diagnostic*> redirect_info{};
    FileIncludeReason* preferred_location{};
    Collections::Set<FileIncludeReason*> seen_reasons{};
    if (FileIncludeReason::is_referenced_file(diagnostic_reason)
        && !program->include_processor.get_reference_location(diagnostic_reason, program)->is_synthetic) {
        preferred_location = diagnostic_reason;
    }
    auto process_related_info = [&](FileIncludeReason* include_reason) {
        if (!preferred_location && FileIncludeReason::is_referenced_file(include_reason)
            && !program->include_processor.get_reference_location(include_reason, program)->is_synthetic) {
            preferred_location = include_reason;
        } else if (preferred_location != include_reason) {
            if (auto info = program->include_processor.get_related_info(include_reason, program))
                related_info.push(info);
        }
    };
    auto process_include = [&](FileIncludeReason* include_reason) {
        if (!seen_reasons.add_if_absent(include_reason)) return;
        include_details.push(include_reason->to_diagnostic(program, false, ""));
        process_related_info(include_reason);
    };
    if (file != "") {
        auto reasons = program->include_reasons(file);
        include_details = make_slice<Ast::Diagnostic*>(0, len(reasons));
        for (auto reason : reasons) process_include(reason);
        redirect_info = program->include_processor.explain_redirect_and_implied_format(
            program, file, [&](TsPath::RootedFilePath file_name) -> Str { return file_name.as_string(); });
    }
    if (diagnostic_reason) process_include(diagnostic_reason);
    Slice<Ast::Diagnostic*> chain{};
    if (include_details != nullptr && (!preferred_location || len(seen_reasons.m) != 1)) {
        auto file_reason = Ast::new_compiler_diagnostic(Diagnostics::The_file_is_in_the_program_because_Colon, nullptr);
        file_reason->set_message_chain(include_details);
        chain = slice_of<Ast::Diagnostic*>(file_reason);
    }
    if (redirect_info != nullptr) chain.push_all(redirect_info);
    Ast::Diagnostic* result{};
    auto message_args = Core::map<Str, Any>(args, [&](Str arg) -> Any { return Any(arg); });
    if (preferred_location)
        result = program->include_processor.get_reference_location(preferred_location, program)
                     ->diagnostic_at(message, message_args);
    if (!result) result = Ast::new_compiler_diagnostic(message, message_args);
    if (chain != nullptr) result->set_message_chain(chain);
    if (related_info != nullptr) result->set_related_info(related_info);
    return result;
}

}
