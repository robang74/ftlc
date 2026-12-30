--!A cross-platform build utility based on Lua
--
-- Licensed under the Apache License, Version 2.0 (the "License");
-- you may not use this file except in compliance with the License.
-- You may obtain a copy of the License at
--
--     http://www.apache.org/licenses/LICENSE-2.0
--
-- Unless required by applicable law or agreed to in writing, software
-- distributed under the License is distributed on an "AS IS" BASIS,
-- WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
-- See the License for the specific language governing permissions and
-- limitations under the License.
--
-- Copyright (C) 2015-present, Xmake Open Source Community.
--
-- Adapted from the FTLC xmake toolchain to lzcc.
--
-- @file        xmake.lua
--

toolchain("lzcc")
    set_kind("standalone")
    set_homepage("https://github.com/KaruroChori/lzcc")
    set_description("lzcc C23 and C++23 compiler (FTLC fork)")

    on_check(function (toolchain)
        import("lib.detect.find_tool")

        local paths = {}
        local bindir = toolchain:bindir()
        if bindir then
            table.insert(paths, bindir)
        end
        local sdkdir = toolchain:sdkdir()
        if sdkdir then
            table.insert(paths, path.join(sdkdir, "bin"))
        end
        for _, package in ipairs(toolchain:packages()) do
            local installdir = package:installdir()
            if installdir then
                table.insert(paths, path.join(installdir, "bin"))
            end
        end

        local lzcc = os.getenv("LZCC")
        if lzcc and os.isfile(lzcc) then
            lzcc = path.absolute(lzcc)
            toolchain:config_set("lzcc", lzcc)
            toolchain:config_set("bindir", path.directory(lzcc))
            return true
        end
        lzcc = find_tool("lzcc", {paths = paths, force = true})
        if lzcc then
            toolchain:config_set("lzcc", lzcc.program)
            if os.isfile(lzcc.program) then
                toolchain:config_set("bindir", path.directory(lzcc.program))
            end
            return true
        end
    end)

    on_load(function (toolchain)
        local lzcc = toolchain:config("lzcc") or "lzcc"
        toolchain:set("toolset", "cc",  "gcc@" .. lzcc)
        toolchain:set("toolset", "cxx", "g++@" .. lzcc)
        toolchain:set("toolset", "ld",  "g++@" .. lzcc)
        toolchain:set("toolset", "sh",  "g++@" .. lzcc)
        toolchain:set("toolset", "as",  "gcc@" .. lzcc)
        toolchain:set("toolset", "mm",  "gcc@" .. lzcc)
        toolchain:set("toolset", "mxx", "g++@" .. lzcc)
        toolchain:set("toolset", "ar", "ar")
        toolchain:set("toolset", "ranlib", "ranlib")
        toolchain:set("toolset", "strip", "strip")

        local march
        if toolchain:is_arch("x86_64", "x64") then
            march = "-m64"
        elseif toolchain:is_arch("i386", "x86") then
            march = "-m32"
        end
        if march then
            toolchain:add("cxflags", march)
            toolchain:add("mxflags", march)
            toolchain:add("asflags", march)
            toolchain:add("ldflags", march)
            toolchain:add("shflags", march)
        end
    end)
