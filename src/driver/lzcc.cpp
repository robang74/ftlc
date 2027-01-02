// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

int lzcc_driver(int argc, char** argv);

namespace {

int lzcc_run_external(const Vec<String>& args);

String lzcc_self_exe() {
    char buf[4096];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    if (n > 0) return String(buf, usize(n));
    if (main_argv && main_argv[0]) return String(main_argv[0]);
    return String("ftlc");
}

int lzcc_wait_status(pid_t pid) {
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) continue;
        return 127;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 127;
}

int lzcc_run(const Vec<String>& args, String* captured_err = nullptr) {
    if (args.empty()) return 127;
    String errfile;
    if (captured_err) {
        char tmpl[] = "/tmp/lzcc-err-XXXXXX";
        int fd = mkstemp(tmpl);
        if (fd < 0) return 127;
        close(fd);
        errfile = tmpl;
    }

    String self = lzcc_self_exe();
    Vec<char*> av;
    av.reserve(args.size() + 1);
    // This is an internal FTLC backend process, not another public LZCC
    // invocation. Keep argv[0] independent of the parent's installed name;
    // LZCC_BACKEND below carries the backend-mode identity explicitly.
    char backend_argv0[] = "ftlc";
    av.push_back(backend_argv0);
    for (usize i = 1; i < args.size(); ++i) av.push_back(const_cast<char*>(args[i].c_str()));
    av.push_back(nullptr);

    // Reproduce setenv("LZCC_BACKEND", "1", 1) in the child without mutating
    // the driver's environment before posix_spawn().
    Vec<String> env_storage;
    for (char** e = environ; e && *e; ++e)
        if (!StringView(*e).starts_with("LZCC_BACKEND=")) env_storage.emplace_back(*e);
    env_storage.emplace_back("LZCC_BACKEND=1");
    Vec<char*> envp;
    envp.reserve(env_storage.size() + 1);
    for (String& e : env_storage) envp.push_back(e.data());
    envp.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    bool actions_ready = false;
    int spawn_error = 0, errfd = -1;
    if (!errfile.empty()) {
        spawn_error = posix_spawn_file_actions_init(&actions);
        actions_ready = spawn_error == 0;
        if (!spawn_error) {
            errfd = open(errfile.c_str(), O_WRONLY | O_TRUNC);
            if (errfd >= 0) {
                spawn_error = posix_spawn_file_actions_adddup2(&actions, errfd, STDERR_FILENO);
                if (!spawn_error && errfd != STDERR_FILENO)
                    spawn_error = posix_spawn_file_actions_addclose(&actions, errfd);
            }
        }
    }

    pid_t pid = -1;
    if (!spawn_error)
        spawn_error = posix_spawn(&pid, self.c_str(), actions_ready ? &actions : nullptr, nullptr, av.data(), envp.data());
    if (errfd >= 0) close(errfd);
    if (actions_ready) posix_spawn_file_actions_destroy(&actions);
    if (spawn_error) {
        if (!errfile.empty()) unlink(errfile.c_str());
        return 127;
    }

    int code = lzcc_wait_status(pid);
    if (captured_err && !errfile.empty()) {
        int fd = open(errfile.c_str(), O_RDONLY);
        if (fd >= 0) {
            char buf[4096];
            ssize_t n;
            while ((n = read(fd, buf, sizeof buf)) > 0) captured_err->append(buf, usize(n));
            close(fd);
        }
        unlink(errfile.c_str());
    }
    return code;
}

void lzcc_print_err(StringView text) {
    if (!text.empty()) (void)!write(2, text.data(), text.size());
}

void lzcc_die(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    String msg = Ftl::vformat(fmt, ap);
    va_end(ap);
    String line = "lzcc: error: " + msg + "\n";
    (void)!write(2, line.data(), line.size());
    std::exit(1);
}

