// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// End-to-end test of the Fcitx 5 front end: runs a real in-process fcitx5
// Instance, loads the built qingwu addon and replays key sequences through
// fcitx5's testfrontend, asserting commits and input panel contents. The
// structure follows fcitx5-chinese-addons' testpinyin.cpp.
//
// The exported testfrontend functions are declared here instead of including
// testing/testfrontend_public.h, which fcitx5-modules-dev does not ship.
#include <fcitx/addoninstance.h>
#include <fcitx/inputcontext.h>

FCITX_ADDON_DECLARE_FUNCTION(TestFrontend, createInputContext,
                             ICUUID(const std::string &));
FCITX_ADDON_DECLARE_FUNCTION(TestFrontend, destroyInputContext, void(ICUUID));
FCITX_ADDON_DECLARE_FUNCTION(TestFrontend, keyEvent,
                             void(ICUUID, const Key &, bool isRelease));
FCITX_ADDON_DECLARE_FUNCTION(TestFrontend, pushCommitExpectation,
                             void(std::string));

#include <fcitx-utils/event.h>
#include <fcitx-utils/eventdispatcher.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/keysym.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/standardpath.h>
#include <fcitx-utils/testing.h>
#include <fcitx/addonmanager.h>
#include <fcitx/candidatelist.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputmethodgroup.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>

#include <sys/stat.h>

#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#ifndef QINGWU_TEST_DATA_DIR
#define QINGWU_TEST_DATA_DIR "."
#endif
#ifndef QINGWU_TEST_BUILD_DIR
#define QINGWU_TEST_BUILD_DIR "."
#endif

using namespace fcitx;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            FCITX_FATAL() << "check failed at line " << __LINE__ << ": "     \
                          << #cond;                                          \
        }                                                                    \
    } while (0)

static void run_tests_part2(Instance* instance, const ICUUID& uuid,
                            InputContext* ic, const std::string& config_dir);

// Event loop sources must be kept alive: the returned handles remove their
// event when destroyed (testfrontend follows the same pattern).
static std::unique_ptr<EventSourceTime> next_phase_event;

static void type(Instance* instance, const ICUUID& uuid,
                 const std::vector<std::string>& keys) {
    auto* frontend = instance->addonManager().addon("testfrontend", true);
    for (const auto& k : keys) {
        frontend->call<ITestFrontend::keyEvent>(uuid, Key(k), false);
    }
}

static bool send_key_event(InputContext* ic, const Key& key) {
    KeyEvent event(ic, key, false);
    // Fcitx 5.0.x returns void here; 5.1.x returns bool. KeyEvent::accepted()
    // exists in both versions and reports whether the framework consumed it.
    ic->keyEvent(event);
    FCITX_INFO() << "KeyEvent key: " << key.toString()
                 << " isRelease: 0 accepted: " << event.accepted();
    return event.accepted();
}

static std::string first_candidate(InputContext* ic) {
    auto& panel = ic->inputPanel();
    auto list = panel.candidateList();
    CHECK(list);
    CHECK(list->size() > 0);
    return list->candidate(0).text().toString();
}

