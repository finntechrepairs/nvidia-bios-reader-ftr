# Format and Confidence Notes

This document records the fields currently exposed by NVIDIA BIOS Reader and
the confidence assigned to their interpretation.

## Confidence levels

| Level | Meaning |
| --- | --- |
| Documented | Structure or field is described by public NVIDIA documentation |
| Cross-validated | Repeated across real ROMs and checked against independent tools |
| Observed | Consistent in the samples examined but not independently specified |
| Inferred | Useful interpretation derived from surrounding data or behavior |
| Unknown | Preserved as a raw value without a semantic claim |

## Parsing path

The parser begins with the PCI expansion-ROM headers and selects the NVIDIA
legacy image. It then locates the `BIT` table and uses its tokens rather than
searching for isolated byte patterns.

| Data | Source | Confidence |
| --- | --- | --- |
| PCI Vendor and Device IDs | Legacy image `PCIR` structure | Documented |
| VBIOS version | BIT information token | Cross-validated |
| GPU chip name | Family/die code lookup | Cross-validated for listed chips |
| Memory Information pointer | BIT memory token | Documented structure, cross-validated use |
| Memory descriptor bit fields | First dword of each Memory Information record | Cross-validated/observed |
| Physical strap mapping | Memory strap translation table | Cross-validated |
| RAMCFG L/M/H codebook | NVIDIA board schematics and repeated board layouts | Cross-validated for the listed 0-15 codes |
| Timing map and record pointers | BIT performance token | Documented structure, cross-validated use |
| NVIDIA/Afterburner MCLK range | Timing-map low/high values | Observed/cross-validated |
| Memory-device clock | MCLK divided by four for GDDR6 or eight for GDDR6X | Inferred/cross-validated against GPU-Z |
| CONFIG0 through CONFIG5 names | Reverse-engineered field mapping | Observed |

## Memory descriptor

For the currently supported layout, the first little-endian dword of a Memory
Information record is separated as follows:

| Bits | Current interpretation |
| --- | --- |
| 0-3 | Memory type code |
| 4-7 | Strap selector code |
| 8-11 | Variant index |
| 12-15 | Memory vendor code |
| 16-19 | Revision code |
| 20-23 | Per-device density code |
| 24-26 | Organization code |
| 27-31 | Feature/unknown code |

The descriptor's logical entry number is also used as a timing-map group index
in the validated ROMs. The translation table maps physical strap values back
to those logical entries.

## Physical RAMCFG codebook

NVIDIA boards can strap each of three selector inputs to low (`L`), midpoint
(`M`), or high (`H`) voltage. Although three three-level inputs allow 27
electrical combinations, the observed RAMCFG convention defines the following
16-code subset. It is a codebook, not ordinary base-three counting.

| Code | RAMCFG[4:0] | STRAP2 | STRAP1 | STRAP0 |
| ---: | :---: | :---: | :---: | :---: |
| 0 | `00000` | L | L | L |
| 1 | `00001` | L | L | H |
| 2 | `00010` | L | H | L |
| 3 | `00011` | L | H | H |
| 4 | `00100` | H | L | L |
| 5 | `00101` | H | L | H |
| 6 | `00110` | H | H | L |
| 7 | `00111` | H | H | H |
| 8 | `01000` | L | L | M |
| 9 | `01001` | L | M | L |
| 10 | `01010` | L | M | H |
| 11 | `01011` | L | H | M |
| 12 | `01100` | M | L | L |
| 13 | `01101` | M | L | H |
| 14 | `01110` | M | H | L |
| 15 | `01111` | M | H | H |

On RTX 50 boards, GB202 and GB203 schematics list codes 0-4 and 7 with the
levels above, with high at 1.8 V and midpoint at 0.6 V. The GB202 ROMs examined
also map codes 8-11, which those schematics do not list. The reader therefore
marks the levels of every other code on this generation as inferred.

This electrical codebook and the VBIOS translation table are different
layers. A code can exist electrically while being absent from a particular
ROM's declared translation-table count. The reader reports only declared
translation bytes as selectable mappings; it does not interpret adjacent ROM
bytes as additional entries.

The GUI therefore reports three separate counts: all records declared by the
Memory Information table, non-`Skip` descriptors shown in the grid, and unique
descriptors referenced by at least one declared physical translation code. A
large record count does not by itself mean that every record is selectable or
timing-complete. The compact grid label `Unmapped` means precisely "not
referenced by the declared translation table"; the detailed view and report
retain the longer wording.

Density is per memory device. Neither density nor organization alone proves
the total memory capacity or physical population of a board. In particular,
an `x8` or clamshell-capable profile in the ROM may be an unused alternative.

