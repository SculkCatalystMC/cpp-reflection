// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/result.hpp"
#include "sculk/reflection/yaml/detail/deserialization.hpp"

namespace sculk::reflection::yaml {

/** @brief An owning YAML document that retains tags, anchors, aliases and comments. */
class document {
    struct parser_deleter {
        void operator()(fy_parser* parser) const {
            if (parser) fy_parser_destroy(parser);
        }
    };
    struct document_deleter {
        fy_parser* parser{};
        void       operator()(fy_document* doc) const {
            if (doc) fy_parse_document_destroy(parser, doc);
        }
    };

    std::unique_ptr<std::string>                   input_;
    std::unique_ptr<fy_parser, parser_deleter>     parser_;
    std::unique_ptr<fy_document, document_deleter> document_;

    static bool valid_aliases(fy_node* node) {
        if (!node) return false;
        if (fy_node_is_alias(node)) return fy_node_resolve_alias(node) != nullptr;
        void* iter = nullptr;
        if (fy_node_get_type(node) == FYNT_SEQUENCE) {
            while (auto* item = fy_node_sequence_iterate(node, &iter))
                if (!valid_aliases(item)) return false;
        } else if (fy_node_get_type(node) == FYNT_MAPPING) {
            while (auto* pair = fy_node_mapping_iterate(node, &iter))
                if (!valid_aliases(fy_node_pair_key(pair)) || !valid_aliases(fy_node_pair_value(pair))) return false;
        }
        return true;
    }

public:
    document() : document_(nullptr, document_deleter{}) {}
    document(const document&)            = delete;
    document& operator=(const document&) = delete;
    document(document&&) noexcept        = default;
    document& operator=(document&& other) noexcept {
        input_.swap(other.input_);
        parser_.swap(other.parser_);
        document_.swap(other.document_);
        return *this;
    }

    /** @brief Parse one document without expanding its alias graph. */
    [[nodiscard]] static result_t<document> parse(std::string_view input, const deserialization_options& opts = {}) {
        if (!detail::valid_utf8(input)) return std::unexpected("YAML input contains invalid UTF-8");
        document result;
        result.input_ = std::make_unique<std::string>(input);
        fy_parse_cfg config{};
        config.flags = static_cast<fy_parse_cfg_flags>(
            FYPCF_QUIET | FYPCF_KEEP_STYLE | FYPCF_ALLOW_DUPLICATE_KEYS | (opts.ignore_comments ? 0 : FYPCF_PARSE_COMMENTS)
        );
        result.parser_.reset(fy_parser_create(&config));
        if (!result.parser_ || fy_parser_set_string(result.parser_.get(), result.input_->data(), result.input_->size()))
            return std::unexpected("cannot initialize YAML parser");
        result.document_ = decltype(document_)(fy_parse_load_document(result.parser_.get()), document_deleter{result.parser_.get()});
        if (!result.document_) return std::unexpected("invalid or empty YAML document");
        if (auto keys = detail::validate_mapping_keys(fy_document_root(result.document_.get())); !keys) return std::unexpected(keys.error());
        if (!opts.ignore_comments)
            if (auto comments = detail::preserve_alias_comments(fy_document_root(result.document_.get()), *result.input_, true); !comments)
                return std::unexpected(comments.error());
        auto* extra = fy_parse_load_document(result.parser_.get());
        if (extra) {
            fy_parse_document_destroy(result.parser_.get(), extra);
            return std::unexpected("multiple YAML documents are not supported");
        }
        if (fy_parser_get_stream_error(result.parser_.get())) return std::unexpected("invalid trailing YAML content");
        if (!valid_aliases(fy_document_root(result.document_.get()))) return std::unexpected("unresolved YAML alias");
        return result;
    }

    /** @brief Access the document using libfyaml; the handle is owned by this object. */
    [[nodiscard]] fy_document*       native_handle() { return document_.get(); }
    [[nodiscard]] const fy_document* native_handle() const { return document_.get(); }

    /** @brief Emit the document without resolving aliases. */
    [[nodiscard]] result_t<std::string> emit(const serialization_options& opts = {}) const {
        if (!document_) return std::unexpected("empty YAML document");
        if (opts.indent < 0 || opts.indent > 9) return std::unexpected("YAML indentation must be between 0 and 9");
        auto flags = static_cast<fy_emitter_cfg_flags>(
            FYECF_MODE_ORIGINAL | FYECF_DOC_START_MARK_ON | FYECF_DOC_END_MARK_ON
            | (opts.ignore_comments ? 0U : static_cast<unsigned>(FYECF_OUTPUT_COMMENTS)) | FYECF_INDENT(opts.indent)
        );
        std::unique_ptr<char, decltype(&std::free)> output(fy_emit_document_to_string(document_.get(), flags), &std::free);
        if (!output) return std::unexpected("cannot emit YAML document");
        std::string text(output.get());
        auto        check = parse(text);
        if (!check) return std::unexpected("emitted YAML failed verification: " + std::string(check.error().message()));
        return text;
    }
};

} // namespace sculk::reflection::yaml
