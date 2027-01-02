#include "app/repaint_request.hpp"
#include "test_util.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <thread>

namespace {

// Purpose: Own a message-only test destination without displaying or interacting with desktop windows.
// Inputs: The native STATIC window class. Outputs: An owned message queue target, destroyed on every exit.
class RepaintTestWindow {
  public:
    // Purpose: Create a message-only destination; inputs: system class; outputs: owned HWND or assertion failure.
    RepaintTestWindow() {
        window_ = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr),
                                  nullptr);
        REQUIRE_TRUE(window_ != nullptr);
    }
    RepaintTestWindow(const RepaintTestWindow&) = delete;
    RepaintTestWindow& operator=(const RepaintTestWindow&) = delete;

    // Purpose: Destroy the private destination; inputs: owned HWND; outputs: no retained window or desktop changes.
    ~RepaintTestWindow() {
        static_cast<void>(DestroyWindow(window_));
    }

    // Purpose: Attempt real asynchronous queue admission; inputs: owned HWND; outputs: native success status.
    bool post() const noexcept {
        return PostMessageW(window_, kMessage, 0, 0) != 0;
    }

    // Purpose: Consume only this test window's notification; inputs: current owner thread; outputs: exact presence.
    bool take() const noexcept {
        MSG message{};
        return PeekMessageW(&message, window_, kMessage, kMessage, PM_REMOVE) != 0;
    }

  private:
    static constexpr UINT kMessage = WM_APP + 41;
    HWND window_ = nullptr;
};

// Purpose: Model exact compare_exchange_strong value transitions without depending on thread scheduling.
// Inputs: An explicit competing ownership transition immediately before one compare/exchange.
// Outputs: The same equality-based success/failure and expected-value update as the real atomic; records the
// bounded attempted transitions for assertions. No thread, timing, Windows queue or production state is touched.
class ScriptedRepaintState {
  public:
    struct Attempt {
        std::uint64_t prior = 0;
        std::uint64_t expected_before = 0;
        std::uint64_t desired = 0;
        std::uint64_t after = 0;
        std::uint64_t expected_after = 0;
        bool exchanged = false;
    };

    explicit ScriptedRepaintState(std::uint64_t initial = 0) noexcept : value_(initial) {}

    std::uint64_t load() const noexcept {
        return value_;
    }

    void compete_before_next_exchange(std::uint64_t next) noexcept {
        competing_value_ = next;
        compete_ = true;
    }

    bool compare_exchange_strong(std::uint64_t& expected, std::uint64_t desired) noexcept {
        if (compete_) {
            value_ = competing_value_;
            compete_ = false;
        }
        const auto prior = value_;
        const auto expected_before = expected;
        const bool exchanged = value_ == expected;
        if (exchanged)
            value_ = desired;
        else
            expected = value_;
        if (attempt_count_ < attempts_.size())
            attempts_[attempt_count_] = {prior, expected_before, desired, value_, expected, exchanged};
        ++attempt_count_;
        return exchanged;
    }

    std::uint64_t fetch_and(std::uint64_t bits) noexcept {
        const auto prior = value_;
        value_ &= bits;
        return prior;
    }

    std::size_t attempts() const noexcept {
        return attempt_count_;
    }

    const Attempt& at(std::size_t index) const noexcept {
        return attempts_[index];
    }

  private:
    std::uint64_t value_ = 0;
    std::uint64_t competing_value_ = 0;
    bool compete_ = false;
    std::array<Attempt, 4> attempts_{};
    std::size_t attempt_count_ = 0;
};

}  // namespace

// Purpose: Prevent a refused post from permanently suppressing subsequent UI notifications.
// Inputs: One controlled platform refusal followed by real posts to an owned message-only destination.
// Outputs: Exactly one delivered notification after each refusal; ordinary duplicates stay coalesced.
TEST_CASE(repaint_request_failed_post_recovers_with_real_queue_delivery) {
    RepaintTestWindow window;
    flitzzip::app::RepaintRequest request;
    const auto post = [&]() noexcept { return window.post(); };
    for (unsigned round = 0; round < 3; ++round) {
        REQUIRE_TRUE(!request.request([]() noexcept { return false; }));
        REQUIRE_TRUE(!window.take());
        REQUIRE_TRUE(request.request(post));
        REQUIRE_TRUE(request.request(post));
        REQUIRE_TRUE(window.take());
        REQUIRE_TRUE(!window.take());
        request.acknowledge();
    }
}

