#include "native_window_visual_fixture.hpp"
#include "native_accessibility_apartment.hpp"
#include "native_window_queue_fence.hpp"
#include "app/extract_preview.hpp"
#include "cpio/cpio_adapter.hpp"
#include "zip/zip_adapter.hpp"

#include <oleacc.h>
#include <wrl/client.h>

namespace {

using namespace flitzzip_test::native_window;
using flitzzip_test::NativeAccessibilityApartment;
using namespace std::chrono_literals;

// Observe asynchronous metadata through the actual Queue cells before using the selected inputs.
// Compare the type text of each expected row in the owned window.
void require_native_queue_types(HWND window, const std::vector<std::wstring_view>& types) {
    REQUIRE_TRUE(!types.empty() && types.size() <= 2U);
    const auto dpi = GetDpiForWindow(window);
    const auto scale = [dpi](int value) { return MulDiv(value, static_cast<int>(dpi), 96); };
    RECT client{};
    REQUIRE_TRUE(GetClientRect(window, &client) != FALSE);
    QueueCapture frame(client.right, client.bottom);
    const int available = std::max(scale(360), static_cast<int>(client.right) - scale(flitzzip::app::kRailWidth) -
                                                   scale(2 * flitzzip::app::kPageInsetX) -
                                                   scale(flitzzip::app::kQueueCheckboxColumnWidth) - scale(22));
    const auto widths = flitzzip::app::fit_table_columns(std::array<double, 4>{276, 100, 96, 468},
                                                         flitzzip::app::kQueueColumnMinimums, available, dpi);
    auto first_cell = first_queue_size_cell(window);
    first_cell.left += widths[1];
    first_cell.right = first_cell.left + widths[2] - scale(16);
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    do {
        HiddenController::send(window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(frame.dc()), PRF_CLIENT);
        bool complete = true;
        for (std::size_t row = 0; row < types.size(); ++row) {
            auto cell = first_cell;
            OffsetRect(&cell, 0, scale(flitzzip::app::kQueueRowHeight) * static_cast<int>(row));
            complete = native_cell_text_matches(frame.dc(), cell, dpi, types[row]) && complete;
        }
        if (complete) {
            return;
        }
        std::this_thread::sleep_for(10ms);
    } while (std::chrono::steady_clock::now() < deadline);
    throw std::runtime_error("Queue rows did not display their expected types");
}

// Purpose: Reach the real extraction consumer through Queue admission, navigation and destination selection.
// Inputs: Owned hidden window, existing archive files and the fixture's isolated destination override.
// Outputs: Extract page form bounds; no worker is started and no private controller state is changed.
flitzzip::app::ExtractLayout prepare_native_extraction(HWND window,
                                                       const std::vector<std::filesystem::path>& archives) {
    for (const auto& archive : archives) {
        ControllerFixture::queue_path(window, archive);
    }
    require_native_queue_types(window, std::vector<std::wstring_view>(archives.size(), L"Archive"));
    click_native_navigation(window, 2);
    const auto layout = flitzzip::app::make_extract_layout(native_content_rect(window), GetDpiForWindow(window));
    click_native_control(window, layout.destination);
    return layout;
}

// Purpose: Produce a small valid ZIP for controller tests, whose oracle is independently specified plain bytes.
// Inputs: Existing bounded fixture source. Outputs: One archive outside the extraction destination.
std::filesystem::path create_native_extraction_archive(const ControllerFixture& fixture) {
    const auto archive = fixture.root / L"input.zip";
    flitzzip::compress_zip({fixture.input}, archive);
    return archive;
}

// Purpose: Locate the painted confirmation without reading private modal state.
// Inputs: Owned hidden HWND and its public DPI-scaled client/workspace geometry. Outputs: Dialog bounds.
RECT native_overwrite_panel(HWND window) {
    RECT client{};
    REQUIRE_TRUE(GetClientRect(window, &client) != FALSE);
    const auto content = native_content_rect(window);
    const auto dpi = static_cast<int>(GetDpiForWindow(window));
    const auto px = [dpi](int value) { return MulDiv(value, dpi, 96); };
    const int modal_left = content.left + (client.right - content.left - px(620)) / 2;
    const int modal_top = content.top + (content.bottom - content.top - px(258)) / 2;
    return {modal_left, modal_top, modal_left + px(620), modal_top + px(258)};
}

// Purpose: Locate the two visible overwrite actions from the public dialog geometry.
// Inputs: Owned hidden HWND. Outputs: Continue and Cancel hit rectangles in visual order.
std::array<RECT, 2> native_overwrite_actions(HWND window) {
    const auto modal = native_overwrite_panel(window);
    const auto dpi = static_cast<int>(GetDpiForWindow(window));
    const auto px = [dpi](int value) { return MulDiv(value, dpi, 96); };
    const int button_bottom = modal.bottom - px(22);
    const RECT cancel{modal.right - px(22) - px(110), button_bottom - px(36), modal.right - px(22), button_bottom};
    const RECT allow{cancel.left - px(12) - px(142), cancel.top, cancel.left - px(12), cancel.bottom};
    return {allow, cancel};
}

Microsoft::WRL::ComPtr<IAccessible> accessible_client(HWND window) {
    Microsoft::WRL::ComPtr<IAccessible> result;
    REQUIRE_EQ(AccessibleObjectFromWindow(window, OBJID_CLIENT, IID_IAccessible,
                                          reinterpret_cast<void**>(result.GetAddressOf())),
               S_OK);
    return result;
}

VARIANT accessible_child(LONG number) {
    VARIANT id{};
    id.vt = VT_I4;
    id.lVal = number;
    return id;
}

std::wstring accessible_name(IAccessible* object, LONG number) {
    BSTR value = nullptr;
    const HRESULT status = object->get_accName(accessible_child(number), &value);
    if (status != S_OK) {
        throw std::runtime_error("get_accName failed for child " + std::to_string(number) + " with HRESULT " +
                                 std::to_string(static_cast<unsigned long>(status)));
    }
    const std::wstring result(value, SysStringLen(value));
    SysFreeString(value);
    return result;
}

// A window can replace its client object during a COM call. Return the live root publishing the requested name.
Microsoft::WRL::ComPtr<IAccessible> wait_accessible_root(HWND window, std::wstring_view expected,
                                                         LONG child = CHILDID_SELF) {
    Microsoft::WRL::ComPtr<IAccessible> object;
    require_native_observation(
        [&] {
            object = accessible_client(window);
            BSTR value = nullptr;
            const HRESULT status = object->get_accName(accessible_child(child), &value);
            const bool matches = status == S_OK && value && std::wstring_view(value, SysStringLen(value)) == expected;
            SysFreeString(value);
            REQUIRE_TRUE(status == S_OK || status == S_FALSE || status == CO_E_OBJNOTCONNECTED);
            return matches;
        },
        "The expected accessible window did not appear");
    return object;
}

}  // namespace