void lzcc_help() {
    String s =
        "lzcc - GCC/Clang-compatible FTLC toolchain driver\n\n"
        "Usage: lzcc [options] <files>...\n\n"
        "Common options:\n"
        "  -c                    compile each source to a native ELF object\n"
        "  -shared               link a shared library (via the system linker)\n"
        "  -o <file>             output file\n"
        "  -fPIC / -fno-pic      position-independent code\n"
        "  -O0/-O1/-O2/-O3       optimization level\n"
        "  -g                    debug information\n"
        "  -I <dir>, -D <macro>, -U <macro>\n"
        "  -L <dir>, -l<name>    link search path / library\n"
        "  -Wl,<option>          linker option\n"
        "  -pthread              link with pthread support\n"
        "  -std=<std>, -Wall, -Werror, -w, -x <lang>\n"
        "  -fexceptions / -fno-exceptions, -frtti / -fno-rtti\n"
        "  -ffast-math           relax floating-point math\n"
        "  -E, -S, -fsyntax-only\n"
        "  --version, -dumpmachine, --help\n"
        "  --plugins             list built-in plugins\n"
        "  --plugin-trace        print plugin-generated code\n"
        "  --plugin-out=<dir>    where plugins write their files\n"
        "  --emit-vscode=<dir>   write VS Code grammars for plugins\n"
        "  --forward-profile=<libc|none|file>  runtime-to-host symbol forwarding profile\n"
        "  --forward-symbol=<runtime>[=<host>]  add/override one forwarded symbol\n"
        "  --no-forward          do not load the default libc forwarding profile\n\n"
        "Daemon mode:\n"
        "  daemon [--socket PATH] [--jobs N] [--foreground]  run the compiler daemon\n"
        "  --socket PATH        forward this invocation to a daemon if reachable\n"
        "                      (also LZCCD_SOCKET=PATH; falls back to local compilation)\n\n"
        "FTLC modes (full low-level control):\n"
        "  --native-object       whole-program native ELF object (requires -o)\n"
        "  --external-runtime    native object expects a separate --runtime-object\n"
        "  --runtime-object      emit the FTLC runtime as a native object\n"
        "  --module-object       main-less PIC module object (implies --external-runtime)\n"
        "  --allow-cross-tu-virtual  permit cross-TU virtual dispatch in C++ object mode\n"
        "  --forward-symbol=<runtime>[=<host>]  forward a runtime symbol to a host symbol\n\n"
        "Use --driver=ftlc for the standalone static FTLC default, or --driver=cc for this driver.\n"
        "Linking uses `cc` (override with LZCC_LINKER). -shared links against a cached\n"
        "libftlc.so (LZCC_RUNTIME_DIR overrides the cache directory). Objects from -c require\n"
        "linking through lzcc or an explicit FTLC runtime object.\n";
    std::fwrite(s.data(), 1, s.size(), stdout);
}

struct LzccTemp {
    String dir;
    Vec<String> files;
    LzccTemp() {
        const char* base = std::getenv("TMPDIR");
        String tmpl = String(base && *base ? base : "/tmp") + "/lzcc-XXXXXX";
        Vec<char> buf;
        for (char c : tmpl) buf.push_back(c);
        buf.push_back(0);
        char* p = mkdtemp(buf.data());
        if (!p) lzcc_die("cannot create temporary directory: %s", std::strerror(errno));
        dir = p;
    }
    ~LzccTemp() {
        for (const String& f : files) unlink(f.c_str());
        if (!dir.empty()) rmdir(dir.c_str());
    }
    String file(StringView name) {
        String p = dir + "/" + String(name);
        files.push_back(p);
        return p;
    }
};

bool lzcc_source_name(StringView p) {
    usize dot = p.rfind('.');
    if (dot == StringView::npos) return false;
    StringView e = p.substr(dot + 1);
    return e == "c" || e == "cc" || e == "cp" || e == "cpp" || e == "cxx" || e == "c++" || e == "C" || e == "m" || e == "mm" || e == "s" || e == "S";
}

bool lzcc_link_input(StringView p) {
    usize dot = p.rfind('.');
    if (dot == StringView::npos) return true;
    StringView e = p.substr(dot + 1);
    return e == "o" || e == "a" || e == "so" || e == "lo" || e == "obj" || e == "lib" || e == "dylib" ||
           p.find(".so.") != StringView::npos;
}

struct LzccOpts {
    bool compile_only = false;
    bool shared = false;
    bool help = false, version = false, dumpmachine = false, dumpversion = false;
    bool pic = false;
    bool freestanding = false;
    bool verbose = false;
    bool delegate_ftlc = false;
    String output;
    bool output_set = false;
    String lang;
    Vec<String> sources, objects, cflags, lflags;
    Vec<Pair<String, String>> forward, forward_explicit;
    bool profile_given = false;
    bool no_forward = false;
};

