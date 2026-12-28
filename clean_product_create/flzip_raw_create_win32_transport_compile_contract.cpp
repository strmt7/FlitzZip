// Compile-only translation unit. Not a native fixture, executable, package
// or authorization. The future exact admitted /c-only stock recipe must
// never link or invoke this translation unit.
#include "flzip_raw_create_win32_transport.hpp"

#include <atomic>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace flitzzip::clean_raw_v1_create::native_shape::win32::compile_contract {
static_assert(std::is_final_v<Win32Transport>);
static_assert(std::is_base_of_v<Transport, Win32Transport>);
static_assert(!std::is_copy_constructible_v<Win32Transport> && !std::is_copy_assignable_v<Win32Transport>);
static_assert(noexcept(Win32Transport(std::declval<const Plan&>(), std::declval<const Admission&>(), nullptr)));

// Emit the exact interface/vtable into a Windows object without an entry
// point or native operation. Heap allocation is explicit; never a large
// temporary stack owner. The constructor itself only binds inert evidence.
// Separate native admission and a different finite fixture are required.
[[nodiscard]] std::unique_ptr<Transport> construct_inert_for_object_only(const Plan& plan, const Admission& a,
                                                                         const std::atomic_bool* stop) noexcept {
    return std::unique_ptr<Transport>(new (std::nothrow) Win32Transport(plan, a, stop));
}
}  // namespace flitzzip::clean_raw_v1_create::native_shape::win32::compile_contract
