// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#ifndef JSONC_USE_EXPECTED
#ifdef JSONC_RESULT
#error "libjsonc was already included without JSONC_USE_EXPECTED; define it before including libjsonc"
#else
#define JSONC_USE_EXPECTED
#endif
#endif
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
#error "Reflection requires detailed libjsonc errors"
#endif
#include <sculk/jsonc/libjsonc.hpp>
#include <utility>

namespace sculk::reflection::jsonc::detail {
template <typename T>
concept detailed_jsonc_result = requires(T result) {
    result.has_value();
    result.error().message();
};

static_assert(
    detailed_jsonc_result<decltype(std::declval<const ::sculk::jsonc::ordered_jsonc&>().dump())>,
    "Reflection requires libjsonc to be included with JSONC_USE_EXPECTED and detailed errors"
);

template <bool O, bool A>
using basic_jsonc = ::sculk::jsonc::detail::basic_jsonc<O, A, false>;
} // namespace sculk::reflection::jsonc::detail