LzccOpts lzcc_parse(int argc, char** argv) {
    LzccOpts o;
    bool forced_source = false;
    auto need = [&](int& i, const String& opt) -> String {
        if (i + 1 >= argc) lzcc_die("option '%s' needs an argument", opt.c_str());
        return String(argv[++i]);
    };
    for (int i = 1; i < argc; ++i) {
        String a = argv[i];
        if (a == "--") {
            for (++i; i < argc; ++i) {
                String p = argv[i];
                if (forced_source || lzcc_source_name(p)) o.sources.push_back(p);
                else o.objects.push_back(p);
            }
            break;
        }
        if (a == "--driver=ftlc") { o.delegate_ftlc = true; continue; }
        if (a == "--driver=cc") continue;
        if (a == "--plugins" || a.starts_with("--emit-vscode=")) { o.delegate_ftlc = true; continue; }
        if (a == "--allow-cross-tu-virtual") { o.cflags.push_back(a); continue; }
        if (a == "--plugin-trace" || a.starts_with("--plugin-out=")) { o.cflags.push_back(a); continue; }
        if (a == "--help" || a == "-h" || a == "help") { o.help = true; continue; }
        if (a == "--version" || a == "-V") { o.version = true; continue; }
        if (a == "-dumpmachine") { o.dumpmachine = true; continue; }
        if (a == "-dumpversion") { o.dumpversion = true; continue; }
        if (a == "-E" || a == "-S" || a == "-fsyntax-only" || a == "-M" || a == "-MM") { o.delegate_ftlc = true; continue; }
        if (a == "-c") { o.compile_only = true; continue; }
        if (a == "-shared" || a == "--shared") { o.shared = true; continue; }
        if (a == "-o") { o.output = need(i, a); o.output_set = true; continue; }
        if (a.starts_with("-o") && a.size() > 2) { o.output = a.substr(2); o.output_set = true; continue; }
        if (a == "-fPIC" || a == "-fpic" || a == "-fPIE" || a == "-fpie") {
            o.pic = true, o.cflags.push_back(a);
            continue;
        }
        if (a == "-fno-pic" || a == "-fno-PIC" || a == "-fno-PIE" || a == "-fno-pie") {
            o.pic = false, o.cflags.push_back(a);
            continue;
        }
        if (a == "-ffreestanding" || a == "-fno-freestanding" || a == "-fhosted") {
            o.freestanding = a != "-fno-freestanding" && a != "-fhosted";
            o.cflags.push_back(a);
            continue;
        }
        if (a == "-pthread") { o.cflags.push_back(a); o.lflags.push_back(a); continue; }
        if (a.starts_with("--forward-symbol=")) {
            String spec = a.substr(17);
            usize eq = spec.find('=');
            String from = eq == String::npos ? spec : spec.substr(0, eq);
            String to = eq == String::npos ? spec : spec.substr(eq + 1);
            if (from.empty() || to.empty()) lzcc_die("'%s': forward-symbol expects <runtime>[=<host>]", a.c_str());
            o.forward_explicit.push_back({from, to});
            continue;
        }
        if (a.starts_with("--forward-profile=")) {
            String spec = a.substr(18);
            o.profile_given = true;
            if (spec == "none") { o.no_forward = true; o.forward.clear(); }
            else {
                Vec<Pair<String, String>> loaded;
                String err;
                if (!ftlc_read_forward_profile(spec, loaded, err)) lzcc_die("%s", err.c_str());
                for (auto& p : loaded) o.forward.push_back(std::move(p));
            }
            continue;
        }
        if (a == "--no-forward" || a == "-fno-forward-runtime") { o.no_forward = true; continue; }
        if (a == "-I" || a == "-D" || a == "-U" || a == "-isystem" || a == "-include" || a == "-iquote" || a == "-idirafter" ||
            a == "-MF" || a == "-MT" || a == "-MQ" || a == "-imacros") {
            o.cflags.push_back(a);
            o.cflags.push_back(need(i, a));
            continue;
        }
        if (a.starts_with("-I") || a.starts_with("-D") || a.starts_with("-U") || a.starts_with("-MF") || a.starts_with("-MT") ||
            a.starts_with("-MQ")) {
            o.cflags.push_back(a);
            continue;
        }
        if (a == "-L") { o.lflags.push_back(a); o.lflags.push_back(need(i, a)); continue; }
        if (a.starts_with("-L") && a.size() > 2) { o.lflags.push_back(a); continue; }
        if (a == "-l") { o.lflags.push_back(a); o.lflags.push_back(need(i, a)); continue; }
        if (a.starts_with("-l") && a.size() > 2) { o.lflags.push_back(a); continue; }
        if (a.starts_with("-Wl,")) { o.lflags.push_back(a); continue; }
        if (a == "-Xlinker") { o.lflags.push_back(a); o.lflags.push_back(need(i, a)); continue; }
        if (a == "-rdynamic" || a == "-static" || a == "-shared-libgcc" || a == "-no-pie" || a == "-pie" ||
            a == "-nostdlib" || a == "-nodefaultlibs" || a == "-nostartfiles" || a == "-s") {
            o.lflags.push_back(a);
            continue;
        }
        if (a.starts_with("-fuse-ld=")) { o.lflags.push_back(a); continue; }
        if (a == "-x") { o.lang = need(i, a); o.cflags.push_back("-x"); o.cflags.push_back(o.lang); forced_source = !o.lang.empty() && o.lang != "none"; continue; }
        if (a.starts_with("-x") && a.size() > 2) {
            o.lang = a.substr(2); o.cflags.push_back(a); forced_source = !o.lang.empty() && o.lang != "none"; continue;
        }
        if (a == "-v" || a == "--verbose") { o.verbose = true; continue; }
        if (a == "-MD" || a == "-MMD" || a == "-MP" || a == "-MG" || a == "-P" || a == "-C" ||
            a == "-dM" || a == "-dD") { o.cflags.push_back(a); continue; }
        if (a == "-g" || a.starts_with("-g") || a.starts_with("-O") || a.starts_with("-W") || a.starts_with("-m") ||
            a.starts_with("-std=") || a.starts_with("-f") || a.starts_with("-pedantic") || a == "-w" || a == "-ansi" ||
            a.starts_with("-fdiagnostics-") || a.starts_with("-Wp,")) {
            o.cflags.push_back(a);
            continue;
        }
        if (a.starts_with("-")) {
            if (a == "-") { o.sources.push_back(a); continue; }
            // GCC-style flags we do not need to interpret are passed to the compiler if plausible;
            // options with values are handled above.
            lzcc_die("unrecognized command-line option '%s'", a.c_str());
        }
        if (forced_source || lzcc_source_name(a)) o.sources.push_back(a);
        else o.objects.push_back(a);
    }
    return o;
}

