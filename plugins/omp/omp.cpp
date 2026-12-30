// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include "plugin/plugin.h"

namespace Ftl::Plugins::Omp {

void pragma(const Ftl::Plugin::PragmaIn&, Ftl::Plugin::Out&) {}

}

FTLC_PLUGIN({.name = "omp", .pragmas = {"omp"}, .pragma = Ftl::Plugins::Omp::pragma});
