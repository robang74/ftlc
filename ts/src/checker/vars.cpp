// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
Atomic::Uint32 next_checker_id{};
CacheHashKey signature_key_erased = CacheHashKey(Xxh3::hash_string128("-"));
CacheHashKey signature_key_base = CacheHashKey(Xxh3::hash_string128("#"));
CacheHashKey signature_key_inner = CacheHashKey(Xxh3::hash_string128("<"));
CacheHashKey signature_key_outer = CacheHashKey(Xxh3::hash_string128(">"));
HashMap<Str, IntrinsicTypeKind> intrinsic_type_kinds =
    map_of<Str, IntrinsicTypeKind>({{"Uppercase", IntrinsicTypeKindUppercase},
                                    {"Lowercase", IntrinsicTypeKindLowercase},
                                    {"Capitalize", IntrinsicTypeKindCapitalize},
                                    {"Uncapitalize", IntrinsicTypeKindUncapitalize},
                                    {"NoInfer", IntrinsicTypeKindNoInfer}});
Func<HashMap<Str, Ast::Symbol*>()> primitive_type_alias_suggestions =
    Sync_::once_value<HashMap<Str, Ast::Symbol*>>(own([]() mutable -> HashMap<Str, Ast::Symbol*> {
        auto result = make_map<Str, Ast::Symbol*>(6);
        for (auto [primitive, builtin] : {Tup2<Str, Str>{"string", "String"},
                                          {"number", "Number"},
                                          {"boolean", "Boolean"},
                                          {"object", "Object"},
                                          {"bigint", "BigInt"},
                                          {"symbol", "Symbol"}}) {
            auto sym = Ast::new_symbol();
            sym->set_flags(Ast::SymbolFlagsTypeAlias | Ast::SymbolFlagsTransient);
            sym->set_name(primitive);
            result.set(builtin, sym);
        }
        return result;
    }));
HashMap<Str, TypeFacts> typeof_ne_facts = map_of<Str, TypeFacts>({{"string", TypeFactsTypeofNEString},
                                                                  {"number", TypeFactsTypeofNENumber},
                                                                  {"bigint", TypeFactsTypeofNEBigInt},
                                                                  {"boolean", TypeFactsTypeofNEBoolean},
                                                                  {"symbol", TypeFactsTypeofNESymbol},
                                                                  {"undefined", TypeFactsNEUndefined},
                                                                  {"object", TypeFactsTypeofNEObject},
                                                                  {"function", TypeFactsTypeofNEFunction}});
CacheHashKey non_dotted_name_cache_key = CacheHashKey(Xxh3::hash_string128("?"));
Anon3 jsx_names = Anon3{.jsx = "JSX",
                        .intrinsic_elements = "IntrinsicElements",
                        .element_class = "ElementClass",
                        .element_attributes_property_name_container = "ElementAttributesProperty",
                        .element_children_attribute_name_container = "ElementChildrenAttribute",
                        .element = "Element",
                        .element_type = "ElementType",
                        .intrinsic_attributes = "IntrinsicAttributes",
                        .intrinsic_class_attributes = "IntrinsicClassAttributes",
                        .library_managed_attributes = "LibraryManagedAttributes"};
Anon4 react_names = Anon4{.fragment = "Fragment"};
LanguageFeatureMinimumTargetMap language_feature_minimum_target =
    LanguageFeatureMinimumTargetMap{.async_functions = Core::ScriptTargetES2017,
                                    .for_await_of = Core::ScriptTargetES2018,
                                    .async_generators = Core::ScriptTargetES2018,
                                    .object_spread_rest = Core::ScriptTargetES2018,
                                    .private_names_and_class_static_blocks = Core::ScriptTargetES2022,
                                    .using_and_await_using = Core::ScriptTargetESNext,
                                    .class_and_class_element_decorators = Core::ScriptTargetESNext};
