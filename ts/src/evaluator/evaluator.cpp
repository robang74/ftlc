// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Evaluator {
Result new_result(Any value, bool is_syntactically_string, bool resolved_other_files, bool has_external_references) {
    return Result{.value = value,
                  .is_syntactically_string = is_syntactically_string,
                  .resolved_other_files = resolved_other_files,
                  .has_external_references = has_external_references};
}

static Any evaluate_numbers(Ast::Kind op, JsNum::Number left, JsNum::Number right) {
    switch (op) {
        case Ast::KindBarToken: return Any(JsNum::number_bitwise_or(left, right));
        case Ast::KindAmpersandToken: return Any(JsNum::number_bitwise_and(left, right));
        case Ast::KindGreaterThanGreaterThanToken: return Any(JsNum::number_signed_right_shift(left, right));
        case Ast::KindGreaterThanGreaterThanGreaterThanToken:
            return Any(JsNum::number_unsigned_right_shift(left, right));
        case Ast::KindLessThanLessThanToken: return Any(JsNum::number_left_shift(left, right));
        case Ast::KindCaretToken: return Any(JsNum::number_bitwise_xor(left, right));
        case Ast::KindAsteriskToken: return Any(left * right);
        case Ast::KindSlashToken: return Any(left / right);
        case Ast::KindPlusToken: return Any(left + right);
        case Ast::KindMinusToken: return Any(left - right);
        case Ast::KindPercentToken: return Any(JsNum::number_remainder(left, right));
        case Ast::KindAsteriskAsteriskToken: return Any(JsNum::number_exponentiate(left, right));
    }
    return nullptr;
}

Evaluator new_evaluator(Evaluator evaluate_entity, Ast::OuterExpressionKinds outer_expressions_to_skip) {
    Evaluator& evaluate = *create<Evaluator>();
    evaluate = own([=, &evaluate](Ast::Node* expr, Ast::Node* location) mutable -> Result {
        expr = Ast::skip_outer_expressions(expr, outer_expressions_to_skip | Ast::OEKParentheses);
        switch (expr->kind) {
            case Ast::KindPrefixUnaryExpression: {
                auto result = evaluate(expr->as_prefix_unary_expression()->operand, location);
                result.is_syntactically_string = false;
                auto [value, ok] = as_ok<JsNum::Number>(result.value);
                result.value = nullptr;
                if (ok) {
                    switch (expr->as_prefix_unary_expression()->operator_) {
                        case Ast::KindPlusToken: result.value = Any(value); break;
                        case Ast::KindMinusToken: result.value = Any(-value); break;
                        case Ast::KindTildeToken: result.value = Any(JsNum::number_bitwise_not(value)); break;
                    }
                }
                return result;
            }
            case Ast::KindBinaryExpression: {
                auto left = evaluate(expr->as_binary_expression()->left, location);
                auto right = evaluate(expr->as_binary_expression()->right, location);
                auto op = expr->as_binary_expression()->operator_token->kind;
                auto [left_number, left_is_number] = as_ok<JsNum::Number>(left.value);
                auto [right_number, right_is_number] = as_ok<JsNum::Number>(right.value);
                Any value{};
                if (left_is_number && right_is_number) value = evaluate_numbers(op, left_number, right_number);
                else if (op == Ast::KindPlusToken && (left_is_number || is<Str>(left.value))
                         && (right_is_number || is<Str>(right.value)))
                    value = Any(any_to_string(left.value) + any_to_string(right.value));
                return new_result(
                    value, (left.is_syntactically_string || right.is_syntactically_string) && op == Ast::KindPlusToken,
                    left.resolved_other_files || right.resolved_other_files,
                    left.has_external_references || right.has_external_references);
            }
            case Ast::KindStringLiteral:
            case Ast::KindNoSubstitutionTemplateLiteral: return new_result(Any(expr->text()), true, false, false);
            case Ast::KindTemplateExpression: return evaluate_template_expression(expr, location, evaluate);
            case Ast::KindNumericLiteral: return new_result(Any(JsNum::from_string(expr->text())), false, false, false);
            case Ast::KindIdentifier: return evaluate_entity(expr, location);
            case Ast::KindElementAccessExpression:
            case Ast::KindPropertyAccessExpression:
                if (Ast::is_entity_name_expression(expr->expression())) return evaluate_entity(expr, location);
                break;
        }
        return Result{};
    });
    return evaluate;
}

Result evaluate_template_expression(Ast::Node* expr, Ast::Node* location, Evaluator evaluate) {
    Strings::Builder sb{};
    sb.write_string(expr->as_template_expression()->head->text());
    bool resolved_other_files = false;
    bool has_external_references = false;
    for (auto span : expr->as_template_expression()->template_spans->nodes) {
        auto span_result = evaluate(span->expression(), location);
        if (span_result.value == nullptr) return new_result(nullptr, true, false, false);
        sb.write_string(any_to_string(span_result.value));
        sb.write_string(span->as_template_span()->literal->text());
        resolved_other_files |= span_result.resolved_other_files;
        has_external_references |= span_result.has_external_references;
    }
    return new_result(Any(sb.string()), true, resolved_other_files, has_external_references);
}

Str any_to_string(Any v) {
    if (is<Str>(v)) return as<Str>(v);
    if (is<JsNum::Number>(v)) return JsNum::number_string(as<JsNum::Number>(v));
    if (is<bool>(v)) return as<bool>(v) ? Str("true") : "false";
    if (is<JsNum::PseudoBigInt>(v)) return as<JsNum::PseudoBigInt>(v).string();
    panic(Str("Unhandled case in AnyToString"));
}

bool is_truthy(Any v) {
    if (is<Str>(v)) return len(as<Str>(v)) != 0;
    if (is<JsNum::Number>(v)) return as<JsNum::Number>(v) != 0 && !JsNum::number_is_na_n(as<JsNum::Number>(v));
    if (is<bool>(v)) return as<bool>(v);
    if (is<JsNum::PseudoBigInt>(v)) return as<JsNum::PseudoBigInt>(v) != JsNum::PseudoBigInt{};
    panic(Str("Unhandled case in IsTruthy"));
}

}
