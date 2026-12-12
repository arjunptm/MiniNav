# C152 synchronous DMA strip comparison

[Visual-first memory audit](https://github.com/arjunptm/smart-keychain/blob/a6b9743afe93ddb9260ed25a8dbd07263e1d7550/docs/knowledge/mininav-memory.md) · [Issue #12](https://github.com/arjunptm/smart-keychain/issues/12) · Offline preparation, 2026-12-12

## Question and isolation

Can the StopWatch use one internal RGB565 strip with the same pixel stream, latency and reliability? Both A (two strips) and B (one) use source [45e9350](https://github.com/arjunptm/MiniNav/tree/45e93506d96b9d66e983ccb08476f4367f3110e4) directly above standalone [3930f46](https://github.com/arjunptm/MiniNav/tree/3930f46097824ab60a27987d851f26b3127621b9). Both report the same app revision. Identify by **archive, app SHA-256 and boot strip count together**. Use the original battery-enabled image or its private full backup for restoration. Keep microphone, M7, banner compression, AU queues and geometry work independent.

Use separate clean CMake build directories for `boards/stopwatch` with the pinned IDF 5.4.2, ESP32-S3 target, existing locks and standalone configuration. Set `-DPROJECT_VER=45e9350` and `-DC152_STRIP_EXPERIMENT=2` or `=1`. Use `=off` to clear a cached selection. Off is the default and retains the existing uninstrumented transfer path. The root Waveshare target keeps its two buffers and waits for its previous asynchronous transfer before submitting the next. Never apply this synchronous reuse rule to that path.

## Transfer ownership audit

- [Board startup and transfer](main/stopwatch.cpp) create a binary semaphore initially empty. After the existing expander readiness check and panel setup, register the completion callback and retain 25% brightness. Before handing off to the display task, initialization clears 466 rows using its own temporary 9,320-byte internal DMA buffer. There are 46 ten-row draws and one six-row draw. Free it only after the final wait.
- The pinned [CO5300 SPI implementation](https://github.com/espressif/esp-iot-solution/blob/2d289eb1f14431e345b345c3fd6fc299a555d770/components/display/lcd/esp_lcd_co5300/esp_lcd_co5300_spi.c) (2.2.0) sets the window and calls tx_color once per bitmap. [IDF SPI IO](https://github.com/espressif/esp-idf/blob/v5.4.2/components/esp_lcd/spi/esp_lcd_panel_io_spi.c#L362-L425) clears the transaction descriptor and enables the callback on the final color chunk. The callback gives the semaphore from ISR. Each draw blocks for this signal, including a signal arriving before the wait begins. This is DMA completion, not evidence of panel scanout or freedom from tearing.
- [Display task](../../main/board.cpp) serializes splash, status, submitted video/demo frames, banner redraw and the separate 56 × 12 battery tile (1,344 B static DMA). Input polling updates the atomic battery value. Only the display task draws a changed value. The tile never borrows a frame strip. There is no second concurrent color submitter in the reviewed path.
- Both experiments use [the same helper](main/strip_transfer.h). Check for an unexpected pre-existing token before each draw. Treat it as fatal. Preserve driver errors and the 1,000 ms completion timeout. Neither failure authorizes another write to that source. A binary semaphore cannot identify transaction IDs or count duplicate callbacks. A stray callback after precheck could masquerade as the current completion. Correctness depends on the single owner and the pinned driver's one final signal. Re-audit after any driver, callback or concurrency change.
- Each frame copies 15 consecutive 320 × 16 strips with the existing banner overlay before submission. A alternates pointers and B always reuses the first after return. No overlap is removed on C152. Width, height, even origin (72,112), color conversion, offline clip, input and transport stay fixed. Payload remains 153,600 bytes per full push. Requested DMA storage falls from 20,480 to 10,240 B. This **10 KiB prediction** excludes allocator overhead, pointer storage and rounding. There is no predicted reduction in bus bytes or guaranteed battery gain.

## Offline verification

Build [the host test](../../tools/test_c152_strips.cpp) as C++17 with assertions enabled. Exercise early and delayed completion, missing token, rejected submission and stale token. Compare both strip counts to an independent synthetic RGB565 reference, with and without a cross-strip overlay. Include partial rows, pointer rotation, source immutability and guards. The clear and tile dimensions are synthetic geometry cases. They do not emulate the actual panel driver or the battery glyphs.

MSVC C++17 (/W4 /WX) passed all 12 completion combinations and 30 synthetic frames. An additional private host harness extracted the real C152 push loop, blend and overlay functions and compared both modes against the uninstrumented path using a mock synchronous sink. All 256 patterned frames matched exactly, including alternating synthetic banner data. The existing battery harness passed cadence, endpoint, failure/recovery and 102 drawing states. These extra harnesses are local checks. The tracked test above is self-contained.

Both clean C152 builds completed with no compiler warnings reported. The root Waveshare incremental build passed. All three images contain the unchanged 1,659,582-byte demo. The C152 SDK configurations match the archived battery baseline byte for byte. Both ELFs exclude the mic backend and worker. The linked strip pointer arrays are 8 and 4 bytes respectively.

| Offline measurement, bytes | A (2) | B (1) | B minus A |
|---|---:|---:|---:|
| Application binary | 2,759,792 | 2,759,760 | −32 |
| DRAM data | 26,900 | 26,900 | 0 |
| DRAM BSS | 30,528 | 30,520 | −8 |
| IRAM text | 122,159 | 122,159 | 0 |
| Requested strip heap, calculated | 20,480 | 10,240 | −10,240 |

Original 3930f46 app 2,759,168 B, static DRAM 57,140 B. A adds 624 B of app and 288 B of linked DRAM. Padding and alignment affect linked deltas. No runtime savings measured yet.

The standalone arguments match for DIO, 80 MHz, 16 MiB. Both app binaries fit the 6 MiB slot. Verified esptool image checksums and appended hashes for both apps and both bootloaders. Their 19,904-byte bootloaders differ only in timestamp digits, checksum and hash. Partition bytes match the original. Each private archive has a separately rechecked 13-file inventory including the matching support images, arguments, configuration, lock, ELF, map and log. Public build SHA-256 values below identify only these experiment images.

| Region | A | B |
|---|---|---|
| Bootloader 0x0 | `b3fc656235717a01720ce164b4b0dfb97af01bd9d7874205625221b22db58dd4` | `dac115842a48e743f0a21d4c477ab40800aca89c0bf6c86a75fdb58c0cf2ad6f` |
| Table 0x8000 | `fabcbebf733457e9706b46544b2a1cb9672a8e1ce626f5dc7d7e6fb4738d5b0e` | Same |
| App 0x10000 | `113d9e1a880f03d74bd7c846e26dc390e3d2e53d50fe1e66992ee482b7fa010a` | `1bea4e5cd0e368d759858829f70146b86f827015b6bf90691f4aaf7aa1f3c92f` |

## Reading the bounded diagnostics

Both builds add a post-allocation snapshot and summaries at the existing roughly ten-second stats cadence. The display task counts completed **submitted** video or demo frames only. A short locked snapshot is logged by the main task outside the lock. No logging or allocation added to the ISR. No per-pixel data is recorded.

- `[strip] allocated n=...` precedes normal projection. Compare A/B/A here first. For int8, dma8 and PSRAM the following lines give current free bytes, largest block and lifetime minimum. Internal 8-bit and internal DMA 8-bit overlap. Compare like capabilities only. Lifetime lows include startup and cannot locate an event.
- `frames` counts finished pushes, including copy, overlay and all waits in mean/max microseconds. Calculate rate from actual log intervals. The independent existing `[perf]` counters cover decode, scale, drops and errors. Neither counter measures visible refresh.
- `gap95_ms` is the upper edge of a 4 ms completion-gap bucket. Zero means no interval. 256 denotes overflow (at least 252 ms). Gaps carry across windows and can span idle or reconnect time. Exclude transitions and mixed-mode windows. Do not average percentiles. Compare corresponding stable windows and obtain external timing if quantization or saturation obscures the decision. The instrumentation has a common memory and logging cost.

## Proposed physical A/B/A card

**Separate authorization required.** Use the central [capture workflow](https://github.com/arjunptm/smart-keychain/blob/main/docs/hardware-capture.md). End the turn for each owner batch. Verify the listener and inspect evidence before changing images. Keep identifiers, routes and raw results private.

1. Verify identity, flash security, installed standalone image, settings and recovery assets. Capture and verify a private full-flash restore point before writing. Recheck each archive inventory and its own three flash regions before use. Independently verify written bytes before boot. Never substitute a different bootloader or partition table. Preserve NVS. Stop on any discrepancy.
2. Use **A1 → B → identical A2**. Hold power, cable, brightness, theme, Touch On, Full screen Off, phone versions, route scenario, hotspot and Bluetooth output constant. For each image verify boot count, one splash, usable menu, matching n, readiness without abort and the allocated heap lines. Check tile and menu updates. Stop on stale completion, timeout, reset or unexpected color/layout change.
3. Per leg, allow a warm-up window then take three matched 60-second moving demo windows. Include a separate banner create/expire check, still redraw, A exit/restart and B theme. Compare colors, edges, tearing and residual pixels. Parked projection follows only after offline success. Use the same scripted launcher scrolls and taps across three 60-second moving windows, including multiple battery polls. Confirm Maps readability, boundary release, reversals, fresh taps, Touch Off and accessible grid targets separately. Keep transitions out of timing samples. Record owner observations independently.
4. Screen B against **both** controls. Require ≥9 KiB more free internal DMA after allocation and no smaller largest block. Median completed rate at least 95% of control, p95 inter-completion and externally timed tap-to-visible delay no more than 110% of control. Use synchronized external video for visual timing. Mark unavailable measurements open. Require no new corruption, input failures, persistent drops, decode errors, allocation/TLS failures, route losses or audio routing changes. A drifting baseline or ambiguous timing is inconclusive.
5. Only for a separately approved finalist, follow the audit's five interruption recoveries within 30 seconds each, 30-minute sustained run, settled heap trend, Bluetooth music/guidance/calls and matched energy checks. Do not infer efficiency from battery percentage. Stop on any regression, retain evidence and return to the verified standalone restore point under authorization. A2 is an instrumented control, not the original installation.
