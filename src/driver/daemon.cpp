// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant
//
// Compiled into the main lzcc/ftlc binary:
//   lzcc daemon [--socket PATH] [--jobs N] [--foreground]
//   LZCCD_SOCKET=PATH lzcc ...        (or --socket PATH)

#include "driver/daemon.h"

#if !defined(__wasi__) && !defined(__ftl_windows__)

#include "../../include/lzcc/compile.h"

#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace Ftl::Daemon {
namespace {

constexpr std::uint32_t magic = 0x4c5a4344u;  // "LZCD"
constexpr std::uint32_t version = 1;
constexpr std::uint32_t frame_stderr = 1;
constexpr std::uint32_t frame_stdout = 2;
constexpr std::uint32_t frame_done = 3;
constexpr std::size_t max_frame = 256u << 20;

bool default_socket_path(std::string& path) {
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    const char* dir = runtime && *runtime ? runtime : "/tmp";
    path = std::string(dir) + "/lzccd-" + std::to_string(static_cast<unsigned long>(::getuid())) + ".sock";
    return path.size() < sizeof(sockaddr_un::sun_path);
}

bool resolve_socket_path(const char* value, std::string& path) {
    if (!value || !*value) return default_socket_path(path);
    if (value[0] == '/') {
        path = value;
    } else {
        char cwd[4096];
        if (!::getcwd(cwd, sizeof cwd)) return false;
        path = std::string(cwd) + "/" + value;
    }
    return path.size() < sizeof(sockaddr_un::sun_path);
}

bool make_addr(const std::string& path, sockaddr_un& addr, socklen_t& len) {
    std::memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    if (path.empty() || path.size() >= sizeof addr.sun_path) return false;
    std::memcpy(addr.sun_path, path.c_str(), path.size() + 1);
    len = static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + path.size() + 1);
    return true;
}

void put_u32(std::uint8_t* p, std::uint32_t v) {
    p[0] = static_cast<std::uint8_t>(v);
    p[1] = static_cast<std::uint8_t>(v >> 8);
    p[2] = static_cast<std::uint8_t>(v >> 16);
    p[3] = static_cast<std::uint8_t>(v >> 24);
}

std::uint32_t get_u32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16 | std::uint32_t(p[3]) << 24;
}

bool write_all(int fd, const void* data, std::size_t size) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    while (size) {
#ifdef MSG_NOSIGNAL
        ssize_t n = ::send(fd, p, size, MSG_NOSIGNAL);
#else
        ssize_t n = ::write(fd, p, size);
#endif
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        p += n;
        size -= static_cast<std::size_t>(n);
    }
    return true;
}

bool read_all(int fd, void* data, std::size_t size) {
    auto* p = static_cast<std::uint8_t*>(data);
    while (size) {
        ssize_t n = ::recv(fd, p, size, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        p += n;
        size -= static_cast<std::size_t>(n);
    }
    return true;
}

bool read_u32(int fd, std::uint32_t& value) {
    std::uint8_t b[4];
    if (!read_all(fd, b, sizeof b)) return false;
    value = get_u32(b);
    return true;
}

bool write_u32(int fd, std::uint32_t value) {
    std::uint8_t b[4];
    put_u32(b, value);
    return write_all(fd, b, sizeof b);
}

bool send_frame(int fd, std::uint32_t type, const void* data, std::size_t size) {
    if (size > max_frame) return false;
    if (!write_u32(fd, type) || !write_u32(fd, static_cast<std::uint32_t>(size))) return false;
    return !size || write_all(fd, data, size);
}

// ---------------------------------------------------------------------------
// Server

volatile sig_atomic_t stop_requested = 0;

void on_signal(int) { stop_requested = 1; }

void daemon_usage(const char* prog) {
    std::fprintf(stderr,
                 "usage: %s daemon [--socket PATH] [--jobs N] [--foreground]\n"
                 "  --socket PATH   Unix socket path (default: $XDG_RUNTIME_DIR/lzccd-UID.sock or /tmp/lzccd-UID.sock)\n"
                 "  --jobs N        set FTLC_JOBS for the daemon\n"
                 "  --foreground    stay in the foreground and log errors to stderr\n"
                 "  --help          show this help\n",
                 prog);
}

int listen_on(const std::string& path, bool foreground) {
    sockaddr_un addr{};
    socklen_t len = 0;
    if (!make_addr(path, addr, len)) {
        std::fprintf(stderr, "lzcc: daemon socket path is too long: %s\n", path.c_str());
        return -1;
    }
    int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        std::fprintf(stderr, "lzcc: daemon socket: %s\n", std::strerror(errno));
        return -1;
    }
    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), len) != 0) {
        if (errno == EADDRINUSE) {
            int probe = ::socket(AF_UNIX, SOCK_STREAM, 0);
            bool active = false;
            if (probe >= 0) {
                if (::connect(probe, reinterpret_cast<sockaddr*>(&addr), len) == 0) active = true;
                ::close(probe);
            }
            if (active) {
                std::fprintf(stderr, "lzcc: daemon already running on %s\n", path.c_str());
                ::close(fd);
                return -1;
            }
            ::unlink(path.c_str());
            if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), len) != 0) {
                std::fprintf(stderr, "lzcc: cannot bind daemon socket %s: %s\n", path.c_str(), std::strerror(errno));
                ::close(fd);
                return -1;
            }
        } else {
            std::fprintf(stderr, "lzcc: cannot bind daemon socket %s: %s\n", path.c_str(), std::strerror(errno));
            ::close(fd);
            return -1;
        }
    }
    ::chmod(path.c_str(), 0600);
    if (::listen(fd, 64) != 0) {
        std::fprintf(stderr, "lzcc: daemon listen: %s\n", std::strerror(errno));
        ::close(fd);
        ::unlink(path.c_str());
        return -1;
    }
    if (foreground) std::fprintf(stderr, "lzcc: daemon listening on %s\n", path.c_str());
    return fd;
}

