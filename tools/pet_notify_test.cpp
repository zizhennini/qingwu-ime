// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
//
// Regression test for the desktop-pet datagram channel: the notifier must send
// exactly one "key <keysym>" / "commit" message per event and stay harmless when no pet
// is listening or when no runtime directory exists.

#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "core/pet_notify.h"

namespace {

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

bool receive(int fd, std::string* out) {
    char buffer[64];
    const ssize_t n = ::recv(fd, buffer, sizeof(buffer) - 1, 0);
    if (n <= 0) return false;
    buffer[n] = '\0';
    *out = buffer;
    return true;
}

}  // namespace

int main() {
    char dir[] = "/tmp/qingwu-pet-test-XXXXXX";
    if (!::mkdtemp(dir)) {
        std::perror("mkdtemp");
        return 1;
    }
    const std::string path = std::string(dir) + "/pet.sock";

    const int fd = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    check(fd >= 0, "receiver socket created");
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    std::strncpy(address.sun_path, path.c_str(), sizeof(address.sun_path) - 1);
    check(::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0,
          "receiver bound to the socket path");
    timeval timeout{1, 0};
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    check(::setenv("QINGWU_PET_SOCKET", path.c_str(), 1) == 0,
          "QINGWU_PET_SOCKET exported");

    {
        qingwu::PetNotifier pet;
        check(pet.enabled(), "notifier enabled when a path is configured");
        pet.key(0x68);
        std::string message;
        check(receive(fd, &message) && message == "key 68",
              "the key datagram carries the keysym");
        pet.commit();
        check(receive(fd, &message) && message == "commit",
              "one commit datagram reaches the pet");
    }

    // No receiver at this path any more: sending must not fail or crash.
    ::unlink(path.c_str());
    {
        qingwu::PetNotifier pet;
        pet.key(0x68);
        pet.commit();
        std::string message;
        check(!receive(fd, &message), "no datagram arrives after the pet stops");
    }
    ::close(fd);

    // Without a socket override and without XDG_RUNTIME_DIR the notifier is a
    // deliberate no-op, so an embedded/test environment never needs one.
    ::unsetenv("QINGWU_PET_SOCKET");
    ::unsetenv("XDG_RUNTIME_DIR");
    {
        qingwu::PetNotifier pet;
        check(!pet.enabled(), "notifier disabled without a runtime directory");
        pet.key(0x68);
        pet.commit();
    }

    ::rmdir(dir);
    if (failures == 0) {
        std::puts("pet_notify: all checks passed");
    }
    return failures == 0 ? 0 : 1;
}
