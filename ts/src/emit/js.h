// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

namespace Emit {
using Ast::Node, Ast::NodeList;

struct JavaScript : SourceEdits {
    Compiler::Program* program;
    Checker::Checker* c;
    Core::CompilerOptions* options;
    Core::ScriptTarget target;
    bool is_module, is_commonjs, is_js;
    bool has_require;
    bool defines_fields;
    bool keeps_fields;
    Node* unsupported = nullptr;
    const char* reason = nullptr;
    JavaScript(Compiler::Program* program, Checker::Checker* c, Ast::SourceFile* file);
    bool write(Output& out);
    void refuse(Node* n, const char* why) {
        if (!unsupported) unsupported = n, reason = why;
    }
    static Slice<Node*> declarations_of(Node* list) {
        return list->as_variable_declaration_list()->declarations->nodes;
    }
    static Str name_of(Node* declaration) {
        return declaration->name() ? declaration->name()->text() : Str("default_1");
    }
    struct Scope {
        int at = 0;
        Slice<Str> names;
        Slice<Pieces> bindings;
    };
    Scope file_scope, *scope = &file_scope;
    Collections::Set<Node*> used;
    HashMap<Str, Node*> imports = make_map<Str, Node*>();
    HashMap<Node*, Str> places = make_map<Node*, Str>();
    HashMap<Str, Slice<Str>> exports =
        make_map<Str, Slice<Str>>();
    HashMap<Node*, Str> prefixes =
        make_map<Node*, Str>();
    Slice<Node*> containers;
    P<Ast::Symbol> decorated{};
    Str decorated_class, decorated_name;
    Str this_name;
    Str variable();
    Str own(Str name) { return is_named(name) ? unique(name) : name; }
    void keep_imports(Node* erased);
    Pieces declarations(const Scope& s);
    template <class F> void in_scope(int at, const F& body, Slice<Pieces> bindings = nullptr) {
        Scope inner{at, nullptr, bindings};
        auto* outer = std::exchange(scope, &inner);
        body();
        scope = outer;
        if (auto all = declarations(inner); len(all)) after(at, all);
    }
    Ast::Symbol* find(Str name, Node* place) {
        constexpr auto value = Ast::SymbolFlagsValue | Ast::SymbolFlagsExportValue | Ast::SymbolFlagsAlias;
        return c->resolve_name(place, name, value, nullptr, false, false);
    }
    Str rename(Str name, Ast::Symbol* symbol, Node* place);
    bool is_indirect = false;
    Str rename(Node* id) {
        return may_be_renamed(id->text()) ? rename(id->text(), c->get_resolved_symbol(id), id) : Str();
    }
    bool may_be_renamed(Str name) {
        return imports.has(name) || len(containers) || exports.has(name) || decorated && name == decorated_class;
    }
    void reference(Node* id, bool is_called = false);
    Str entity(Node* name, Node* place);
    Str current(Str name, Node* place);
    Str prefix_of(Node* container);
    Str in_container(Str name) { return prefix_of(containers[len(containers) - 1]) + "." + name; }
    bool is_value(Node* alias);
    bool imports_value(Node* declaration);
    bool is_erased(Node* n);
    void visit(Node* n);
    void visit_children(Node* n);
    void visit_all(NodeList* list) {
        if (list)
            for (auto n : list->nodes) visit(n);
    }
    void visit_name(Node* name);
    void visit_statements(NodeList* list);
    void visit_modifiers(Node* n, u32 keep = ~0u);
    void visit_function(Node* n);
    Slice<Pieces> visit_parameters(NodeList* list);
    void visit_body(Node* body, Slice<Pieces> bindings = nullptr);
    void erase_types(NodeList* list);
    void visit_call(Node* n);
    void visit_callee(Node* n);
    void visit_optional(Node* n);
    void visit_object(Node* n);
    void visit_assignment(Node* n);
    void visit_update(Node* n);
    bool has_rest(Node* name) {
        if (!Ast::is_object_binding_pattern(name) || target >= Core::ScriptTargetES2018 || !len(name->elements()))
            return false;
        auto last = name->elements()[len(name->elements()) - 1];
        return last->as_binding_element()->dot_dot_dot_token && Ast::is_identifier(last->name());
    }
    Pieces without_rest(Node* pattern, Str value);
    struct Awaiter {
        Str arguments, super;
        Slice<Str> used;
    };
    Awaiter* awaiter = nullptr;
    bool is_awaited = false;
    Pieces open_awaiter(Node* n);
    bool stands_alone(Node* n);
    Str held(Node* n);
    Str reserve(Node* n);
    HashMap<Node*, Str> reserved = make_map<Node*, Str>();
    Str constant(Node* n);
    Ast::Symbol* resolved(Node* n);
    void visit_enum(Node* n);
    void visit_namespace(Node* n);
    Str open_container(Node* n);
    Str close_container(Node* n);
    void visit_variables(Node* n);
    bool is_exported(Node* n);
    Str environment;
    void open_using(NodeList* list);
    void visit_using(Node* list);
    Tup2<Str, Str> using_around(bool is_async);
    Str resource(Node* list, Str value) {
        return helper("__addDisposableResource") + "(" + environment + ", " + value
            + (list->flags & Ast::NodeFlagsConst ? Str(", true)") : Str(", false)"));
    }
    void find_names();
    void visit_export(Node* n);
    void visit_export_assignment(Node* n);
    void export_after(Node* n, Slice<Str> names);
    Str exports_of(Str local, Str value);
    static Str assign_to(Slice<Str> names, Str value);
    Slice<Str> exported_as(Node* id);
    void finish_imports(Slice<Node*> statements);
    void finish_import(Node* n);
    void finish_import_equals(Node* n);
    Slice<Str> exported_values, exported_functions;
    Str getter(Str name, Str value);
    Pieces specifier(Node* n);
    Str module_name(Node* specifier);
    Pieces required(Node* specifier, bool has_star, bool has_default);
    int top();
    Str start();
    bool has_strict = false, needs_require = false;
    Str require_variable;
    Str require_name() { return require_variable == "" ? require_variable = own("__require") : require_variable; }
    Pieces exported;
    bool is_still_module = false;
    struct Class;
    void visit_class(Node* n);
    struct Private {
        char kind;
        bool is_static;
        Str state, value, setter;
    };
    Slice<HashMap<Str, Private>> privates;
    bool loses_super = false;
    const Private* private_of(Node* name);
    bool is_lost_private(Node* n) {
        return target < Core::ScriptTargetES2022 && Ast::is_property_access_expression(n)
            && Ast::is_private_identifier(n->name());
    }
    void declare_privates(Class& k, Str name);
    void visit_private_function(Class& k, Node* m);
    Pieces private_get(Node* name, Pieces object);
    Pieces private_set(Node* name, Pieces object, Pieces value);
    bool change_private(Node* n, Node* target, Ast::Kind op, Node* right);
    void visit_property(Class& k, Node* m);
    void evaluate_keys(Class& k, Node* name);
    void visit_constructor(Class& k, Node* m);
    Pieces member_decorators(Node* m, Class& k);
    Pieces decorate_call(Slice<Node*> decorators, Node* parameters, Str head, Str tail, Class& k);
    Slice<Str> metadata(Node* m, Node* parameters, Node* place);
    Node *metadata_place = nullptr,
         *metadata_import = nullptr;
    Str metadata_type(Node* type, Node* place);
    Str big_int() {
        return target < Core::ScriptTargetES2020 ? Str("typeof BigInt === \"function\" ? BigInt : Object")
                                                 : Str("BigInt");
    }
    Str runtime_type(Node* type);
    Str runtime_types(Slice<Node*> types, bool is_intersection);
    Str runtime_reference(Node* name);
    Tup2<Str, Str> guarded(Node* name);
    Str jsx_file;
    HashMap<Str, Str> jsx_names =
        make_map<Str, Str>();
    HashMap<Str, Str> jsx_functions = make_map<Str, Str>(),
                      jsx_modules =
                          make_map<Str, Str>();
    void visit_jsx(Node* n);
    Str jsx_function(Str name);
    Pieces jsx_attributes(Slice<Node*> attributes, Pieces children, bool is_classic);
    Pieces jsx_value(Node* n);
    Str react(Node* place);
    Str jsx_tag(Node* tag);
    Collections::Set<Str> helpers;
    Str helper(Str name);
};

}
