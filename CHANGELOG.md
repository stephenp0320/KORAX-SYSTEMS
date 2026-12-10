# Changelog

All notable changes to this project are documented here. The format is based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project aims
to follow [Semantic Versioning](https://semver.org/) from 1.0.

## [Unreleased]

### Added
- Professional project layout: namespaced public headers under `include/korax/`,
  CMake build with `libkorax` static library and CTest integration, CI workflow,
  and open-source meta files (LICENSE, NOTICE, CONTRIBUTING, SECURITY).
- `prev_location` tracking and a haversine jump/speed check (initial).

### Changed
- Error handling now uses a granular `decode_result_t` enum instead of a single
  error code.
- **koraxd config is now validated after all overrides (may reject existing
  configs).** `config_validate()` runs once after defaults -> file -> CLI and
  koraxd exits non-zero with the offending field logged. Thresholds must be
  > 0; `grace_seconds <= expiry_seconds`; `teleport_threshold > max_speed_kmh`;
  `altitude_floor_m < max_altitude_m`; NaN/inf are rejected.
- Thresholds can now be loosened above their defaults, up to hard limits in
  `include/daemon/config.h`: `max_speed_kmh` 500, `min_broadcast_hz` (0, 2],
  `max_climb_ms` 100, `max_operator_distance_km` 100, `id_churn_limit` 100,
  `teleport_threshold` 50000.

### Fixed
- Full ODID wire-format accuracy across all six message types and the message
  pack (endianness, flag-bit packing, field scaling).
- koraxd CLI numeric flags reject non-numeric, trailing-junk, overflowing and
  NaN values instead of silently using 0; `--has-sensor-pos` accepts
  `true/false/1/0` again; float thresholds no longer overwrite neighbouring
  fields (#12).
- A sensor on the equator or Greenwich meridian is no longer rejected; only
  the unset (0, 0) position is.

## [0.1.0] - unreleased
- Initial decode engine and in-memory track table.
