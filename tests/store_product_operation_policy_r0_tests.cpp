#include "store_product_operation_policy_r0.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace p = flitz::commerce::product_r0;
namespace a = flitz::commerce::adapter_r0;
using Classification = p::Classification;
using Admission = p::Admission;

namespace {
std::size_t checks{};
void check(bool value) {
    ++checks;
    if (!value) {
        throw std::runtime_error("product operation admission control failed");
    }
}
struct Case {
    unsigned product, action;
    Classification expected;
};
// Independently preregistered numeric pairs, not a product source enumeration.
constexpr std::array<Case, 25U> rows{{
    Case{1U, 1U, Classification::ordinary_existing},      Case{1U, 2U, Classification::ordinary_existing},
    Case{1U, 3U, Classification::ordinary_existing},      Case{1U, 4U, Classification::ordinary_new},
    Case{1U, 5U, Classification::premium_candidate},      Case{2U, 16U, Classification::ordinary_existing},
    Case{2U, 17U, Classification::ordinary_existing},     Case{2U, 18U, Classification::ordinary_existing},
    Case{2U, 19U, Classification::ordinary_existing},     Case{2U, 20U, Classification::ordinary_new},
    Case{2U, 21U, Classification::premium_candidate},     Case{3U, 32U, Classification::ordinary_existing},
    Case{3U, 33U, Classification::ordinary_existing},     Case{3U, 34U, Classification::ordinary_existing},
    Case{3U, 35U, Classification::ordinary_new},          Case{3U, 36U, Classification::premium_candidate},
    Case{1U, 48U, Classification::owned_retirement_only}, Case{1U, 49U, Classification::owned_retirement_only},
    Case{1U, 50U, Classification::owned_retirement_only}, Case{2U, 48U, Classification::owned_retirement_only},
    Case{2U, 49U, Classification::owned_retirement_only}, Case{2U, 50U, Classification::owned_retirement_only},
    Case{3U, 48U, Classification::owned_retirement_only}, Case{3U, 49U, Classification::owned_retirement_only},
    Case{3U, 50U, Classification::owned_retirement_only},
}};
constexpr std::array<unsigned, 4U> intents{0U, 1U, 2U, 255U};
constexpr unsigned max_byte = 255U;

p::Request request(unsigned product, unsigned action, unsigned intent) noexcept {
    return {static_cast<p::Product>(product), static_cast<p::Action>(action), static_cast<p::Intent>(intent)};
}

Classification expected(unsigned product, unsigned action, unsigned intent) noexcept {
    if (intent != 1U && intent != 2U) {
        return Classification::invalid;
    }
    for (const auto& row : rows) {
        if (row.product == product && row.action == action) {
            if (row.expected == Classification::premium_candidate && intent == 1U) {
                return Classification::opt_in_required;
            }
            return row.expected;
        }
    }
    return Classification::invalid;
}
Admission without_binding(Classification value) noexcept {
    switch (value) {
    case Classification::invalid:
        return Admission::invalid;
    case Classification::ordinary_existing:
        return Admission::ordinary_existing;
    case Classification::ordinary_new:
        return Admission::ordinary_new;
    case Classification::owned_retirement_only:
        return Admission::owned_retirement_only;
    case Classification::opt_in_required:
        return Admission::opt_in_required;
    case Classification::premium_candidate:
        return Admission::premium_locked;
    }
    return Admission::invalid;
}

void relation() {
    std::array<std::size_t, 6U> counts{};
    for (unsigned product = 0U; product <= max_byte; ++product) {
        for (unsigned action = 0U; action <= max_byte; ++action) {
            for (const unsigned intent : intents) {
                const auto want = expected(product, action, intent);
                const auto req = request(product, action, intent);
                const auto got = p::classify(req);
                check(got == want);
                const auto index = static_cast<std::size_t>(got);
                check(index < counts.size());
                ++counts[index];
                // No provider object exists for any of these admissions.
                check(p::decide(req, nullptr, a::Site{}) == without_binding(want));
            }
        }
    }
    check(counts == std::array<std::size_t, 6U>{262094U, 20U, 6U, 18U, 3U, 3U});
}

a::Id id(std::u16string_view value) {
    const auto result = a::Id::make(value);
    check(result.has_value());
    return *result;
}
struct Fake final : a::Transport {
    explicit Fake(a::Site site) : site_(site) {}
    a::Site site_;
    std::shared_ptr<a::EventCell> event;
    a::LicenseValue next_value{};
    std::array<unsigned, 5U> counts{};
    std::uint64_t live{};
    std::uint64_t next_token{201U};
    bool bad{};
    bool bound{};

