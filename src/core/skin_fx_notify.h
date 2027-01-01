// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
//
// Fire-and-forget notifier for the optional 2027 theme key effects overlay.
//
// The input method must never depend on the overlay being installed or
// running. Like the desktop pet channel this only sends tiny datagrams and
// silently ignores every error. qingwu-tray binds
// $XDG_RUNTIME_DIR/qingwu/fx.sock and reacts to:
//
//   key <hex> <x> <y> <w> <h>  a key consumed by Qingwu + client cursor rect
//   commit <x> <y> <w> <h>     text was committed + client cursor rect
//
// QINGWU_FX_SOCKET overrides the path for tests and relocated runtime dirs.
#pragma once

#include <string>

namespace qingwu {

struct SkinFxRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

class SkinFxNotifier {
public:
    SkinFxNotifier();
    ~SkinFxNotifier();

    SkinFxNotifier(const SkinFxNotifier&) = delete;
    SkinFxNotifier& operator=(const SkinFxNotifier&) = delete;

    // False when no AF_UNIX socket / runtime directory is available; send()
    // is then a no-op.
    bool enabled() const { return fd_ >= 0; }

    void key(unsigned int keysym, const SkinFxRect& rect);
    void commit(const SkinFxRect& rect);

private:
    void send(const char* message);

    int fd_ = -1;
    std::string path_;
};

}  // namespace qingwu
