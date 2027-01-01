// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// Fcitx 5 input method front end. All pinyin logic lives in the
// framework-independent qingwu-core library; this file only translates
// Fcitx key events / display primitives to and from that engine.
//
// Design notes (mirroring src/fcitx/qingwu_addon.cpp where applicable):
//   * The engine owns composition, candidates, paging and punctuation. The
//     candidate list handed to the UI only ever contains the currently
//     visible page, exactly like the Fcitx 4 front end; digit selection,
//     space, paging etc. all run through Engine::process.
//   * Chinese/English switching follows the Fcitx 5 convention: tapping a
//     modifier hotkey (fcitx5 global config, AltTriggerKeys=Shift_L by
//     default) or Ctrl+Space toggles the whole input method in the core.
//     This addon therefore keeps the engine permanently in Chinese mode -
//     the engine's internal English submode (a Fcitx 4 presentation detail)
//     is disabled here, see QingwuAddon::applyConfigDefaults.
//   * ~/.config/qingwu/config.json is watched with inotify so qingwu-config
//     and the tray hot-reload the engine without restarting fcitx5, which
//     is what the Fcitx 4 addon achieves via its ReloadConfig hook.
#include <sys/inotify.h>
#include <unistd.h>

#include <fcitx-utils/event.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/keysym.h>
#include <fcitx-utils/keysymgen.h>
#include <fcitx-utils/log.h>
#include <fcitx/text.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addoninstance.h>
#include <fcitx/addonmanager.h>
#include <fcitx/candidatelist.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputmethodentry.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/userinterface.h>

#include <cerrno>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/engine.h"
#include "core/pet_notify.h"
#include "core/skin_fx_notify.h"

#ifndef QINGWU_DATA_DIR
#define QINGWU_DATA_DIR "/usr/share/qingwu/data"
#endif

#define QINGWU5_ERROR() FCITX_ERROR() << "[qingwu] "
#define QINGWU5_WARN() FCITX_WARN() << "[qingwu] "
#define QINGWU5_DEBUG() FCITX_DEBUG() << "[qingwu] "