// The engine is driven through the real front end, so the expected commits
// are pushed before the keys that produce them (testfrontend compares
// synchronously and aborts on any mismatch, which CHECK-escapes this test).
static void run_tests_part1(Instance* instance, const ICUUID& uuid,
                            InputContext* ic, const std::string& config_dir) {
    auto* frontend = instance->addonManager().addon("testfrontend", true);
    CHECK(instance->inputMethodManager().entry("qingwu"));

    // ---- full pinyin + digit selection ----
    frontend->call<ITestFrontend::pushCommitExpectation>("你好");
    type(instance, uuid, {"n", "i", "h", "a", "o"});
    {
        auto list = ic->inputPanel().candidateList();
        CHECK(list);
        CHECK(ic->inputPanel().clientPreedit().toString() == "nihao");
        CHECK(list->size() == 9);  // default page_size
        CHECK(first_candidate(ic) == "你好");
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("1"), false);
        CHECK(!ic->inputPanel().candidateList());
    }

    // ---- out-of-range digits keep the composition alive ----
    // With page_size 9, "0" addresses the unshown 10th slot; it must not
    // flush "ni0" into the application.
    type(instance, uuid, {"n", "i"});
    {
        auto list = ic->inputPanel().candidateList();
        CHECK(list && list->size() == 9);
        CHECK(ic->inputPanel().clientPreedit().toString() == "ni");
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("0"), false);
        CHECK(ic->inputPanel().candidateList());
        CHECK(ic->inputPanel().clientPreedit().toString() == "ni");
        const std::string first = first_candidate(ic);
        frontend->call<ITestFrontend::pushCommitExpectation>(first);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("1"), false);
        CHECK(!ic->inputPanel().candidateList());
    }

    // ---- arrow keys edit the composition before the caret ----
    frontend->call<ITestFrontend::pushCommitExpectation>("你好");
    type(instance, uuid, {"n", "i", "h", "a", "o"});
    {
        auto preedit = ic->inputPanel().clientPreedit();
        CHECK(preedit.toString() == "nihao");
        CHECK(preedit.cursor() == 5);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Left"), false);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Left"), false);
        preedit = ic->inputPanel().clientPreedit();
        CHECK(preedit.cursor() == 3);
        // Insert a stray letter at the caret and remove it again: the
        // candidates must follow the corrected spelling.
        type(instance, uuid, {"x"});
        CHECK(ic->inputPanel().clientPreedit().toString() == "nihxao");
        CHECK(ic->inputPanel().clientPreedit().cursor() == 4);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("BackSpace"), false);
        CHECK(ic->inputPanel().clientPreedit().toString() == "nihao");
        CHECK(ic->inputPanel().clientPreedit().cursor() == 3);
        CHECK(first_candidate(ic) == "你好");
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("End"), false);
        CHECK(ic->inputPanel().clientPreedit().cursor() == 5);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("space"), false);
        CHECK(!ic->inputPanel().candidateList());
    }

    // ---- Caps Lock commits literal uppercase Latin ----
    frontend->call<ITestFrontend::pushCommitExpectation>("N");
    frontend->call<ITestFrontend::keyEvent>(
        uuid, Key(FcitxKey_n, KeyState::CapsLock), false);
    CHECK(!ic->inputPanel().candidateList());
    CHECK(ic->inputPanel().clientPreedit().toString().empty());

    // A pending spelling is flushed before the literal letter.
    frontend->call<ITestFrontend::pushCommitExpectation>("nihaoN");
    type(instance, uuid, {"n", "i", "h", "a", "o"});
    frontend->call<ITestFrontend::keyEvent>(
        uuid, Key(FcitxKey_n, KeyState::CapsLock), false);
    CHECK(!ic->inputPanel().candidateList());
    CHECK(ic->inputPanel().clientPreedit().toString().empty());

    // ---- space commits the first candidate ----
    frontend->call<ITestFrontend::pushCommitExpectation>("你好");
    type(instance, uuid, {"n", "i", "h", "a", "o", "space"});
    CHECK(!ic->inputPanel().candidateList());

    // ---- sentence / word lookup ----
    frontend->call<ITestFrontend::pushCommitExpectation>("我爱你");
    type(instance, uuid, {"w", "o", "a", "i", "n", "i", "space"});
    frontend->call<ITestFrontend::pushCommitExpectation>("你好");
    type(instance, uuid, {"n", "h", "space"});  // initials abbreviation

    // ---- Chinese punctuation with empty composition ----
    frontend->call<ITestFrontend::pushCommitExpectation>("，");
    type(instance, uuid, {","});

    // ---- quick mode: v + digit category + selection ----
    frontend->call<ITestFrontend::pushCommitExpectation>("，");
    type(instance, uuid, {"v", "1", "1"});
    CHECK(ic->inputPanel().clientPreedit().toString().empty());
    frontend->call<ITestFrontend::pushCommitExpectation>("α");
    type(instance, uuid, {"v", "7", "1"});
    frontend->call<ITestFrontend::pushCommitExpectation>("😀");
    type(instance, uuid, {"v", "9", "1"});
    CHECK(ic->inputPanel().clientPreedit().toString().empty());

    // ---- local toolbox: calculator keeps '-' and '=' as operators ----------
    // Outside the calculator FcitxKey_minus/equal stay page keys, so this also
    // checks that the front end only redirects them while the calculator runs.
    type(instance, uuid, {"v", "j", "s", "8"});
    frontend->call<ITestFrontend::keyEvent>(uuid, Key(FcitxKey_minus), false);
    type(instance, uuid, {"3"});
    CHECK(ic->inputPanel().clientPreedit().toString() == "vjs8-3");
    CHECK(first_candidate(ic) == "5");
    frontend->call<ITestFrontend::pushCommitExpectation>("5");
    frontend->call<ITestFrontend::keyEvent>(uuid, Key(FcitxKey_equal), false);
    CHECK(!ic->inputPanel().candidateList());
    CHECK(ic->inputPanel().clientPreedit().toString().empty());

    frontend->call<ITestFrontend::pushCommitExpectation>(
        "壹仟贰佰叁拾肆元伍角陆分");
    type(instance, uuid, {"v", "r", "m", "b", "1", "2", "3", "4"});
    frontend->call<ITestFrontend::keyEvent>(uuid, Key(FcitxKey_period), false);
    frontend->call<ITestFrontend::keyEvent>(uuid, Key(FcitxKey_5), false);
    frontend->call<ITestFrontend::keyEvent>(uuid, Key(FcitxKey_6), false);
    CHECK(first_candidate(ic) == "壹仟贰佰叁拾肆元伍角陆分");
    frontend->call<ITestFrontend::keyEvent>(uuid, Key("space"), false);
    CHECK(!ic->inputPanel().candidateList());

    frontend->call<ITestFrontend::pushCommitExpectation>("中");
    type(instance, uuid, {"v", "u", "n", "i", "4", "e", "2", "d", "space"});
    CHECK(!ic->inputPanel().candidateList());

    type(instance, uuid, {"v", "u", "u", "i", "d"});
    {
        const std::string generated = first_candidate(ic);
        CHECK(generated.size() == 36 && generated[14] == '4');
        frontend->call<ITestFrontend::pushCommitExpectation>(generated);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("space"), false);
        CHECK(!ic->inputPanel().candidateList());
    }

    // Page keys still page when no calculator expression is active.
    type(instance, uuid, {"n", "i"});
    {
        const std::string before = first_candidate(ic);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key(FcitxKey_equal), false);
        const std::string after = first_candidate(ic);
        CHECK(after != before);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key(FcitxKey_minus), false);
        CHECK(first_candidate(ic) == before);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Escape"), false);
    }

    // ---- take first/last character from the first multi-character word ----
    frontend->call<ITestFrontend::pushCommitExpectation>("你");
    type(instance, uuid, {"n", "i", "h", "a", "o"});
    frontend->call<ITestFrontend::keyEvent>(uuid, Key(FcitxKey_bracketleft), false);
    CHECK(ic->inputPanel().clientPreedit().toString().empty());
    frontend->call<ITestFrontend::pushCommitExpectation>("好");
    type(instance, uuid, {"n", "i", "h", "a", "o"});
    frontend->call<ITestFrontend::keyEvent>(uuid, Key(FcitxKey_bracketright), false);
    CHECK(ic->inputPanel().clientPreedit().toString().empty());

    // ---- paired punctuation: '(' commits （） and the matching ')' skips ----
    frontend->call<ITestFrontend::pushCommitExpectation>("（）");
    type(instance, uuid, {"(", ")"});
    CHECK(ic->inputPanel().clientPreedit().toString().empty());

    // ---- punctuation flushes the pending composition ----
    // Engine behavior (identical on fcitx4): the unconfirmed spelling goes
    // out raw, followed by the punctuation sign.
    frontend->call<ITestFrontend::pushCommitExpectation>("nihao，");
    type(instance, uuid, {"n", "i", "h", "a", "o", ","});

    // ---- Enter commits the raw spelling ----
    frontend->call<ITestFrontend::pushCommitExpectation>("nihao");
    type(instance, uuid, {"n", "i", "h", "a", "o", "Return"});

    // ---- Escape clears the composition ----
    type(instance, uuid, {"n", "i", "h", "a", "o", "Escape"});
    CHECK(!ic->inputPanel().candidateList());
    CHECK(ic->inputPanel().clientPreedit().toString().empty());
    frontend->call<ITestFrontend::pushCommitExpectation>("ni");
    type(instance, uuid, {"n", "i", "Return"});

    // ---- Backspace ----
    frontend->call<ITestFrontend::pushCommitExpectation>("nih");
    type(instance, uuid,
         {"n", "i", "h", "a", "o", "BackSpace", "BackSpace", "Return"});

    // ---- paging ----
    type(instance, uuid, {"n"});
    {
        const std::string before = first_candidate(ic);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Down"), false);
        const std::string after = first_candidate(ic);
        CHECK(before != after);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Up"), false);
        CHECK(first_candidate(ic) == before);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Escape"), false);
    }

    // ---- mouse/wheel paging + selecting a single char from page 2 ----
    // The candidate list owns arrow/wheel paging in classic-ui, while the
    // engine owns keyboard paging. Both must stay in sync so a character
    // hidden on page 2 (e.g. 臂 for "bi") is reachable by mouse and keyboard.
    type(instance, uuid, {"b", "i"});
    {
        auto list = ic->inputPanel().candidateList();
        CHECK(list);
        auto *pageable = list->toPageable();
        CHECK(pageable && pageable->hasNext());
        const std::string before = first_candidate(ic);
        pageable->next();
        const std::string after = first_candidate(ic);
        CHECK(after != before);
        CHECK(after == "臂");
        // Next key event mirrors the list page before digit selection.
        frontend->call<ITestFrontend::pushCommitExpectation>("臂");
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("1"), false);
        CHECK(!ic->inputPanel().candidateList());
    }
    type(instance, uuid, {"b", "i"});
    {
        auto list = ic->inputPanel().candidateList();
        CHECK(list);
        auto *pageable = list->toPageable();
        CHECK(pageable && pageable->hasNext());
        const std::string before = first_candidate(ic);
        pageable->next();
        const std::string target = first_candidate(ic);
        CHECK(target != before);
        // Mouse selection uses the absolute candidate index, not engine page.
        // (Learning may have promoted 臂 after the previous commit, so use the
        // candidate actually displayed on page 2 here.)
        frontend->call<ITestFrontend::pushCommitExpectation>(target);
        list->candidate(0).select(ic);
        CHECK(!ic->inputPanel().candidateList());
    }

    // ---- common app shortcuts pass through; Qingwu shortcuts edit/preview ---
    // Ctrl+C/V/X/A/S belong to the application even while composing. Qingwu
    // only consumes its own composition shortcuts while a spelling is open.
    CHECK(!send_key_event(ic, Key(FcitxKey_c, KeyState::Ctrl)));
    type(instance, uuid, {"n", "i", "h", "a", "o"});
    {
        for (KeySym sym : {FcitxKey_c, FcitxKey_v, FcitxKey_x, FcitxKey_a,
                           FcitxKey_s, FcitxKey_f}) {
            CHECK(!send_key_event(ic, Key(sym, KeyState::Ctrl)));
        }
        CHECK(ic->inputPanel().clientPreedit().toString() == "nihao");
        CHECK(ic->inputPanel().clientPreedit().cursor() == 5);

        // Ctrl+. / Ctrl+, page the candidate list like PageDown / PageUp.
        CHECK(send_key_event(ic, Key(FcitxKey_period, KeyState::Ctrl)));
        auto list = ic->inputPanel().candidateList();
        CHECK(list && list->toPageable());
        CHECK(list->toPageable()->currentPage() == 1);
        CHECK(ic->inputPanel().clientPreedit().toString() == "nihao");
        CHECK(send_key_event(ic, Key(FcitxKey_comma, KeyState::Ctrl)));
        list = ic->inputPanel().candidateList();
        CHECK(list && list->toPageable());
        CHECK(list->toPageable()->currentPage() == 0);

        // Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z undo and redo spelling edits without
        // touching the application text.
        CHECK(send_key_event(ic, Key(FcitxKey_z, KeyState::Ctrl)));
        CHECK(ic->inputPanel().clientPreedit().toString() == "niha");
        CHECK(send_key_event(ic, Key(FcitxKey_y, KeyState::Ctrl)));
        CHECK(ic->inputPanel().clientPreedit().toString() == "nihao");
        CHECK(send_key_event(ic, Key(FcitxKey_z, KeyState::Ctrl)));
        CHECK(ic->inputPanel().clientPreedit().toString() == "niha");
        CHECK(send_key_event(ic, Key(FcitxKey_z,
                                     KeyState::Ctrl_Shift)));
        CHECK(ic->inputPanel().clientPreedit().toString() == "nihao");

        // Ctrl+Backspace clears the pending composition; after that Ctrl+Z is
        // the application's again.
        CHECK(send_key_event(ic, Key(FcitxKey_BackSpace, KeyState::Ctrl)));
        CHECK(ic->inputPanel().clientPreedit().toString().empty());
        CHECK(!ic->inputPanel().candidateList());
        CHECK(!send_key_event(ic, Key(FcitxKey_z, KeyState::Ctrl)));
    }

    // ---- mouse click selection (CandidateWord::select) ----
    frontend->call<ITestFrontend::pushCommitExpectation>("你好");
    type(instance, uuid, {"n", "i", "h", "a", "o"});
    {
        auto list = ic->inputPanel().candidateList();
        CHECK(list);
        list->candidate(0).select(ic);
        CHECK(!ic->inputPanel().candidateList());
    }

    // ---- Shift+letter keeps composing ----
    frontend->call<ITestFrontend::pushCommitExpectation>("n");
    type(instance, uuid, {"Shift+n", "Return"});

    // ---- config hot reload via inotify ----
    // With the composition "n" open, rewrite config.json the way
    // qingwu-config does (write + close). The addon's inotify watch reloads
    // the engine and redraws focused input contexts.
    const std::string config_file = config_dir + "/qingwu/config.json";
    type(instance, uuid, {"n"});
    {
        std::ofstream out(config_file, std::ios::trunc);
        out << "{\"page_size\": 3, \"layout\": \"horizontal\"}";
        out.close();
        CHECK(out.good());
        // Continue after the event loop had a chance to deliver inotify.
        // Returning false ends this one-shot event. Do not destroy its handle
        // from inside the callback: Fcitx 5.0.x still accesses it afterwards.
        next_phase_event = instance->eventLoop().addTimeEvent(
            CLOCK_MONOTONIC, now(CLOCK_MONOTONIC) + 500000, 0,
            [instance, uuid, ic, config_dir](EventSourceTime*, uint64_t) {
                run_tests_part2(instance, uuid, ic, config_dir);
                return false;
            });
    }
}

