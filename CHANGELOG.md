# Changelog

All notable changes to this project will be documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and the project intends to follow [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- experimental GeForce RTX 50 (Blackwell) support: GB202 identification, GDDR7
  memory type, organization code 3, and MCLK/8 device clock;
- GB203 and GB205 names, now exercised on 53 and 6 ROMs;
- GB206 (RTX 5060, RTX 5060 Ti) and GB207 (RTX 5050) identification;
- GP102, GV100, and GA100 identification;
- GDDR5X memory type (code 8);
- GDDR7 organization code 2 as double-sided, and GDDR7 density code 7 as
  24 Gbit, both marked inferred;
- a corpus run over 2,234 unique ROMs, recorded in the format notes;
- `OUT OF ORDER` timing status for profiles whose RC falls as the clock rises,
  on every generation;
- marking of strap levels that are inferred rather than checked against board
  schematics on RTX 50;
- parser tests that use synthetic ROM images.

### Changed

- HBM2 density codes are shown as undecoded. They were shown with the sizes
  used for GDDR devices, which do not fit HBM2 cards.

### Planned

- machine-readable JSON reports;
- regression tests using synthetic fixtures and privately held ROM hashes;
- broader Turing, Ampere, and Ada validation;
- additional read-only VBIOS tables.

## [0.3.0] - 2026-08-08

Release notes are available in
[`docs/releases/v0.3.0.md`](docs/releases/v0.3.0.md).

### Added

- physical RAMCFG decoding with five-bit values and STRAP2/1/0 L/M/H levels;
- explicit translation-table mappings in exported CLI and GUI reports;
- separate declared-record, described-profile, and referenced-profile counts;
- contextual GUI tooltips for RAMCFG notation, profile counts, timing-status
  classifications, clock ranges, and decoded CONFIG fields;
- focused terminology tooltips for entry/group numbering, per-device density,
  memory organization, raw descriptors, and ROM map/record offsets;
- separate NVIDIA/Afterburner MCLK ranges from inferred memory-device clocks,
  using the GDDR6 and GDDR6X-specific conversion factors;
- manual documentation for the 16-code multilevel RAMCFG convention.

### Changed

- clarified the difference between electrically possible strap codes and the
  physical codes declared by a particular VBIOS translation table;
- shortened physical strap labels in the GUI while retaining full wording in
  profile details and exported reports;
- marked development builds as `0.3.0-dev` to distinguish them from v0.2.0;
- corrected the former universal `raw / 4` clock conversion, which overstated
  the GPU-Z-style device clock for GDDR6X by two times;
- batch-positioned child controls during live resizing, removed full-window
  erase on every pixel, and throttled only column/tooltip geometry updates.

## [0.2.0] - 2026-08-06

### Added

- native Windows graphical interface;
- portable command-line interface;
- GPU chip, PCI ID, and VBIOS version reporting;
- Memory Information and physical strap translation decoding;
- memory timing-map coverage classification;
- CONFIG0 through CONFIG5 timing-field decoding;
- detailed report export with source offsets;
- CMake build, install rules, and basic CLI test;
- repository documentation and GitHub continuous integration;
- project-origin notes and public references for density-mod instability.
- author, citation, release, and Windows executable version metadata.
- discreet clickable author credit in the lower-right status area;
- complete About dialog with version, author, GitHub links, license, and
  NVIDIA independence notice.

### Changed

- replaced resize-sensitive group-box controls with stable section headings;
- coalesced GUI repaint requests and avoided redundant column resizing.
