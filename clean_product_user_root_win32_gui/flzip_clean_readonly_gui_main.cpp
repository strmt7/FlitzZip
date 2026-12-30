// Original independent Windows read-only GUI engineering entry point.
#if !defined(_WIN64) || !defined(_M_X64) || defined(_M_ARM64) || defined(_M_ARM64EC) || defined(_M_IX86)
#error FLITZ_CLEAN_ARCHIVE_GUI_WINDOWS_AMD64_ONLY
#endif
#include "flzip_clean_cli.hpp"
#include "flzip_user_root_archive_reader.hpp"
#include "flzip_user_root_win32_archive_calls.hpp"
#include "flitz/commerce/store_product_operation_policy_r0.hpp"
#include "flitz/ui/standard_win32_shell_r0.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>
#include <process.h>
#include <span>
#include <string_view>

namespace {
namespace cli = flitzzip::clean_cli;
namespace snap = flitzzip::clean_user_root_snapshot;
namespace native = snap::native_adapter;
namespace policy = flitz::commerce::product_r0;
namespace ui = flitz::ui::win32_r0;

enum class Phase { ready, starting, running, known_terminal, held_unknown };
enum class Cell : unsigned { idle, entered, success, refused, unknown };

class Application final : public ui::Client {
  public:
    Application() = default;
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;

    [[nodiscard]] bool possible_worker() const noexcept override {
        return phase_ == Phase::starting || phase_ == Phase::running || phase_ == Phase::held_unknown;
    }
    [[nodiscard]] bool held_unknown() const noexcept override {
        return phase_ == Phase::held_unknown;
    }
    void stop_only() noexcept override {
        stop_.store(true, std::memory_order_release);
    }
    void action(ui::Shell& shell, ui::Action kind) noexcept override {
        if (shell.terminal())
            return;
        if (kind == ui::Action::close) {
            if (held_unknown())
                shell.close_unknown();
            else if (possible_worker())
                cancel(shell);
            else
                shell.close_known();
            return;
        }
        if (kind == ui::Action::cancel) {
            if (phase_ == Phase::running)
                cancel(shell);
            return;
        }
        if (phase_ != Phase::ready)
            return;  // one operation per engineering window
        if (kind == ui::Action::help) {
            const auto help = shell.status(L"List shows metadata; Verify checks CRCs, not authenticity. Create and "
                                           L"extract are unavailable in this read-only window.");
            if (help == ui::TextResult::known_refused)
                phase_ = Phase::known_terminal;
            return;
        }
        start(shell, kind);
    }
    void tick(ui::Shell& shell) noexcept override {
        if (phase_ != Phase::running || shell.terminal())
            return;
        // Fixed engineering observation deadline, not a production workload cap.
        // On expiry retain the possible owner, never terminate a thread.
        if (GetTickCount64() - started_ >= 60000ULL) {
            fence(shell);
            return;
        }
        if (!thread_identity()) {
            fence(shell);
            return;
        }
        const DWORD waited = WaitForSingleObject(handle_, 0U);
        if (waited == WAIT_TIMEOUT)
            return;
        if (waited != WAIT_OBJECT_0) {
            fence(shell);
            return;
        }
        if (!thread_identity()) {
            fence(shell);
            return;
        }
        const auto cell = cell_.load(std::memory_order_acquire);
        DWORD code{};
        if (duplicate_entry_.load(std::memory_order_acquire) || entry_.load(std::memory_order_acquire) != thread_id_ ||
            entry_process_.load(std::memory_order_acquire) != process_id_ || !GetExitCodeThread(handle_, &code) ||
            (cell != Cell::success && cell != Cell::refused) || code != (cell == Cell::success ? 81U : 82U)) {
            fence(shell);
            return;
        }
        // Only proven signaled, natural terminal and ordinary reader custody
        // allow a single known close. Unknown never reaches CloseHandle.
        if (!CloseHandle(handle_)) {
            fence(shell);
            return;
        }
        handle_ = nullptr;
        phase_ = Phase::known_terminal;
        if (!shell.enable_cancel(false) || shell.terminal())
            return;
        if (cell == Cell::refused || presentation_refused_) {
            static_cast<void>(shell.status(L"Read-only operation refused or stopped. No result accepted."));
            return;
        }
        const auto shown = shell.show_result(std::wstring_view(output_.data(), output_size_));
        if (shown == ui::TextResult::unknown || shell.terminal())
            return;
        if (shown != ui::TextResult::exact) {
            static_cast<void>(shell.status(L"Result display refused. No result accepted."));
            return;
        }
        // Data may already be visible. A stable status failure is not a hidden
        // result claim and not accepted completion. Never hide/retry afterward.
        const auto marked = shell.status(L"Read-only operation completed.");
        if (marked == ui::TextResult::unknown || shell.terminal())
            return;
        if (!shell.visible_result())
            return;
        if (marked != ui::TextResult::exact)
            presentation_refused_ = true;
    }
    ui::Shell shell{};