static HashMap<Str, Slice<FeatureMapEntry>> make_feature_map() {
    auto since = [](Str lib, std::initializer_list<Str> props) {
        FeatureMapEntry entry{.lib = lib};
        for (auto prop : props) entry.props.push(prop);
        return entry;
    };
    auto arrays2023 = since("es2023", {"findLastIndex", "findLast", "toReversed", "toSorted", "toSpliced", "with"});
    auto result = make_map<Str, Slice<FeatureMapEntry>>();
    auto add = [&](Str type, auto... entries) { result.set(type, slice_of<FeatureMapEntry>(entries...)); };
    add("Array", since("es2015", {"find", "findIndex", "fill", "copyWithin", "entries", "keys", "values"}),
        since("es2016", {"includes"}), since("es2019", {"flat", "flatMap"}), since("es2022", {"at"}), arrays2023);
    add("Iterator", since("es2015", {}));
    add("IteratorConstructor", since("es2026", {"concat"}));
    add("RawJSON", since("es2026", {}));
    add("JSON", since("es2026", {"isRawJSON", "rawJSON"}));
    add("AsyncIterator", since("es2015", {}));
    add("ArrayBuffer",
        since("es2024", {"maxByteLength", "resizable", "resize", "detached", "transfer", "transferToFixedLength"}));
    add("Atomics",
        since("es2017",
              {"add", "and", "compareExchange", "exchange", "isLockFree", "load", "or", "store", "sub", "wait",
               "notify", "xor"}),
        since("es2024", {"waitAsync"}));
    add("SharedArrayBuffer", since("es2017", {"byteLength", "slice"}),
        since("es2024", {"growable", "maxByteLength", "grow"}));
    add("AsyncIterable", since("es2018", {}));
    add("AsyncIterableIterator", since("es2018", {}));
    add("AsyncGenerator", since("es2018", {}));
    add("AsyncGeneratorFunction", since("es2018", {}));
    add("RegExp", since("es2015", {"flags", "sticky", "unicode"}), since("es2018", {"dotAll"}),
        since("es2024", {"unicodeSets"}));
    add("RegExpConstructor", since("es2025", {"escape"}));
    add("Reflect",
        since("es2015",
              {"apply", "construct", "defineProperty", "deleteProperty", "get", "getOwnPropertyDescriptor",
               "getPrototypeOf", "has", "isExtensible", "ownKeys", "preventExtensions", "set", "setPrototypeOf"}));
    add("ArrayConstructor", since("es2015", {"from", "of"}), since("es2026", {"fromAsync"}));
    add("ObjectConstructor", since("es2015", {"assign", "getOwnPropertySymbols", "keys", "is", "setPrototypeOf"}),
        since("es2017", {"values", "entries", "getOwnPropertyDescriptors"}), since("es2019", {"fromEntries"}),
        since("es2022", {"hasOwn"}), since("es2024", {"groupBy"}));
    add("NumberConstructor",
        since("es2015", {"isFinite", "isInteger", "isNaN", "isSafeInteger", "parseFloat", "parseInt"}));
    add("Math",
        since("es2015",
              {"clz32", "imul", "sign", "log10", "log2", "log1p", "expm1", "cosh", "sinh", "tanh", "acosh", "asinh",
               "atanh", "hypot", "trunc", "fround", "cbrt"}),
        since("es2025", {"f16round"}), since("es2026", {"sumPrecise"}));
    add("Map", since("es2015", {"entries", "keys", "values"}), since("es2026", {"getOrInsert", "getOrInsertComputed"}));
    add("MapConstructor", since("es2024", {"groupBy"}));
    add("Set", since("es2015", {"entries", "keys", "values"}),
        since("es2025",
              {"union", "intersection", "difference", "symmetricDifference", "isSubsetOf", "isSupersetOf",
               "isDisjointFrom"}));
    add("PromiseConstructor", since("es2015", {"all", "race", "reject", "resolve"}), since("es2020", {"allSettled"}),
        since("es2021", {"any"}), since("es2024", {"withResolvers"}), since("es2025", {"try"}));
    add("Symbol", since("es2015", {"for", "keyFor"}), since("es2019", {"description"}));
    add("WeakMap", since("es2015", {}), since("es2026", {"getOrInsert", "getOrInsertComputed"}));
    add("WeakSet", since("es2015", {}));
    add("String",
        since("es2015",
              {"codePointAt", "includes", "endsWith", "normalize", "repeat", "startsWith", "anchor", "big", "blink",
               "bold", "fixed", "fontcolor", "fontsize", "italics", "link", "small", "strike", "sub", "sup"}),
        since("es2017", {"padStart", "padEnd"}), since("es2019", {"trimStart", "trimEnd", "trimLeft", "trimRight"}),
        since("es2020", {"matchAll"}), since("es2021", {"replaceAll"}), since("es2022", {"at"}),
        since("es2024", {"isWellFormed", "toWellFormed"}));
    add("StringConstructor", since("es2015", {"fromCodePoint", "raw"}));
    add("DateTimeFormat", since("es2017", {"formatToParts"}));
    add("Promise", since("es2015", {}), since("es2018", {"finally"}));
    add("RegExpMatchArray", since("es2018", {"groups"}));
    add("RegExpExecArray", since("es2018", {"groups"}));
    add("Intl", since("es2018", {"PluralRules"}), since("es2020", {"RelativeTimeFormat", "Locale", "DisplayNames"}),
        since("es2021", {"ListFormat", "DateTimeFormat"}), since("es2022", {"Segmenter"}),
        since("es2025", {"DurationFormat"}));
    add("NumberFormat", since("es2018", {"formatToParts"}));
    add("SymbolConstructor", since("es2020", {"matchAll"}), since("esnext", {"metadata", "dispose", "asyncDispose"}));
    add("DataView", since("es2020", {"setBigInt64", "setBigUint64", "getBigInt64", "getBigUint64"}),
        since("es2025", {"setFloat16", "getFloat16"}));
    add("BigInt", since("es2020", {}));
    add("RelativeTimeFormat", since("es2020", {"format", "formatToParts", "resolvedOptions"}));
    for (auto type : std::initializer_list<Str>{"Int8Array", "Uint8ClampedArray", "Int16Array", "Uint16Array",
                                                "Int32Array", "Uint32Array", "Float32Array", "Float64Array"})
        add(type, since("es2022", {"at"}), arrays2023);
    add("Uint8Array", since("es2022", {"at"}), arrays2023,
        since("es2026", {"toBase64", "setFromBase64", "toHex", "setFromHex"}));
    add("Float16Array", since("es2025", {}));
    add("BigInt64Array", since("es2020", {}), since("es2022", {"at"}), arrays2023);
    add("BigUint64Array", since("es2020", {}), since("es2022", {"at"}), arrays2023);
    add("Error", since("es2022", {"cause"}));
    add("ErrorConstructor", since("es2026", {"isError"}));
    add("Uint8ArrayConstructor", since("es2026", {"fromBase64", "fromHex"}));
    add("DisposableStack", since("esnext", {}));
    add("AsyncDisposableStack", since("esnext", {}));
    add("Date", since("esnext", {"toTemporalInstant"}));
    return result;
}

Func<HashMap<Str, Slice<FeatureMapEntry>>()> get_feature_map =
    Sync_::once_value<HashMap<Str, Slice<FeatureMapEntry>>>(make_feature_map);

}