struct Session {
    int fd = -1;
    bool ok = true;
};

void send_text(Session& s, std::uint32_t type, const char* data, std::size_t size) {
    while (s.ok && size) {
        std::size_t chunk = size > (64u << 10) ? (64u << 10) : size;
        if (!send_frame(s.fd, type, data, chunk)) {
            s.ok = false;
            return;
        }
        data += chunk;
        size -= chunk;
    }
}

void on_diagnostic(const char* data, std::size_t size, void* user) {
    send_text(*static_cast<Session*>(user), frame_stderr, data, size);
}

void on_output(const char* data, std::size_t size, void* user) {
    send_text(*static_cast<Session*>(user), frame_stdout, data, size);
}

bool read_string(int fd, std::string& out) {
    std::uint32_t n = 0;
    if (!read_u32(fd, n) || n > max_frame) return false;
    out.resize(n);
    return !n || read_all(fd, out.data(), n);
}

void finish(int fd, int status) {
    std::uint8_t payload[4];
    put_u32(payload, static_cast<std::uint32_t>(status));
    send_frame(fd, frame_done, payload, sizeof payload);
}

void fail_request(int fd, const char* message) {
    Session s{fd, true};
    send_text(s, frame_stderr, message, std::strlen(message));
    if (s.ok) finish(fd, 2);
}

void handle_client(int fd) {
    std::uint32_t req_magic = 0, req_version = 0, cwd_len = 0, argc = 0;
    if (!read_u32(fd, req_magic) || !read_u32(fd, req_version) || !read_u32(fd, cwd_len) || !read_u32(fd, argc)
        || req_magic != magic || req_version != version || cwd_len > max_frame || argc > 1u << 20) {
        fail_request(fd, "lzcc daemon: invalid protocol request\n");
        return;
    }
    std::string cwd;
    cwd.resize(cwd_len);
    if (cwd_len && !read_all(fd, cwd.data(), cwd_len)) {
        fail_request(fd, "lzcc daemon: truncated request\n");
        return;
    }
    std::vector<std::string> args;
    args.reserve(argc);
    for (std::uint32_t i = 0; i < argc; ++i) {
        std::string arg;
        if (!read_string(fd, arg)) {
            fail_request(fd, "lzcc daemon: truncated argument\n");
            return;
        }
        args.push_back(std::move(arg));
    }
    Session session{fd, true};
    if (argc == 0 && cwd_len == 0) {
        finish(fd, 0);
        return;
    }

    char old_cwd[4096];
    bool have_old_cwd = ::getcwd(old_cwd, sizeof old_cwd) != nullptr;
    if (::chdir(cwd.c_str()) != 0) {
        std::string message = "lzcc daemon: cannot enter client working directory '" + cwd + "': " + std::strerror(errno) + "\n";
        send_text(session, frame_stderr, message.data(), message.size());
        finish(fd, 2);
        return;
    }

    std::vector<const char*> argv;
    argv.reserve(args.size() + 1);
    argv.push_back("ftlc");
    for (const std::string& arg : args) argv.push_back(arg.c_str());
    lzcc_compile_callbacks callbacks{};
    callbacks.diagnostic = on_diagnostic;
    callbacks.output = on_output;
    callbacks.user = &session;
    int status = lzcc_compile_args(static_cast<int>(argv.size()), argv.data(), &callbacks);
    if (have_old_cwd) ::chdir(old_cwd);
    finish(fd, status);
}

