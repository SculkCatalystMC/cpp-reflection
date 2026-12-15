# Changelog

## [2.0.0]

### Breaking changes

- Require C++23 and use `std::expected` for public conversion and file errors.
- Refactor the reflection core and format APIs without preserving 1.x API or ABI compatibility.
- Update the JSONC backend to libjsonc 2.1.0 with explicit expected-based error handling.

### Added

- Add independent JSON, YAML, TOML and Properties adapters alongside JSONC.
- Support variants, including `std::monostate` for null or absent values where the format supports them.
- Support format-specific serialization and deserialization options and custom field-name formatters.
- Preserve configuration comments when rewriting supported formats where their association can be tracked.

### Changed

- Collect reflected field conversion errors while continuing with other fields; failed fields retain their original values.
- Replace Boost.PFR and magic_enum with the library's own reflection and enum support.
- Build and test the core and format combinations across Linux, macOS and Windows.
