#include "injamm.hpp"
#include "injamm/bytecode_debug.hpp"
#include "injamm/bytecode_exec.hpp"
#include "injamm/bytecode_io.hpp"
#include "injamm/types.hpp"
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <climits>
#include <cstring>
#include <forward_list>
#include <glaze/glaze.hpp>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "test_injamm_shared.hpp"

TEST_CASE("bc_filter_int64_edges", "[injamm][filter][regression]") {
  BcInt64Data data{std::numeric_limits<long long>::min()};

  SECTION("bin keeps all 65 chars") {
    auto bc = injamm::engine<BcInt64Data>("{{n | bin}}");
    auto r  = bc.render(data);
    REQUIRE(r.has_value());
    REQUIRE(*r == "-1000000000000000000000000000000000000000000000000000000000000000");
  }
  SECTION("mod -1 avoids LLONG_MIN overflow") {
    auto bc = injamm::engine<BcInt64Data>("{{n | mod(-1)}}");
    auto r  = bc.render(data);
    REQUIRE(r.has_value());
    REQUIRE(*r == "0");
  }
  SECTION("div -1 avoids LLONG_MIN overflow") {
    auto bc = injamm::engine<BcInt64Data>("{{n | div(-1)}}");
    auto r  = bc.render(data);
    REQUIRE(r.has_value());
    REQUIRE(*r == "9223372036854775808");
  }
}




// ---- loop.* セクション: else 対応 / loop.key / loop.parent.* メタデータ（VM 経路） ----



TEST_CASE("at_section supports else", "[injamm][loop]") {
  AtSectionElseData d;
  auto out = injamm::engine<AtSectionElseData>("{{#items}}{{#loop.is_first}}F{{else}}N{{/loop.is_first}}{{/items}}").render(d);
  REQUIRE(out.has_value());
  CHECK(*out == "FNN");

  auto out2 = injamm::engine<AtSectionElseData>("{{#items}}{{^loop.is_first}}N{{else}}F{{/loop.is_first}}{{/items}}").render(d);
  REQUIRE(out2.has_value());
  CHECK(*out2 == "FNN");
}

TEST_CASE("at_key_section supports else", "[injamm][loop]") {
  AtSectionElseMapData m;
  auto out = injamm::engine<AtSectionElseMapData>("{{#config}}{{#loop.key}}K{{else}}E{{/loop.key}}{{/config}}").render(m);
  REQUIRE(out.has_value());
  CHECK(*out == "KK");

  AtSectionElseData v;
  auto out2 = injamm::engine<AtSectionElseData>("{{#items}}{{#loop.key}}K{{else}}E{{/loop.key}}{{/items}}").render(v);
  REQUIRE(out2.has_value());
  CHECK(*out2 == "EEE");
}


TEST_CASE("loop.parent metadata section", "[injamm][loop]") {
  AtParentMetaData d;
  auto out = injamm::engine<AtParentMetaData>(
                 "{{#tags}}{{#elems}}{{#loop.parent.is_first}}P{{else}}E{{/loop.parent.is_first}}{{name}}{{/elems}}{{/tags}}")
                 .render(d);
  REQUIRE(out.has_value());
  CHECK(*out == "PxPyEz");

  auto out2 = injamm::engine<AtParentMetaData>(
                  "{{#tags}}{{#elems}}{{^loop.parent.is_first}}N{{/loop.parent.is_first}}{{name}}{{/elems}}{{/tags}}")
                  .render(d);
  REQUIRE(out2.has_value());
  CHECK(*out2 == "xyNz");
}

// ---- join + continue: 区切り文字は末尾要素でも二重にならない ----

TEST_CASE("section join with continue", "[section][filter]") {
  JoinBreakData d;
  /** 末尾要素が continue しても trailing delimiter は出力されない */
  auto out = injamm::engine<JoinBreakData>(
                 R"({{#items | join(", ")}}{{#if loop.is_last}}{{#continue}}{{/if}}{{this}}{{/items}}Z)")
                 .render(d);
  REQUIRE(out);
  CHECK(*out == "a, bZ");

  /** 中間要素の continue でも同様 */
  auto out2 = injamm::engine<JoinBreakData>(
                  R"({{#items | join(", ")}}{{#if loop.index == 1}}{{#continue}}{{/if}}{{this}}{{/items}})")
                  .render(d);
  REQUIRE(out2);
  CHECK(*out2 == "a, c");
}