Vec<String> lzcc_forward_args(const LzccOpts& o) {
    Vec<Pair<String, String>> all;
    if (!o.no_forward && !o.profile_given) {
        String err;
        if (!ftlc_read_forward_profile("libc", all, err))
            lzcc_die("cannot find the default 'libc' forwarding profile (%s); pass --forward-profile=<file> or --no-forward",
                     err.c_str());
    }
    for (const auto& p : o.forward) all.push_back(p);
    for (const auto& p : o.forward_explicit) all.push_back(p);
    Vec<String> args;
    for (const auto& [from, to] : all) args.push_back("--forward-symbol=" + from + "=" + to);
    return args;
}

Vec<String> lzcc_backend_args(StringView out, const Vec<String>& cflags, StringView src) {
    Vec<String> a;
    a.push_back(program_name());
    for (const String& f : cflags) a.push_back(f);
    a.push_back("-o"); a.push_back(String(out)); a.push_back(String(src));
    return a;
}

int lzcc_compile_unit(const String& src, const String& out, const Vec<String>& cflags, bool force_pic, bool shared_mode,
                      const Vec<String>& forward_args) {
    if (shared_mode) {
        Vec<String> a;
        a.push_back(program_name());
        bool has_pic = any_of(cflags, [](const String& f) { return f == "-fPIC" || f == "-fpic" || f == "-fPIE" || f == "-fpie"; });
        if (!has_pic) a.push_back("-fPIC");
        for (const String& f : cflags) a.push_back(f);
        for (const String& f : forward_args) a.push_back(f);
        a.push_back("--module-object");
        a.push_back("-o"); a.push_back(out); a.push_back(src);
        return lzcc_run(a);
    }
    Vec<String> base;
    base.push_back(program_name());
    for (const String& f : cflags) base.push_back(f);
    for (const String& f : forward_args) base.push_back(f);
    if (force_pic) {
        Vec<String> mod = base;
        mod.push_back("--module-object");
        mod.push_back("-o"); mod.push_back(out); mod.push_back(src);
        String err;
        int r = lzcc_run(mod, &err);
        lzcc_print_err(err);
        return r;
    }
    Vec<String> native = base;
    native.push_back("--external-runtime");
    native.push_back("--native-object");
    native.push_back("-o"); native.push_back(out); native.push_back(src);
    String err;
    int r = lzcc_run(native, &err);
    if (r == 0) { lzcc_print_err(err); return 0; }
    if (err.find("no definition of 'main'") != String::npos) {
        Vec<String> mod = base;
        mod.push_back("--module-object");
        mod.push_back("-o"); mod.push_back(out); mod.push_back(src);
        String err2;
        int r2 = lzcc_run(mod, &err2);
        if (r2 == 0) { lzcc_print_err(err2); return 0; }
        lzcc_print_err(err);
        lzcc_print_err(err2);
        return r2;
    }
    lzcc_print_err(err);
    return r;
}

