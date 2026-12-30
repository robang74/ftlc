// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include "plugin/plugin.h"

namespace Ftl::Plugins::Interp {
using Ftl::Plugin::LiteralIn;
using Ftl::Plugin::Out;

String escape_literal(StringView text) {
    String out;
    for (char c : text) {
        if (c == '{') out += "{{";
        else if (c == '}') out += "}}";
        else out += c;
    }
    return out;
}

void literal(const LiteralIn& in, Out& out) {
    String format;
    Vec<String> args;
    for (const LiteralIn::Part& p : in.parts) {
        String part(in.part(p));
        if (!p.hole) {
            format += escape_literal(part);
            continue;
        }
        if (part.empty()) {
            out.error(p.begin, "empty interpolation expression");
            return;
        }
        format += "{}";
        args.push_back(std::move(part));
    }
    String serializer;
    if (in.args.empty()) {
        serializer = "std::format";
    } else {
        String spec(in.args);
        bool callable = spec.ends_with("::format") || spec.contains("(");
        serializer = callable ? spec : spec + "::format";
    }
    String code = serializer + "(" + Ftl::Plugin::cxx_string(format);
    for (const String& a : args) code += ", (" + a + ")";
    code += ")";
    out.code(code, 0);
}
}

FTLC_PLUGIN({.name = "interp", .literals = {"interp"}, .holes = Ftl::Plugin::Holes::Dollar,
             .literal = Ftl::Plugins::Interp::literal, .support_headers = {"format", "string"}});