TEST_CASE("section join empty separator", "[section][filter]") {
  /** join("") は空区切りでも有効な join（要素連結。区切りなしと区別しない） */
  auto out = injamm::engine<JoinBreakData>(R"({{#items | join("")}}{{this}}{{/items}})").render(JoinBreakData{});
  REQUIRE(out);
  CHECK(*out == "abc");

  auto out2 = injamm::engine<JoinBreakData>(R"({{#items | join("")}}{{this}}{{/items}}Z)").render(JoinBreakData{});
  REQUIRE(out2);
  CHECK(*out2 == "abcZ");
}

TEST_CASE("section stride skip pipeline composes left to right", "[section][filter]") {
  /** フィルタは左から右に畳み込まれる: stride(1,1) → [1,3,5] → skip(1) → [3,5] */
  auto out = injamm::engine<SectionFilterData5>("{{#items | stride(1,1) | skip(1)}}{{this}}{{/items}}").render(SectionFilterData5{});
  REQUIRE(out);
  CHECK(*out == "35");

  auto out2 = injamm::engine<SectionFilterData5>("{{#items | reverse | stride(1,1) | skip(1)}}{{this}}{{/items}}").render(SectionFilterData5{});
  REQUIRE(out2);
  /** reverse → [5,4,3,2,1] → stride(1,1) → [5,3,1] → skip(1) → [3,1] */
  CHECK(*out2 == "31");
}

/** @brief join 区切りに '|' を含むケース（引用符内のパイプはフィルタ区切りにしない） */
TEST_CASE("section join pipe separator", "[section][filter]") {
  SectionFilterData5 d;
  auto out = injamm::engine<SectionFilterData5>(R"({{#items | join("|")}}{{this}}{{/items}})").render(d);
  REQUIRE(out);
  CHECK(*out == "1|2|3|4|5");
}

/** @brief 出力後に continue した要素は出力も区切りも破棄される */
TEST_CASE("section join continue after output", "[section][filter]") {
  SectionFilterData5 d;
  auto out = injamm::engine<SectionFilterData5>(
                 R"({{#items | join(", ")}}<{{this}}>{{#if loop.index == 1}}{{#continue}}{{/if}}{{/items}})")
                 .render(d);
  REQUIRE(out);
  CHECK(*out == "<1>, <3>, <4>, <5>");
}


TEST_CASE("section join on map with continue", "[section][filter]") {
  JoinMapData d;
  auto out = injamm::engine<JoinMapData>(
                 R"({{#m | join(", ")}}{{#if loop.index == 1}}{{#continue}}{{/if}}{{this}}{{/m}})")
                 .render(d);
  REQUIRE(out);
  CHECK(*out == "1, 3");
}


TEST_CASE("compare binding key rhs does not double strip", "[injamm][compare]") {
  /** items.n はループ束縛（現在要素）の n に解決される。旧実装は key を二重に
   *  除去して範囲外参照（SIGSEGV）していた */
  BindCmpData d;
  auto r = injamm::engine<BindCmpData>("{{#items}}{{#if n == items.n}}Y{{else}}N{{/if}}{{/items}}").render(d);
  REQUIRE(r.has_value());
  CHECK(*r == "YY");
}


TEST_CASE("compare numeric lhs with numeric string variable", "[injamm][compare]") {
  CmpIntStrVarData d;
  auto r = injamm::engine<CmpIntStrVarData>("{{#if target == numstr}}Y{{else}}N{{/if}}").render(d);
  REQUIRE(r.has_value());
  CHECK(*r == "Y");

  /** 非数値文字列との等値比較は常に偽、不等値比較は真 */
  auto r2 = injamm::engine<CmpIntStrVarData>("{{#if target == word}}Y{{else}}N{{/if}}").render(d);
  REQUIRE(r2.has_value());
  CHECK(*r2 == "N");

  auto r3 = injamm::engine<CmpIntStrVarData>("{{#if target != word}}Y{{else}}N{{/if}}").render(d);
  REQUIRE(r3.has_value());
  CHECK(*r3 == "Y");
}


