#pragma once
#ifndef INJAMM_CODEGEN_NS_67656E657261746564_FN_72656E6465723133_HPP
#define INJAMM_CODEGEN_NS_67656E657261746564_FN_72656E6465723133_HPP
/**
 * @file render.hpp
 * @brief injamm_codegen によって自動生成されたレンダリング関数
 */

#include <expected>
#include <iterator>
#include <string>
#include <type_traits>
#include <vector>

#include <injamm/types.hpp>
#if !defined(INJAMM_CODEGEN_NO_GLAZE) && __has_include(<glaze/glaze.hpp>)
#include <glaze/glaze.hpp>
#ifndef INJAMM_CODEGEN_HAS_GLAZE
#define INJAMM_CODEGEN_HAS_GLAZE 1
#endif
#else
#ifndef INJAMM_CODEGEN_HAS_GLAZE
#define INJAMM_CODEGEN_HAS_GLAZE 0
#endif
#endif
#include <injamm/escape.hpp>
#include <injamm/codegen_helpers.hpp>

namespace generated {

namespace cgns_render13 {
struct control_slot {
  bool break_requested = false;
  bool continue_requested = false;
  bool failed = false;             /**< 本体内でエラーが発生した（ルートまで伝播する） */
  injamm::error_ctx error{};       /**< 伝播するエラー */
};
/**
 * @brief コンテナ要素を VM セクションの現在値へ変換する
 * @details VM は map 系コンテナのセクションで mapped value を現在値とするため、
 *          map 由来（key_type/mapped_type 持ち）のコンテナだけ second を参照する。
 *          vector<pair<...>> の要素は pair のまま渡す（VM も走査しない）。
 */
template <class C, class It>
inline decltype(auto) cg_elem_of(C const&, It const& it) {
  if constexpr (requires { typename C::key_type; typename C::mapped_type; }) {
    return (it->second);
  } else {
    return (*it);
  }
}
/**
 * @brief コンテナの要素数を取得する
 * @details size() を持たないコンテナ（std::forward_list 等）は
 *          begin()/end() で事前走査して数える。
 */
template <class C>
inline std::size_t cg_container_size(C const& c) {
  if constexpr (requires { c.size(); }) {
    return c.size();
  } else {
    std::size_t n = 0;
    for (auto it = c.begin(); it != c.end(); ++it) ++n;
    return n;
  }
}
/**
 * @brief VM eval_var_truthy と同一規則の汎用真偽評価
 * @details optional は has_value、文字列は非空、コンテナは非空、enum は
 *          underlying 値 != 0、算術型は != 0、それ以外（構造体）は true。
 */
template <class T>
inline bool cg_truthy(T const& v) {
  if constexpr (requires { v.has_value(); }) {
    return v.has_value();
  } else if constexpr (std::same_as<T, std::string> || std::same_as<T, std::string_view> ||
             (std::is_pointer_v<T> && std::convertible_to<T, const char*>)) {
    return !injamm::detail::to_sv(v).empty();
  } else if constexpr (requires { v.begin(); v.end(); }) {
    return !(v.begin() == v.end());
  } else if constexpr (std::is_enum_v<T>) {
    return static_cast<std::underlying_type_t<T>>(v) != 0;
  } else if constexpr (std::is_arithmetic_v<T>) {
    return v != 0;
  } else if constexpr (std::is_pointer_v<T>) {
    return v != nullptr;
  } else {
    return true;
  }
}
} // namespace cgns_render13

namespace cgns_render13 {
template <class T>
inline constexpr bool cg_has_seg_6E616D65 =
    codegen_field_detail::has_explicit_glaze_meta_v<T>
        ? (codegen_field_detail::reflect_key_index_v<T, "name"> >= 0)
        : (requires(T const& o) { o.name; } || (codegen_field_detail::reflect_key_index_v<T, "name"> >= 0));
template <class T>
inline decltype(auto) cg_seg_6E616D65(T const& o) {
  if constexpr (codegen_field_detail::has_explicit_glaze_meta_v<T>) {
    return codegen_field_detail::reflect_get<"name">(o);
  } else if constexpr (requires { o.name; }) {
    return (o.name);
  } else {
    return codegen_field_detail::reflect_get<"name">(o);
  }
}
template <class T>
consteval bool cg_has_path_6E616D65() noexcept {
  return cg_has_seg_6E616D65<T>;
}
template <class T>
inline decltype(auto) cg_path_6E616D65(T const& o) {
  return cg_seg_6E616D65(o);
}
} // namespace cgns_render13


/**
 * @brief テンプレート文字列から生成されたレンダリング関数（バッファ再利用版）
 *
 * @details injamm_codegen によって自動生成された関数。
 *          出力先を引数で受け取る。std::string ならバッファを再利用し、
 *          injamm::detail::output_sink を満たす型（callback_sink 等）なら
 *          ストリーミング出力する。
 *
 * @tparam T    データ型（フィールドへのアクセスが必要）
 * @tparam Sink 出力先型（std::string または output_sink を満たす型）
 * @param data レンダリング対象のデータ
 * @param out  出力先（std::string なら内容はクリアされる）
 * @return 正常時: void。エラー時: error_ctx
 */
template <typename T, typename Sink = std::string>
  requires injamm::detail::output_sink<Sink>
[[nodiscard]] std::expected<void, injamm::error_ctx>
render13([[maybe_unused]] const T& data, Sink& out) {
  if constexpr (std::is_same_v<Sink, std::string>) {
    out.clear();
  }
  std::string _filtered;
  _filtered.reserve(64);
  [[maybe_unused]] cgns_render13::control_slot _root_control;

  codegen_load_filtered_json(_filtered, cgns_render13::cg_path_6E616D65(data));
  html_escape_append(out, _filtered);

  return {};
}

/**
 * @brief テンプレート文字列から生成されたレンダリング関数
 *
 * @details injamm_codegen によって自動生成された関数。
 *          バッファ再利用版 (render(data, out)) のラッパー。
 *
 * @tparam T データ型（フィールドへのアクセスが必要）
 * @param data レンダリング対象のデータ
 * @return 正常時: レンダリング結果文字列。エラー時: error_ctx
 *
 * @code
 *   // 使い方例:
 *   #include "render.hpp"
 *
 *   struct UserData { std::string name; int age; };
 *   UserData user{"Alice", 30};
 *   auto result = generated::render(user);
 *   if (result) std::cout << *result << std::endl;
 * @endcode
 */
template <typename T>
[[nodiscard]] std::expected<std::string, injamm::error_ctx>
render13(const T& data) {
  std::string out;
  auto result = render13(data, out);
  if (!result) return std::unexpected(result.error());
  return out;
}

} // namespace generated

#endif // INJAMM_CODEGEN_NS_67656E657261746564_FN_72656E6465723133_HPP
