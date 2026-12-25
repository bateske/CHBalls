# Pachinko SD machines

Pachinko 0.2 requires `PACHINKO.DAT` at the root of a FAT16/FAT32 SD card.
The exported `.chgame` carries this file automatically. The bundled pack
contains only **NEON HALL**, the original machine with its exact nail layout,
geometry, payouts and art. Choose **MACHINE** in the menu with LEFT/RIGHT.
Without the card the title screen still plays (on a copy of the first machine
in `Builtin.h`, which the builder writes); pressing A there says whether the
card, the file or its contents are at fault, and A tries again.

The engine accepts up to **32 machines per pack**. A selected machine is read
and checked before play, then runs entirely from RAM. Loading another machine
reuses the same bounded cache: additional catalog entries consume SD space,
not additional firmware or active-machine RAM. No card writes occur.

## Authoring

Edit `content/machines.json`, keeping `format: 1`, and append objects to
`machines`. Start from the original object. Build from this game folder:

```
python tools/build_sd.py
```

To experiment without replacing the shipped single-machine pack:

```
python tools/build_sd.py --input my-machines.json --output out/trial/PACHINKO.DAT
```

Set `CHSD_CARD` to the output's absolute path before running the simulator.
The builder sorts nails by height and rejects malformed geometry and tuning.
The firmware independently checks the resulting file; compiler validation is
not a substitute for device-side validation.

| Field | Meaning / supported range |
|---|---|
| `id` | Unique stable integer 1–65535. Original machine is 1. Never reuse an ID for unrelated scoring rules. |
| `name` | 1–15 printable ASCII characters; menu label. |
| `palette` | Three RGB444 values, dark / middle / light playing-surface colours; hex strings such as `"214"`. |
| `pins` | 1–200 `[x,y]` nail coordinates, in mm. World is 400×440, y up. |
| `extra_walls` | Up to 12 `[x0,y0,x1,y1]` collision segments, drawn in chrome. |
| `pockets` | Exactly seven `[x,y,kind,closedHalfWidth,openHalfWidth,pay,payOpen]` records, in the order below. |
| `stash` | Starting balls, 1–1000. |
| `launch_every` | Ticks between launches, 24–255, at 60 ticks/s. Original 36. |
| `wings_ticks` | Gate-triggered start-wing duration, 0–3600 ticks. |
| `fever_odds`, `reach_miss` | Chances out of 1000; each 0–500, sum ≤900. Existing luck adjustment still applies. |
| `fever_rounds`, `super_rounds` | Rounds after a normal or 777 win, each 1–10. |
| `round_ticks`, `round_balls` | End an open round after 60–1800 ticks or 1–20 tulip balls. |
| `sweet`, `right` | Suggested left-road and FEVER powers, 0–255. Used by scripted autoplay and tuning tools. |
| `left_max`, `right_min` | Gold/red knob-zone boundaries and aim hints; left_max < right_min. |
| `target_base` | Unused, 0–5000. Kept so that existing packs still load. |
| `rival_tulip_pay`, `rival_side_pay` | Unused, 0–50. Kept so that existing packs still load. |

Pocket roles remain ordered: start (`kind=0`), two sides (`1`), two lows (`2`),
tulip (`3`), gate (`4`). Widths are 0–30 mm, closed ≤ open; payouts 0–50.
The tulip may move within x=60–364, y=40–230; its lid, petals and FEVER camera
move with it. Start-pocket slow motion follows its new location. Pocket
mouths must remain inside the cabinet and outside the fixed reel display.

This framework changes layouts within Pachinko's existing mechanical model.
The outer tombstone, launch rail, drain, reel box, ball/nail radii, gravity,
restitution, reel timing, four held spins and two game modes stay in firmware.
Extra walls add guides and deflectors; they do not replace the cabinet shell.
New mechanics, arbitrary moving obstacles or bitmap cabinet artwork would
need a later format/engine extension. Current per-machine art is its surface
palette plus the geometry rendered by the existing detailed art code.

Neither the builder nor firmware guarantees a layout is fun,
reachable or economically balanced. Keep the launch arc clear, allow drainage,
keep colliders out of the reel box and tune the knob zones with `chgame test map`.

## Records and card updates

Each machine has separate HIGH SCORE and TIME ATTACK best scores. Records use
stable IDs, so reordering the catalog retains scores and selected machine.
Version-1 settings and both original best scores migrate to machine 1.
The save stores the **32 most recently selected IDs**; when a player encounters
a 33rd distinct ID over time, the least recently used record is replaced.

## Binary contract and budget

`PACHINKO.DAT` is one 512-byte header followed by three sectors per machine:
**512 + 1536×count bytes** (2,048 B for the original; 49,664 B for 32).
All integers are little-endian. There are no pointers or native-size integers.

Header: bytes 0–7 `BLPACHI1`, uint16 version at 8, count at 10, sectors/record
(`3`) at 11, uint32 total sectors at 12, up to 32 uint16 IDs at 32. FNV-1a of
bytes 0–507 is at 508. Unused bytes are zero.

Each record: the 214-byte `pachi::Machine` wire structure at offset 0,
200 int16 X coordinates at 512, 200 int16 Y coordinates at 1024. Unused
positions/padding are zero. FNV-1a of record bytes 0–1531 is at 1532.
`Pachi.h` and `tools/build_sd.py` define exact fields and size assertions.
Counts, file length, IDs, checksum, names, palettes, tuning, pocket roles,
coordinate bounds, nail ordering/separation and wall lengths are checked.

The reader handles up to four FAT extents. If a heavily fragmented pack is
rejected, recopy it to free contiguous space. Files are read only at startup,
machine selection and retry, after the graphics DMA has finished. The reader
borrows CHGfx's sector scratch buffer rather than allocating a second buffer.

Measured release: **44,684 B image**, **17,288 B static RAM**, plus the separate
2,048 B stack. Both save pages remain available. Save payload is 230 of 244 B.
The 800 B nail arrays are the same allocation used before SD conversion.

Validation: `chgame test` runs the original physics/reels/aim/economy suite,
configurable pocket/payout/wall/cadence tests and real two-page save migration
tests under UBSan. `python tools/sd_test.py` covers real FAT16/FAT32 loaders,
multiple machines, the 32-entry boundary, fragmentation, malformed records,
card removal during play and retry recovery. Its second board is a test fixture
only and is not part of the shipped pack.