// Purpose: Preserve a newer admission when an older failed post completes after UI acknowledgement.
// Inputs: A deterministic interleaving and real successful queue admission. Outputs: No lost coalescing ownership.
TEST_CASE(repaint_request_failed_old_post_preserves_newer_admission) {
    RepaintTestWindow window;
    flitzzip::app::RepaintRequest request;
    unsigned posts = 0;
    const auto post = [&]() noexcept {
        ++posts;
        return window.post();
    };
    bool newer_admitted = false;
    const bool admitted = request.request([&]() noexcept {
        request.acknowledge();
        newer_admitted = request.request(post);
        return false;
    });
    REQUIRE_TRUE(!admitted);
    REQUIRE_TRUE(newer_admitted);
    REQUIRE_EQ(posts, 1U);
    REQUIRE_TRUE(request.request(post));
    REQUIRE_EQ(posts, 1U);
    REQUIRE_TRUE(window.take());
    REQUIRE_TRUE(!window.take());
    request.acknowledge();
    REQUIRE_TRUE(request.request(post));
    REQUIRE_EQ(posts, 2U);
    REQUIRE_TRUE(window.take());
}

// Purpose: Coalesce concurrent producer bursts without dropping the next acknowledged notification.
// Inputs: Four joined producer threads and a real message-only native destination. Outputs: One post per burst.
TEST_CASE(repaint_request_concurrent_producers_coalesce_until_acknowledged) {
    RepaintTestWindow window;
    flitzzip::app::RepaintRequest request;
    for (unsigned round = 0; round < 3; ++round) {
        std::atomic_uint posts = 0;
        std::atomic_uint failed = 0;
        const auto post = [&]() noexcept {
            ++posts;
            return window.post();
        };
        std::array<std::jthread, 4> producers;
        for (auto& producer : producers) {
            producer = std::jthread([&] {
                for (unsigned repeat = 0; repeat < 32; ++repeat) {
                    if (!request.request(post))
                        ++failed;
                }
            });
        }
        for (auto& producer : producers)
            producer.join();
        REQUIRE_EQ(failed.load(), 0U);
        REQUIRE_EQ(posts.load(), 1U);
        REQUIRE_TRUE(window.take());
        REQUIRE_TRUE(!window.take());
        request.acknowledge();
    }
}

// Purpose: A compare/exchange loss to an already pending competitor must not issue a duplicate post.
// Inputs: A competitor claims generation 1 after the original load and before its attempted claim.
// Outputs: True for the existing pending notification, zero callback invocations, exact failed compare/exchange.
TEST_CASE(repaint_request_scripted_competing_pending_owner_never_posts_twice) {
    ScriptedRepaintState state;
    state.compete_before_next_exchange(3U);
    unsigned posts = 0;
    const auto post = [&]() noexcept {
        ++posts;
        return true;
    };

    REQUIRE_TRUE(flitzzip::app::detail::request_repaint_transition(state, post));
    REQUIRE_EQ(posts, 0U);
    REQUIRE_EQ(state.load(), 3U);
    REQUIRE_EQ(state.attempts(), 1U);
    const auto& lost = state.at(0);
    REQUIRE_EQ(lost.prior, 3U);
    REQUIRE_EQ(lost.expected_before, 0U);
    REQUIRE_EQ(lost.desired, 3U);
    REQUIRE_EQ(lost.after, 3U);
    REQUIRE_EQ(lost.expected_after, 3U);
    REQUIRE_TRUE(!lost.exchanged);
}

// Purpose: A compare/exchange loss to a newer acknowledged generation must retry rather than drop a request.
// Inputs: Generation 1 is claimed and acknowledged before the original attempted claim.
// Outputs: The original request admits exactly one new generation, with the corrected expected value.
TEST_CASE(repaint_request_scripted_acknowledged_competitor_retries_new_generation) {
    ScriptedRepaintState state;
    state.compete_before_next_exchange(2U);
    unsigned posts = 0;
    const auto post = [&]() noexcept {
        ++posts;
        return true;
    };

    REQUIRE_TRUE(flitzzip::app::detail::request_repaint_transition(state, post));
    REQUIRE_EQ(posts, 1U);
    REQUIRE_EQ(state.load(), 5U);
    REQUIRE_EQ(state.attempts(), 2U);
    const auto& lost = state.at(0);
    REQUIRE_EQ(lost.prior, 2U);
    REQUIRE_EQ(lost.expected_before, 0U);
    REQUIRE_EQ(lost.desired, 3U);
    REQUIRE_EQ(lost.expected_after, 2U);
    REQUIRE_TRUE(!lost.exchanged);
    const auto& retried = state.at(1);
    REQUIRE_EQ(retried.prior, 2U);
    REQUIRE_EQ(retried.expected_before, 2U);
    REQUIRE_EQ(retried.desired, 5U);
    REQUIRE_EQ(retried.after, 5U);
    REQUIRE_TRUE(retried.exchanged);
    REQUIRE_TRUE(flitzzip::app::detail::request_repaint_transition(state, post));
    REQUIRE_EQ(posts, 1U);
    REQUIRE_EQ(state.attempts(), 2U);
}

