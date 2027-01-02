#pragma once

#include <atomic>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace flitzzip::app {

namespace detail {

inline constexpr std::uint64_t kRepaintRequestPending = 1U;

// Purpose: Perform the repaint ownership transition independently of the atomic implementation.
// Inputs: The real std::atomic_uint64_t in production; an explicitly scripted compare/exchange state in tests.
// Outputs: Identical generation ownership and nonthrowing post semantics; never stores the post callback.
template <typename State, typename Post> bool request_repaint_transition(State& state, Post&& post) noexcept {
    static_assert(std::is_nothrow_invocable_r_v<bool, Post&>);
    auto observed = state.load();
    while ((observed & kRepaintRequestPending) == 0U) {
        const auto claimed = (observed + 2U) | kRepaintRequestPending;
        if (state.compare_exchange_strong(observed, claimed)) {
            if (std::forward<Post>(post)())
                return true;
            // Acknowledgement may have admitted a newer post; release only our failed generation.
            auto failed = claimed;
            static_cast<void>(state.compare_exchange_strong(failed, claimed & ~kRepaintRequestPending));
            return false;
        }
    }
    return true;
}

}  // namespace detail

// Purpose: Coalesce asynchronous native repaint notifications until their UI-thread acknowledgement.
// Inputs: A bounded nonthrowing platform-post operation; acknowledgement also permits minimization resets.
// Outputs: Owns queue-admission state only; never retains a window, callback or caller-owned storage.
class RepaintRequest {
  public:
    // Purpose: Admit one asynchronous post while suppressing duplicate requests.
    // Inputs: Nonthrowing post reports actual queue admission. Outputs: True for an admitted or pending notification.
    template <typename Post> bool request(Post&& post) noexcept {
        return detail::request_repaint_transition(state_, std::forward<Post>(post));
    }

    // Purpose: Release a consumed or explicitly invalidated repaint request.
    // Inputs: UI-thread message consumption or window-state reset. Outputs: Permits a subsequent native post.
    void acknowledge() noexcept {
        static_cast<void>(state_.fetch_and(~detail::kRepaintRequestPending));
    }

  private:
    // The low bit owns pending admission; the remaining bits distinguish successive owners, with unsigned wrap.
    std::atomic_uint64_t state_ = 0U;
};

}  // namespace flitzzip::app