// Opening an archive starts on Queue. The page buttons must work through the public Windows accessibility interface.
TEST_CASE(main_window_accessible_navigation_opens_extract_and_rejects_stale_pages) {
    NativeAccessibilityApartment apartment;
    NativeQueueFence fence;
    VisualSession ui;
    fence.attach(ui.window);
    const auto archive = create_native_extraction_archive(ui.fixture);
    ControllerFixture::queue_path(ui.window, archive);
    require_native_queue_types(ui.window, {L"Archive"});
    auto queue = wait_accessible_root(ui.window, L"Queue");
    const std::array buttons{L"Queue",  L"Compress", L"Extract", L"Security",  L"History",
                             L"System", L"Settings", L"About",   L"Add files", L"Add folder"};
    LONG count = 0;
    REQUIRE_EQ(queue->get_accChildCount(&count), S_OK);
    REQUIRE_EQ(count, static_cast<LONG>(buttons.size()));
    for (LONG index = 0; index < count; ++index) {
        const auto id = accessible_child(index + 1);
        REQUIRE_EQ(accessible_name(queue.Get(), id.lVal), buttons[index]);
        LONG x, y, width, height;
        REQUIRE_EQ(queue->accLocation(&x, &y, &width, &height, id), S_OK);
        REQUIRE_TRUE(width > 0 && height > 0);
        VARIANT hit{};
        REQUIRE_EQ(queue->accHitTest(x + width / 2, y + height / 2, &hit), S_OK);
        REQUIRE_TRUE(hit.vt == VT_I4 && hit.lVal == id.lVal);
    }
    REQUIRE_EQ(queue->accDoDefaultAction(accessible_child(3)), S_OK);
    auto extract = wait_accessible_root(ui.window, L"Extract");
    REQUIRE_EQ(accessible_name(extract.Get(), 1), L"Preview");
    REQUIRE_EQ(accessible_name(extract.Get(), 4), L"Queue");
    REQUIRE_TRUE(FAILED(queue->accDoDefaultAction(accessible_child(1))));
    REQUIRE_EQ(extract->accDoDefaultAction(accessible_child(4)), S_OK);
    (void)wait_accessible_root(ui.window, L"Queue");
    ui.finish();
    fence.require_detached();
}

// Configure the real destination from an empty Extract page, then restore a newly queued archive there.
TEST_CASE(main_window_accessible_destination_precedes_archive_selection) {
    using flitzzip::app::RestoreAccessibility;
    NativeAccessibilityApartment apartment;
    NativeQueueFence fence;
    VisualSession ui;
    ReleaseOnExit release(ui.launcher.released);
    fence.attach(ui.window);
    click_native_navigation(ui.window, 2);
    auto empty = wait_accessible_root(ui.window, L"Extract");
    const auto preview = accessible_child(RestoreAccessibility::button_child);
    const auto start = accessible_child(RestoreAccessibility::form_start);
    const auto destination = accessible_child(RestoreAccessibility::form_destination);
    REQUIRE_EQ(accessible_name(empty.Get(), preview.lVal), L"Preview");
    REQUIRE_EQ(accessible_name(empty.Get(), start.lVal), L"Start");
    for (const auto& disabled : {preview, start}) {
        VARIANT state{};
        REQUIRE_EQ(empty->get_accState(disabled, &state), S_OK);
        REQUIRE_TRUE((state.lVal & STATE_SYSTEM_UNAVAILABLE) != 0 && (state.lVal & STATE_SYSTEM_FOCUSABLE) == 0);
        REQUIRE_EQ(empty->accDoDefaultAction(disabled), E_ACCESSDENIED);
        REQUIRE_EQ(empty->accSelect(SELFLAG_TAKEFOCUS, disabled), E_ACCESSDENIED);
    }
    REQUIRE_EQ(empty->accDoDefaultAction(destination), S_OK);
    auto configured = wait_accessible_root(ui.window, L"Destination: " + ui.fixture.output.wstring(), destination.lVal);
    REQUIRE_EQ(ui.launcher.attempts.load(), 0U);
    REQUIRE_EQ(configured->accDoDefaultAction(accessible_child(4)), S_OK);
    (void)wait_accessible_root(ui.window, L"Queue");
    const auto archive = create_native_extraction_archive(ui.fixture);
    ControllerFixture::queue_path(ui.window, archive);
    require_native_queue_types(ui.window, {L"Archive"});
    click_native_navigation(ui.window, 2);
    auto ready = wait_accessible_root(ui.window, L"Extract");
    REQUIRE_EQ(accessible_name(ready.Get(), destination.lVal), L"Destination: " + ui.fixture.output.wstring());
    REQUIRE_TRUE(FAILED(configured->accDoDefaultAction(start)));
    release.release();
    REQUIRE_EQ(ready->accDoDefaultAction(start), S_OK);
    require_native_observation([&] { return ui.launcher.completed.load() == 1U; },
                               "the configured restore did not finish");
    REQUIRE_EQ(read_native_fixture(ui.fixture.output / L"source.txt"), read_native_fixture(ui.fixture.input));
    ui.finish(1, 1);
    fence.require_detached();
}