static void run_tests_part2(Instance* instance, const ICUUID& uuid,
                            InputContext* ic, const std::string& config_dir) {
    auto* frontend = instance->addonManager().addon("testfrontend", true);
    {
        auto list = ic->inputPanel().candidateList();
        CHECK(list);
        if (!list || list->size() > 3) {
            FCITX_ERROR() << "inotify reload probe: list size="
                          << (list ? list->size() : -1) << " preedit=["
                          << ic->inputPanel().clientPreedit().toString()
                          << "]";
        }
        CHECK(list->size() <= 3);
        CHECK(list->layoutHint() == CandidateLayoutHint::Horizontal);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Escape"), false);
    }

    // ---- direct reload path (what the tray's ReloadAddonConfig reaches) ----
    {
        auto* addon = instance->addonManager().addon("qingwu", true);
        CHECK(addon);
        std::ofstream out(config_dir + "/qingwu/config.json", std::ios::trunc);
        out << "{\"page_size\": 7}";
        out.close();
        CHECK(out.good());
        addon->reloadConfig();
        type(instance, uuid, {"n"});
        auto list = ic->inputPanel().candidateList();
        CHECK(list);
        CHECK(list->size() <= 7);
        CHECK(list->layoutHint() == CandidateLayoutHint::Vertical);
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Escape"), false);
    }

    // ---- shuangpin and fuzzy schemes work through the real front end ----
    {
        auto* addon = instance->addonManager().addon("qingwu", true);
        const std::string config_file = config_dir + "/qingwu/config.json";
        {
            std::ofstream out(config_file, std::ios::trunc);
            out << "{\"shuangpin\": \"xiaohe\"}";
        }
        addon->reloadConfig();
        frontend->call<ITestFrontend::pushCommitExpectation>("你好");
        type(instance, uuid, {"n", "i", "h", "c", "space"});
        CHECK(ic->inputPanel().clientPreedit().toString().empty());

        {
            std::ofstream out(config_file, std::ios::trunc);
            out << "{\"fuzzy\": 1}";
        }
        addon->reloadConfig();
        // z/zh fuzzy: zongguo resolves to 中国 as the top candidate (the
        // frequency-ranked DP/exact pipeline no longer inserts a greedy
        // zong-guó sentence above the exact zhongguo result).
        frontend->call<ITestFrontend::pushCommitExpectation>("中国");
        type(instance, uuid,
             {"z", "o", "n", "g", "g", "u", "o", "space"});
        CHECK(ic->inputPanel().clientPreedit().toString().empty());

        {
            std::ofstream out(config_file, std::ios::trunc);
            out << "{\"fuzzy\": 896}";
        }
        addon->reloadConfig();
        // f/h + ian/iang + uan/uang: qian resolves to 强 (candidate 2).
        frontend->call<ITestFrontend::pushCommitExpectation>("强");
        type(instance, uuid, {"q", "i", "a", "n", "2"});
        CHECK(ic->inputPanel().clientPreedit().toString().empty());

        {
            std::ofstream out(config_file, std::ios::trunc);
            out << "{}";
        }
        addon->reloadConfig();
    }

    // ---- traditional output hot switch through the real candidate list ----
    {
        auto* addon = instance->addonManager().addon("qingwu", true);
        const std::string config_file = config_dir + "/qingwu/config.json";
        {
            std::ofstream out(config_file, std::ios::trunc);
            out << "{\"traditional\": true}";
        }
        addon->reloadConfig();
        type(instance, uuid, {"z", "h", "o", "n", "g", "g", "u", "o"});
        CHECK(first_candidate(ic) == "中國");
        frontend->call<ITestFrontend::pushCommitExpectation>("中國");
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("space"), false);
        CHECK(!ic->inputPanel().candidateList());

        // Phrase table context: 头发 -> 頭髮, not 頭發.
        type(instance, uuid, {"t", "o", "u", "f", "a"});
        CHECK(first_candidate(ic) == "頭髮");
        frontend->call<ITestFrontend::pushCommitExpectation>("頭髮");
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("space"), false);
        CHECK(!ic->inputPanel().candidateList());

        {
            std::ofstream out(config_file, std::ios::trunc);
            out << "{}";
        }
        addon->reloadConfig();
        type(instance, uuid, {"t", "o", "u", "f", "a"});
        CHECK(first_candidate(ic) == "头发");
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Escape"), false);
    }

    // ---- staged user-dictionary edit applies via reloadConfig ----
    {
        const std::string data_dir =
            std::string(getenv("XDG_DATA_HOME")) + "/qingwu";
        mkdir(data_dir.c_str(), 0755);
        const std::string pending = data_dir + "/user.import.tsv";
        {
            std::ofstream out(pending, std::ios::trunc);
            out << "#replace\n你好\t1\n";
        }
        auto* addon = instance->addonManager().addon("qingwu", true);
        CHECK(addon);
        addon->reloadConfig();
        std::ifstream leftover(pending);
        CHECK(!leftover.good());
        std::ifstream saved(data_dir + "/user.tsv");
        CHECK(saved.good());
    }

    // ---- deactivate / reactivate with Ctrl+Space ----
    {
        const auto& group = instance->inputMethodManager().currentGroup();
        FCITX_ERROR() << "group probe: name=" << group.name()
                      << " items=" << group.inputMethodList().size()
                      << " entry_kb="
                      << (instance->inputMethodManager().entry("testkb") ? "yes"
                                                                         : "no")
                      << " entry_qingwu="
                      << (instance->inputMethodManager().entry("qingwu") ? "yes"
                                                                        : "no");
    }
    type(instance, uuid, {"n", "i"});
    CHECK(ic->inputPanel().candidateList());
    bool consumed = send_key_event(ic, Key("Control+space"));
    CHECK(consumed);  // the toggle hotkey is swallowed by the core
    CHECK(!ic->inputPanel().candidateList());
    consumed = send_key_event(ic, Key("n"));
    CHECK(!consumed);  // forwarded verbatim while deactivated
    CHECK(!ic->inputPanel().candidateList());
    frontend->call<ITestFrontend::keyEvent>(uuid, Key("Control+space"), false);
    consumed = send_key_event(ic, Key("n"));
    CHECK(consumed);  // composing again after reactivation
    frontend->call<ITestFrontend::keyEvent>(uuid, Key("Escape"), false);

    frontend->call<ITestFrontend::destroyInputContext>(uuid);
    instance->exit();
}