int lzcc_link(const Vec<String>& objs, const Vec<String>& lflags, const String& out, bool shared, int argc, char** argv,
              const String& runtime_obj, const String& runtime_dir) {
    String ld = std::getenv("LZCC_LINKER") && *std::getenv("LZCC_LINKER") ? std::getenv("LZCC_LINKER") : String("cc");
    Vec<String> a;
    a.push_back(ld);
    if (shared) a.push_back("-shared");
    else a.push_back("-no-pie");
    a.push_back("-o"); a.push_back(out);
    for (const String& o : objs) a.push_back(o);
    if (!runtime_obj.empty()) a.push_back(runtime_obj);
    else if (!runtime_dir.empty()) {
        a.push_back("-L" + runtime_dir);
        a.push_back("-lftlc");
        a.push_back("-Wl,-rpath," + runtime_dir);
    }
    for (const String& f : lflags) a.push_back(f);
    a.push_back("-lm"); a.push_back("-lpthread"); a.push_back("-ldl");
    if (std::getenv("LZCC_VERBOSE") || false) {}
    (void)argc; (void)argv;
    return lzcc_run_external(a);
}

// Separate helper because linker is an external program, not this compiler.
int lzcc_run_external(const Vec<String>& args) {
    if (args.empty()) return 127;
    Vec<char*> av;
    av.reserve(args.size() + 1);
    for (const String& s : args) av.push_back(const_cast<char*>(s.c_str()));
    av.push_back(nullptr);
    pid_t pid = -1;
    if (posix_spawnp(&pid, av[0], nullptr, nullptr, av.data(), environ)) return 127;
    return lzcc_wait_status(pid);
}

bool lzcc_mkdir_p(const String& path) {
    if (path.empty()) return false;
    for (usize i = 1; i <= path.size(); ++i) {
        if (i != path.size() && path[i] != '/') continue;
        String part = path.substr(0, i);
        if (part.empty()) continue;
        if (mkdir(part.c_str(), 0755) != 0 && errno != EEXIST) return false;
    }
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

String lzcc_runtime_dir() {
    if (const char* d = std::getenv("LZCC_RUNTIME_DIR"); d && *d) return String(d);
    String base;
    if (const char* x = std::getenv("XDG_CACHE_HOME"); x && *x) base = x;
    else if (const char* h = std::getenv("HOME"); h && *h) base = String(h) + "/.cache";
    else base = "/tmp/lzcc-" + std::to_string(getuid());
    return base + "/lzcc";
}

bool lzcc_prepare_shared_runtime(LzccTemp& tmp, String* dir_out) {
    String dir = lzcc_runtime_dir();
    if (!lzcc_mkdir_p(dir)) return false;
    *dir_out = dir;
    String lib = dir + "/libftlc.so";
    bool need = std::getenv("LZCC_REBUILD_RUNTIME") && *std::getenv("LZCC_REBUILD_RUNTIME");
    struct stat ls{};
    if (!need && stat(lib.c_str(), &ls) == 0 && ls.st_size > 0) {
        struct stat es{};
        if (stat(lzcc_self_exe().c_str(), &es) != 0 || ls.st_mtim.tv_sec >= es.st_mtim.tv_sec) return true;
    }
    String obj = tmp.file("runtime-pic.o");
    Vec<String> ca{program_name(), "-fPIC", "--runtime-object", "-o", obj};
    if (lzcc_run(ca) != 0) return false;
    String tmp_lib = dir + "/.libftlc.so.tmp." + std::to_string(getpid());
    String ld = std::getenv("LZCC_LINKER") && *std::getenv("LZCC_LINKER") ? std::getenv("LZCC_LINKER") : String("cc");
    Vec<String> la{ld, "-shared", "-Wl,-soname,libftlc.so", "-o", tmp_lib, obj, "-lm", "-lpthread", "-ldl"};
    if (lzcc_run_external(la) != 0) {
        unlink(tmp_lib.c_str());
        return false;
    }
    if (rename(tmp_lib.c_str(), lib.c_str()) != 0) {
        unlink(tmp_lib.c_str());
        return access(lib.c_str(), R_OK) == 0;
    }
    return true;
}

}  // namespace