namespace fcitx {

std::string installed_data_dir() {
    const char* override_dir = getenv("QINGWU_DATA_DIR");
    return override_dir && *override_dir ? override_dir : QINGWU_DATA_DIR;
}

// User configuration directory, mirroring config_file_path() in
// src/core/engine.cpp (kept in sync by the dictionary_pinyin tests).
std::string config_dir_path() {
    const char* xdg_config = getenv("XDG_CONFIG_HOME");
    std::string dir = (xdg_config && *xdg_config)
                          ? std::string(xdg_config)
                          : std::string(getenv("HOME") ? getenv("HOME") : ".") +
                                "/.config";
    dir += "/qingwu";
    return dir;
}

// Translates a normalized Fcitx 5 key into the engine's Key. The mapping is
// identical to make_key() in the Fcitx 4 front end, so both front ends feed
// the engine with the same key stream (replayable via tools/query.cpp).
qingwu::Key make_key(const Key& key, const qingwu::Engine& engine) {
    qingwu::Key result;
    const KeyStates states = key.states();
    result.ctrl = states.test(KeyState::Ctrl);
    result.alt = states.test(KeyState::Alt);
    result.shift = states.test(KeyState::Shift);
    // Super/Meta combos belong to the window manager, not to the IME.
    result.super = states.test(KeyState::Super) || states.test(KeyState::Super2) ||
                   states.test(KeyState::Hyper) || states.test(KeyState::Meta);

    const KeySym sym = key.sym();
    if (sym >= FcitxKey_a && sym <= FcitxKey_z) {
        result.kind = qingwu::KeyKind::kChar;
        result.ch = static_cast<char>('a' + (sym - FcitxKey_a));
    } else if (sym >= FcitxKey_A && sym <= FcitxKey_Z) {
        result.kind = qingwu::KeyKind::kChar;
        result.ch = static_cast<char>('A' + (sym - FcitxKey_A));
    } else if (sym >= FcitxKey_0 && sym <= FcitxKey_9) {
        result.kind = qingwu::KeyKind::kDigit;
        result.ch = static_cast<char>('0' + (sym - FcitxKey_0));
    } else if (sym >= FcitxKey_KP_0 && sym <= FcitxKey_KP_9) {
        // Numpad digits pick candidates just like the top-row digits.
        result.kind = qingwu::KeyKind::kDigit;
        result.ch = static_cast<char>('0' + (sym - FcitxKey_KP_0));
    } else {
        switch (sym) {
            case FcitxKey_BackSpace:
                result.kind = qingwu::KeyKind::kBackspace;
                break;
            case FcitxKey_Delete:
                result.kind = qingwu::KeyKind::kDelete;
                break;
            case FcitxKey_Left:
                result.kind = qingwu::KeyKind::kLeft;
                break;
            case FcitxKey_Right:
                result.kind = qingwu::KeyKind::kRight;
                break;
            case FcitxKey_Home:
                result.kind = qingwu::KeyKind::kHome;
                break;
            case FcitxKey_End:
                result.kind = qingwu::KeyKind::kEnd;
                break;
            case FcitxKey_Return:
            case FcitxKey_KP_Enter:
                result.kind = qingwu::KeyKind::kReturn;
                break;
            case FcitxKey_Escape:
                result.kind = qingwu::KeyKind::kEscape;
                break;
            case FcitxKey_space:
            case FcitxKey_KP_Space:
                result.kind = qingwu::KeyKind::kSpace;
                break;
            case FcitxKey_minus:
                if (engine.calculator_active()) {
                    result.kind = qingwu::KeyKind::kChar;
                    result.ch = '-';
                } else {
                    result.kind = qingwu::KeyKind::kPageUp;
                }
                break;
            case FcitxKey_equal:
                if (engine.calculator_active()) {
                    result.kind = qingwu::KeyKind::kChar;
                    result.ch = '=';
                } else {
                    result.kind = qingwu::KeyKind::kPageDown;
                }
                break;
            case FcitxKey_Prior:
            case FcitxKey_KP_Prior:
            case FcitxKey_Up:
                result.kind = qingwu::KeyKind::kPageUp;
                break;
            case FcitxKey_Next:
            case FcitxKey_KP_Next:
            case FcitxKey_Down:
                result.kind = qingwu::KeyKind::kPageDown;
                break;
            default:
                if (sym >= 0x20 && sym <= 0x7e) {
                    result.kind = qingwu::KeyKind::kChar;
                    result.ch = static_cast<char>(sym);
                }
                break;
        }
    }
    return result;
}

qingwu::SkinFxRect cursor_fx_rect(InputContext* inputContext) {
    qingwu::SkinFxRect rect;
    if (!inputContext) return rect;
    const Rect& cursor = inputContext->cursorRect();
    rect.x = cursor.left();
    rect.y = cursor.top();
    rect.w = cursor.width();
    rect.h = cursor.height();
    return rect;
}

KeyList selection_keys() {
    // Same choose keys as the Fcitx 4 addon: FcitxCandidateWordSetChoose(list,
    // "1234567890"). These are display labels only; the digit keys are
    // processed by the engine in keyEvent.
    KeyList keys;
    for (KeySym sym : {FcitxKey_1, FcitxKey_2, FcitxKey_3, FcitxKey_4,
                       FcitxKey_5, FcitxKey_6, FcitxKey_7, FcitxKey_8,
                       FcitxKey_9, FcitxKey_0}) {
        keys.emplace_back(sym);
    }
    return keys;
}

class QingwuAddon;

// A candidate word backed by its absolute index in the engine's full list.
// The UI calls select() for mouse clicks; keyboard selection goes through
// Engine::process instead.
class QingwuCandidateWord : public CandidateWord {
public:
    QingwuCandidateWord(QingwuAddon* addon, std::size_t index, std::string text)
        : CandidateWord(Text(std::move(text))), addon_(addon), index_(index) {}

