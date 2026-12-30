--!A cross-platform build utility based on Lua
--
-- lzcc build and install script.
--
-- The compiler is a staged unity bootstrap: the host C++ compiler builds a
-- bridge compiler, lzcc builds itself, records the runtime memo, and then
-- rebuilds itself twice to verify that the final binary is reproducible.

set_project("lzcc")

option("plugins")
    set_default(true)
    set_showmenu(true)
    set_description("Build the plugin-enabled compiler variants (lzcc-plugins / ftlc-plugins)")
option_end()

local function helpers(os, io, path, hash, option, try, catch)
    local projectdir = os.projectdir()
    local builddir = "build/xmake"

    local function log(message)
        print("[lzcc] " .. message)
    end

    local function absolute(pathname)
        if path.is_absolute(pathname) then
            return pathname
        end
        return path.join(projectdir, pathname)
    end

    local function join_args(...)
        local result = {}
        for _, args in ipairs({...}) do
            for _, value in ipairs(args) do
                result[#result + 1] = value
            end
        end
        return result
    end

    local function add_file_hash(parts, seen, filepath)
        if seen[filepath] or not os.isfile(absolute(filepath)) then
            return
        end
        seen[filepath] = true
        parts[#parts + 1] = filepath .. ":" .. hash.sha256(absolute(filepath))
    end

    local function tree_signature(patterns, extra)
        local files = {}
        for _, pattern in ipairs(patterns) do
            local matched = os.files(pattern)
            if matched then
                for _, filepath in ipairs(matched) do
                    if os.isfile(absolute(filepath)) then
                        files[#files + 1] = filepath
                    end
                end
            end
        end
        table.sort(files)

        local parts = {extra or ""}
        local seen = {}
        for _, filepath in ipairs(files) do
            add_file_hash(parts, seen, filepath)
        end
        add_file_hash(parts, seen, "xmake.lua")
        return table.concat(parts, "\n")
    end

    local function host_signature(host_cxx)
        local output, errors = os.iorunv(host_cxx, {"--version"})
        local version = output and tostring(output) or tostring(errors or "")
        return "host=" .. tostring(host_cxx) .. "\n" .. version
    end

    local function current_memo()
        return "-DFTLC_RTMEMO_IMAGE=" .. hash.sha256(absolute(builddir .. "/gen/rtmemo.inc"))
    end

    local function ensure_plugin_manifest()
        if not os.isfile(absolute("plugins/ftlc_plugins.inc")) then
            log("creating plugins/ftlc_plugins.inc with the default plugins")
            io.writefile(absolute("plugins/ftlc_plugins.inc"), table.concat({
                '#include "data/json.cpp"',
                '#include "data/csv.cpp"',
                '#include "data/toml.cpp"',
                '#include "sql/sql.cpp"',
                '#include "regex/re.cpp"',
                '#include "si/si.cpp"',
                '#include "soa/soa.cpp"',
                '#include "layout/layout.cpp"',
                '#include "omp/omp.cpp"',
                '#include "git/git.cpp"',
                '#include "interp/interp.cpp"',
                ""
            }, "\n"))
        end
    end

    local function build_main(target)
        local host_cxx = target:tool("cxx")
        local stamp = absolute(builddir .. "/main.stamp")
        local signature = tree_signature({"src/**"}, host_signature(host_cxx))
        local expected = {
            absolute(builddir .. "/stage2"),
            absolute(builddir .. "/lzcc"),
            absolute(builddir .. "/gen/rtmemo.inc")
        }
        local fresh = os.isfile(stamp) and io.readfile(stamp) == signature
        if fresh then
            for _, filepath in ipairs(expected) do
                if not os.isfile(filepath) then
                    fresh = false
                    break
                end
            end
        end
        if fresh and not target:is_rebuilt() and not option.get("rebuild") then
            log("compiler is up to date")
            return
        end

        local top = projectdir
        local mkembed = absolute(builddir .. "/mkembed")
        local mkimage = absolute(builddir .. "/mkimage")
        local stage0 = absolute(builddir .. "/stage0")
        local stage1 = absolute(builddir .. "/stage1")
        local stage2 = absolute(builddir .. "/stage2")
        local stage3 = absolute(builddir .. "/stage3")
        local rtmemo_dir = absolute(builddir .. "/rtmemo")

        os.mkdir(absolute(builddir .. "/gen"))

        log("building mkembed and mkimage with " .. tostring(host_cxx))
        os.execv(host_cxx, {
            "-std=c++23", "-O3", "src/tools/mkembed.cpp", "-o", mkembed
        }, {curdir = top})
        os.execv(mkembed, {"src", builddir .. "/gen"}, {curdir = top})

        os.execv(host_cxx, {
            "-std=c++23", "-O3", "-Isrc", "-I" .. builddir .. "/gen",
            "src/tools/mkimage.cpp", "-o", mkimage
        }, {curdir = top})
        os.execv(mkimage, {
            builddir .. "/gen/libimage.bin", builddir .. "/gen/libimage_embed.cpp"
        }, {curdir = top})

        local flags = {
            "-std=c++23", "-O3", "-Wall", "-Wextra", "-Wno-unused-parameter",
            "-Isrc", "-I" .. builddir .. "/gen", "src/unity.cpp", "-static"
        }

        log("building bridge compiler (stage0)")
        local static_ok = false
        try {
            function ()
                os.execv(host_cxx, {
                    "-std=c++23", "-O0", "-w", "-Isrc", "-I" .. builddir .. "/gen",
                    "src/unity.cpp", "-static", "-o", stage0
                }, {curdir = top})
                static_ok = true
            end,
            catch {
                function (errors)
                    static_ok = false
                end
            }
        }
        if not static_ok then
            log("host compiler cannot link a static stage0; retrying without -static")
            os.execv(host_cxx, {
                "-std=c++23", "-O0", "-w", "-Isrc", "-I" .. builddir .. "/gen",
                "src/unity.cpp", "-o", stage0
            }, {curdir = top})
        end

        log("building self-hosted compiler (stage1)")
        os.execv(stage0, join_args(flags, {"-o", stage1}), {curdir = top})

        log("recording runtime memo from src/tools/train")
        os.tryrm(rtmemo_dir)
        os.mkdir(rtmemo_dir)
        local train = {}
        for _, pattern in ipairs({"src/tools/train/*.c", "src/tools/train/*.cpp"}) do
            local matched = os.files(pattern) or {}
            table.sort(matched)
            for _, filepath in ipairs(matched) do
                train[#train + 1] = filepath
            end
        end
        local n = 0
        for _, filepath in ipairs(train) do
            for _, optimization in ipairs({"-O0", "-O3"}) do
                n = n + 1
                local recorddir = path.join(rtmemo_dir, tostring(n))
                os.mkdir(recorddir)
                os.execv(stage1, {
                    optimization, absolute(filepath), "-o", os.nuldev()
                }, {
                    curdir = rtmemo_dir,
                    envs = {
                        FTLC_RTMEMO_RECORD = recorddir,
                        FTLC_NOCACHE = "1"
                    }
                })
            end
        end
        os.execv(mkembed, {
            "--rtmemo", builddir .. "/rtmemo", builddir .. "/gen"
        }, {curdir = top})

        log("building reproducible compiler (stages 2 and 3)")
        local memo = current_memo()
        local self_flags = join_args(flags, {memo})
        os.execv(stage1, join_args(self_flags, {"-o", stage2}), {curdir = top})
        os.execv(stage2, join_args(self_flags, {"-o", stage3}), {curdir = top})
        if hash.sha256(stage2) ~= hash.sha256(stage3) then
            os.raise("[lzcc] stage2 and stage3 binaries differ; the compiler build is not reproducible")
        end

        os.tryrm(absolute(builddir .. "/lzcc"))
        os.cp(stage2, absolute(builddir .. "/lzcc"))
        io.writefile(stamp, signature)
        log("built lzcc successfully")
    end

    local function build_plugins(target)
        ensure_plugin_manifest()
        local host_cxx = target:tool("cxx")
        local stamp = absolute(builddir .. "/plugins.stamp")
        local signature = tree_signature({"src/**", "plugins/**"}, host_signature(host_cxx))
        local output = absolute(builddir .. "/lzcc-plugins")
        local fresh = os.isfile(stamp) and io.readfile(stamp) == signature and os.isfile(output)
        if fresh and not target:is_rebuilt() and not option.get("rebuild") then
            log("plugin-enabled compiler is up to date")
            return
        end

        local top = projectdir
        local stage2 = absolute(builddir .. "/stage2")
        if not os.isfile(stage2) then
            os.raise("[lzcc] missing " .. stage2 .. "; build the lzcc target first")
        end
        local memo = current_memo()

        log("building plugin-enabled compiler (lzcc-plugins)")
        os.tryrm(output)
        os.execv(stage2, {
            "-std=c++23", "-O3", memo, "-DFTLC_PLUGINS",
            "-Isrc", "-Iplugins", "-I" .. builddir .. "/gen",
            "src/unity.cpp", "-static", "-o", output
        }, {curdir = top})
        os.execv(output, {"--plugins"}, {curdir = top})

        io.writefile(stamp, signature)
        log("built lzcc-plugins successfully")
    end

    local function install_binary(target, artifact, name, aliases)
        local source = absolute(artifact)
        if not os.isfile(source) then
            os.raise("[lzcc] missing " .. source .. "; run `xmake build` before `xmake install`")
        end
        local bindir = target:installdir("bin")
        os.mkdir(bindir)
        local destination = path.join(bindir, name)
        os.tryrm(destination)
        os.cp(source, destination)
        for _, alias in ipairs(aliases) do
            local alias_path = path.join(bindir, alias)
            os.tryrm(alias_path)
            if os.host() == "windows" then
                os.cp(destination, alias_path)
            else
                os.ln(name, alias_path)
            end
        end
        log("installed " .. destination)
    end

    return {
        build_main = build_main,
        build_plugins = build_plugins,
        install_binary = install_binary
    }
end

target("lzcc")
    set_kind("phony")
    on_build(function (target)
        import("core.base.option")
        helpers(os, io, path, hash, option, try, catch).build_main(target)
    end)
    on_clean(function (target)
        os.tryrm(path.join(os.projectdir(), "build/xmake"))
    end)
    on_install(function (target)
        helpers(os, io, path, hash, option, try, catch).install_binary(
            target, "build/xmake/lzcc", "lzcc", {"ftlc"})
    end)

if has_config("plugins") then
    target("lzcc-plugins")
        set_kind("phony")
        add_deps("lzcc")
        on_build(function (target)
            import("core.base.option")
            helpers(os, io, path, hash, option, try, catch).build_plugins(target)
        end)
        on_clean(function (target)
            local builddir = path.join(os.projectdir(), "build/xmake")
            os.tryrm(path.join(builddir, "lzcc-plugins"))
            os.tryrm(path.join(builddir, "plugins.stamp"))
        end)
        on_install(function (target)
            helpers(os, io, path, hash, option, try, catch).install_binary(
                target, "build/xmake/lzcc-plugins", "lzcc-plugins", {"ftlc-plugins"})
        end)
end
