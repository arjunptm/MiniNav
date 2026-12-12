# Compact notification banner experiment

[Visual-first memory audit](https://github.com/arjunptm/smart-keychain/blob/a6b9743/docs/knowledge/mininav-memory.md) · [Issue #12](https://github.com/arjunptm/smart-keychain/issues/12)

Use standalone 3930f46 as the control and 2117fc0 for the candidate. The candidate retains the two original strips, microphone capture excluded, the centered viewport, battery telemetry, touch and phone Bluetooth audio policy. The independent single-strip experiment remains in [PR #8](https://github.com/arjunptm/MiniNav/pull/8).

## Coverage and rendering

The 200 × 36 banner starts at x=60, y=12 on the 320 × 240 logical canvas. The radius-18 capsule uses pixel centers, a one-pixel soft edge and opacity capped at 235. Every center column has coverage 235, including its first and last rows. Reflect one 18 × 18 quadrant vertically and horizontally for the ends. The same square root, clamp and truncation generate 324 values on first sprite allocation, down from 7,200. No square roots enter the frame path. The two edge pixels on each iteration share coverage but read distinct sprite and background pixels.

An analytic reconstruction per frame adds square roots or a second numerical approximation. A full PSRAM mask preserves indexing but adds external-memory reads. Packing the edge rows or baking a flash table could save the remaining 324 bytes with extra representation or cache considerations. The quadrant retains the original arithmetic and removes 6,876 bytes from the mask itself. Each intersecting row reads 18 alpha bytes and blends the constant 164-pixel center without alpha loads or zero checks. The RGB565 blend arithmetic and byte order are unchanged. The loops have different access order and the compiler may inline a second copy of the blend. Operation counts inform this comparison. Frame-time and energy claims require hardware measurements.

The PSRAM sprite, font rendering, timeout and display notifications remain as before. Pushes copy the original frame into each strip before blending. New or replacement text redraws even on a quiet map and expiry re-pushes the saved frame. The display task still owns the overlay and LCD. It checks expiration every 100 ms while a banner is pending, using the existing 1,500 ms deadline. This change does not address pre-existing ownership or scheduling limitations.

## Offline verification

Build both targets with ESP-IDF 5.4.2 and pinned dependencies. Use the normal root Waveshare entry point and the standalone boards/stopwatch entry point in separate directories. Set PROJECT_VER to 2117fc0. Use the original standalone configuration, matching bootloader and partition table. Keep builds, maps, archives and private flash evidence in the central ignored local directory.

The C++17 host test passed on MSVC with assertions enabled. Run it from the root in a Visual Studio x64 developer prompt with the following commands.

~~~cmd
cl /nologo /EHsc /W4 /WX /O2 /fp:precise /std:c++17 tools\test_banner_coverage.cpp /Fo:%TEMP%\test_banner_coverage.obj /Fe:%TEMP%\test_banner_coverage.exe
%TEMP%\test_banner_coverage.exe
~~~
 It compares all 7,200 emitted alpha values against the original formula and compares every output pixel in each full frame. The test varies source and destination RGB565 data, checks all 240 strip heights, exercises the no-sprite case, replacement, repeated pushes and restoration from an unchanged saved frame. The lifecycle test models the existing redraw contract. It does not emulate FreeRTOS, UI text rendering or panel DMA.

Both candidate targets built successfully. The linked mask shrank from 7,200 to 324 bytes on both. The whole-section change differs by a few bytes because the linker lays out other objects around the mask.

| Target | Linked DRAM BSS before → after | Net BSS saving | App before → after | Flash text increase |
|---|---:|---:|---:|---:|
| C152 | 30,240 → 23,368 B | 6,872 B | 2,759,168 → 2,759,488 B | 320 B |
| Waveshare | 30,680 → 23,800 B | 6,880 B | 2,736,416 → 2,736,736 B | 312 B |

Initialized DRAM and IRAM text sizes are unchanged. C152 was compared with the exact 3930f46 archive. The Waveshare comparator is the existing matched-config regression build from the strip investigation, whose Waveshare path retains double buffering. The comparison uses linked section sizes and cannot establish runtime free heap or the size of its largest free block.

The two private archives each contain the matched app, bootloader, partition table, flash arguments, config, ELF, map and a SHA-256 inventory. Independent rehashes matched the build outputs. Offline image checks passed for the two apps and bootloaders. The partition binaries match their respective controls, the apps fit their slots, and both contain the original embedded demo byte-for-byte. The C152 config matches the standalone archive, and neither ELF links the microphone worker or backend.

## Bounded physical acceptance

Run only after archive verification and separate flash authorization. Use the private matching images and the verified standalone restore point. Keep capture passive. Give the owner each bounded batch and end the turn while they perform it.

1. Start the standalone control and verify its battery indicator and original settings. Use a stationary route with a quiet map and a moving or changing map view. Trigger an existing banner using blue B during projection. Record its position, edges, text, opacity and expiry. Repeat before expiration and after expiration. Verify the uncovered view and touch. Keep source screenshots and serial captures private.
2. Run the same sequence on the candidate with the same theme sequence, route and power setup. Verify no edge seams, dark fringes, flicker, stale banner pixels, corrupted map pixels or extra visible delay. Check underlying pixels on the quiet map after expiry. Check multiple redraws over incoming frames and both screen themes. Confirm offline demo start, exit and restart, normal touch and unchanged Bluetooth output. Stop on a reboot, projection loss or visible corruption.
3. Compare passive serial memory and frame statistics on matched short windows with banners active and inactive. Require no material regression in visible smoothness, touch responsiveness, memory trend or frame errors. If a timing difference is ambiguous, restore the control and compare again. Additional on-device instrumentation requires a separate reviewed build. The desktop host test and source operation counts establish no ESP32 latency or power result.

Restore the verified standalone image if needed. Keep the centered layout and the previously validated firmware available for normal use.