## Clock domains

The timing-map low/high values correlate directly with the MCLK domain exposed
by NVIDIA telemetry and MSI Afterburner. Different tools present the same
physical memory using different clock conventions:

| Memory type | NVIDIA/Afterburner MCLK | Device clock shown by GPU-Z | Effective data rate |
| --- | ---: | ---: | ---: |
| GDDR6 example | 7000 MHz | 1750 MHz (`MCLK / 4`) | 14000 Mb/s |
| GDDR6X example | 11501 MHz | about 1437.6 MHz (`MCLK / 8`) | about 23002 Mb/s |
| GDDR7 example | 14000 MHz | 1750 MHz (`MCLK / 8`) | 28000 Mb/s |

The reader displays the firmware MCLK range directly and labels the converted
device clock as inferred. Neither value is a P-state name, and a wide final
range such as `8500-16383` is a selector interval rather than the claimed
operating clock of the card.

## Timing coverage

Each used frequency range contains one timing ID for every logical memory
group. `FF` means that the range has no timing-record reference for that group.
The reader classifies a profile as follows:

| Status | Rule |
| --- | --- |
| `FULL` | Every used range references a present, non-zero record |
| `PARTIAL` | At least one used range is present and at least one is `FF` |
| `EMPTY (all FF)` | Every used range is `FF` |
| `INVALID REFERENCE` | A reference is missing, outside the table, or all zero |
| `UNAVAILABLE` | A compatible timing map/table was not located |

A `0-0` range is treated as an unused slot and does not affect coverage.

`OUT OF ORDER` is appended when RC, the row-cycle count in CONFIG0, falls as
the clock rises. A row cycle takes a roughly fixed time, so its cycle count
should not shrink at higher clocks. Examples from the examined ROMs:

- `Skip` entries on AD102, AD103, and AD104 reference the IDs of a valid
  profile in reverse, which suggests that this pattern is filler;
- on GB202, the Micron entry selected by code 2 uses descending IDs from 20 to
  14 and then `FF`;
- on GB202, the Samsung entry selected by code 7 uses nearly sequential IDs
  from 0 to 9, so its 11350-13249 MHz range references the record that another
  Samsung entry uses at 5000-7499 MHz.

Whether such profiles are unfinished is not known. Their effect has not been
tested on hardware.

## Blackwell (RTX 50) comparison

Eight GB202 ROMs (VBIOS 98.02, Device ID `0x2B85`) were compared with 212
Ampere and Ada ROMs. The table structure is unchanged, so the same parsing path
applies:

| Item | GA10x | AD10x | GB202 |
| --- | --- | --- | --- |
| Legacy image offset | `0x9200` or `0x9400` | `0x9400` | `0x38000` |
| BIT token `M` version / length | 2 / 41 | 2 / 41 | 2 / 41 |
| Declared physical codes | 14 | 14 | 13 |
| Memory Information version / header | `10` / 7 | `10` / 7 | `10` / 7 |
| Memory type code | `9`, `A` | `A` | `D` |
| Organization codes | 0, 1, 2 | 2 | 3 |
| Timing map version | `11` | `11` | `11` |
| Used clock ranges | 7 | 7 | 10 |
| Timing table version / stride | `20` / 76 | `20` / 80 or 84 | `20` / 105 |

| Blackwell interpretation | Basis | Confidence |
| --- | --- | --- |
| Memory type `D` is GDDR7 | Only type on all eight RTX 5090 ROMs | Cross-validated |
| Vendor codes 1, 6, and F | Codes 0-3 name the same vendors in GB202 schematics | Cross-validated |
| Density code 6 is 16 Gbit | Sixteen devices give 32 GB; same schematics | Cross-validated |
| Organization `3` is single-sided | Only code seen on GB202 RTX 5090 ROMs; board has sixteen devices on 512 bits | Inferred |
| CONFIG0 layout | RC is within two cycles of RAS + RP in every record | Observed |
| CONFIG1 through CONFIG5 layout | Carried over from earlier generations | Inferred |

## Corpus run of January 2027

The reader was run over 2,234 unique ROM hashes from a public BIOS collection.
Every file parsed. The ROMs are not part of this repository.

| Chip | ROMs | Chip | ROMs | Chip | ROMs |
| --- | --- | --- | --- | --- | --- |
| GP102 | 6 | GA102 | 677 | AD102 | 65 |
| GV100 | 9 | GA103 | 1 | AD103 | 53 |
| GA100 | 1 | GA104 | 506 | AD104 | 64 |
| TU102 | 128 | GA106 | 131 | AD106 | 27 |
| TU104 | 182 | GA107 | 22 | AD107 | 18 |
| TU106 | 135 | GB202 | 38 | GB205 | 6 |
| TU116 | 83 | GB203 | 53 | GB206 | 15 |
| TU117 | 13 | | | GB207 | 1 |