void serve(int listen_fd, const std::string& socket_path) {
    struct sigaction sa {};
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    ::sigaction(SIGINT, &sa, nullptr);
    ::sigaction(SIGTERM, &sa, nullptr);
    std::signal(SIGPIPE, SIG_IGN);

    while (!stop_requested) {
        int fd = ::accept(listen_fd, nullptr, nullptr);
        if (fd < 0) {
            if (errno == EINTR) continue;
            std::fprintf(stderr, "lzcc: daemon accept: %s\n", std::strerror(errno));
            break;
        }
        handle_client(fd);
        ::close(fd);
    }
    ::close(listen_fd);
    ::unlink(socket_path.c_str());
}

int daemon_main(int argc, char** argv) {
    std::string socket_path;
    const char* socket_arg = nullptr;
    bool foreground = false;
    int jobs = 0;
    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            daemon_usage(argv[0]);
            return 0;
        }
        if (std::strcmp(argv[i], "--foreground") == 0) {
            foreground = true;
        } else if (std::strcmp(argv[i], "--socket") == 0 && i + 1 < argc) {
            socket_arg = argv[++i];
        } else if (std::strncmp(argv[i], "--socket=", 9) == 0) {
            socket_arg = argv[i] + 9;
        } else if (std::strcmp(argv[i], "--jobs") == 0 && i + 1 < argc) {
            jobs = std::atoi(argv[++i]);
            if (jobs < 1) {
                std::fprintf(stderr, "lzcc: daemon --jobs expects a positive integer\n");
                return 2;
            }
        } else {
            daemon_usage(argv[0]);
            return 2;
        }
    }
    if (!resolve_socket_path(socket_arg, socket_path)) {
        std::fprintf(stderr, "lzcc: invalid daemon socket path\n");
        return 2;
    }
    if (jobs > 0) {
        std::string value = std::to_string(jobs);
        ::setenv("FTLC_JOBS", value.c_str(), 1);
    }

    if (!foreground) {
        int ready[2];
        if (::pipe(ready) != 0) {
            std::fprintf(stderr, "lzcc: daemon pipe: %s\n", std::strerror(errno));
            return 1;
        }
        pid_t pid = ::fork();
        if (pid < 0) {
            std::fprintf(stderr, "lzcc: daemon fork: %s\n", std::strerror(errno));
            return 1;
        }
        if (pid > 0) {
            ::close(ready[1]);
            char ok = '0';
            ssize_t n = ::read(ready[0], &ok, 1);
            ::close(ready[0]);
            int status = 0;
            ::waitpid(pid, &status, 0);
            if (n == 1 && ok == '1') return 0;
            std::fprintf(stderr, "lzcc: daemon failed to start\n");
            return 1;
        }
        ::close(ready[0]);
        if (::setsid() < 0) _exit(1);
        pid_t daemon = ::fork();
        if (daemon < 0) _exit(1);
        if (daemon > 0) _exit(0);

        ::umask(0077);
        int null_fd = ::open("/dev/null", O_RDWR);
        if (null_fd >= 0) {
            ::dup2(null_fd, STDIN_FILENO);
            ::dup2(null_fd, STDOUT_FILENO);
            ::dup2(null_fd, STDERR_FILENO);
            if (null_fd > STDERR_FILENO) ::close(null_fd);
        }
        int listen_fd = listen_on(socket_path, false);
        if (listen_fd < 0) {
            char fail = '0';
            (void)::write(ready[1], &fail, 1);
            ::close(ready[1]);
            _exit(1);
        }
        char success = '1';
        (void)::write(ready[1], &success, 1);
        ::close(ready[1]);
        serve(listen_fd, socket_path);
        return 0;
    }

    int listen_fd = listen_on(socket_path, true);
    if (listen_fd < 0) return 1;
    serve(listen_fd, socket_path);
    return 0;
}

