// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant
//
// Integrated lzcc compiler daemon and client mode.

#pragma once

namespace Ftl::Daemon {

// Handles the `daemon`/`server` subcommand and transparent client forwarding
// when a Unix socket is selected by --socket or LZCCD_SOCKET.
// Returns true if the invocation was handled; otherwise argc/argv may have had
// --socket removed so local compilation can proceed.
bool maybe_handle_cli(int& argc, char**& argv, int& exit_code);

}  // namespace Ftl::Daemon
