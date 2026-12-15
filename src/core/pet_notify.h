// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
//
// Fire-and-forget notifier for the optional desktop pet (qingwu-pet).
//
// The input method must never depend on a pet being installed or running, so
// this class only sends one tiny datagram per event and silently ignores every
// error. The pet binds $XDG_RUNTIME_DIR/qingwu/pet.sock and reacts to:
//
//   key <hex> one key press consumed by Qingwu; the X11 keysym lets the pet
//             put the right paw on the right keycap
//   commit    text was committed to the application (tail flick)
//
// QINGWU_PET_SOCKET overrides the path for tests and for users who relocate
// their runtime directory.
#pragma once

#include <string>

namespace qingwu {

class PetNotifier {
public:
    PetNotifier();
    ~PetNotifier();

    PetNotifier(const PetNotifier&) = delete;
    PetNotifier& operator=(const PetNotifier&) = delete;

    // Whether a datagram socket could be created at all. False on platforms
    // without AF_UNIX or when XDG_RUNTIME_DIR is unset; send() is then a no-op.
    bool enabled() const { return fd_ >= 0; }

    void key(unsigned int keysym);
    void commit();

private:
    void send(const char* message);

    int fd_ = -1;
    std::string path_;
};

}  // namespace qingwu