  private:
    std::atomic_bool stop_{false};
    native::Win32ArchiveCalls calls_{};
    native::ArchiveReader reader_{calls_, std::as_bytes(std::span{&calls_, 1U}), stop_};
    cli::CommandPlan plan_{};
    cli::State state_{};
    ui::Shell::Input root_{}, leaf_{};
    std::size_t root_size_{}, leaf_size_{};
    std::array<wchar_t, ui::Shell::result_cap + 1U> output_{};
    std::size_t output_size_{};
    std::atomic<Cell> cell_{Cell::idle};
    std::atomic<unsigned> entry_{0U};
    std::atomic<DWORD> entry_process_{0U};
    std::atomic_bool duplicate_entry_{false};
    inline static std::atomic<Application*> owner_{nullptr};
    HANDLE handle_{};
    DWORD process_id_{};
    unsigned thread_id_{};
    ULONGLONG started_{};
    Phase phase_{Phase::ready};
    bool cancellation_requested_{}, presentation_refused_{};

    [[nodiscard]] bool thread_identity() const noexcept {
        return handle_ != nullptr && thread_id_ != 0U && process_id_ != 0U && GetThreadId(handle_) == thread_id_ &&
               GetProcessIdOfThread(handle_) == process_id_;
    }
    void known_refusal(ui::Shell& shell) noexcept {
        phase_ = Phase::known_terminal;
        static_cast<void>(shell.status(L"Input or operation refused. Close this window and retry in a new window."));
    }
    void fence(ui::Shell& shell) noexcept {
        if (shell.terminal() || phase_ == Phase::held_unknown)
            return;
        phase_ = Phase::held_unknown;
        // No shutdown, force or retirement inferred. One independently
        // qualified fixed status, and only if exact, one cancel disable.
        const auto status = shell.status(L"Worker ownership unassessed. Close the window to stop this session.");
        if (status == ui::TextResult::exact && !shell.terminal())
            static_cast<void>(shell.enable_cancel(false));
    }
    void cancel(ui::Shell& shell) noexcept {
        if (cancellation_requested_ || shell.terminal() || held_unknown())
            return;
        using namespace policy;
        if (decide({Product::zip, Action::cancel_owned, Intent::ordinary}, nullptr, {}) !=
            Admission::owned_retirement_only) {
            fence(shell);
            return;
        }
        cancellation_requested_ = true;
        stop_only();
        const auto status = shell.status(L"Stop requested; waiting for the owned worker.");
        if (status == ui::TextResult::known_refused)
            presentation_refused_ = true;
        if (status != ui::TextResult::exact || shell.terminal())
            return;
        static_cast<void>(shell.enable_cancel(false));
    }
    void start(ui::Shell& shell, ui::Action kind) noexcept {
        if (kind != ui::Action::list && kind != ui::Action::verify) {
            known_refusal(shell);
            return;
        }
        if (!shell.freeze_inputs() || shell.terminal())
            return;
        const auto root_read = shell.input(false, root_, root_size_);
        if (root_read != ui::TextResult::exact) {
            if (root_read == ui::TextResult::known_refused && !shell.terminal())
                known_refusal(shell);
            return;
        }
        const auto leaf_read = shell.input(true, leaf_, leaf_size_);
        if (leaf_read != ui::TextResult::exact) {
            if (leaf_read == ui::TextResult::known_refused && !shell.terminal())
                known_refusal(shell);
            return;
        }
        const std::array<std::u16string_view, 5U> args{{kind == ui::Action::list ? u"list" : u"verify",
                                                        u"--archive-root",
                                                        {root_.data(), root_size_},
                                                        u"--archive-leaf",
                                                        {leaf_.data(), leaf_size_}}};
        const auto action = kind == ui::Action::list ? policy::Action::zip_inspect : policy::Action::zip_verify;
        if (policy::decide({policy::Product::zip, action, policy::Intent::ordinary}, nullptr, {}) !=
                policy::Admission::ordinary_existing ||
            cli::parse(args, plan_, stop_) != cli::ParseStatus::ok ||
            plan_.command() != (kind == ui::Action::list ? cli::Command::list : cli::Command::verify)) {
            known_refusal(shell);
            return;
        }
        const auto status = shell.status(L"Reading the owned archive; no output file is created.");
        if (status != ui::TextResult::exact || shell.terminal()) {
            phase_ = Phase::known_terminal;
            return;
        }
        if (!shell.enable_cancel(true) || shell.terminal())
            return;
        process_id_ = GetCurrentProcessId();
        Application* expected_owner = nullptr;
        if (process_id_ == 0U || !owner_.compare_exchange_strong(expected_owner, this, std::memory_order_release,
                                                                 std::memory_order_relaxed)) {
            shell.ui_unknown();
            return;
        }
        phase_ = Phase::starting;
        started_ = GetTickCount64();
        // Nonmoving output slot in the process arena: even a zero result is
        // conservative held unknown, not proof the callback never entered.
        const auto raw = _beginthreadex(nullptr, 0U, worker, this, 0U, &thread_id_);
        if (raw == 0U) {
            fence(shell);
            return;
        }
        handle_ = reinterpret_cast<HANDLE>(raw);
        if (!thread_identity()) {
            fence(shell);
            return;
        }
        phase_ = Phase::running;
    }