#ifndef INJAMM_NO_ENUM_REGISTRY
TEST_CASE("compare element enum with enumerator name literal", "[injamm][compare]") {
  BindEnumData d;
  auto r = injamm::engine<BindEnumData>("{{#items}}{{#if color == \"green\"}}G{{else}}-{{/if}}{{/items}}").render(d);
  REQUIRE(r.has_value());
  CHECK(*r == "-G-");

  auto r2 = injamm::engine<BindEnumData>("{{#items}}{{#if color == \"blue\"}}B{{else}}-{{/if}}{{/items}}").render(d);
  REQUIRE(r2.has_value());
  CHECK(*r2 == "--B");
}
#endif

// ---- 型付き比較オペランド（v7）: float / 空文字 / inactive メタ / this / loop メタ ----



TEST_CASE("compare float literal rhs", "[injamm][compare][v7]") {
  CmpFloatData d;
  auto r = injamm::engine<CmpFloatData>("{{#if price == 19.99}}Y{{else}}N{{/if}}").render(d);
  REQUIRE(r.has_value());
  CHECK(*r == "Y");

  CmpFloatData d2{20.0};
  auto r2 = injamm::engine<CmpFloatData>("{{#if price == 19.99}}Y{{else}}N{{/if}}").render(d2);
  REQUIRE(r2.has_value());
  CHECK(*r2 == "N");

  auto r3 = injamm::engine<CmpFloatData>("{{#if price != 19.99}}Y{{else}}N{{/if}}").render(d2);
  REQUIRE(r3.has_value());
  CHECK(*r3 == "Y");

  auto r4 = injamm::engine<CmpFloatData>("{{#if price > 19.5}}Y{{else}}N{{/if}}").render(d);
  REQUIRE(r4.has_value());
  CHECK(*r4 == "Y");
}

TEST_CASE("compare empty string literal rhs", "[injamm][compare][v7]") {
  BcRootData d;  // app_name = "injamm"
  auto r = injamm::engine<BcRootData>("{{#if app_name == \"\"}}Y{{else}}N{{/if}}").render(d);
  REQUIRE(r.has_value());
  CHECK(*r == "N");

  BcRootData d2;
  d2.app_name = "";
  auto r2 = injamm::engine<BcRootData>("{{#if app_name == \"\"}}Y{{else}}N{{/if}}").render(d2);
  REQUIRE(r2.has_value());
  CHECK(*r2 == "Y");
}

// ---- Issue #18: glz::meta / const char* メンバ / reflect::size == 0 型 ----

struct BcCstrMetaData {
  const char*                text_ptr = "ptr";
  std::optional<const char*> opt_ptr  = "opt";
};

template <>
struct glz::meta<BcCstrMetaData> {
  static constexpr auto value = glz::object("text_ptr", &BcCstrMetaData::text_ptr,
                                            "opt_ptr", &BcCstrMetaData::opt_ptr);
};

struct BcReorderedMetaData {
  int         hidden = 999;
  std::string first  = "A";
  const char* second = "B";
  int         third  = 42;
};

template <>
struct glz::meta<BcReorderedMetaData> {
  static constexpr auto value = glz::object("third", &BcReorderedMetaData::third,
                                            "second", &BcReorderedMetaData::second,
                                            "first", &BcReorderedMetaData::first);
};

class BcNonAggregateMetaData {
 public:
  explicit BcNonAggregateMetaData(const char* label, int count) : label_(label), count_(count) {}
  const char* label_;
  int         count_;
};

template <>
struct glz::meta<BcNonAggregateMetaData> {
  static constexpr auto value = glz::object("label", &BcNonAggregateMetaData::label_,
                                            "count", &BcNonAggregateMetaData::count_);
};

struct BcEmptyStruct {};

struct BcRawPtrNoMeta {
  const char* text_ptr = "PTR";
};

struct BcMergeSubA {
  const char* head_ptr = "H";
  int         num      = 1;
};

struct BcMergeSubB {
  const char* tail_ptr = "T";
};

struct BcMergePureSub {
  std::string tag = "pure";
};

struct BcMergedData {
  BcMergeSubA    a{};
  BcMergeSubB    b{};
  BcMergePureSub c{};
};

template <>
struct glz::meta<BcMergeSubA> {
  static constexpr auto value = glz::object("head_ptr", &BcMergeSubA::head_ptr,
                                            "num", &BcMergeSubA::num);
};

template <>
struct glz::meta<BcMergeSubB> {
  static constexpr auto value = glz::object("tail_ptr", &BcMergeSubB::tail_ptr);
};

