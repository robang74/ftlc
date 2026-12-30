// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant

//@section meta
namespace std {
namespace meta {
using info = unsigned long;

struct access_context {
  info scope{};
  info designating_class{};
  consteval access_context() {}
  consteval access_context(info s, info d) : scope(s), designating_class(d) {}
  static consteval access_context unchecked() { return {}; }
  static consteval access_context current() { return {}; }
  static consteval access_context unprivileged() { return {}; }
};

struct data_member_options {
  string_view name{};
  int alignment = 0;
  int bit_width = 0;
  bool no_unique_address = false;
};

struct member_offset {
  unsigned long bytes;
};

struct source_location {
  const char* __file = "";
  unsigned long __line = 0;
  unsigned long __column = 0;
  consteval string_view file_name() const { return string_view(__file); }
  consteval unsigned long line() const { return __line; }
  consteval unsigned long column() const { return __column; }
};

consteval unsigned long __ftl_meta_offset_bytes(info r) { return 0; }

consteval const char* __ftl_meta_define_static_string(const char* p, unsigned long n) { return ""; }
consteval info __ftl_meta_type_of(info r) { return 0; }
consteval info __ftl_meta_remove_const(info r) { return 0; }
consteval info __ftl_meta_remove_cvref(info r) { return 0; }
consteval bool __ftl_meta_is_same_type(info a, info b) { return false; }
consteval bool __ftl_meta_is_structural_type(info r) { return false; }
consteval bool __ftl_meta_is_class_type(info r) { return false; }
consteval bool __ftl_meta_is_lvalue_reference_type(info r) { return false; }
consteval bool __ftl_meta_is_type(info r) { return false; }
consteval bool __ftl_meta_is_function(info r) { return false; }
consteval bool __ftl_meta_has_identifier(info r) { return false; }
consteval bool __ftl_meta_is_static_member(info r) { return false; }
consteval bool __ftl_meta_is_integral_type(info r) { return false; }
consteval bool __ftl_meta_is_floating_point_type(info r) { return false; }
consteval info __ftl_meta_dealias(info r) { return 0; }
consteval info __ftl_meta_template_of(info r) { return 0; }
consteval bool __ftl_meta_has_template_arguments(info r) { return false; }
consteval info __ftl_meta_return_type_of(info r) { return 0; }
consteval unsigned long __ftl_meta_template_arg_count(info r) { return 0; }
consteval info __ftl_meta_template_arg_at(info r, unsigned long i) { return 0; }
template <class T> consteval info __ftl_meta_reflect_constant_impl(T r) { return 0; }
consteval info __ftl_meta_substitute_impl(info tmpl, info* xs, unsigned long n) { return 0; }
consteval info __ftl_meta_data_member_spec(info type, data_member_options options) { return 0; }
consteval void __ftl_meta_define_aggregate(info type, info* specs, unsigned long n) {}
consteval unsigned long __ftl_meta_base_count(info r, access_context c) { return 0; }
consteval info __ftl_meta_base_at(info r, unsigned long i, access_context c) { return 0; }
consteval unsigned long __ftl_meta_typed_annotation_count(info r, info t) { return 0; }
consteval info __ftl_meta_typed_annotation_at(info r, info t, unsigned long i) { return 0; }
consteval const char* __ftl_meta_display_string(info r) { return ""; }
consteval unsigned long __ftl_meta_display_string_len(info r) { return 0; }
consteval const char* __ftl_meta_source_file(info r) { return ""; }
consteval unsigned long __ftl_meta_source_line(info r) { return 0; }
consteval unsigned long __ftl_meta_source_column(info r) { return 0; }
consteval unsigned long __ftl_meta_member_count(info r, access_context c) { return 0; }
consteval info __ftl_meta_member_at(info r, unsigned long i, access_context c) { return 0; }
consteval unsigned long __ftl_meta_members_count(info r, access_context c) { return 0; }
consteval info __ftl_meta_members_at(info r, unsigned long i, access_context c) { return 0; }
consteval unsigned long __ftl_meta_parameter_count(info r) { return 0; }
consteval info __ftl_meta_parameter_at(info r, unsigned long i) { return 0; }
consteval unsigned long __ftl_meta_enumerator_count(info r) { return 0; }
consteval info __ftl_meta_enumerator_at(info r, unsigned long i) { return 0; }
consteval unsigned long __ftl_meta_annotation_count(info r) { return 0; }
consteval info __ftl_meta_annotation_at(info r, unsigned long i) { return 0; }
consteval const char* __ftl_meta_identifier(info r) { return ""; }
consteval unsigned long __ftl_meta_identifier_len(info r) { return 0; }
consteval info __ftl_meta_remove_cv(info r) { return 0; }
consteval info __ftl_meta_remove_extent(info r) { return 0; }
consteval unsigned long __ftl_meta_extent(info r) { return 0; }
consteval info __ftl_meta_add_const(info r) { return 0; }
consteval info __ftl_meta_add_pointer(info r) { return 0; }
consteval info __ftl_meta_add_lvalue_reference(info r) { return 0; }
consteval bool __ftl_meta_is_array_type(info r) { return false; }
consteval bool __ftl_meta_is_const_type(info r) { return false; }
consteval bool __ftl_meta_is_volatile_type(info r) { return false; }
consteval bool __ftl_meta_is_reference_type(info r) { return false; }
consteval bool __ftl_meta_is_enum_type(info r) { return false; }
consteval bool __ftl_meta_is_union_type(info r) { return false; }
consteval bool __ftl_meta_is_nonstatic_data_member(info r) { return false; }
consteval bool __ftl_meta_is_bit_field(info r) { return false; }
consteval bool __ftl_meta_is_public(info r) { return false; }
consteval unsigned long __ftl_meta_size_of(info r) { return 0; }
consteval unsigned long __ftl_meta_alignment_of(info r) { return 0; }
consteval bool __ftl_meta_is_pointer_type(info r) { return false; }
consteval bool __ftl_meta_is_rvalue_reference_type(info r) { return false; }
consteval bool __ftl_meta_is_signed_type(info r) { return false; }
consteval bool __ftl_meta_is_unsigned_type(info r) { return false; }
consteval bool __ftl_meta_is_complete_type(info r) { return false; }
consteval bool __ftl_meta_is_namespace(info r) { return false; }
consteval bool __ftl_meta_is_scope(info r) { return false; }
consteval bool __ftl_meta_is_template(info r) { return false; }


consteval info type_of(info r) { return __ftl_meta_type_of(r); }
consteval info remove_const(info r) { return __ftl_meta_remove_const(r); }
consteval info remove_cv(info r) { return __ftl_meta_remove_cv(r); }
consteval info remove_extent(info r) { return __ftl_meta_remove_extent(r); }
consteval info add_const(info r) { return __ftl_meta_add_const(r); }
consteval info add_pointer(info r) { return __ftl_meta_add_pointer(r); }
consteval info add_lvalue_reference(info r) { return __ftl_meta_add_lvalue_reference(r); }
consteval info remove_cvref(info r) { return __ftl_meta_remove_cvref(r); }
consteval bool is_same_type(info a, info b) { return __ftl_meta_is_same_type(a, b); }
consteval bool is_structural_type(info r) { return __ftl_meta_is_structural_type(r); }
consteval bool is_class_type(info r) { return __ftl_meta_is_class_type(r); }
consteval bool is_lvalue_reference_type(info r) { return __ftl_meta_is_lvalue_reference_type(r); }
consteval bool is_type(info r) { return __ftl_meta_is_type(r); }
consteval bool is_function(info r) { return __ftl_meta_is_function(r); }
consteval bool has_identifier(info r) { return __ftl_meta_has_identifier(r); }
consteval bool is_static_member(info r) { return __ftl_meta_is_static_member(r); }
consteval bool is_integral_type(info r) { return __ftl_meta_is_integral_type(r); }
consteval bool is_floating_point_type(info r) { return __ftl_meta_is_floating_point_type(r); }
consteval info dealias(info r) { return __ftl_meta_dealias(r); }
consteval info template_of(info r) { return __ftl_meta_template_of(r); }
consteval bool has_template_arguments(info r) { return __ftl_meta_has_template_arguments(r); }
consteval info return_type_of(info r) { return __ftl_meta_return_type_of(r); }
consteval vector<info> template_arguments_of(info r) {
  vector<info> v;
  auto n = __ftl_meta_template_arg_count(r);
  for (unsigned long i = 0; i < n; ++i) v.push_back(__ftl_meta_template_arg_at(r, i));
  return v;
}

consteval unsigned long extent(info r) { return __ftl_meta_extent(r); }
consteval bool is_array_type(info r) { return __ftl_meta_is_array_type(r); }
consteval bool is_const_type(info r) { return __ftl_meta_is_const_type(r); }
consteval bool is_volatile_type(info r) { return __ftl_meta_is_volatile_type(r); }
consteval bool is_reference_type(info r) { return __ftl_meta_is_reference_type(r); }
consteval bool is_enum_type(info r) { return __ftl_meta_is_enum_type(r); }
consteval bool is_union_type(info r) { return __ftl_meta_is_union_type(r); }
consteval bool is_nonstatic_data_member(info r) { return __ftl_meta_is_nonstatic_data_member(r); }
consteval bool is_bit_field(info r) { return __ftl_meta_is_bit_field(r); }
consteval bool is_public(info r) { return __ftl_meta_is_public(r); }
consteval unsigned long size_of(info r) { return __ftl_meta_size_of(r); }
consteval unsigned long alignment_of(info r) { return __ftl_meta_alignment_of(r); }
consteval bool is_pointer_type(info r) { return __ftl_meta_is_pointer_type(r); }
consteval bool is_rvalue_reference_type(info r) { return __ftl_meta_is_rvalue_reference_type(r); }
consteval bool is_signed_type(info r) { return __ftl_meta_is_signed_type(r); }
consteval bool is_unsigned_type(info r) { return __ftl_meta_is_unsigned_type(r); }
consteval bool is_complete_type(info r) { return __ftl_meta_is_complete_type(r); }
consteval bool is_namespace(info r) { return __ftl_meta_is_namespace(r); }
consteval bool is_scope(info r) { return __ftl_meta_is_scope(r); }
consteval bool is_template(info r) { return __ftl_meta_is_template(r); }

consteval vector<info> nonstatic_data_members_of(info r, access_context c) {
  vector<info> v;
  auto n = __ftl_meta_member_count(r, c);
  for (unsigned long i = 0; i < n; ++i) v.push_back(__ftl_meta_member_at(r, i, c));
  return v;
}
consteval vector<info> members_of(info r, access_context c) {
  vector<info> v;
  auto n = __ftl_meta_members_count(r, c);
  for (unsigned long i = 0; i < n; ++i) v.push_back(__ftl_meta_members_at(r, i, c));
  return v;
}
consteval vector<info> parameters_of(info r) {
  vector<info> v;
  auto n = __ftl_meta_parameter_count(r);
  for (unsigned long i = 0; i < n; ++i) v.push_back(__ftl_meta_parameter_at(r, i));
  return v;
}
consteval vector<info> enumerators_of(info r) {
  vector<info> v;
  auto n = __ftl_meta_enumerator_count(r);
  for (unsigned long i = 0; i < n; ++i) v.push_back(__ftl_meta_enumerator_at(r, i));
  return v;
}
consteval vector<info> annotations_of(info r) {
  vector<info> v;
  auto n = __ftl_meta_annotation_count(r);
  for (unsigned long i = 0; i < n; ++i) v.push_back(__ftl_meta_annotation_at(r, i));
  return v;
}
consteval string_view identifier_of(info r) {
  return string_view(__ftl_meta_identifier(r), __ftl_meta_identifier_len(r));
}
template <class T> consteval T __ftl_meta_extract(info r) { return T{}; }
template <class T> consteval T extract(info r) { return __ftl_meta_extract<T>(r); }

template <class R> consteval info __ftl_meta_substitute_range(info tmpl, const R& xs) {
  info a[128] = {};
  unsigned long n = 0;
  for (const auto& x : xs) { if (n < 128) a[n] = x; ++n; }
  return __ftl_meta_substitute_impl(tmpl, a, n);
}
consteval info substitute(info tmpl, std::initializer_list<info> xs) {
  return __ftl_meta_substitute_range(tmpl, xs);
}
template <class R> consteval info substitute(info tmpl, const R& xs) {
  return __ftl_meta_substitute_range(tmpl, xs);
}
template <class T> consteval info reflect_constant(T value) { return __ftl_meta_reflect_constant_impl(value); }
template <class T> consteval info reflect_object(T& value) { return __ftl_meta_reflect_constant_impl(value); }
template <class T> consteval info reflect_constant_string(T value) { return __ftl_meta_reflect_constant_impl(value); }
template <class T> consteval info reflect_constant_array(T value) { return __ftl_meta_reflect_constant_impl(value); }
consteval info object_of(info r) { return 0; }
consteval info data_member_spec(info type, data_member_options options = {}) {
  return __ftl_meta_data_member_spec(type, options);
}
template <class R> consteval void define_aggregate(info type, const R& specs) {
  info a[256] = {};
  unsigned long n = 0;
  for (const auto& x : specs) { if (n < 256) a[n] = x; ++n; }
  __ftl_meta_define_aggregate(type, a, n);
}
consteval vector<info> bases_of(info r, access_context c) {
  vector<info> v;
  auto n = __ftl_meta_base_count(r, c);
  for (unsigned long i = 0; i < n; ++i) v.push_back(__ftl_meta_base_at(r, i, c));
  return v;
}
consteval vector<info> annotations_of_with_type(info r, info t) {
  vector<info> v;
  auto n = __ftl_meta_typed_annotation_count(r, t);
  for (unsigned long i = 0; i < n; ++i) v.push_back(__ftl_meta_typed_annotation_at(r, t, i));
  return v;
}
consteval string_view display_string_of(info r) {
  return string_view(__ftl_meta_display_string(r), __ftl_meta_display_string_len(r));
}
consteval member_offset offset_of(info r) { return member_offset{__ftl_meta_offset_bytes(r)}; }
consteval source_location source_location_of(info r) {
  return source_location{__ftl_meta_source_file(r), __ftl_meta_source_line(r), __ftl_meta_source_column(r)};
}
} // namespace meta

template <class R> consteval meta::info define_static_array(R&& r) { return 0; }
consteval const char* define_static_string(string_view s) {
  return meta::__ftl_meta_define_static_string(s.data(), s.size());
}
template <class C, unsigned long N> consteval const char* define_static_string(const C (&r)[N]) {
  return meta::__ftl_meta_define_static_string((const char*)&r[0], N);
}
template <class R> consteval const char* define_static_string(R&& r) {
  return meta::__ftl_meta_define_static_string((const char*)r.data(), (unsigned long)r.size());
}
template <class T> consteval const T* define_static_object(T&& v) { return &v; }
} // namespace std
