# Screenshot scratch experiment

[Visual-first memory audit](https://github.com/arjunptm/smart-keychain/blob/a6b9743/docs/knowledge/mininav-memory.md) · [Issue #12](https://github.com/arjunptm/smart-keychain/issues/12)

Standalone control 3930f46, candidate 3596ea5. Keep the two original DMA strips and full-size banner mask. This experiment is independent of the single-strip and banner candidates.

## Audit and choice

The console poller reads newline-terminated USB Serial/JTAG commands. The poller runs in the main task and is excluded when serial carries projection. An explicit shot command calls display_dump synchronously. The original code selects the last displayed decoded frame during demo or projection and otherwise selects the status canvas. It formats a row with one prefix and 320 four-digit uppercase words into a 1,296-byte static array. It emits each row with one puts call and yields every 16 rows.

The replacement requests exactly 1,290 bytes of byte-accessible PSRAM once per shot. It formats the prefix and 16-bit words directly and frees the row after success or an output error. It returns before emitting rows if the allocation fails. There is no internal fallback. No row-sized automatic buffer is added to the console stack. The normal render path is untouched. The byte order, numbering, single puts per row and yield cadence are unchanged. Eliminating 321 formatter calls per row should reduce formatting work. The overall capture time depends on the console and host, so measure it on hardware.

| Alternative | Assessment |
|---|---|
| Compile out screenshot support | Reclaims static storage and code but removes an existing diagnostics path and requires multiple images. |
| Format in small stack chunks | Bounds stack use. Preserving an uninterrupted row would need a verified write lock across chunks and all console writers, or a new parser contract. Individual small writes add overhead. |
| Move the whole row to the stack | Avoids allocation failure but adds about 1.3 KiB to a constrained main-task stack for a convenience feature. |
| Keep permanent PSRAM scratch | Removes internal storage but retains memory through normal operation. |
| Temporary PSRAM row | Preserves a single write operation per row and the original parser. Requires approximately 1.3 KiB of contiguous PSRAM during the command, plus allocator overhead. |

## Ownership, latency and privacy

The capture still reads a borrowed buffer. The display task can update the status canvas, and an older video frame can return to the producer when the next frame becomes the last shown. A live capture may mix frame contents. The diagnostic also excludes strip-applied banners and panel overlays such as the battery tile. Treat it as a logical framebuffer dump. A coherent live snapshot would require separately designed ownership and buffering.

The command still occupies the main task during output, so console commands and main-task input polling can wait. Each row is submitted through the same stdio call as the baseline. The existing USB Serial/JTAG VFS path uses a write lock while consuming each write and copies bytes into its driver path. The PSRAM row is read as ordinary byte-accessible memory. The change avoids introducing new interleaving points within a row. Logs between lines are allowed. Other serial writers or transport interruption can still corrupt a capture. A full dump has 309,600 bytes including LF line ends, or 309,840 with CRLF. At a literal 115200 baud using 8N1, the LF stream alone would take about 27 seconds. USB Serial/JTAG host transfer timing must be measured independently. The existing host script times out after 20 seconds and may save an incomplete PNG. Check for all 240 rows.

There is no new capture trigger, transport endpoint, upload or persistent firmware storage. Only capture synthetic or offline content. Write PNGs and raw diagnostic logs to private ignored storage. Keep captures out of Git and stop other serial readers before using the port.

## Offline verification

Build C152 and Waveshare with ESP-IDF 5.4.2, locked dependencies and separate standalone build directories. Use PROJECT_VER=3596ea5. Keep archives with the matching app, bootloader, partition table, flash args, ELF, map and checksums in private storage.

The fixture and parser tests passed with MSVC and Python 3.11. To reproduce, compile tools/test_screenshot_row.cpp in a Visual Studio x64 developer prompt with assertions enabled. The fixture visits every 16-bit word and compares the row, including NUL, against the original formatter. Its guard bytes detect writes beyond the row. Run tools/test_screenshot_parser.py with the resulting executable and the existing Pillow installation. The parser test replaces the serial module before invoking the unmodified screenshot tool. It verifies all 76,800 PNG pixels against the original byte-swap and RGB conversion with split reads, between-row logs, LF and CRLF. It uses temporary files and no serial device.

~~~cmd
cl /nologo /EHsc /W4 /WX /O2 /std:c++17 tools\test_screenshot_row.cpp /Fo:"%TEMP%\shot-host.obj" /Fe:"%TEMP%\shot-host.exe"
python -B tools\test_screenshot_parser.py "%TEMP%\shot-host.exe"
~~~

## Linked results

Both ESP-IDF builds succeeded. The screenshot row symbol is absent from both candidate ELFs. The banner mask remains 7,200 bytes. The C152 comparison uses the exact standalone 3930f46 archive. Waveshare uses the existing matched-config regression build with its original asynchronous strips.

| Target | Linked DRAM BSS before → after | DRAM saved | App image before → after |
|---|---:|---:|---:|
| C152 | 30,240 → 28,944 B | 1,296 B | 2,759,168 → 2,759,408 B |
| Waveshare | 30,680 → 29,384 B | 1,296 B | 2,736,416 → 2,736,672 B |

Initialized DRAM and IRAM text sizes are unchanged. In Xtensa disassembly, the display_dump entry frame is 32 bytes in both controls and 80 in both candidates. This measures the function's own stack frame without its callees. It does not measure main-task high-water marks. The 1,290-byte PSRAM allocation exists only for the capture.

Both apps fit their partitions and retain the original embedded demo bytes. Partition binaries match their controls. App and bootloader image validation passed. Both private bundles include matching build artifacts and SHA-256 inventories. Rehashing the archives matched the build outputs.

## Bounded physical acceptance

Follow the project hardware workflow only after separate flash authorization. Verify hashes and the standalone recovery image first. Use the same host port, tool, idle theme and settings on the known baseline and candidate. Run only one host reader at a time. The stock tool assumes a macOS device name. On Windows use the established private serial capture setup or a locally selected port with the same parser.

1. Start on the idle menu with the phone hotspot off. Capture one complete image and verify that every row index from 000 to 239 occurs once, lines are intact and the PNG matches the static logical canvas. Time from shot to final row. Check that the device returns to normal input.
2. Repeat three shots on the candidate with one status or theme change between them. Compare matching-state images with the baseline. Verify no reboot, log damage within rows, serial stalls or declining free PSRAM after capture where observable.
3. Start the built-in demo. Capture once, allow playback to continue, then exit with A. A changing scene is only a protocol and responsiveness check. It cannot establish coherent frame selection. Stop if outputs truncate, rendering stalls persist or controls fail after capture. Retain evidence privately and restore the known standalone image under authorization.

The existing actual device timing, stack high-water mark and USB output behavior remain physical checks.