int lzcc_driver(int argc, char** argv) {
    LzccOpts o = lzcc_parse(argc, argv);
    if (o.help) { lzcc_help(); return 0; }
    if (o.version) { print_version(stdout); return 0; }
    if (o.dumpmachine) { String t = target_triple(); std::fwrite(t.data(), 1, t.size(), stdout); std::fputc('\n', stdout); return 0; }
    if (o.dumpversion) { std::printf("%s\n", ftlc_public_version); return 0; }
    if (o.delegate_ftlc || o.freestanding) {
        // For preprocessing, assembly listing, syntax-only, freestanding, and explicit
        // --driver=ftlc, keep the original argument vector and run the standalone compiler path.
        Vec<String> a;
        a.push_back(program_name());
        for (int i = 1; i < argc; ++i) a.push_back(argv[i]);
        return lzcc_run(a);
    }
    if (o.sources.empty() && o.objects.empty()) lzcc_die("no input files");
    if (o.compile_only && o.output_set && o.sources.size() > 1)
        lzcc_die("cannot specify '-o' with '-c' and several files");
    if (o.compile_only && o.shared) o.shared = false;

    LzccTemp tmp;
    Vec<String> forward_args = lzcc_forward_args(o);
    if (o.compile_only) {
        for (const String& src : o.sources) {
            String out = o.output_set ? o.output : source_stem(src) + ".o";
            int r = lzcc_compile_unit(src, out, o.cflags, o.pic, false, forward_args);
            if (r != 0) return r;
        }
        return 0;
    }

    String out = o.output_set ? o.output : (Ftl::target_os_windows ? "a.exe" : "a.out");
    Vec<String> objs;
    if (o.shared) {
        for (usize k = 0; k < o.sources.size(); ++k) {
            String obj = tmp.file("src" + std::to_string(k) + ".o");
            int r = lzcc_compile_unit(o.sources[k], obj, o.cflags, true, true, forward_args);
            if (r != 0) return r;
            objs.push_back(obj);
        }
        objs.insert(objs.end(), o.objects.begin(), o.objects.end());
        String rt_dir;
        if (!lzcc_prepare_shared_runtime(tmp, &rt_dir)) lzcc_die("failed to prepare shared libftlc runtime");
        return lzcc_link(objs, o.lflags, out, true, argc, argv, String(), rt_dir);
    }

    // Whole-program native build when only source inputs are present; this keeps
    // FTLC's whole-program semantics and startup for multi-file C/C++ programs.
    if (o.objects.empty() && !o.sources.empty()) {
        String obj = tmp.file("program.o");
        Vec<String> a;
        a.push_back(program_name());
        for (const String& f : o.cflags) a.push_back(f);
        for (const String& f : forward_args) a.push_back(f);
        a.push_back("--external-runtime");
        a.push_back("--native-object");
        a.push_back("-o"); a.push_back(obj);
        for (const String& s : o.sources) a.push_back(s);
        int r = lzcc_run(a);
        if (r != 0) return r;
        String rt = tmp.file("runtime.o");
        Vec<String> ra{program_name(), "--runtime-object", "-o", rt};
        if ((r = lzcc_run(ra)) != 0) return r;
        return lzcc_link({obj}, o.lflags, out, false, argc, argv, rt, String());
    }

    // Link object/archive inputs (with optional source inputs compiled per-unit).
    for (usize k = 0; k < o.sources.size(); ++k) {
        String obj = tmp.file("src" + std::to_string(k) + ".o");
        int r = lzcc_compile_unit(o.sources[k], obj, o.cflags, o.pic, false, forward_args);
        if (r != 0) return r;
        objs.push_back(obj);
    }
    objs.insert(objs.end(), o.objects.begin(), o.objects.end());
    String rt = tmp.file("runtime.o");
    {
        Vec<String> a{program_name(), "--runtime-object", "-o", rt};
        int r = lzcc_run(a);
        if (r != 0) return r;
    }
    return lzcc_link(objs, o.lflags, out, false, argc, argv, rt, String());
}