    void select(InputContext* inputContext) const override;

private:
    QingwuAddon* addon_;
    std::size_t index_;
};

class QingwuAddon : public InputMethodEngineV2 {
public:
    QingwuAddon(Instance* instance);
    ~QingwuAddon() override;

    void keyEvent(const InputMethodEntry& entry, KeyEvent& event) override;
    void reset(const InputMethodEntry& entry,
               InputContextEvent& event) override;

    // Fcitx 5.0.14 declares these inline, while later releases export them
    // from libFcitx5Core. Overriding them keeps the addon loadable on both.
    std::string subModeIconImpl(const InputMethodEntry&,
                                InputContext&) override {
        return {};
    }
    std::string subModeLabelImpl(const InputMethodEntry&,
                                 InputContext&) override {
        return {};
    }

    void reloadConfig() override;
    void save() override { engine_.save(); }

    void selectCandidate(InputContext* inputContext, std::size_t index);
    void updateUI(InputContext* inputContext);

private:
    void applyConfigDefaults();
    void addConfigWatches();
    void startConfigMonitor();
    void stopConfigMonitor();

    Instance* instance_;
    qingwu::Engine engine_;
    // Optional desktop pet (qingwu-pet): one datagram per key/commit, ignored
    // when the pet is not running.
    qingwu::PetNotifier pet_;
    qingwu::SkinFxNotifier fx_;
    int inotify_fd_ = -1;
    int config_watch_ = -1;
    std::unique_ptr<EventSourceIO> monitor_source_;
};

void QingwuCandidateWord::select(InputContext* inputContext) const {
    if (!addon_) return;
    addon_->selectCandidate(inputContext, index_);
}

QingwuAddon::QingwuAddon(Instance* instance) : instance_(instance) {
    if (!engine_.initialize(installed_data_dir(), std::string{})) {
        // Keep the addon alive so fcitx5 can still report a clean state; the
        // engine simply produces no candidates without its dictionary.
        QINGWU5_ERROR() << "Qingwu IME: dictionary not found in "
                       << installed_data_dir();
    }
    applyConfigDefaults();
    startConfigMonitor();
}

QingwuAddon::~QingwuAddon() { stopConfigMonitor(); }

// The engine reads default_english from the shared config.json. That option
// describes the Fcitx 4 in-IM English submode; on Fcitx 5 the framework owns
// the active/inactive state, so the engine must always start (and reload) in
// Chinese mode, otherwise every keystroke would go through the ASCII
// passthrough path with no way back.
void QingwuAddon::applyConfigDefaults() { engine_.set_english(false); }

void QingwuAddon::reloadConfig() {
    engine_.reload_config();
    applyConfigDefaults();
    // Redraw any live composition with the new settings (page size, layout,
    // shuangpin...), mirroring what a reload achieves mid-composition on
    // Fcitx 4.
    instance_->inputContextManager().foreachFocused([this](InputContext* ic) {
        if (!engine_.preedit().empty() || engine_.candidate_count() > 0) {
            updateUI(ic);
        }
        return true;
    });
}

// Watches both ~/.config (so the qingwu directory is picked up when
// qingwu-config creates it later) and ~/.config/qingwu itself. Any event in
// either directory simply triggers a reload: reading one JSON file is cheap,
// and the extra reloads from unrelated config writes are harmless.
void QingwuAddon::addConfigWatches() {
    const std::string dir = config_dir_path();
    const std::string parent =
        dir.substr(0, dir.find_last_of('/') == std::string::npos
                          ? 0
                          : dir.find_last_of('/'));
    for (const std::string& path : {dir, parent}) {
        const int wd = ::inotify_add_watch(
            inotify_fd_, path.c_str(),
            IN_CLOSE_WRITE | IN_MOVED_TO | IN_CREATE | IN_DELETE | IN_MODIFY);
        if (wd < 0) {
            // Common when the directory does not exist yet; the tray/dbus
            // reload path still works in that case.
            QINGWU5_DEBUG() << "Qingwu IME: cannot watch " << path << ": "
                           << std::strerror(errno);
        }
    }
}

void QingwuAddon::startConfigMonitor() {
    if (inotify_fd_ >= 0) return;
    inotify_fd_ = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (inotify_fd_ < 0) {
        QINGWU5_WARN() << "Qingwu IME: inotify_init failed: "
                      << std::strerror(errno);
        return;
    }
    addConfigWatches();
    monitor_source_ = instance_->eventLoop().addIOEvent(
        inotify_fd_, IOEventFlag::In,
        [this](EventSourceIO*, int fd, IOEventFlags) {
            alignas(inotify_event) char buffer[4096];
            ssize_t nread;
            bool changed = false;
            while ((nread = ::read(fd, buffer, sizeof(buffer))) > 0) {
                changed = true;
            }
            // Re-arm the watches: ~/.config/qingwu may not have existed when
            // the addon started, and inotify does not follow directories
            // created after the watch on the parent was added. add_watch() is
            // idempotent and returns the existing watch descriptor.
            addConfigWatches();
            QINGWU5_DEBUG() << "Qingwu IME: config monitor fired changed="
                           << changed;
            if (changed) {
                reloadConfig();
            }
            return true;
        });
}

void QingwuAddon::stopConfigMonitor() {
    monitor_source_.reset();
    if (inotify_fd_ >= 0) {
        ::close(inotify_fd_);
        inotify_fd_ = -1;
        config_watch_ = -1;
    }
}

void QingwuAddon::selectCandidate(InputContext* inputContext,
                                 std::size_t index) {
    const std::string text = engine_.select_absolute(index);
    if (text.empty()) return;
    inputContext->commitString(text);
    pet_.commit();
    fx_.commit(cursor_fx_rect(inputContext));
    // A partial selection leaves the rest of the spelling in the engine, so
    // the panel must be rebuilt instead of just cleared.
    updateUI(inputContext);
}

// Rebuilds the whole input panel (preedit + current candidate page). The
// engine decides what is visible; this is the Fcitx 5 counterpart of the
// Fcitx 4 front end's GetCandWords + update_display.
void QingwuAddon::updateUI(InputContext* inputContext) {
    auto& panel = inputContext->inputPanel();
    panel.reset();

    const std::string preedit_text = engine_.preedit();
    if (preedit_text.empty() && engine_.candidate_count() == 0) {
        inputContext->updatePreedit();
        inputContext->updateUserInterface(UserInterfaceComponent::InputPanel);
        return;
    }

    // Client preedit (embedded in the application, underlined like
    // fcitx5-chinese-addons) and the floating window preedit.
    Text client_preedit;
    client_preedit.append(preedit_text, TextFormatFlag::Underline);
    client_preedit.setCursor(static_cast<int>(engine_.cursor()));
    panel.setClientPreedit(client_preedit);
    Text window_preedit;
    window_preedit.append(preedit_text);
    window_preedit.setCursor(static_cast<int>(engine_.cursor()));
    panel.setPreedit(window_preedit);

    if (engine_.candidate_count() > 0) {
        auto list = std::make_unique<CommonCandidateList>();
        const int page_size =
            engine_.config().page_size < 1 ? 1 : engine_.config().page_size;
        list->setPageSize(page_size);
        list->setSelectionKey(selection_keys());
        // Horizontal/vertical candidate display follows the "layout" config
        // key (qingwu-config --set layout horizontal).
        list->setLayoutHint(engine_.config().layout == "horizontal"
                                ? CandidateLayoutHint::Horizontal
                                : CandidateLayoutHint::Vertical);
        // Append the whole list, not just the current page: CommonCandidateList
        // implements the page arrows / mouse wheel by paging itself, so a list
        // holding only one page has hasNext() == false and the buttons do
        // nothing. The engine still owns keyboard paging; keyEvent() mirrors
        // the list's current page back before Engine::process().
        std::size_t index = 0;
        for (const auto& candidate : engine_.display_candidates()) {
            list->append(std::make_unique<QingwuCandidateWord>(this, index,
                                                              candidate.text));
            ++index;
        }
        if (list->totalPages() > 0) {
            list->setPage(engine_.page());
        }
        panel.setCandidateList(std::move(list));
    }

    inputContext->updatePreedit();
    inputContext->updateUserInterface(UserInterfaceComponent::InputPanel);
}

void QingwuAddon::keyEvent(const InputMethodEntry& entry, KeyEvent& event) {
    FCITX_UNUSED(entry);
    auto* inputContext = event.inputContext();

    // Modifier releases and other key-up events carry no input semantics for
    // this IME: fcitx5's core handles the Chinese/English toggle hotkeys
    // (including tapped Shift) before the engine ever sees them.
    if (event.isRelease()) {
        return;
    }

    // Mouse clicks on the page arrows and wheel scrolling page the candidate
    // list directly; sync that page back to the engine so the next digit or
    // space key selects from the page the user is actually looking at.
    if (auto list = inputContext->inputPanel().candidateList()) {
        if (auto *pageable = list->toPageable();
            pageable && pageable->currentPage() >= 0) {
            engine_.set_page(pageable->currentPage());
        }
    }

    qingwu::Key key = make_key(event.key(), engine_);
    // KeyEvent::key() is normalized to Ctrl/Alt/Shift/Super and therefore
    // drops Caps Lock; the raw event still carries it.
    key.caps_lock = event.rawKey().states().test(KeyState::CapsLock);
    const auto result = engine_.process(key);

    // The desktop pet reacts to keys Qingwu actually consumes, so it stays
    // quiet for other input methods and for unhandled shortcuts.
    if (result.consumed || !result.commit.empty()) {
        const qingwu::SkinFxRect rect = cursor_fx_rect(inputContext);
        pet_.key(event.key().sym());
        if (result.commit.empty()) {
            fx_.key(event.key().sym(), rect);
        } else {
            fx_.commit(rect);
        }
    }
    if (!result.commit.empty()) {
        pet_.commit();
        inputContext->commitString(result.commit);
    }
    // Paired punctuation asks for the caret to move into/over the pair after
    // the commit (or without a commit when skipping an existing closer).
    for (std::size_t i = 0; i < result.cursor_left; ++i) {
        inputContext->forwardKey(Key(FcitxKey_Left));
    }
    for (std::size_t i = 0; i < result.cursor_right; ++i) {
        inputContext->forwardKey(Key(FcitxKey_Right));
    }
    if (!result.commit.empty()) {
        // A partial selection (e.g. picking a single character) leaves the rest
        // of the spelling in the engine, so rebuild the panel instead of just
        // clearing it; updateUI() also tells clients the preedit changed.
        updateUI(inputContext);
        event.filterAndAccept();
        return;
    }
    if (result.consumed) {
        event.filterAndAccept();
        if (result.display_changed) {
            updateUI(inputContext);
        }
        return;
    }
    // Unhandled (Ctrl/Alt combos, unknown keys): leave unfiltered so the key
    // is forwarded to the application.
}

void QingwuAddon::reset(const InputMethodEntry& entry,
                       InputContextEvent& event) {
    FCITX_UNUSED(entry);
    FCITX_UNUSED(event);
    engine_.reset();
    auto* inputContext = event.inputContext();
    if (inputContext) {
        inputContext->inputPanel().reset();
        // Tell clients that mirrored the preedit that it is gone.
        inputContext->updatePreedit();
        inputContext->updateUserInterface(UserInterfaceComponent::InputPanel);
    }
}

class QingwuFactory : public AddonFactory {
public:
    AddonInstance* create(AddonManager* manager) override {
        return new QingwuAddon(manager->instance());
    }
};

}  // namespace fcitx

FCITX_ADDON_FACTORY(fcitx::QingwuFactory)