template <>
struct glz::meta<BcMergedData> {
  static constexpr auto value = glz::merge{&BcMergedData::a, &BcMergedData::b, &BcMergedData::c};
};

TEST_CASE("const char* member with glz::meta works in VM and NTTP", "[injamm][issue18][cstring]") {
  BcCstrMetaData d{"<hello>", "world"};
  BcCstrMetaData d_empty{"", ""};
  BcCstrMetaData d_null{nullptr, std::nullopt};

  constexpr injamm::fixed_string tmpl =
      "{{text_ptr}}|{{{text_ptr}}}|{{text_ptr | upper}}|{{text_ptr.size}}|"
      "{{#text_ptr}}[{{text_ptr}}]{{/text_ptr}}|{{^text_ptr}}N{{/text_ptr}}|"
      "{{#if text_ptr == \"<hello>\"}}EQ{{else}}NE{{/if}}|"
      "{{opt_ptr | upper}}";

  auto vm1 = injamm::engine<BcCstrMetaData>(std::string_view{tmpl.data, tmpl.size()}).render(d);
  auto ct1 = injamm::render<tmpl>(d);
  REQUIRE(vm1.has_value());
  REQUIRE(ct1.has_value());
  CHECK(*vm1 == "&lt;hello&gt;|<hello>|&lt;HELLO&gt;|7|[&lt;hello&gt;]||EQ|WORLD");
  CHECK(*ct1 == *vm1);

  auto vm2 = injamm::engine<BcCstrMetaData>(std::string_view{tmpl.data, tmpl.size()}).render(d_empty);
  auto ct2 = injamm::render<tmpl>(d_empty);
  REQUIRE(vm2.has_value());
  REQUIRE(ct2.has_value());
  CHECK(*vm2 == "|||0||N|NE|");
  CHECK(*ct2 == *vm2);

  auto vm3 = injamm::engine<BcCstrMetaData>(std::string_view{tmpl.data, tmpl.size()}).render(d_null);
  auto ct3 = injamm::render<tmpl>(d_null);
  REQUIRE(vm3.has_value());
  REQUIRE(ct3.has_value());
  CHECK(*vm3 == "|||0||N|NE|");
  CHECK(*ct3 == *vm3);

  // ct_exec 高速パス（単純な直線テンプレート）でも glz::meta 経由の const char* が動作する
  constexpr injamm::fixed_string simple_tmpl = "v={{text_ptr}}";
  auto                           ct_simple   = injamm::render<simple_tmpl>(d);
  REQUIRE(ct_simple.has_value());
  CHECK(*ct_simple == "v=&lt;hello&gt;");
}

TEST_CASE("glz::meta reordered, subset, and non-aggregate types resolve via glz::get_member", "[injamm][issue18][meta]") {
  BcReorderedMetaData r;
  constexpr injamm::fixed_string tmpl_r = "{{first}}-{{second}}-{{third}}";
  auto                           vm_r   = injamm::engine<BcReorderedMetaData>(std::string_view{tmpl_r.data, tmpl_r.size()}).render(r);
  auto                           ct_r   = injamm::render<tmpl_r>(r);
  REQUIRE(vm_r.has_value());
  REQUIRE(ct_r.has_value());
  CHECK(*vm_r == "A-B-42");
  CHECK(*ct_r == "A-B-42");

  // glz::meta に含まれていない hidden メンバは unknown_key
  auto vm_hidden = injamm::engine<BcReorderedMetaData>("{{hidden}}").render(r);
  REQUIRE(!vm_hidden.has_value());
  CHECK(vm_hidden.error().ec == injamm::error_code::unknown_key);

  // 非アグリゲートクラス（ユーザー定義コンストラクタあり）
  BcNonAggregateMetaData na{"non-agg", 7};
  constexpr injamm::fixed_string tmpl_na = "{{label}}:{{count}}";
  auto                           vm_na   = injamm::engine<BcNonAggregateMetaData>(std::string_view{tmpl_na.data, tmpl_na.size()}).render(na);
  auto                           ct_na   = injamm::render<tmpl_na>(na);
  REQUIRE(vm_na.has_value());
  REQUIRE(ct_na.has_value());
  CHECK(*vm_na == "non-agg:7");
  CHECK(*ct_na == "non-agg:7");
}

