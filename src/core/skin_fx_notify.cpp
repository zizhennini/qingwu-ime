// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.

#include "skin_fx_notify.h"

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace qingwu {
namespace {

std::string resolve_socket_path() {
    const char* override_path = std::getenv("QINGWU_FX_SOCKET");
    if (override_path && *override_path) return override_path;
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    if (!runtime || !*runtime) return {};
    return std::string(runtime) + "/qingwu/fx.sock";
}

}  // namespace

SkinFxNotifier::SkinFxNotifier() : path_(resolve_socket_path()) {
    if (path_.empty()) return;
    fd_ = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
}

SkinFxNotifier::~SkinFxNotifier() {
    if (fd_ >= 0) ::close(fd_);
}

void SkinFxNotifier::key(unsigned int keysym, const SkinFxRect& rect) {
    char message[128];
    std::snprintf(message, sizeof(message), "key %x %d %d %d %d", keysym,
                  rect.x, rect.y, rect.w, rect.h);
    send(message);
}

void SkinFxNotifier::commit(const SkinFxRect& rect) {
    char message[128];
    std::snprintf(message, sizeof(message), "commit %d %d %d %d", rect.x,
                  rect.y, rect.w, rect.h);
    send(message);
}

void SkinFxNotifier::send(const char* message) {
    if (fd_ < 0 || path_.empty()) return;

    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (path_.size() >= sizeof(address.sun_path)) return;
    std::memcpy(address.sun_path, path_.c_str(), path_.size() + 1);

    // MSG_DONTWAIT: a full queue must never stall keystrokes.
    // MSG_NOSIGNAL: a dead tray must not raise SIGPIPE.
    ::sendto(fd_, message, std::strlen(message), MSG_DONTWAIT | MSG_NOSIGNAL,
             reinterpret_cast<sockaddr*>(&address), sizeof(address));
}

}  // namespace qingwu