// A checked ZIP goes offline after both archives were admitted. The painted field and the public controls
// identify it, and starting the recovered batch writes both original payloads to their own destinations.
TEST_CASE(main_window_extract_missing_checked_archive_blocks_both_actions_until_recovery) {
    using flitzzip::app::RestoreAccessibility;
    NativeAccessibilityApartment apartment;
    VisualSession ui;
    ReleaseOnExit release(ui.launcher.released);
    const auto first = create_native_extraction_archive(ui.fixture);
    const auto second = ui.fixture.root / "regional-quarterly-reports-before-reconciliation.zip";
    const auto offline = ui.fixture.root / "peer.offline";
    std::filesystem::copy_file(first, second);
    const auto form = prepare_native_extraction(ui.window, {first, second});
    ui.require_field(form.archive, L"Multiple selected archives", false);
    std::filesystem::rename(second, offline);
    const auto queued = flitzzip::windows_regular_path(second).wstring();
    const auto require_blocked = [&](const std::wstring& reason) {
        ui.require_field(form.archive, reason, false, true, 10s);
        auto blocked = wait_accessible_root(ui.window, L"Extract");
        for (const LONG child : {RestoreAccessibility::button_child, RestoreAccessibility::form_start}) {
            const auto id = accessible_child(child);
            VARIANT state{};
            REQUIRE_EQ(blocked->get_accState(id, &state), S_OK);
            REQUIRE_TRUE((state.lVal & STATE_SYSTEM_UNAVAILABLE) != 0);
            BSTR description = nullptr;
            REQUIRE_EQ(blocked->get_accDescription(id, &description), S_OK);
            const std::wstring spoken(description, SysStringLen(description));
            SysFreeString(description);
            REQUIRE_EQ(spoken, reason);
            REQUIRE_EQ(blocked->accDoDefaultAction(id), E_ACCESSDENIED);
        }
    };
    require_blocked(L"Missing archive \"" + queued + L"\". Restore it or uncheck it in Queue.");
    std::filesystem::create_directory(second);
    require_blocked(L"Archive is now a folder \"" + queued + L"\". Restore the file or uncheck it in Queue.");
    // A long recovery hint can be clipped in the field. Hover publishes the tooltip below it and leave removes it.
    const RECT below{form.archive.left + ui.px(32), form.archive.bottom + ui.px(8), form.archive.left + ui.px(72),
                     form.archive.bottom + ui.px(14)};
    const auto background = ui.pixels(below);
    HiddenController::send(ui.window, WM_MOUSEMOVE, 0,
                           MAKELPARAM(form.archive.left + ui.px(25), form.archive.bottom - ui.px(8)));
    HiddenController::send(ui.window, WM_TIMER, flitzzip::app::kTextTooltipTimer);
    REQUIRE_TRUE(ui.pixels(below) != background);
    HiddenController::send(ui.window, WM_MOUSELEAVE);
    REQUIRE_EQ(ui.pixels(below), background);
    click_native_control(ui.window, form.stop);
    click_native_control(ui.window, form.start);
    REQUIRE_EQ(ui.launcher.attempts.load(), 0U);
    REQUIRE_TRUE(std::filesystem::is_empty(ui.fixture.output));
    REQUIRE_TRUE(std::filesystem::remove(second));
    std::filesystem::rename(offline, second);
    ui.require_field(form.archive, L"Multiple selected archives", false, true, 10s);
    auto ready = wait_accessible_root(ui.window, L"Extract");
    release.release();
    REQUIRE_EQ(ready->accDoDefaultAction(accessible_child(RestoreAccessibility::form_start)), S_OK);
    require_native_observation([&] { return ui.launcher.completed.load() == 1U; }, "Recovered restore did not finish");
    for (const auto& archive : {first, second}) {
        REQUIRE_EQ(read_native_fixture(ui.fixture.output / archive.stem() / ui.fixture.input.filename()),
                   read_native_fixture(ui.fixture.input));
    }
    ui.finish(1, 1);
}

// A user who starts at an empty Queue can add their first archive or folder using Windows accessibility.
TEST_CASE(main_window_accessible_queue_pickers_populate_the_painted_rows) {
    NativeAccessibilityApartment apartment;
    flitzzip_test::ScopedEnvironment selected_files(L"FLITZZIP_GUI_SMOKE_FILE_SELECTION");
    flitzzip_test::ScopedEnvironment selected_folder(L"FLITZZIP_GUI_SMOKE_FOLDER_SELECTION");
    NativeQueueFence fence;
    VisualSession ui;
    ReleaseOnExit release(ui.launcher.released);
    auto scanning = ui.launcher.entered.get_future();
    fence.attach(ui.window);
    const auto archive = create_native_extraction_archive(ui.fixture);
    const auto folder = ui.fixture.root / "picked-folder";
    std::filesystem::create_directory(folder);
    selected_files.set(archive.c_str());
    selected_folder.set(folder.c_str());
    auto queue = wait_accessible_root(ui.window, L"Queue");
    const auto files = accessible_child(flitzzip::app::kPageCount + 1);
    const auto folders = accessible_child(flitzzip::app::kPageCount + 2);
    REQUIRE_EQ(accessible_name(queue.Get(), files.lVal), L"Add files");
    REQUIRE_EQ(accessible_name(queue.Get(), folders.lVal), L"Add folder");
    REQUIRE_EQ(queue->accDoDefaultAction(files), S_OK);
    require_native_queue_types(ui.window, {L"Archive"});
    REQUIRE_EQ(queue->accDoDefaultAction(folders), S_OK);
    require_native_queue_types(ui.window, {L"Archive", L"Folder"});
    require_native_observation(
        [&] {
            ui.paint();
            return scanning.wait_for(0s) == std::future_status::ready;
        },
        "the queued folder did not start a size scan");
    release.release();
    REQUIRE_EQ(queue->accDoDefaultAction(accessible_child(3)), S_OK);
    (void)wait_accessible_root(ui.window, L"Extract");
    REQUIRE_TRUE(FAILED(queue->accDoDefaultAction(files)));
    ui.finish(1, 1);
    fence.require_detached();
}

// The unpainted strip above Queue is not a page button. Compare the real highlighted page after each click.
TEST_CASE(main_window_navigation_gutter_keeps_active_page) {
    VisualSession ui;
    click_native_navigation(ui.window, 2);
    require_native_navigation_selection(ui.window, ui.frame.dc(), 2);
    const int first = ui.px(flitzzip::app::kTopBar) + ui.px(10);
    click_native_point(ui.window, {ui.px(40), first - 1});
    require_native_navigation_selection(ui.window, ui.frame.dc(), 2);
    click_native_point(ui.window, {ui.px(40), first});
    require_native_navigation_selection(ui.window, ui.frame.dc(), 0);
    ui.finish();
}