TEST_CASE("glz::merge flattened sub-objects with const char* work in VM and NTTP", "[injamm][issue18][merge]") {
  BcMergedData d{BcMergeSubA{"<A>", 12}, BcMergeSubB{"<b>"}, BcMergePureSub{"pure"}};
  BcMergedData d_empty{BcMergeSubA{"", 0}, BcMergeSubB{""}, BcMergePureSub{""}};
  BcMergedData d_null{BcMergeSubA{nullptr, 5}, BcMergeSubB{nullptr}, BcMergePureSub{"p"}};

  constexpr injamm::fixed_string tmpl =
      "{{head_ptr}}|{{{tail_ptr}}}|{{head_ptr.size}}|{{tail_ptr.size}}|"
      "{{#if head_ptr}}T{{else}}F{{/if}}|{{#tail_ptr}}[{{tail_ptr | upper}}]{{else}}E{{/tail_ptr}}|"
      "{{num}}|{{tag}}";

  auto vm1 = injamm::engine<BcMergedData>(std::string_view{tmpl.data, tmpl.size()}).render(d);
  auto ct1 = injamm::render<tmpl>(d);
  REQUIRE(vm1.has_value());
  REQUIRE(ct1.has_value());
  CHECK(*vm1 == "&lt;A&gt;|<b>|3|3|T|[&lt;B&gt;]|12|pure");
  CHECK(*ct1 == *vm1);

  auto vm2 = injamm::engine<BcMergedData>(std::string_view{tmpl.data, tmpl.size()}).render(d_empty);
  auto ct2 = injamm::render<tmpl>(d_empty);
  REQUIRE(vm2.has_value());
  REQUIRE(ct2.has_value());
  CHECK(*vm2 == "||0|0|F|E|0|");
  CHECK(*ct2 == *vm2);

  auto vm3 = injamm::engine<BcMergedData>(std::string_view{tmpl.data, tmpl.size()}).render(d_null);
  auto ct3 = injamm::render<tmpl>(d_null);
  REQUIRE(vm3.has_value());
  REQUIRE(ct3.has_value());
  CHECK(*vm3 == "||0|0|F|E|5|p");
  CHECK(*ct3 == *vm3);

  // ct_exec 直線パスでも glz::merge の複数サブオブジェクトが解決される
  constexpr injamm::fixed_string straight = "{{head_ptr}}:{{tail_ptr}}:{{tag}}";
  auto                           ct_s     = injamm::render<straight>(d);
  REQUIRE(ct_s.has_value());
  CHECK(*ct_s == "&lt;A&gt;:&lt;b&gt;:pure");

  // 存在しないキーは VM / NTTP とも unknown_key
  auto vm_miss = injamm::engine<BcMergedData>("{{missing}}").render(d);
  auto ct_miss = injamm::render<"{{missing}}">(d);
  REQUIRE(!vm_miss.has_value());
  REQUIRE(!ct_miss.has_value());
  CHECK(vm_miss.error().ec == injamm::error_code::unknown_key);
  CHECK(ct_miss.error().ec == injamm::error_code::unknown_key);
}