// ---------------------------------------------------------------------------
// Client

bool send_string(int fd, const std::string& value) {
    return write_u32(fd, static_cast<std::uint32_t>(value.size()))
        && (value.empty() || write_all(fd, value.data(), value.size()));
}

bool connect_daemon(const std::string& path, int& fd) {
    sockaddr_un addr{};
    socklen_t len = 0;
    if (!make_addr(path, addr, len)) return false;
    fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return false;
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), len) != 0) {
        ::close(fd);
        fd = -1;
        return false;
    }
    return true;
}

int client_send(const std::string& socket_path, const std::vector<std::string>& args) {
    int fd = -1;
    if (!connect_daemon(socket_path, fd)) return -1;
    char buf[4096];
    if (!::getcwd(buf, sizeof buf)) {
        ::close(fd);
        return -1;
    }
    std::string cwd = buf;
    bool sent = write_u32(fd, magic) && write_u32(fd, version)
        && write_u32(fd, static_cast<std::uint32_t>(cwd.size()))
        && write_u32(fd, static_cast<std::uint32_t>(args.size() - 1));
    if (sent) sent = write_all(fd, cwd.data(), cwd.size());
    for (std::size_t k = 1; sent && k < args.size(); ++k) sent = send_string(fd, args[k]);
    if (!sent) {
        ::close(fd);
        return -1;
    }
    int exit_status = 2;
    for (;;) {
        std::uint32_t type = 0, size = 0;
        if (!read_u32(fd, type) || !read_u32(fd, size) || size > max_frame) break;
        std::string payload;
        payload.resize(size);
        if (size && !read_all(fd, payload.data(), size)) break;
        if (type == frame_done) {
            if (size == 4) exit_status = static_cast<int>(get_u32(reinterpret_cast<const std::uint8_t*>(payload.data())));
            break;
        }
        FILE* stream = type == frame_stdout ? stdout : stderr;
        if (type != frame_stdout && type != frame_stderr) break;
        if (size) std::fwrite(payload.data(), 1, size, stream);
        std::fflush(stream);
    }
    ::close(fd);
    return exit_status;
}

std::vector<std::string> cleaned_storage;
std::vector<char*> cleaned_argv;

}  // namespace

bool maybe_handle_cli(int& argc, char**& argv, int& exit_code) {
    if (argc >= 2 && (std::strcmp(argv[1], "daemon") == 0 || std::strcmp(argv[1], "server") == 0)) {
        exit_code = daemon_main(argc, argv);
        return true;
    }

    const char* socket_arg = nullptr;
    std::vector<std::string> args;
    args.reserve(static_cast<std::size_t>(argc));
    args.emplace_back(argv[0] ? argv[0] : "lzcc");
    bool after_dd = false;
    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        if (!after_dd && std::strcmp(a, "--") == 0) {
            after_dd = true;
            args.emplace_back(a);
        } else if (!after_dd && std::strcmp(a, "--socket") == 0 && i + 1 < argc) {
            socket_arg = argv[++i];
        } else if (!after_dd && std::strncmp(a, "--socket=", 9) == 0) {
            socket_arg = a + 9;
        } else {
            args.emplace_back(a);
        }
    }
    const char* env = std::getenv("LZCCD_SOCKET");
    if ((!env || !*env)) env = std::getenv("LZCC_SOCKET");
    if (!socket_arg && (!env || !*env)) return false;

    cleaned_storage = std::move(args);
    cleaned_argv.clear();
    cleaned_argv.reserve(cleaned_storage.size() + 1);
    for (std::string& s : cleaned_storage) cleaned_argv.push_back(s.data());
    cleaned_argv.push_back(nullptr);
    argc = static_cast<int>(cleaned_storage.size());
    argv = cleaned_argv.data();

    std::string socket_path;
    const char* chosen = socket_arg ? socket_arg : env;
    if (!resolve_socket_path(chosen, socket_path)) return false;
    int status = client_send(socket_path, cleaned_storage);
    if (status < 0) return false;  // no daemon listening: compile locally
    exit_code = status;
    return true;
}

}  // namespace Ftl::Daemon

#else

namespace Ftl::Daemon {
bool maybe_handle_cli(int&, char**&, int&) { return false; }
}  // namespace Ftl::Daemon

#endif