    [[nodiscard]] bool append(std::wstring_view text) noexcept {
        if (output_size_ > ui::Shell::result_cap || text.size() > ui::Shell::result_cap - output_size_)
            return false;
        std::copy(text.begin(), text.end(), output_.begin() + static_cast<std::ptrdiff_t>(output_size_));
        output_size_ += text.size();
        return true;
    }
    [[nodiscard]] bool number(std::size_t value) noexcept {
        std::array<wchar_t, 3U * sizeof(std::size_t)> reverse{};
        std::size_t n = 0U;
        do {
            if (n == reverse.size())
                return false;
            reverse[n++] = static_cast<wchar_t>(L'0' + value % 10U);
            value /= 10U;
        } while (value != 0U);
        while (n != 0U) {
            --n;
            if (!append({reverse.data() + n, 1U}))
                return false;
        }
        return true;
    }
    [[nodiscard]] bool member_name(std::string_view name) noexcept {
        if (name.empty() || name.size() > snap::raw::max_path)
            return false;
        for (const char c : name) {
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '/' || c == '.' ||
                  c == '_' || c == '-'))
                return false;
            const wchar_t w = static_cast<wchar_t>(c);
            if (!append({&w, 1U}))
                return false;
        }
        return true;
    }
    [[nodiscard]] bool render(const cli::Result& result) noexcept {
        const auto receipt = reader_.observation();
        if (result.publication != cli::Publication::not_published || receipt.sticky_unknown || receipt.live_raw != 0U ||
            receipt.uncertain_raw != 0U || receipt.phase != native::ArchivePhase::retired ||
            state_.archive_life() != snap::Life::closed || result.members > snap::raw::max_members ||
            result.logical > snap::raw::max_logical)
            return false;
        if (result.reason == cli::Reason::metadata_only) {
            const auto entries = state_.listing();
            if (entries.size() != result.members || !append(L"Metadata only; member data CRCs not verified.\r\n"))
                return false;
            std::size_t logical = 0U;
            for (const auto& member : entries) {
                if (member.path_size > member.path.size() || member.size > snap::raw::max_member ||
                    member.size > snap::raw::max_logical - logical || !member_name(member.name()) || !append(L"  ") ||
                    !number(member.size) || !append(L" bytes\r\n"))
                    return false;
                logical += member.size;
            }
            if (logical != result.logical)
                return false;
        } else if (result.reason == cli::Reason::verified) {
            if (!append(L"Verified all member CRCs (not authenticity).\r\n"))
                return false;
        } else {
            return false;
        }
        return append(L"Members: ") && number(result.members) && append(L", logical bytes: ") &&
               number(result.logical) && append(L"\r\n");
    }
    static unsigned __stdcall worker(void* opaque) noexcept {
        auto* const owner = owner_.load(std::memory_order_acquire);
        if (owner == nullptr || opaque != owner)
            return 83U;
        auto& self = *owner;
        Cell expected = Cell::idle;
        if (!self.cell_.compare_exchange_strong(expected, Cell::entered, std::memory_order_acq_rel,
                                                std::memory_order_relaxed)) {
            self.duplicate_entry_.store(true, std::memory_order_release);
            return 83U;
        }
        const auto thread = GetCurrentThreadId();
        const auto process = GetCurrentProcessId();
        self.entry_.store(thread, std::memory_order_release);
        self.entry_process_.store(process, std::memory_order_release);
        if (thread == 0U || process == 0U || process != self.process_id_) {
            self.cell_.store(Cell::unknown, std::memory_order_release);
            return 83U;
        }
        const auto result = cli::dispatch(self.plan_, self.reader_, std::as_bytes(std::span{&self.reader_, 1U}),
                                          self.state_, self.stop_);
        const auto receipt = self.reader_.observation();
        const auto life = self.state_.archive_life();
        if (receipt.sticky_unknown || receipt.live_raw != 0U || receipt.uncertain_raw != 0U ||
            result.publication != cli::Publication::not_published ||
            (life != snap::Life::empty && life != snap::Life::closed)) {
            self.cell_.store(Cell::unknown, std::memory_order_release);
            return 83U;
        }
        if (result.code == 78U) {
            if (receipt.phase != native::ArchivePhase::unused && receipt.phase != native::ArchivePhase::retired) {
                self.cell_.store(Cell::unknown, std::memory_order_release);
                return 83U;
            }
            self.cell_.store(Cell::refused, std::memory_order_release);
            return 82U;
        }
        const auto command = self.plan_.command();
        if (result.code != 0U || receipt.phase != native::ArchivePhase::retired || life != snap::Life::closed ||
            !((command == cli::Command::list && result.reason == cli::Reason::metadata_only) ||
              (command == cli::Command::verify && result.reason == cli::Reason::verified))) {
            self.cell_.store(Cell::unknown, std::memory_order_release);
            return 83U;
        }
        if (!self.render(result)) {
            self.cell_.store(Cell::refused, std::memory_order_release);
            return 82U;
        }
        self.cell_.store(Cell::success, std::memory_order_release);
        return 81U;
    }
};
static_assert(sizeof(Application) <= 524288U);
}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    // No CRT destruction is an ownership proof. Both UI and possible worker
    // storage remain in this single process-lifetime arena until natural exit.
    alignas(Application) static std::byte arena[sizeof(Application)]{};
    auto& app = *::new (static_cast<void*>(arena)) Application{};
    if (!app.shell.open(instance, app))
        return 79;
    return app.shell.run();
}
