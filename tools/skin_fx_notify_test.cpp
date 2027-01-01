// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
//
// Regression test for the 2027 theme effect datagram channel: the notifier
// sends one "key <sym> <x> <y> <w> <h>" / "commit <x> <y> <w> <h>" datagram
// per event and stays harmless when no overlay is listening.

#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "core/skin_fx_notify.h"

namespace {

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

bool receive(int fd, std::string* out) {
    char buffer[128];
    const ssize_t n = ::recv(fd, buffer, sizeof(buffer) - 1, 0);
    if (n <= 0) return false;
    buffer[n] = '\0';
    *out = buffer;
    return true;
}

}  // namespace

int main() {
    char dir[] = "/tmp/qingwu-fx-test-XXXXXX";
    if (!::mkdtemp(dir)) {
        std::perror("mkdtemp");
        return 1;
    }
    const std::string path = std::string(dir) + "/fx.sock";

    const int fd = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    check(fd >= 0, "receiver socket created");
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    std::strncpy(address.sun_path, path.c_str(), sizeof(address.sun_path) - 1);
    check(::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0,
          "receiver bound to the socket path");
    timeval timeout{1, 0};
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    check(::setenv("QINGWU_FX_SOCKET", path.c_str(), 1) == 0,
          "QINGWU_FX_SOCKET exported");

    {
        qingwu::SkinFxNotifier fx;
        check(fx.enabled(), "notifier enabled when a path is configured");
        qingwu::SkinFxRect rect{120, 240, 2, 22};
        fx.key(0x68, rect);
        std::string message;
        check(receive(fd, &message) && message == "key 68 120 240 2 22",
              "the key datagram carries the keysym and cursor rect");
        fx.commit(rect);
        check(receive(fd, &message) && message == "commit 120 240 2 22",
              "the commit datagram carries the cursor rect");
        qingwu::SkinFxRect empty{0, 0, 0, 0};
        fx.key(0x20, empty);
        check(receive(fd, &message) && message == "key 20 0 0 0 0",
              "an empty cursor rect is still sent for fallback placement");
    }

    // No receiver at this path any more: sending must not fail or crash.
    ::unlink(path.c_str());
    {
        qingwu::SkinFxNotifier fx;
        qingwu::SkinFxRect rect{1, 2, 3, 4};
        fx.key(0x68, rect);
        fx.commit(rect);
        std::string message;
        check(!receive(fd, &message),
              "no datagram arrives after the overlay stops");
    }
    ::close(fd);

    // Without a socket override and without XDG_RUNTIME_DIR the notifier is a
    // deliberate no-op.
    ::unsetenv("QINGWU_FX_SOCKET");
    ::unsetenv("XDG_RUNTIME_DIR");
    {
        qingwu::SkinFxNotifier fx;
        check(!fx.enabled(), "notifier disabled without a runtime directory");
        qingwu::SkinFxRect rect{1, 2, 3, 4};
        fx.key(0x68, rect);
        fx.commit(rect);
    }

    ::rmdir(dir);
    if (failures == 0) {
        std::puts("skin_fx_notify: all checks passed");
    }
    return failures == 0 ? 0 : 1;
}