What the run added:

| Finding | Basis | Confidence |
| --- | --- | --- |
| BIOS code `9806` is GB206 | 15 ROMs, Device IDs `0x2D04` and `0x2D05`, which the public PCI ID list gives to GB206 (RTX 5060 Ti, RTX 5060) | Cross-validated |
| BIOS code `9807` is GB207 | One ROM, Device ID `0x2D83` (GB207, RTX 5050) in the PCI ID list | One sample |
| BIOS codes `8602`, `8800`, `9200` are GP102, GV100, GA100 | 6, 9, and 1 ROMs whose Device IDs the PCI ID list gives to those chips | Cross-validated; GA100 one sample |
| GB203 and GB205 names | Now exercised on 53 and 6 ROMs (Device IDs `0x2C02`, `0x2C05`, `0x2C34`, `0x2F04`) | Cross-validated |
| Memory type `8` is GDDR5X | The Linux nouveau driver's `M0203E_TYPE_GDDR5X`; the only type on Titan X (Pascal) and Titan Xp ROMs | Cross-validated |
| GDDR7 organization `2` is double-sided | Referenced only on RTX 5060 Ti 16 GB, RTX PRO 4000, 5000, and 6000 Blackwell. Never on RTX 5060, RTX 5060 Ti 8 GB, 5070, 5070 Ti, 5080, or 5090, which use only `3` | Inferred |
| GDDR7 density `7` is 24 Gbit | Samsung entry on strap code 4 of all six RTX PRO 6000 Blackwell (96 GB) ROMs, where the RTX PRO 5000 48 GB ROM has density `6`. Also on four RTX 5060 ROMs, where it proves nothing | Inferred |
| RTX 5050 (GB207) uses GDDR6 | Type `9` on every referenced entry of the one ROM, Samsung and Hynix 16 Gbit | One sample |
| All five GB20x chips share one layout | 13 physical codes, Memory Information record length 22, timing stride 105 on all 113 ROMs | Observed |

Raw patterns that are not decoded:

- **Descriptor bit 27.** On GB203 and GB206 ROMs, 136 of 204 Hynix GDDR7
  descriptors have bit 27 set (`0x0B60611D`, `0x0A60611D`). No Samsung or
  Micron descriptor does, and no GB202 or GB205 descriptor does. The
  organization field is read from bits 24 to 26, so it is not affected.
- **Empty entries that a strap code selects.** The RTX 5050 ROM maps physical
  code 1 to descriptor `0x00000119`: vendor 0, density 0, organization 0. It
  is shown as read, with an unknown vendor.
- **HBM2.** On GV100 and GA100 the density codes do not count memory devices
  (a 12 GB Titan V and a 16 GB Tesla V100 share code 3), so the reader now
  shows them as undecoded instead of as a size. Organization codes 0, 3, and 4
  are also undecoded, and timing coverage is unavailable on the GA100 ROM.
- **A Device ID that disagrees with a file's label.** One ROM labelled Titan V
  32 GB has Device ID `0x1DBA`, which the PCI ID list names Quadro GV100.

## Decoded timing fields

The current decoder extracts the following fields from the first 24 bytes of a
timing record:

`RC`, `RFC`, `RAS`, `RP`, `CL`, `WL`, `RD_RCD`, `WR_RCD`, `RPRE`, `WPRE`,
`CDLR`, `WR`, `W2R_BUS`, `R2W_BUS`, `FAW`, `REFRESH`, `RRD`, and `WRCRC`.

These are raw memory-controller values or cycle counts. Comparing two profiles
at the same clock can be useful, but smaller is not universally "better": some
fields encode delays differently, training behavior also matters, and not all
record bytes have been decoded.

## Public references

- [NVIDIA BIOS Information Table Specification](https://download.nvidia.com/open-gpu-doc/BIOS-Information-Table/1/BIOS-Information-Table.html)
- [NVIDIA Memory Clock Table Specification](https://download.nvidia.com/open-gpu-doc/MemoryClockTable/1/MemoryClockTable.html)
- [NVIDIA open-gpu-doc Virtual BIOS repository](https://github.com/NVIDIA/open-gpu-doc/tree/master/virtual-bios)

The public documents do not define every generation-specific memory descriptor
or every timing-record bit. Those gaps are the reason this project preserves
raw values and explicit confidence labels.
