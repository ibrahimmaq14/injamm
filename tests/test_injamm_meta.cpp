#include "injamm.hpp"
#include <catch2/catch_test_macros.hpp>
#include <glaze/glaze.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

// ---- Issue #18: glz::meta / const char* メンバ / glz::merge / reflect::size == 0 / 遅延評価 ----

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

  // 3. ネストパス・構造体セクション take(1) でも除外フィールドの getter を評価しない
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
