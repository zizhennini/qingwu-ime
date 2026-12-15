// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.

#include "pet_notify.h"

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace qingwu {
namespace {

std::string resolve_socket_path() {
    const char* override_path = std::getenv("QINGWU_PET_SOCKET");
    if (override_path && *override_path) return override_path;
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    if (!runtime || !*runtime) return {};
    return std::string(runtime) + "/qingwu/pet.sock";
}

}  // namespace

PetNotifier::PetNotifier() : path_(resolve_socket_path()) {
    if (path_.empty()) return;
    // A datagram socket is the cheapest possible channel: no handshake, no
    // buffering, and a missing pet simply leaves sendto() with ENOENT.
    fd_ = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
}

PetNotifier::~PetNotifier() {
    if (fd_ >= 0) ::close(fd_);
}

void PetNotifier::key(unsigned int keysym) {
    char message[32];
    std::snprintf(message, sizeof(message), "key %x", keysym);
    send(message);
}

void PetNotifier::commit() { send("commit"); }

void PetNotifier::send(const char* message) {
    if (fd_ < 0 || path_.empty()) return;

    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (path_.size() >= sizeof(address.sun_path)) return;
    std::memcpy(address.sun_path, path_.c_str(), path_.size() + 1);

    // MSG_DONTWAIT: a full socket queue must never stall keystrokes.
    // MSG_NOSIGNAL: a dead pet must not raise SIGPIPE.
    ::sendto(fd_, message, std::strlen(message), MSG_DONTWAIT | MSG_NOSIGNAL,
             reinterpret_cast<sockaddr*>(&address), sizeof(address));
}

}  // namespace qingwu