    a::OwnerReceipt bind(const a::Site& where, std::shared_ptr<a::EventCell> cell) noexcept override {
        ++counts[0];
        bad = bad || bound || where != site_ || !cell;
        if (bad) {
            return {a::Outcome::known_refused, 0U};
        }
        bound = true;
        event = std::move(cell);
        return {a::Outcome::known_ok, 101U};
    }
    a::OwnerReceipt start(std::uint64_t context, a::Operation operation, const a::Id& product) noexcept override {
        ++counts[1];
        bad = bad || !bound || context != 101U || live != 0U || operation != a::Operation::license || !product.empty();
        if (bad) {
            return {a::Outcome::known_refused, 0U};
        }
        live = next_token++;
        return {a::Outcome::known_ok, live};
    }
    a::PollReceipt poll(std::uint64_t context, std::uint64_t operation) noexcept override {
        ++counts[2];
        bad = bad || !bound || context != 101U || live == 0U || operation != live;
        if (bad) {
            return {operation, a::PollKind::unknown, {}};
        }
        return {live, a::PollKind::license_value, next_value};
    }
    a::Outcome close_operation(std::uint64_t context, std::uint64_t operation) noexcept override {
        ++counts[3];
        bad = bad || !bound || context != 101U || live == 0U || operation != live;
        if (bad) {
            return a::Outcome::unknown;
        }
        live = 0U;
        return a::Outcome::known_ok;
    }
    a::Outcome unbind(std::uint64_t context) noexcept override {
        ++counts[4];
        bad = bad || !bound || context != 101U || live != 0U;
        if (bad) {
            return a::Outcome::unknown;
        }
        bound = false;
        return a::Outcome::known_ok;
    }
};
struct ProductFixture {
    unsigned product, existing, basic, premium, other_product, other_premium;
    std::u16string_view app, add_on_product, sku;
};
constexpr std::array<ProductFixture, 3U> products{{
    {1U, 3U, 4U, 5U, 2U, 21U, u"fixture-zip-app", u"fixture-zip-addon", u"fixture-zip-sku"},
    {2U, 17U, 20U, 21U, 3U, 36U, u"fixture-fs-app", u"fixture-fs-addon", u"fixture-fs-sku"},
    {3U, 33U, 35U, 36U, 1U, 5U, u"fixture-ram-app", u"fixture-ram-addon", u"fixture-ram-sku"},
}};

void adapter_relation(const ProductFixture& fixture) {
    const auto pvalue = static_cast<p::Product>(fixture.product);
    const auto other = static_cast<p::Product>(fixture.other_product);
    const a::Site site{fixture.product, 12U, fixture.product + 20U, 14U, 15U, true, true};
    const a::Catalogue catalogue{id(fixture.app), id(fixture.add_on_product), id(fixture.sku),
                                 flitz::commerce::PlatformCachePolicy::permit_platform_managed};
    Fake provider(site);
    a::Adapter adapter(provider, site, catalogue);
    const p::Binding binding{pvalue, &adapter};
    const p::Binding wrong{other, &adapter};
    const p::Binding empty{pvalue, nullptr};
    const a::Site wrong_site{};
    const auto advanced = request(fixture.product, fixture.premium, 2U);
    const auto ordinary = request(fixture.product, fixture.premium, 1U);
    const auto existing = request(fixture.product, fixture.existing, 1U);
    const auto basic = request(fixture.product, fixture.basic, 2U);
    const auto finish = request(fixture.product, 49U, 1U);
    const auto assert_policy = [&](Admission advanced_result) {
        const auto old_calls = provider.counts;
        check(p::decide(advanced, &binding, site) == advanced_result);
        check(p::decide(advanced, &wrong, site) == Admission::premium_locked);
        check(p::decide(advanced, &empty, site) == Admission::premium_locked);
        check(p::decide(advanced, &binding, wrong_site) == Admission::premium_locked);
        check(p::decide(advanced, nullptr, site) == Admission::premium_locked);
        check(p::decide(request(fixture.other_product, fixture.other_premium, 2U), &binding, site) ==
              Admission::premium_locked);
        check(p::decide(request(fixture.other_product, fixture.premium, 2U), &binding, site) == Admission::invalid);
        check(p::decide(ordinary, &binding, site) == Admission::opt_in_required);
        check(p::decide(existing, nullptr, wrong_site) == Admission::ordinary_existing);
        check(p::decide(basic, &wrong, wrong_site) == Admission::ordinary_new);
        check(p::decide(finish, nullptr, wrong_site) == Admission::owned_retirement_only);
        check(provider.counts == old_calls && !provider.bad);
    };

    assert_policy(Admission::premium_locked);
    check(adapter.bind(site) == a::Result::bound);
    assert_policy(Admission::premium_locked);
    const a::LicenseValue valid{true,
                                true,
                                false,
                                true,
                                catalogue.app_sku,
                                catalogue.add_on_sku,
                                catalogue.add_on_sku,
                                a::Membership::durable,
                                a::Cache::possible};
    const auto query = [&](const a::LicenseValue& value, a::Result expected_result) {
        provider.next_value = value;
        check(adapter.begin_query(site) == a::Result::started);
        assert_policy(Admission::premium_locked);
        check(adapter.observe(site) == expected_result);
    };
    query(valid, a::Result::license_entitled);
    assert_policy(Admission::premium_admitted);

    check(provider.event != nullptr);
    provider.event->publish();
    assert_policy(Admission::premium_locked);
    auto expired = valid;
    expired.member = a::Membership::expired;
    query(expired, a::Result::license_locked);
    assert_policy(Admission::premium_locked);
    auto wrong_sku = valid;
    wrong_sku.record_sku = id(u"fixture-not-the-sku");
    query(wrong_sku, a::Result::license_locked);
    assert_policy(Admission::premium_locked);
    check(adapter.shutdown(site) == a::Result::closed);
    check(adapter.safe_to_destroy());
    assert_policy(Admission::premium_locked);
    check(!provider.bad && !provider.bound && provider.live == 0U &&
          provider.counts == std::array<unsigned, 5U>{1U, 3U, 3U, 3U, 1U});
}
}  // namespace

int main() {
    try {
        relation();
        for (const auto& fixture : products) {
            adapter_relation(fixture);
        }
        std::cout << "FLITZ_COMMON_PRODUCT_OPERATION_R0 matrix=262144 rows=25 "
                     "products=3 provider_calls=33 checks="
                  << checks << " native=NO store=NO purchase=NO\n";
        return EXIT_SUCCESS;
    } catch (const std::exception&) {
        std::cerr << "FLITZ_COMMON_PRODUCT_OPERATION_R0 HOLD\n";
        return EXIT_FAILURE;
    }
}