// Purpose: A failed older callback must not remove a newer successfully admitted pending generation.
// Inputs: The old callback acknowledges generation 1, admits generation 2 using the same transition, then refuses.
// Outputs: The exact cleanup compare/exchange fails against generation 2; later requests remain coalesced.
TEST_CASE(repaint_request_scripted_old_owner_cleanup_preserves_new_generation) {
    ScriptedRepaintState state;
    unsigned posts = 0;
    const auto post = [&]() noexcept {
        ++posts;
        return true;
    };
    bool newer = false;
    const bool admitted = flitzzip::app::detail::request_repaint_transition(state, [&]() noexcept {
        static_cast<void>(state.fetch_and(~flitzzip::app::detail::kRepaintRequestPending));
        newer = flitzzip::app::detail::request_repaint_transition(state, post);
        return false;
    });
    REQUIRE_TRUE(!admitted);
    REQUIRE_TRUE(newer);
    REQUIRE_EQ(posts, 1U);
    REQUIRE_EQ(state.load(), 5U);
    REQUIRE_EQ(state.attempts(), 3U);
    const auto& cleanup = state.at(2);
    REQUIRE_EQ(cleanup.prior, 5U);
    REQUIRE_EQ(cleanup.expected_before, 3U);
    REQUIRE_EQ(cleanup.desired, 2U);
    REQUIRE_EQ(cleanup.after, 5U);
    REQUIRE_EQ(cleanup.expected_after, 5U);
    REQUIRE_TRUE(!cleanup.exchanged);
    REQUIRE_TRUE(flitzzip::app::detail::request_repaint_transition(state, post));
    REQUIRE_EQ(posts, 1U);
    REQUIRE_EQ(state.attempts(), 3U);
}

// Purpose: Unsigned generation wrap must preserve pending ownership and allow the next acknowledgement.
// Inputs: The highest even uint64_t generation, then an acknowledgement and one subsequent request.
// Outputs: Exactly two posts and the original modulo-2^64 pending/acknowledged values.
TEST_CASE(repaint_request_scripted_generation_wrap_preserves_pending_and_recovery) {
    const auto last_even = (std::numeric_limits<std::uint64_t>::max)() - 1U;
    ScriptedRepaintState state(last_even);
    unsigned posts = 0;
    const auto post = [&]() noexcept {
        ++posts;
        return true;
    };

    REQUIRE_TRUE(flitzzip::app::detail::request_repaint_transition(state, post));
    REQUIRE_EQ(state.load(), 1U);
    REQUIRE_EQ(posts, 1U);
    REQUIRE_EQ(state.attempts(), 1U);
    REQUIRE_EQ(state.at(0).expected_before, last_even);
    REQUIRE_EQ(state.at(0).desired, 1U);
    REQUIRE_TRUE(state.at(0).exchanged);
    REQUIRE_TRUE(flitzzip::app::detail::request_repaint_transition(state, post));
    REQUIRE_EQ(posts, 1U);
    const auto prior = state.fetch_and(~flitzzip::app::detail::kRepaintRequestPending);
    REQUIRE_EQ(prior, 1U);
    REQUIRE_EQ(state.load(), 0U);
    REQUIRE_TRUE(flitzzip::app::detail::request_repaint_transition(state, post));
    REQUIRE_EQ(state.load(), 3U);
    REQUIRE_EQ(posts, 2U);
    REQUIRE_EQ(state.attempts(), 2U);
    REQUIRE_EQ(state.at(1).expected_before, 0U);
    REQUIRE_EQ(state.at(1).desired, 3U);
    REQUIRE_TRUE(state.at(1).exchanged);
}