int main() {
    // Hermetic per-user state: the engine reads ~/.config/qingwu/config.json
    // and writes ~/.local/share/qingwu/user.tsv via XDG env vars.
    std::string tmpl_str = "/tmp/qingwu-fcitx5-test-XXXXXX";
    std::vector<char> tmpl(tmpl_str.begin(), tmpl_str.end());
    tmpl.push_back('\0');
    char* dir = mkdtemp(tmpl.data());
    CHECK(dir != nullptr);
    std::string config_home = std::string(dir) + "/config";
    std::string data_home = std::string(dir) + "/data";
    mkdir(config_home.c_str(), 0755);
    mkdir(data_home.c_str(), 0755);
    mkdir((config_home + "/qingwu").c_str(), 0755);
    setenv("QINGWU_CONFIG_DIR", config_home.c_str(), 1);
    setenv("XDG_CONFIG_HOME", config_home.c_str(), 1);
    setenv("XDG_DATA_HOME", data_home.c_str(), 1);
    // The addon is compiled with the install-time data dir; point it at the
    // freshly generated dictionaries in the build tree.
    setenv("QINGWU_DATA_DIR", QINGWU_TEST_DATA_DIR, 1);

    setupTestingEnvironment(
        QINGWU_TEST_BUILD_DIR, {"fcitx5"},
        {"test/fcitx5", StandardPath::fcitxPath("pkgdatadir")});
    char arg0[] = "qingwu-fcitx5-test";
    char arg1[] = "--disable=all";
    // testim provides the pass-through "testkb" entry so the group is a real
    // two-member list: while deactivated, keys are forwarded verbatim.
    char arg2[] = "--enable=testfrontend,qingwu,testim";
    char* argv[] = {arg0, arg1, arg2};
    Instance instance(3, argv);
    instance.addonManager().registerDefaultLoader(nullptr);

    EventDispatcher dispatcher;
    dispatcher.attach(&instance.eventLoop());
    dispatcher.schedule([&instance]() {
        // Addon loading and IM group setup must happen once the instance is
        // running (see fcitx5-chinese-addons testpinyin.cpp).
        auto* frontend = instance.addonManager().addon("testfrontend", true);
        CHECK(frontend);
        auto group = instance.inputMethodManager().currentGroup();
        group.inputMethodList().clear();
        group.inputMethodList().push_back(InputMethodGroupItem("testkb"));
        group.inputMethodList().push_back(InputMethodGroupItem("qingwu"));
        group.setDefaultInputMethod("");
        instance.inputMethodManager().setGroup(std::move(group));

        auto uuid =
            frontend->call<ITestFrontend::createInputContext>("testapp");
        auto* ic = instance.inputContextManager().findByUUID(uuid);
        CHECK(ic);
        // Activate qingwu; fcitx5 core handles Ctrl+Space before the IM.
        frontend->call<ITestFrontend::keyEvent>(uuid, Key("Control+space"),
                                                false);
        run_tests_part1(&instance, uuid, ic,
                        std::string(getenv("QINGWU_CONFIG_DIR")));
    });
    instance.exec();
    return 0;
}
