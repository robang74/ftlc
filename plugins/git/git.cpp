// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant

#include "plugin/plugin.h"

#if !defined(__wasi__) && !defined(__ftl_windows__)
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace Ftl::Plugins::Git {

namespace {

struct Parsed {
    String url;
    String repo;
    String ref;
    String path;
};

bool parse(StringView spec, Parsed& p, String* err) {
    usize hash = spec.rfind('#');
    if (hash == StringView::npos) {
        *err = "git include needs a '#path', for example <git:github.com/owner/repo@ref#include/header.hpp>";
        return false;
    }
    StringView repo_ref = spec.substr(0, hash);
    StringView path = spec.substr(hash + 1);
    if (repo_ref.empty() || path.empty()) {
        *err = "git include has an empty repository or path";
        return false;
    }
    if (path.front() == '/') {
        *err = "git include path must be relative to the repository root";
        return false;
    }
    for (usize i = 0; i < path.size();) {
        usize j = path.find('/', i);
        if (j == StringView::npos) j = path.size();
        if (path.substr(i, j - i) == "..") {
            *err = "git include path may not contain '..'";
            return false;
        }
        i = j + 1;
    }
    StringView repo = repo_ref, ref;
    usize at = repo_ref.rfind('@');
    if (at != StringView::npos && !(at == 3 && repo_ref.starts_with("git@"))) {
        repo = repo_ref.substr(0, at);
        ref = repo_ref.substr(at + 1);
    }
    if (repo.empty() || repo.back() == '/') {
        *err = "git include has an invalid repository";
        return false;
    }
    p.repo = String(repo);
    p.ref = String(ref);
    p.path = String(path);
    p.url = p.repo;
    if (repo.starts_with("github.com/")) p.url = "https://" + p.url;
    else if (!repo.starts_with("http://") && !repo.starts_with("https://") && !repo.starts_with("ssh://")
             && !repo.starts_with("git://") && !repo.starts_with("file://") && repo.front() != '/'
             && !repo.starts_with("./") && !repo.starts_with("../")
             && repo.find('/') != StringView::npos && repo.find('/', repo.find('/') + 1) == StringView::npos)
        p.url = "https://github.com/" + p.url;
    return true;
}

u64 hash_key(StringView s) {
    u64 h = 14695981039346656037ull;
    for (char c : s) h = (h ^ u8(c)) * 1099511628211ull;
    return h;
}

String cache_root() {
    if (const char* c = std::getenv("LZCC_GIT_CACHE"); c && *c) return String(c);
    if (const char* c = std::getenv("FTLC_GIT_CACHE"); c && *c) return String(c);
    if (const char* x = std::getenv("XDG_CACHE_HOME"); x && *x) return String(x) + "/lzcc/git";
    if (const char* h = std::getenv("HOME"); h && *h) return String(h) + "/.cache/lzcc/git";
    return String(Ftl::temp_root()) + "/lzcc-git";
}

String cache_root_for(const Parsed& p) {
    String key;
    key.reserve(p.url.size() + p.ref.size() + 2);
    key += p.url;
    key += '\n';
    key += p.ref;
    char hex[17];
    std::snprintf(hex, sizeof hex, "%016llx", (unsigned long long)hash_key(key));
    return cache_root() + "/" + hex + "/src";
}

void add_search_dirs(const String& file, const String& root, Vec<String>& dirs) {
    if (file.empty() || root.empty()) return;
    usize slash = file.rfind('/');
    if (slash == String::npos) return;
    String dir = file.substr(0, slash);
    while (dir.size() >= root.size()) {
        if (none_of(dirs, [&](const String& d) { return d == dir; })) dirs.push_back(dir);
        if (dir.size() == root.size()) break;
        slash = dir.rfind('/');
        if (slash == String::npos) break;
        dir.resize(slash);
    }
}

#if !defined(__wasi__) && !defined(__ftl_windows__)
int git_run(const Vec<String>& args, String* err) {
    int fds[2];
    if (pipe(fds) != 0) return 127;
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]), close(fds[1]);
        return 127;
    }
    if (pid == 0) {
        close(fds[0]);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) dup2(devnull, 1), close(devnull);
        dup2(fds[1], 2);
        close(fds[1]);
        Vec<char*> av;
        av.reserve(args.size() + 2);
        av.push_back(const_cast<char*>("git"));
        for (const String& a : args) av.push_back(const_cast<char*>(a.c_str()));
        av.push_back(nullptr);
        execvp("git", av.data());
        _exit(127);
    }
    close(fds[1]);
    char buf[512];
    for (ssize_t n; (n = read(fds[0], buf, sizeof buf)) > 0;)
        if (err && err->size() < 8192) err->append(buf, usize(n));
    close(fds[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR) return 127;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

void remove_tree(const String& path) {
    struct stat st;
    if (lstat(path.c_str(), &st) != 0) return;
    if (S_ISDIR(st.st_mode)) {
        if (DIR* d = opendir(path.c_str())) {
            while (struct dirent* e = readdir(d))
                if (std::strcmp(e->d_name, ".") != 0 && std::strcmp(e->d_name, "..") != 0)
                    remove_tree(path + "/" + e->d_name);
            closedir(d);
        }
        rmdir(path.c_str());
    } else {
        unlink(path.c_str());
    }
}

void mkdir_p(const String& path) {
    for (usize i = 1; i <= path.size(); ++i)
        if (i == path.size() || path[i] == '/')
            if (mkdir(path.substr(0, i).c_str(), 0777) != 0 && errno != EEXIST) return;
}

bool fetch(const Parsed& p, String* result, String* root_out, String* err) {
    String cache = cache_root();
    mkdir_p(cache);
    String dest = cache_root_for(p);
    struct stat st;
    if (stat(dest.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) {
        static Atomic<u64> serial{0};
        String tmp = cache + "/.tmp-" + std::to_string(int(getpid())) + "-" + std::to_string(serial++);
        remove_tree(tmp);
        String git_err;
        bool ok = false;
        if (p.ref.empty()) {
            ok = git_run({"clone", "--quiet", "--depth=1", "--", p.url, tmp}, &git_err) == 0;
        } else {
            if (git_run({"init", "--quiet", tmp}, &git_err) == 0
                && git_run({"-C", tmp, "remote", "add", "origin", p.url}, &git_err) == 0
                && git_run({"-C", tmp, "fetch", "--quiet", "--depth=1", "--", "origin", p.ref}, &git_err) == 0
                && git_run({"-C", tmp, "checkout", "--quiet", "--detach", "FETCH_HEAD"}, &git_err) == 0)
                ok = true;
            if (!ok) {
                remove_tree(tmp);
                git_err.clear();
                if (git_run({"clone", "--quiet", "--", p.url, tmp}, &git_err) == 0
                    && git_run({"-C", tmp, "checkout", "--quiet", "--detach", p.ref}, &git_err) == 0)
                    ok = true;
            }
        }
        if (!ok) {
            remove_tree(tmp);
            String shown = git_err.size() > 500 ? git_err.substr(0, 500) : git_err;
            *err = "cannot fetch git include '" + p.repo + "'";
            if (!p.ref.empty()) *err += " at '" + p.ref + "'";
            *err += ": " + shown;
            return false;
        }
        usize slash = dest.rfind('/');
        if (slash != String::npos) mkdir_p(dest.substr(0, slash));
        if (rename(tmp.c_str(), dest.c_str()) != 0) {
            if (errno != EEXIST && errno != ENOTEMPTY) {
                int e = errno;
                remove_tree(tmp);
                *err = "cannot cache git include '" + p.repo + "': " + std::strerror(e);
                return false;
            }
            remove_tree(tmp);
        }
    }
    String file = dest + "/" + p.path;
    if (stat(file.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
        *err = "git include '" + p.repo + "' has no file '" + p.path + "'";
        return false;
    }
    String root = Ftl::real_path(dest.c_str());
    String canonical = Ftl::real_path(file.c_str());
    if (root.empty()) root = dest;
    if (canonical.empty()) canonical = file;
    *result = canonical;
    if (root_out) *root_out = root;
    return true;
}
#endif

}  // namespace

void include(const Ftl::Plugin::IncludeIn& in, Ftl::Plugin::IncludeOut& out) {
#if defined(__ftl_windows__)
    static_cast<void>(in);
    out.error(0, "git includes are not available in Windows-hosted lzcc builds");
#else
    if (!in.name.starts_with(in.prefix)) {
        out.error(0, "git include handler received an unexpected prefix");
        return;
    }
    Parsed p;
    String error;
    if (!parse(in.name.substr(in.prefix.size()), p, &error)) {
        out.error(0, error);
        return;
    }
    String root = cache_root_for(p), file;
#if defined(__wasi__)
    // WebAssembly-hosted compilers cannot spawn git; resolve from a preloaded cache.
    file = root + "/" + p.path;
#else
    if (!fetch(p, &file, &root, &error)) {
        out.error(0, error);
        return;
    }
#endif
    out.path = file;
    add_search_dirs(file, root, out.dirs);
#endif
}

}  // namespace Ftl::Plugins::Git

FTLC_PLUGIN({.name = "git", .include_prefixes = {"git:"}, .include = Ftl::Plugins::Git::include});
