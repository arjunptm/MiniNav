# C152 microphone-only experiment

This standalone experiment starts at battery-enabled MiniNav `3930f46`. Enable `CONFIG_MININAV_STOPWATCH_MIC=y` in the separate StopWatch target. It defaults off and is unavailable in motorcycle, speech/media-sink or USB protocol-test configurations. Use ESP-IDF 5.4.2 and the existing StopWatch lock. Keep the `3930f46` archive for comparison and restoration and keep the commissioned M7 firmware and recovery work separate.

Review this change on top of [battery telemetry PR #5](https://github.com/arjunptm/MiniNav/pull/5). Its firmware dependency is `3930f46`. The battery PR also contains its own documentation. This change adds the opt-in microphone path and leaves the battery readout, polling and physical buttons as implemented in the baseline.

## Source evidence

- The C152 has a MEMS microphone through the ES8311. Its audio rail (M5IOE1 PYG3) is separate from the AW8737A speaker amplifier enable (PYG10). The pinned StopWatch BSP 1.0.0 maps these to `BSP_FEATURE_MIC` and `BSP_FEATURE_SPEAKER`. In `src/bsp_audio.c`, the microphone helper starts both I²S directions and keeps their handles. The factory reference uses the same audio pins and reads signed 16-bit mono samples at 44.1 kHz, with an initial 30 dB gain. This is source evidence for the board path. It does not establish 16 kHz input on this hardware. [C152 hardware and schematic](https://docs.m5stack.com/en/core/StopWatch) · [Factory audio HAL](https://github.com/m5stack/M5StopWatch-UserDemo/blob/1eac41431de49ca72fc288d16c4fdd44adf67339/main/hal/hal_audio.cpp)
- The pinned `esp_codec_dev` 1.5.11 has an ES8311 ADC-only mode and a 4.096 MHz MCLK coefficient for 16 kHz. The candidate uses the BSP I²C handle, pins and rail controls, and one RX-only Philips I²S channel in the BSP's mono slot configuration. The speaker amplifier is explicitly disabled before powering the audio rail. There is no I²S output pin or TX DMA. Codec control and battery polling share the IDF I²C bus. Physical tests must verify ADC slot/polarity, gain, clock accuracy, startup and rail shutdown.
- The modern protocol reference uses `0x8005` Open/Close, `0x8006` with status field 1 and session ID field 2, and `0x8004` ACK with the session ID and count. Older OpenAuto source has a different response field ordering. This experiment follows the modern schema already used by MiniNav's decline path. Uplink `0x0000` carries an eight-byte big-endian timestamp in microseconds, followed by 2,048 little-endian PCM16 mono samples at 16 kHz. That's 4,096 bytes every 128 ms before framing. The test phone's request order, ACK behavior and wake-word handling remain to be measured. [Open Headunit media schema](https://github.com/andreknieriem/open-headunit/blob/cf159afa2af2bbcb019f95d934a0bcf0cd0dfdef/app/src/main/proto/media.proto) · [Open Headunit packet sizing](https://github.com/andreknieriem/open-headunit/blob/cf159afa2af2bbcb019f95d934a0bcf0cd0dfdef/app/src/main/java/com/andrerinas/openheadunit/decoder/audio/MicChunkAccumulator.kt) · [AASDK timestamp encoding](https://github.com/f1xpl/aasdk/blob/master/src/Messenger/Timestamp.cpp)

## Capture and memory

- An encrypted Open on the opened microphone channel is required. Discovery and setup alone leave capture off. A lower-priority worker owns the codec, I²S and one PCM packet buffer. It replies before sending PCM and reads in 16 ms pieces. The phone's positive ACK credit is capped locally at four packets. Duplicate Open keeps its session ID. Stale, oversized and wrong-session ACKs do not release credit.
- Close, Stop, channel or projection teardown, a read failure, one second without uplink progress or 30 seconds of capture retire the session. Unsent PCM is discarded and the packet and shared outgoing plaintext buffers are cleared. The build writes no PCM logs or recordings. The existing TLS policy does not independently authenticate the peer. Use the experimental image only on the trusted phone hotspot. A phone-side Open drives capture with no separate check of user intent.
- Settled `3930f46` projection sampled about 16 KiB free internal RAM and 1,983–1,986 KiB free PSRAM. The worker requests a 4 KiB internal stack plus task control block. Capture adds three 512-byte internal DMA payloads plus descriptors, driver and codec allocations, and one 4,104-byte buffer in PSRAM. It requires 11 KiB free internal 8-bit heap before setup and 8 KiB afterward. These are experimental refusal thresholds. Serial reports before/active/after heap, lifetime heap low, stack watermark and packet counts. Actual peak use and available DMA blocks require hardware measurement.
- The uplink uses the existing TLS and socket lock. A PCM packet can wait up to 4 ms for that lock, then drops if busy. Microphone sends have a 25 ms socket budget. An incomplete encrypted write closes the connection to avoid reusing partial framing or advanced TLS state. Voice latency, input quality and projection under TLS contention need hardware measurement.

## Audio routing and focus

The baseline always advertises a system-sound sink and acknowledges and discards incoming sound. Optional speech and media sinks are disabled in both `3930f46` and this experiment. The candidate preserves that discovery behavior and adds the microphone uplink. Music, guidance, Assistant responses and existing call behavior must be verified on the phone's Bluetooth output.

On control message 18 MiniNav replies with message 19 and its existing gain, transient, guidance-only or loss state. It also reports gain when an audio sink is set up. Startup and teardown send no media play or pause command. A focus or route transition during setup could briefly pause the current player. Losing the hotspot can interrupt the goodbye exchange, and the phone or media app may release or fail to reacquire audio focus as projection ends. A Bluetooth link that remains connected does not establish the media focus owner. Compare sink setup and focus events with observed playback at first video, a layout-triggered reconnect and hotspot loss. Avoid automatic playback commands. [Android audio focus behavior](https://developer.android.com/media/optimize/audio-focus)

## Capture shutdown review

The `5f0cfd9` source and linked images were reviewed offline. The host test covers the session state and wire helpers. Hardware shutdown and cancellation timing require separate measurements.

| Case | Source finding |
|---|---|
| Boot and projection idle | The worker waits without opening I²S, applying codec configuration or enabling the audio rail. The StopWatch board startup has no corresponding audio initialization. This leaves the idle rail at the board's existing power-on state rather than explicitly driving and reading it back at startup. |
| Phone Open and initialization | The receive path requires an encrypted Open on an opened microphone channel and valid credit. Only a notified worker can prepare the hardware. It checks the request again before enabling I²S RX. PCM uplink also requires a successful Open reply and current session credit. A failed allocation or admission check prevents capture. Partial preparation, I²S enable failure and a failed reply lead to cleanup. |
| Close, disconnect and runtime failure | Close, Stop, channel close, projection exit and detected transport failure reach retirement. Retirement removes send eligibility under the TX lock. Setup or a read already underway may finish before the worker tears down I²S, releases the codec and requests rail-off. This is asynchronous after disconnect detection. There is no claim of instant shutdown at the moment Wi-Fi is lost. |
| Shutdown failure | I²S disable/delete return values are not checked. Rail-off failure is logged and blocks future capture for that boot, but the code does not verify that the rail actually went low. Treat teardown failures as an open hardware-off guarantee. |

Before accepting the candidate for normal use, verify zero PCM outside the negotiated session and check the idle, closed, disconnected and failed-initialization states. Verify the rail and I²S clocks through suitable readback or measurement if available. If teardown cannot establish the hardware is off, stop the trial. Keep voice data out of traces.

## Future push-to-talk and notification replies

MiniNav already advertises keycode `84` in service discovery. Its physical A and B handlers still perform local actions and emit no keycode 84 event. Android calls 84 `KEYCODE_SEARCH`. Open Headunit exposes a Search mapping, and Google's Desktop Head Unit documents `keycode search` separately from `mic begin`, its simulation of a steering-wheel voice click. A future debounced press/release pair on the projected input channel is a plausible Assistant trigger. First compare those two DHU commands on the target phone and check whether each actually results in a microphone Open. Verify what releasing or holding the button does before deciding between tap-to-invoke and hold-to-talk. Any later button mapping should leave microphone activation gated by the phone's Open. [Android keycodes](https://developer.android.com/reference/android/view/KeyEvent#KEYCODE_SEARCH) · [Open Headunit input mappings](https://github.com/andreknieriem/open-headunit/wiki/Settings) · [Google DHU microphone and keycodes](https://developer.android.com/training/cars/testing/dhu#microphone)

Android Auto notification replies deliver text to the messaging app through `RemoteInput`. Google's messaging documentation describes the phone-side reply and does not identify the source of its microphone input. If dictation opens the negotiated head-unit microphone, it can use the same `0x8005` Open/Close and PCM path as an Assistant request, with no reply-specific feature on the watch. That routing remains unverified. A future parked check should compare a generic Assistant prompt with a synthetic notification reply and check for the same microphone lifecycle, cancelling before sending. Keep text, transcripts and PCM out of logs. There is no button reassignment or local wake-word detector in this experiment. [Android Auto notification replies](https://developer.android.com/training/cars/communication/notification-messaging)

## Offline verification

Both standalone C152 configurations built with ESP-IDF 5.4.2 and reported source revision `5f0cfd9` in their app descriptors. Relative sizes below come from the two images and their ELF sections.

| Measurement | Mic disabled | Mic enabled | Increase |
|---|---:|---:|---:|
| App image | 2,759,168 B | 2,786,512 B | 27,344 B |
| Static DRAM data + BSS | 57,148 B | 57,220 B | 72 B |
| IRAM text | 122,159 B | 123,095 B | 936 B |

The host test in `tools/test_mic_session.cpp` passed for request admission, session reuse and rollover between sessions, stale and invalid ACKs, packet credits, and timestamp byte order. ELF checks found the microphone worker and board backend only with the option enabled. Both images retained the embedded demo and the archived standalone partition binary and offsets. esptool validated their checksums and appended image hashes. The enabled build and matching standalone flash files are archived privately with a SHA-256 inventory.

The measured static increases are separate from the worker stack and session allocations. Given the previous 16 KiB projection observations, the admission check may decline capture under ordinary memory pressure. The remaining gate is physical evidence of adequate internal headroom, clean negotiated capture and stable projection with Bluetooth output.

## Bounded physical acceptance

Use independently verified standalone assets and a separately authorized parked or desk session on the trusted manual hotspot. Log only event and resource counts using the detached recorder. Use generic prompts and keep speech, transcripts and routes out of retained evidence. End the turn during owner-performed batches.

1. Verify one cold boot, battery indicator and ordinary projection with the known phone Bluetooth output. Leave the map up for one minute. The watch should be silent with no recording or PCM packets at idle.
2. Try three short Assistant prompts, starting with deliberate manual activation and attempting the wake phrase separately. Confirm intelligible capture from the watch using proximity to distinguish its microphone from the phone or Bluetooth device. Verify music, one navigation announcement and the Assistant response on Bluetooth while the watch stays silent. Check ACK progression, no PCM after Close, resource recovery, and normal display and battery behavior. Record packet and skip counts, free memory and stack headroom.
3. During one short voice request disconnect the hotspot. Confirm that capture ends. After the same route reconnects, verify a fresh voice session, then check that memory returns to the idle range. Compare one start/stop music observation with the previous `3930f46` behavior, keeping phone-side and serial evidence separate.

Stop on unexpected capture, speaker output, an incorrect output route, persistent ACK starvation, free internal heap below 8 KiB during capture, failed cleanup, a reset or a projection regression. A memory refusal or silent input is a finding. Restore the standalone baseline only with separate authorization.