// Purpose: Preserve existing files on cancelled confirmation and keep overwrite approval local to one operation.
// Inputs: Real ZIP, pre-existing destination bytes, keyboard and mouse modal actions and a gated native extraction.
// Outputs: No work before approval, exact decoded bytes afterward, unrelated files intact and retry asks again.
TEST_CASE(main_window_extract_confirmation_cancel_retry_preserves_existing_files) {
    ControllerFixture fixture(false, true);
    const auto archive = create_native_extraction_archive(fixture);
    const auto target = fixture.output / L"source.txt";
    const auto sentinel = fixture.output / L"unrelated.txt";
    std::ofstream(target, std::ios::binary) << "existing user data";
    std::ofstream(sentinel, std::ios::binary) << "preserve unrelated file";
    GatedLauncher launcher;
    NativeQueueFence fence;
    auto entered = launcher.entered.get_future();
    HiddenController controller(launcher);
    ReleaseOnExit release(launcher.released);
    const auto window = controller.wait_window();
    fence.attach(window);
    const auto layout = prepare_native_extraction(window, {archive});
    const auto settings = read_native_fixture(flitzzip::app::settings_file_path());
    RECT client{};
    REQUIRE_TRUE(GetClientRect(window, &client) != FALSE);
    QueueCapture frame(client.right, client.bottom);
    unsigned jobs = 0;
    unsigned prompts = 0;
    const auto wait_job = [&] {
        ++jobs;
        const auto diagnostic = "extraction job " + std::to_string(jobs) + " did not finish (" +
                                std::to_string(launcher.attempts.load()) + " admitted)";
        require_native_observation([&] { return launcher.completed.load() == jobs; }, diagnostic.c_str());
        fence.drain(window);
        REQUIRE_EQ(launcher.attempts.load(), jobs);
    };
    const auto open_prompt = [&] {
        click_native_control(window, layout.start);
        if (jobs == 0) {
            REQUIRE_TRUE(entered.wait_for(3s) == std::future_status::ready);
            HiddenController::send(window, WM_NULL);
            REQUIRE_EQ(read_native_fixture(target), "existing user data");
            release.release();
        }
        wait_job();
        require_native_log_count("Extract: awaiting overwrite approval", ++prompts);
    };
    for (const auto cancel_key : {VK_RETURN, VK_ESCAPE}) {
        open_prompt();
        click_native_navigation(window, 6);
        HiddenController::send(window, WM_KEYDOWN, cancel_key);
        require_native_navigation_selection(window, frame.dc(), 2);
        REQUIRE_EQ(launcher.attempts.load(), jobs);
        REQUIRE_EQ(read_native_fixture(target), "existing user data");
    }
    open_prompt();
    HiddenController::send(window, WM_KEYDOWN, VK_LEFT);
    HiddenController::send(window, WM_KEYDOWN, VK_RETURN);
    wait_job();
    REQUIRE_EQ(read_native_fixture(target), "controller ownership fixture\n");
    REQUIRE_EQ(read_native_fixture(sentinel), "preserve unrelated file");
    require_native_navigation_selection(window, frame.dc(), 4);
    click_native_navigation(window, 2);
    open_prompt();
    HiddenController::send(window, WM_KEYDOWN, VK_RETURN);
    REQUIRE_EQ(launcher.attempts.load(), jobs);
    REQUIRE_EQ(read_native_fixture(flitzzip::app::settings_file_path()), settings);

    const auto actions = native_overwrite_actions(window);
    open_prompt();
    click_native_control(window, actions[1]);
    REQUIRE_EQ(launcher.attempts.load(), jobs);
    REQUIRE_EQ(read_native_fixture(target), "controller ownership fixture\n");
    open_prompt();
    click_native_control(window, actions[0]);
    wait_job();
    REQUIRE_EQ(read_native_fixture(target), "controller ownership fixture\n");
    REQUIRE_EQ(read_native_fixture(sentinel), "preserve unrelated file");
    REQUIRE_EQ(read_native_fixture(flitzzip::app::settings_file_path()), settings);
    HiddenController::send(window, WM_CLOSE);
    controller.require_closed();
    REQUIRE_TRUE(!launcher.release_timed_out.load());
    REQUIRE_EQ(read_native_fixture(fixture.input), "controller ownership fixture\n");
}

// Purpose: Allow Stop while Ask before overwriting is checking a captured request.
// Inputs: A gated worker, existing ZIP member and the real Extract Stop button.
// Outputs: No prompt or file change after Stop; a fresh attempt checks again and offers explicit approval.
TEST_CASE(main_window_extract_stop_before_destination_review_can_retry) {
    ControllerFixture fixture(false, true);
    const auto archive = create_native_extraction_archive(fixture);
    const auto target = fixture.output / L"source.txt";
    std::ofstream(target, std::ios::binary) << "keep existing file";
    GatedLauncher launcher;
    NativeQueueFence fence;
    auto entered = launcher.entered.get_future();
    HiddenController controller(launcher);
    ReleaseOnExit release(launcher.released);
    const auto window = controller.wait_window();
    fence.attach(window);
    const auto layout = prepare_native_extraction(window, {archive});
    click_native_control(window, layout.start);
    REQUIRE_TRUE(entered.wait_for(3s) == std::future_status::ready);
    click_native_control(window, layout.stop);
    release.release();
    require_native_observation([&] { return launcher.completed.load() == 1U; }, "stopped review did not finish");
    fence.drain(window);
    REQUIRE_EQ(read_native_fixture(target), "keep existing file");
    require_native_log_count("Extract: awaiting overwrite approval", 0U);
    require_native_log_count("Extract: stopped", 1U);
    click_native_navigation(window, 2);
    click_native_control(window, layout.start);
    require_native_observation([&] { return launcher.completed.load() == 2U; }, "retry review did not finish");
    fence.drain(window);
    require_native_log_count("Extract: awaiting overwrite approval", 1U);
    HiddenController::send(window, WM_KEYDOWN, VK_ESCAPE);
    REQUIRE_EQ(read_native_fixture(target), "keep existing file");
    HiddenController::send(window, WM_CLOSE);
    controller.require_closed();
    REQUIRE_TRUE(!launcher.release_timed_out.load());
}