TEST_CASE("reflect size == 0 structs compile safely in VM and NTTP", "[injamm][issue18][zero-reflect]") {
  BcEmptyStruct empty{};
  auto          vm_lit = injamm::engine<BcEmptyStruct>("hello").render(empty);
  auto          ct_lit = injamm::render<"hello">(empty);
  REQUIRE(vm_lit.has_value());
  REQUIRE(ct_lit.has_value());
  CHECK(*vm_lit == "hello");
  CHECK(*ct_lit == "hello");

  auto vm_miss = injamm::engine<BcEmptyStruct>("{{missing}}").render(empty);
  auto ct_miss = injamm::render<"{{missing}}">(empty);
  REQUIRE(!vm_miss.has_value());
  REQUIRE(!ct_miss.has_value());
  CHECK(vm_miss.error().ec == injamm::error_code::unknown_key);
  CHECK(ct_miss.error().ec == injamm::error_code::unknown_key);

  auto vm_sec = injamm::engine<BcEmptyStruct>("{{#missing}}X{{else}}Y{{/missing}}|{{^missing}}Z{{/missing}}").render(empty);
  auto ct_sec = injamm::render<"{{#missing}}X{{else}}Y{{/missing}}|{{^missing}}Z{{/missing}}">(empty);
  REQUIRE(vm_sec.has_value());
  REQUIRE(ct_sec.has_value());
  CHECK(*vm_sec == "Y|Z");
  CHECK(*ct_sec == "Y|Z");

  auto vm_sz = injamm::engine<BcEmptyStruct>("{{missing.size}}").render(empty);
  auto ct_sz = injamm::render<"{{missing.size}}">(empty);
  REQUIRE(!vm_sz.has_value());
  REQUIRE(!ct_sz.has_value());
  CHECK(vm_sz.error().ec == injamm::error_code::unknown_key);
  CHECK(ct_sz.error().ec == injamm::error_code::unknown_key);

  // glz::meta なしの const char* 構造体（C++23 Glaze pure reflection では reflect::size == 0）も
  // VM / NTTP ともコンパイルエラーにならず安全に動作する
  BcRawPtrNoMeta raw_no_meta{};
  auto           vm_raw_lit = injamm::engine<BcRawPtrNoMeta>("plain").render(raw_no_meta);
  auto           ct_raw_lit = injamm::render<"plain">(raw_no_meta);
  REQUIRE(vm_raw_lit.has_value());
  REQUIRE(ct_raw_lit.has_value());
  CHECK(*vm_raw_lit == "plain");
  CHECK(*ct_raw_lit == "plain");

  auto vm_raw_key = injamm::engine<BcRawPtrNoMeta>("{{text_ptr}}").render(raw_no_meta);
  auto ct_raw_key = injamm::render<"{{text_ptr}}">(raw_no_meta);
  REQUIRE(!vm_raw_key.has_value());
  REQUIRE(!ct_raw_key.has_value());
  CHECK(vm_raw_key.error().ec == injamm::error_code::unknown_key);
  CHECK(ct_raw_key.error().ec == injamm::error_code::unknown_key);

  auto vm_raw_sec = injamm::engine<BcRawPtrNoMeta>("{{#text_ptr}}X{{else}}Y{{/text_ptr}}|{{^text_ptr}}Z{{/text_ptr}}").render(raw_no_meta);
  auto ct_raw_sec = injamm::render<"{{#text_ptr}}X{{else}}Y{{/text_ptr}}|{{^text_ptr}}Z{{/text_ptr}}">(raw_no_meta);
  REQUIRE(vm_raw_sec.has_value());
  REQUIRE(ct_raw_sec.has_value());
  CHECK(*vm_raw_sec == "Y|Z");
  CHECK(*ct_raw_sec == "Y|Z");

  auto vm_raw_sz = injamm::engine<BcRawPtrNoMeta>("{{text_ptr.size}}").render(raw_no_meta);
  auto ct_raw_sz = injamm::render<"{{text_ptr.size}}">(raw_no_meta);
  REQUIRE(!vm_raw_sz.has_value());
  REQUIRE(!ct_raw_sz.has_value());
  CHECK(vm_raw_sz.error().ec == injamm::error_code::unknown_key);
  CHECK(ct_raw_sz.error().ec == injamm::error_code::unknown_key);
}

struct BcLazyCallableMetaData {
  std::string first          = "ok";
  mutable int computed_calls = 0;
};

template <>
struct glz::meta<BcLazyCallableMetaData> {
  static constexpr auto value = glz::object(
      "first", &BcLazyCallableMetaData::first,
      "computed", [](BcLazyCallableMetaData const& d) -> int {
        ++d.computed_calls;
        return 123;
      },
      "exploding", [](BcLazyCallableMetaData const&) -> int {
        throw std::runtime_error("unused getter must not be evaluated");
      });
};

struct BcLazyOuterData {
  BcLazyCallableMetaData inner{};
};

struct BcLazyMergeSubA {
  std::string first = "merged_ok";
};

template <>
struct glz::meta<BcLazyMergeSubA> {
  static constexpr auto value = glz::object("first", &BcLazyMergeSubA::first);
};

struct BcLazyMergeSubB {
  mutable int getter_calls = 0;
};

template <>
struct glz::meta<BcLazyMergeSubB> {
  static constexpr auto value = glz::object(
      "lazy_val", [](BcLazyMergeSubB const& b) -> int {
        ++b.getter_calls;
        return 77;
      },
      "boom", [](BcLazyMergeSubB const&) -> int {
        throw std::runtime_error("unused merge getter must not be evaluated");
      });
};

struct BcLazyMergedData {
  BcLazyMergeSubA a{};
  BcLazyMergeSubB b{};
};

