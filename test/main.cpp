// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#ifdef REFLECTION_TEST_JSONC
#undef JSONC_USE_EXPECTED
#include "sculk/reflection/jsonc/detail/jsonc_header.hpp"
#ifndef JSONC_USE_EXPECTED
#error "Reflection must enable JSONC_USE_EXPECTED before including libjsonc"
#endif
#endif
#include "tests.hpp"

#if !defined(REFLECTION_TEST_JSONC) && !defined(REFLECTION_TEST_JSON) && !defined(REFLECTION_TEST_YAML) && !defined(REFLECTION_TEST_TOML)
#include "sculk/reflection/detail/aggregate.hpp"

struct core_test_aggregate {
    int  number;
    bool flag;
};

int test_core() {
    core_test_aggregate value{42, true};
    int                 fields = 0;
    sculk::reflection::detail::aggregate::for_each_field_with_name(value, [&](auto, auto&) { ++fields; });
    return fields == 2 ? 0 : 1;
}
#endif

int main() {
    if (int result = test_properties()) return result;
#ifdef REFLECTION_TEST_JSONC
    if (int result = test_jsonc()) return result;
#endif
#ifdef REFLECTION_TEST_JSON
    if (int result = test_json()) return result;
#endif
#ifdef REFLECTION_TEST_YAML
    if (int result = test_yaml()) return result;
#endif
#ifdef REFLECTION_TEST_TOML
    if (int result = test_toml()) return result;
#endif
#if !defined(REFLECTION_TEST_JSONC) && !defined(REFLECTION_TEST_JSON) && !defined(REFLECTION_TEST_YAML) && !defined(REFLECTION_TEST_TOML)
    if (int result = test_core()) return result;
#endif
    return 0;
}