// The accessible Stop action must cancel only its running restore and leave the next operation free to finish.
TEST_CASE(main_window_accessible_stop_preserves_destination_and_allows_retry) {
    NativeAccessibilityApartment apartment;
    NativeQueueFence fence;
    VisualSession ui;
    fence.attach(ui.window);
    const auto archive = create_native_extraction_archive(ui.fixture);
    const auto target = ui.fixture.output / L"source.txt";
    const auto layout = prepare_native_extraction(ui.window, {archive});
    auto form = wait_accessible_root(ui.window, L"Extract");
    ReleaseOnExit release(ui.launcher.released);
    auto entered = ui.launcher.entered.get_future();
    REQUIRE_EQ(form->accDoDefaultAction(accessible_child(2)), S_OK);
    REQUIRE_TRUE(entered.wait_for(3s) == std::future_status::ready);
    auto running = wait_accessible_root(ui.window, L"Extract");
    REQUIRE_EQ(accessible_name(running.Get(), 1), L"Stop");
    LONG count = 0;
    REQUIRE_EQ(running->get_accChildCount(&count), S_OK);
    REQUIRE_EQ(count, flitzzip::app::AccessibleOverwritePolicy::last_option);
    const auto hit_at_center = [&](const RECT& rect) {
        POINT center{(rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2};
        REQUIRE_TRUE(ClientToScreen(ui.window, &center));
        VARIANT hit{};
        REQUIRE_EQ(running->accHitTest(center.x, center.y, &hit), S_OK);
        REQUIRE_EQ(hit.vt, VT_I4);
        return hit.lVal;
    };
    REQUIRE_EQ(hit_at_center(layout.stop), 1L);
    REQUIRE_EQ(hit_at_center(layout.start), 2L);
    REQUIRE_EQ(accessible_name(running.Get(), 2), L"Running...");
    REQUIRE_EQ(running->accDoDefaultAction(accessible_child(2)), E_ACCESSDENIED);
    REQUIRE_EQ(hit_at_center(layout.destination), 3L);
    REQUIRE_TRUE(FAILED(form->accDoDefaultAction(accessible_child(2))));
    REQUIRE_EQ(running->accDoDefaultAction(accessible_child(1)), S_OK);
    fence.drain(ui.window);
    require_native_log_count("Extract: stop requested", 1U);
    release.release();
    require_native_observation([&] { return ui.launcher.completed.load() == 1U; }, "accessible Stop did not finish");
    fence.drain(ui.window);
    REQUIRE_TRUE(!std::filesystem::exists(target));
    REQUIRE_TRUE(FAILED(running->accDoDefaultAction(accessible_child(1))));
    click_native_navigation(ui.window, 2);
    form = wait_accessible_root(ui.window, L"Extract");
    REQUIRE_EQ(accessible_name(form.Get(), 2), L"Start");
    REQUIRE_EQ(form->accDoDefaultAction(accessible_child(2)), S_OK);
    require_native_observation([&] { return ui.launcher.completed.load() == 2U; }, "retry after Stop did not finish");
    REQUIRE_EQ(read_native_fixture(target), read_native_fixture(ui.fixture.input));
    ui.finish(2, 2);
    fence.require_detached();
}

// Purpose: Bind visible Extract controls to the actual overwrite policy without persisting unapplied choices.
// Inputs: One real ZIP, an existing target, keyboard dropdown choice and native toggle clicks on a hidden window.
// Outputs: Exact field/switch states, disabled ZIP encoding override, no prompt and exact target replacement.
TEST_CASE(main_window_extract_controls_drive_overwrite_without_prompt) {
    VisualSession ui;
    const auto archive = create_native_extraction_archive(ui.fixture);
    const auto target = ui.fixture.output / L"source.txt";
    std::ofstream(target, std::ios::binary) << "existing user data";
    const auto layout = prepare_native_extraction(ui.window, {archive});
    const auto settings = read_native_fixture(flitzzip::app::settings_file_path());
    // Purpose: Name the public field whose exact native glyph observation failed.
    // Inputs: Field, expected label and diagnostic name. Outputs: Exact match or attributed failure.
    const auto require_field = [&](const RECT& field, std::wstring_view expected, const char* name,
                                   bool enabled = true) {
        try {
            ui.require_field(field, expected, true, enabled);
        } catch (const std::exception& error) {
            throw std::runtime_error(std::string(name) + ": " + error.what());
        }
    };
    require_field(layout.overwrite_policy, L"Ask before overwriting", "default overwrite policy");
    ui.choose_option(layout.overwrite_policy, 1);
    require_field(layout.overwrite_policy, L"Overwrite without asking", "selected overwrite policy");
    require_field(layout.name_encoding, L"UTF-8", "ZIP member name encoding", false);
    click_native_control(ui.window, layout.name_encoding);
    require_field(layout.name_encoding, L"UTF-8", "disabled ZIP encoding override", false);

    const std::array toggles{std::pair{layout.validate_before_publish, true},
                             std::pair{layout.open_destination_after_extract, false}, std::pair{layout.sha, false},
                             std::pair{layout.defender, false}};
    for (const auto& [rect, initial] : toggles) {
        require_native_toggle(ui.window, ui.frame.dc(), rect, initial);
        click_native_control(ui.window, rect);
        require_native_toggle(ui.window, ui.frame.dc(), rect, !initial);
        click_native_control(ui.window, rect);
        require_native_toggle(ui.window, ui.frame.dc(), rect, initial);
    }

    auto entered = ui.launcher.entered.get_future();
    auto completed = ui.launcher.first_completed.get_future();
    ReleaseOnExit release(ui.launcher.released);
    click_native_control(ui.window, layout.start);
    REQUIRE_TRUE(entered.wait_for(3s) == std::future_status::ready);
    REQUIRE_EQ(ui.launcher.attempts.load(), 1U);
    REQUIRE_EQ(read_native_fixture(target), "existing user data");
    release.release();
    REQUIRE_TRUE(completed.wait_for(5s) == std::future_status::ready);
    HiddenController::send(ui.window, WM_TIMER, flitzzip::app::kClockTimer);
    REQUIRE_EQ(read_native_fixture(target), "controller ownership fixture\n");
    REQUIRE_EQ(read_native_fixture(flitzzip::app::settings_file_path()), settings);
    ui.finish(1, 1);
}

// Inspect a real ZIP twice and observe its member row changing after a file appears in the destination.
// Preview, row navigation and dismissal leave the fixture and the previously captured settings intact.
TEST_CASE(main_window_extract_preview_rechecks_destination_without_writing) {
    NativeQueueFence fence;
    VisualSession ui;
    fence.attach(ui.window);
    const auto archive = create_native_extraction_archive(ui.fixture);
    const auto target = ui.fixture.output / L"source.txt";
    const auto layout = prepare_native_extraction(ui.window, {archive});
    const auto settings = read_native_fixture(flitzzip::app::settings_file_path());
    const auto width = layout.area.right - layout.area.left;
    const int status_column = width >= ui.px(560) ? 79 : 64;
    const RECT member_status{layout.area.left + width * status_column / 100, layout.area.top + ui.px(76) + ui.px(28),
                             layout.area.right, layout.area.top + ui.px(76) + 2 * ui.px(28)};
    ReleaseOnExit release(ui.launcher.released);
    release.release();
    const auto preview = [&](unsigned attempt) {
        click_native_control(ui.window, layout.stop);
        require_native_observation([&] { return ui.launcher.completed.load() == attempt; },
                                   "archive contents preview did not complete");
        fence.drain(ui.window);
        return ui.pixels(member_status);
    };
    const auto available = preview(1);
    REQUIRE_TRUE(!std::filesystem::exists(target));
    ui.key(VK_END);
    REQUIRE_TRUE(ui.pixels(member_status) != available);
    ui.key(VK_HOME);
    REQUIRE_EQ(ui.pixels(member_status), available);
    ui.key(VK_ESCAPE);
    std::ofstream(target, std::ios::binary) << "preserve this file";
    const auto occupied = preview(2);
    REQUIRE_TRUE(occupied != available);
    click_native_control(ui.window, layout.start);
    REQUIRE_EQ(read_native_fixture(target), "preserve this file");
    REQUIRE_EQ(read_native_fixture(flitzzip::app::settings_file_path()), settings);
    ui.finish(2, 2);
    fence.require_detached();
}

// Query the public Windows accessibility interface from a separate apartment. Old child IDs cannot operate a new view.
TEST_CASE(main_window_extract_preview_accessible_members_and_actions) {
    NativeAccessibilityApartment apartment;
    NativeQueueFence fence;
    VisualSession ui;
    fence.attach(ui.window);
    const auto archive = create_native_extraction_archive(ui.fixture);
    const auto target = ui.fixture.output / L"source.txt";
    std::ofstream(target, std::ios::binary) << "original destination";
    prepare_native_extraction(ui.window, {archive});
    ReleaseOnExit release(ui.launcher.released);
    auto entered = ui.launcher.entered.get_future();
    auto form = wait_accessible_root(ui.window, L"Extract");
    REQUIRE_EQ(accessible_name(form.Get(), 1), L"Preview");
    REQUIRE_EQ(form->accDoDefaultAction(accessible_child(1)), S_OK);
    REQUIRE_TRUE(entered.wait_for(10s) == std::future_status::ready);
    release.release();
    require_native_observation([&] { return ui.launcher.completed.load() == 1; },
                               "accessible Preview did not open the archive");
    fence.drain(ui.window);
    auto contents = wait_accessible_root(ui.window, L"Archive contents");
    LONG count = 0;
    REQUIRE_EQ(contents->get_accChildCount(&count), S_OK);
    REQUIRE_EQ(count, 3L);
    REQUIRE_EQ(accessible_name(contents.Get(), 1), L"Back");
    REQUIRE_TRUE(accessible_name(contents.Get(), 2).find(archive.filename().wstring()) != std::wstring::npos);
    const auto member_name = accessible_name(contents.Get(), 3);
    const auto source_separator = archive.filename().wstring() + L"  \u2192  ";
    REQUIRE_TRUE(member_name.find(source_separator) != std::wstring::npos);
    for (const auto* expected : {L"source.txt", L"File", L"bytes", L"File exists"}) {
        REQUIRE_TRUE(member_name.find(expected) != std::wstring::npos);
    }
    REQUIRE_TRUE(FAILED(form->accDoDefaultAction(accessible_child(1))));
    REQUIRE_EQ(contents->accSelect(SELFLAG_TAKEFOCUS | SELFLAG_TAKESELECTION, accessible_child(3)), S_OK);
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    VARIANT selection{};
    do {
        VariantClear(&selection);
        REQUIRE_EQ(contents->get_accSelection(&selection), S_OK);
        if (selection.vt == VT_I4 && selection.lVal == 3) {
            break;
        }
        std::this_thread::sleep_for(10ms);
    } while (std::chrono::steady_clock::now() < deadline);
    REQUIRE_TRUE(selection.vt == VT_I4 && selection.lVal == 3);
    LONG x, y, width, height;
    REQUIRE_EQ(contents->accLocation(&x, &y, &width, &height, accessible_child(3)), S_OK);
    REQUIRE_TRUE(width > 0 && height > 0);
    VARIANT hit{};
    REQUIRE_EQ(contents->accHitTest(x + width / 2, y + height / 2, &hit), S_OK);
    REQUIRE_TRUE(hit.vt == VT_I4 && hit.lVal == 3);
    REQUIRE_EQ(contents->accSelect(SELFLAG_TAKESELECTION | SELFLAG_ADDSELECTION, accessible_child(3)), E_INVALIDARG);
    REQUIRE_EQ(contents->accSelect(SELFLAG_TAKESELECTION, accessible_child(1)), E_INVALIDARG);
    BSTR invalid = nullptr;
    REQUIRE_EQ(contents->get_accName(accessible_child(count + 1), &invalid), E_INVALIDARG);
    ui.key(VK_ESCAPE);
    REQUIRE_EQ(accessible_name(wait_accessible_root(ui.window, L"Extract").Get(), 1), L"Preview");
    REQUIRE_TRUE(FAILED(contents->accDoDefaultAction(accessible_child(1))));
    REQUIRE_EQ(read_native_fixture(target), "original destination");
    ui.finish(1, 1);
    fence.require_detached();
}

// Choose an overwrite policy through the same public objects a screen reader uses, then read the restored file.
TEST_CASE(main_window_accessible_overwrite_policy_controls_a_real_restore) {
    NativeAccessibilityApartment apartment;
    NativeQueueFence fence;
    VisualSession ui;
    fence.attach(ui.window);
    auto archive = create_native_extraction_archive(ui.fixture);
    const auto target = ui.fixture.output / L"source.txt";
    std::ofstream(target, std::ios::binary) << "previous contents";
    const auto layout = prepare_native_extraction(ui.window, {archive});
    ReleaseOnExit release(ui.launcher.released);
    auto form = wait_accessible_root(ui.window, L"Extract");
    LONG count = 0;
    REQUIRE_EQ(form->get_accChildCount(&count), S_OK);
    LONG field = 1;
    while (field <= count && accessible_name(form.Get(), field) != L"Overwrite policy") {
        ++field;
    }
    REQUIRE_TRUE(field <= count);
    const auto id = accessible_child(field);
    VARIANT role{};
    REQUIRE_EQ(form->get_accRole(id, &role), S_OK);
    REQUIRE_EQ(role.lVal, ROLE_SYSTEM_COMBOBOX);
    REQUIRE_EQ(form->accDoDefaultAction(id), S_OK);
    fence.drain(ui.window);
    VARIANT state{};
    REQUIRE_EQ(form->get_accState(id, &state), S_OK);
    REQUIRE_TRUE((state.lVal & STATE_SYSTEM_EXPANDED) != 0);
    const auto allow = accessible_child(field + 2);
    REQUIRE_EQ(accessible_name(form.Get(), allow.lVal), L"Overwrite without asking");
    LONG x, y, width, height;
    REQUIRE_EQ(form->accLocation(&x, &y, &width, &height, allow), S_OK);
    REQUIRE_TRUE(width > 0 && height > 0);
    VARIANT hit{};
    REQUIRE_EQ(form->accHitTest(x + width / 2, y + height / 2, &hit), S_OK);
    REQUIRE_TRUE(hit.vt == VT_I4 && hit.lVal == allow.lVal);
    REQUIRE_EQ(form->accSelect(SELFLAG_TAKESELECTION, allow), S_OK);
    fence.drain(ui.window);
    BSTR value = nullptr;
    REQUIRE_EQ(form->get_accValue(id, &value), S_OK);
    const std::wstring chosen(value, SysStringLen(value));
    SysFreeString(value);
    REQUIRE_EQ(chosen, L"Overwrite without asking");
    REQUIRE_EQ(form->get_accState(id, &state), S_OK);
    REQUIRE_TRUE((state.lVal & STATE_SYSTEM_COLLAPSED) != 0);
    REQUIRE_EQ(form->accDoDefaultAction(allow), E_ACCESSDENIED);
    ui.key(VK_TAB);
    ui.require_field(layout.overwrite_policy, chosen, true);
    REQUIRE_EQ(read_native_fixture(target), "previous contents");
    release.release();
    REQUIRE_EQ(form->accDoDefaultAction(accessible_child(2)), S_OK);
    require_native_observation([&] { return ui.launcher.completed.load() == 1U; }, "restore did not finish");
    REQUIRE_EQ(read_native_fixture(target), read_native_fixture(ui.fixture.input));
    ui.finish(1, 1);
    fence.require_detached();
}

// Approval names the same literal file in the painted field and the accessibility tree, and applies to one attempt.
TEST_CASE(main_window_accessible_overwrite_confirmation_cancel_retry_and_allow) {
    NativeAccessibilityApartment apartment;
    NativeQueueFence fence;
    VisualSession ui;
    fence.attach(ui.window);
    const auto member = ui.fixture.root / L"report & r.txt";
    std::filesystem::copy_file(ui.fixture.input, member);
    const auto archive = ui.fixture.root / L"input.zip";
    flitzzip::compress_zip({member}, archive);
    const auto target = ui.fixture.output / member.filename();
    const auto unrelated = ui.fixture.output / L"unrelated.txt";
    std::ofstream(target, std::ios::binary) << "keep until approved";
    std::ofstream(unrelated, std::ios::binary) << "preserve unrelated file";
    prepare_native_extraction(ui.window, {archive});
    ReleaseOnExit release(ui.launcher.released);
    release.release();
    const auto prompt = [&](unsigned attempt) {
        auto form = wait_accessible_root(ui.window, L"Extract");
        REQUIRE_EQ(accessible_name(form.Get(), 2), L"Start");
        REQUIRE_EQ(accessible_name(form.Get(), 3), L"Destination: " + ui.fixture.output.wstring());
        BSTR destination = nullptr;
        REQUIRE_EQ(form->get_accValue(accessible_child(3), &destination), S_OK);
        const std::wstring chosen(destination, SysStringLen(destination));
        SysFreeString(destination);
        REQUIRE_EQ(chosen, ui.fixture.output.wstring());
        REQUIRE_EQ(form->accDoDefaultAction(accessible_child(2)), S_OK);
        require_native_observation([&] { return ui.launcher.completed.load() == attempt; },
                                   "destination review did not finish");
        fence.drain(ui.window);
        auto dialog = wait_accessible_root(ui.window, L"Confirm overwrite");
        REQUIRE_EQ(accessible_name(dialog.Get(), CHILDID_SELF), L"Confirm overwrite");
        LONG children = 0;
        REQUIRE_EQ(dialog->get_accChildCount(&children), S_OK);
        REQUIRE_EQ(children, 3L);
        const auto text = accessible_name(dialog.Get(), 1);
        REQUIRE_TRUE(text.find(L"1 existing file") != std::wstring::npos);
        REQUIRE_TRUE(text.find(target.wstring()) != std::wstring::npos);
        REQUIRE_EQ(accessible_name(dialog.Get(), 2), L"Cancel");
        REQUIRE_EQ(accessible_name(dialog.Get(), 3), L"Allow overwrite");
        BSTR description = nullptr;
        REQUIRE_EQ(dialog->get_accDescription(accessible_child(2), &description), S_OK);
        const std::wstring spoken(description, SysStringLen(description));
        SysFreeString(description);
        REQUIRE_EQ(spoken, text);
        VARIANT state{};
        REQUIRE_EQ(dialog->get_accState(accessible_child(2), &state), S_OK);
        REQUIRE_TRUE(state.vt == VT_I4 && (state.lVal & STATE_SYSTEM_DEFAULT) != 0);
        const auto message = accessible_child(1);
        REQUIRE_EQ(dialog->accDoDefaultAction(message), S_FALSE);
        REQUIRE_EQ(dialog->accSelect(SELFLAG_TAKEFOCUS, message), E_INVALIDARG);
        return dialog;
    };
    auto first = prompt(1);
    const auto panel = native_overwrite_panel(ui.window);
    ui.require_field({panel.left + ui.px(24), panel.top + ui.px(132), panel.right - ui.px(24), panel.top + ui.px(186)},
                     target.wstring(), false);
    REQUIRE_EQ(first->accDoDefaultAction(accessible_child(2)), S_OK);
    (void)wait_accessible_root(ui.window, L"Extract");
    REQUIRE_EQ(read_native_fixture(target), "keep until approved");
    auto retry = prompt(2);
    REQUIRE_TRUE(FAILED(first->accDoDefaultAction(accessible_child(3))));
    REQUIRE_EQ(read_native_fixture(target), "keep until approved");
    REQUIRE_EQ(retry->accDoDefaultAction(accessible_child(3)), S_OK);
    require_native_observation([&] { return ui.launcher.completed.load() == 3; }, "approved extraction did not finish");
    REQUIRE_EQ(read_native_fixture(target), read_native_fixture(ui.fixture.input));
    REQUIRE_EQ(read_native_fixture(unrelated), "preserve unrelated file");
    ui.finish(3, 3);
    fence.require_detached();
}

// Purpose: Offer explicit member-name encoding only for an archive format that supports it.
// Inputs: One real CPIO source through Queue admission and native Extract dropdown interaction.
// Outputs: Both supported labels render exactly, and selection returns to UTF-8 without launching work.
TEST_CASE(main_window_extract_name_encoding_enabled_for_cpio) {
    VisualSession ui;
    const auto archive = ui.fixture.root / L"input.cpio";
    flitzzip::compress_cpio({ui.fixture.input}, archive);
    const auto layout = prepare_native_extraction(ui.window, {archive});
    ui.require_field(layout.name_encoding, L"UTF-8");
    ui.choose_option(layout.name_encoding, 1);
    ui.require_field(layout.name_encoding, L"Windows ANSI");
    ui.choose_option(layout.name_encoding, 0);
    ui.require_field(layout.name_encoding, L"UTF-8");
    ui.finish();
}

// Purpose: Route two equally named archives to distinct output directories in the actual GUI worker.
// Inputs: Two ZIPs with equal member names but different literal content; one normal batch admission.
// Outputs: Both independently expected byte sequences, distinct destinations, one worker and no premature output.
TEST_CASE(main_window_extract_batch_preserves_same_named_archive_contents) {
    ControllerFixture fixture;
    const auto second_source = fixture.root / L"second source" / L"source.txt";
    std::filesystem::create_directories(second_source.parent_path());
    std::ofstream(second_source, std::ios::binary) << "different archive payload\n";
    const auto first_archive = fixture.root / L"first" / L"sample.zip";
    const auto second_archive = fixture.root / L"second" / L"sample.zip";
    std::filesystem::create_directories(first_archive.parent_path());
    std::filesystem::create_directories(second_archive.parent_path());
    flitzzip::compress_zip({fixture.input}, first_archive);
    flitzzip::compress_zip({second_source}, second_archive);
    GatedLauncher launcher;
    auto entered = launcher.entered.get_future();
    auto completed = launcher.first_completed.get_future();
    HiddenController controller(launcher);
    ReleaseOnExit release(launcher.released);
    const auto window = controller.wait_window();
    const auto occupied = fixture.output / L"sample";
    std::filesystem::create_directory(occupied);
    const auto sentinel = occupied / L"unrelated.txt";
    std::ofstream(sentinel, std::ios::binary) << "keep unrelated file";
    const auto layout = prepare_native_extraction(window, {first_archive, second_archive});
    click_native_control(window, layout.start);
    REQUIRE_TRUE(entered.wait_for(3s) == std::future_status::ready);
    REQUIRE_EQ(launcher.attempts.load(), 1U);
    REQUIRE_TRUE(!std::filesystem::exists(occupied / L"source.txt"));
    REQUIRE_TRUE(!std::filesystem::exists(fixture.output / L"sample (2)"));
    release.release();
    REQUIRE_TRUE(completed.wait_for(5s) == std::future_status::ready);
    HiddenController::send(window, WM_TIMER, flitzzip::app::kClockTimer);
    REQUIRE_EQ(read_native_fixture(fixture.output / L"sample" / L"source.txt"), "controller ownership fixture\n");
    REQUIRE_EQ(read_native_fixture(fixture.output / L"sample (2)" / L"source.txt"), "different archive payload\n");
    REQUIRE_TRUE(!std::filesystem::exists(fixture.output / L"source.txt"));
    REQUIRE_EQ(read_native_fixture(sentinel), "keep unrelated file");
    require_native_log_count("Extract: awaiting overwrite approval", 0U);
    HiddenController::send(window, WM_CLOSE);
    controller.require_closed();
    REQUIRE_TRUE(!launcher.release_timed_out.load());
    REQUIRE_EQ(read_native_fixture(fixture.input), "controller ownership fixture\n");
    REQUIRE_EQ(read_native_fixture(second_source), "different archive payload\n");
}

// Purpose: Recover extraction admission after an actual thread-launch refusal without losing the captured inputs.
// Inputs: One valid ZIP, an instance-local launcher refusal and a successful native retry.
// Outputs: No publication on refusal; one completed extraction after retry with exact bytes and joined ownership.
TEST_CASE(main_window_extract_launch_refusal_then_retry_recovers) {
    ControllerFixture fixture;
    const auto archive = create_native_extraction_archive(fixture);
    GatedLauncher launcher;
    launcher.refuse_first = true;
    auto entered = launcher.entered.get_future();
    auto completed = launcher.first_completed.get_future();
    HiddenController controller(launcher);
    ReleaseOnExit release(launcher.released);
    const auto window = controller.wait_window();
    const auto layout = prepare_native_extraction(window, {archive});
    click_native_control(window, layout.start);
    REQUIRE_EQ(launcher.attempts.load(), 1U);
    REQUIRE_TRUE(std::filesystem::is_empty(fixture.output));
    click_native_control(window, layout.start);
    REQUIRE_TRUE(entered.wait_for(3s) == std::future_status::ready);
    REQUIRE_EQ(launcher.attempts.load(), 2U);
    REQUIRE_TRUE(std::filesystem::is_empty(fixture.output));
    release.release();
    REQUIRE_TRUE(completed.wait_for(5s) == std::future_status::ready);
    HiddenController::send(window, WM_TIMER, flitzzip::app::kClockTimer);
    REQUIRE_EQ(read_native_fixture(fixture.output / L"source.txt"), "controller ownership fixture\n");
    HiddenController::send(window, WM_CLOSE);
    controller.require_closed();
    REQUIRE_TRUE(!launcher.release_timed_out.load());
}