template <>
struct glz::meta<BcLazyMergedData> {
  static constexpr auto value = glz::merge{&BcLazyMergedData::a, &BcLazyMergedData::b};
};

TEST_CASE("glz::meta and glz::merge evaluate fields lazily without touching unused callables", "[injamm][issue18][lazy]") {
  // 1. {{first}} のみ描画時は未使用 computed getter / 例外送出 getter を評価しない（VM / NTTP）
  {
    BcLazyCallableMetaData d{};
    auto vm_first = injamm::engine<BcLazyCallableMetaData>("{{first}}").render(d);
    REQUIRE(vm_first.has_value());
    CHECK(*vm_first == "ok");
    CHECK(d.computed_calls == 0);

    auto ct_first = injamm::render<"{{first}}">(d);
    REQUIRE(ct_first.has_value());
    CHECK(*ct_first == "ok");
    CHECK(d.computed_calls == 0);

    // 実際に {{computed}} を参照したときだけ 1 回評価され、exploding は依然評価されない
    auto vm_comp = injamm::engine<BcLazyCallableMetaData>("{{computed}}").render(d);
    REQUIRE(vm_comp.has_value());
    CHECK(*vm_comp == "123");
    CHECK(d.computed_calls == 1);

    auto ct_comp = injamm::render<"{{computed}}">(d);
    REQUIRE(ct_comp.has_value());
    CHECK(*ct_comp == "123");
    CHECK(d.computed_calls == 2);

    // 未知キー（線形フォールバック経路）でも未使用 getter を評価しない
    auto vm_miss = injamm::engine<BcLazyCallableMetaData>("{{missing}}").render(d);
    REQUIRE(!vm_miss.has_value());
    CHECK(vm_miss.error().ec == injamm::error_code::unknown_key);
    CHECK(d.computed_calls == 2);
  }

  // 2. glz::merge で片側サブオブジェクトのフィールドのみ描画時、他側サブオブジェクトの callable を評価しない
  {
    BcLazyMergedData m{};
    auto vm_first = injamm::engine<BcLazyMergedData>("{{first}}").render(m);
    REQUIRE(vm_first.has_value());
    CHECK(*vm_first == "merged_ok");
    CHECK(m.b.getter_calls == 0);

    auto ct_first = injamm::render<"{{first}}">(m);
    REQUIRE(ct_first.has_value());
    CHECK(*ct_first == "merged_ok");
    CHECK(m.b.getter_calls == 0);

    auto vm_lazy = injamm::engine<BcLazyMergedData>("{{lazy_val}}").render(m);
    REQUIRE(vm_lazy.has_value());
    CHECK(*vm_lazy == "77");
    CHECK(m.b.getter_calls == 1);

    auto ct_lazy = injamm::render<"{{lazy_val}}">(m);
    REQUIRE(ct_lazy.has_value());
    CHECK(*ct_lazy == "77");
    CHECK(m.b.getter_calls == 2);
  }

  // 3. ネストパス・構造体セクション slice でも除外フィールドの getter を評価しない
  {
    BcLazyOuterData o{};
    auto vm_nested = injamm::engine<BcLazyOuterData>("{{inner.first}}").render(o);
    REQUIRE(vm_nested.has_value());
    CHECK(*vm_nested == "ok");
    CHECK(o.inner.computed_calls == 0);

    auto vm_take = injamm::engine<BcLazyOuterData>("{{#inner | take(1)}}{{this}}{{/inner}}").render(o);
    REQUIRE(vm_take.has_value());
    CHECK(*vm_take == "ok");
    CHECK(o.inner.computed_calls == 0);
  }

  // 4. 先頭（インデックス 0）自体が callable の場合も未知キーでは評価されない
  {
    BcLazyMergeSubB sub{};
    auto vm_miss = injamm::engine<BcLazyMergeSubB>("{{missing}}").render(sub);
    REQUIRE(!vm_miss.has_value());
    CHECK(vm_miss.error().ec == injamm::error_code::unknown_key);
    CHECK(sub.getter_calls == 0);

    auto vm_ok = injamm::engine<BcLazyMergeSubB>("{{lazy_val}}").render(sub);
    REQUIRE(vm_ok.has_value());
    CHECK(*vm_ok == "77");
    CHECK(sub.getter_calls == 1);
  }
}
