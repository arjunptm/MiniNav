#include "stopwatch.h"
#include "app.h"
#include "esp_check.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_err.h"
#include "bsp/display.h"
#include "bsp/touch.h"
#include "bsp/m5stack_stopwatch.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include <atomic>
#include <cstdio>
#if MININAV_M7_SWITCHING
#include "esp_ota_ops.h"
#include "esp_system.h"
#endif

// Even origins meet CO5300 transfer alignment. All four viewport corners fit on the dial.
static constexpr int X0 = ((BSP_LCD_H_RES - LCD_W) / 2) & ~1;
static constexpr int Y0 = ((BSP_LCD_V_RES - LCD_H) / 2) & ~1;
static constexpr bool inside_viewport(int x, int y) {
    return x >= X0 && y >= Y0 && x < X0 + LCD_W && y < Y0 + LCD_H;
}
// Translate panel coordinates back to MiniNav's existing decoder/UI coordinates.
static constexpr int frame_x(int x) { return x - X0; }
static constexpr int frame_y(int y) { return y - Y0; }
static_assert(frame_x(X0) == 0 && frame_y(Y0) == 0);
static_assert(frame_x(X0 + LCD_W - 1) == LCD_W - 1 && frame_y(Y0 + LCD_H - 1) == LCD_H - 1);

static constexpr int radius = BSP_LCD_H_RES / 2;
static_assert(BSP_LCD_H_RES == BSP_LCD_V_RES);
static_assert((radius - X0) * (radius - X0) + (radius - Y0) * (radius - Y0) < radius * radius);
static_assert(inside_viewport(X0, Y0) && inside_viewport(X0 + LCD_W - 1, Y0 + LCD_H - 1));
static_assert(!inside_viewport(X0 - 1, Y0) && !inside_viewport(X0, Y0 + LCD_H));
static esp_lcd_touch_handle_t touch;
static bsp_lcd_handles_t lcd;
static SemaphoreHandle_t completed;
static i2c_master_dev_handle_t pmic;
static std::atomic<int> battery_percent{-1};

static bool on_color_done(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *) {
    BaseType_t woke = pdFALSE;
    xSemaphoreGiveFromISR(completed, &woke);
    return woke == pdTRUE;
}

static void transfer(int x, int y, int w, int h, const uint16_t *pixels) {
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(lcd.panel, x, y, x + w, y + h, pixels));
    // Never reuse the DMA source while the panel IO still owns it.
    if (!xSemaphoreTake(completed, pdMS_TO_TICKS(1000))) ESP_ERROR_CHECK(ESP_ERR_TIMEOUT);
}

static esp_err_t wait_for_expander() {
    // The BSP aborts on its first revision read. Test that same transaction first, without
    // changing expander pins or the PMIC. An address ACK alone does not prove the read works.
    const auto bus = bsp_i2c_get_handle();
    i2c_device_config_t config = {};
    config.device_address = BSP_IO_EXPANDER_ADDRESS;
    config.scl_speed_hz = 100000;
    i2c_master_dev_handle_t device;
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &config, &device),
                        "stopwatch", "Could not attach M5IOE1 readiness probe");

    constexpr uint8_t revision_register = 0x02;
    constexpr int max_attempts = 20;
    uint8_t revision;
    esp_err_t result;
    for (int attempt = 1; attempt <= max_attempts; ++attempt) {
        result = i2c_master_transmit_receive(device, &revision_register, 1, &revision, 1, 10);
        if (result == ESP_OK) {
            // Preserve the pinned driver's minimum gap before the BSP reads the revision.
            esp_rom_delay_us(500);
            ESP_LOGI("stopwatch", "M5IOE1 revision readable on attempt %d", attempt);
            break;
        }
        ESP_LOGW("stopwatch", "M5IOE1 revision read attempt %d failed: %s",
                 attempt, esp_err_to_name(result));
        // The pinned IDF reports an incomplete synchronous transaction, including a NACK,
        // as INVALID_STATE. Keep other errors and an exhausted retry budget fatal.
        if (result != ESP_ERR_INVALID_STATE || attempt == max_attempts) break;
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    ESP_RETURN_ON_ERROR(i2c_master_bus_rm_device(device), "stopwatch",
                        "Could not detach M5IOE1 readiness probe");
    return result;
}

void stopwatch_init(int max_transfer) {
    completed = xSemaphoreCreateBinary();
    if (!completed) ESP_ERROR_CHECK(ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(wait_for_expander());
    if (!bsp_io_expander_init()) ESP_ERROR_CHECK(ESP_FAIL);
    bsp_display_config_t config = {};
    config.max_transfer_sz = max_transfer;
    ESP_ERROR_CHECK(bsp_display_new_with_handles(&config, &lcd));
    esp_lcd_panel_io_callbacks_t callbacks = {};
    callbacks.on_color_trans_done = on_color_done;
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(lcd.io, &callbacks, nullptr));
    ESP_ERROR_CHECK(bsp_display_brightness_set(25));

    const int rows = max_transfer / (2 * BSP_LCD_H_RES);
    auto *black = (uint16_t *)heap_caps_calloc(rows * BSP_LCD_H_RES, 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    if (!black) ESP_ERROR_CHECK(ESP_ERR_NO_MEM);
    for (int y = 0; y < BSP_LCD_V_RES; y += rows) {
        int n = BSP_LCD_V_RES - y < rows ? BSP_LCD_V_RES - y : rows;
        transfer(0, y, BSP_LCD_H_RES, n, black);
    }
    heap_caps_free(black);
    // Controller revisions differ. The physical buttons also work without touch.
    const esp_err_t touch_result = bsp_touch_new(nullptr, &touch);
    if (touch_result != ESP_OK) {
        touch = nullptr;
        ESP_LOGW("stopwatch", "Touch unavailable: %s", esp_err_to_name(touch_result));
    }
    gpio_config_t buttons = {};
    buttons.pin_bit_mask = (1ULL << BSP_BUTTON_KEYA_YELLOW_IO) | (1ULL << BSP_BUTTON_KEYB_BLUE_IO);
    buttons.mode = GPIO_MODE_INPUT;
    buttons.pull_up_en = GPIO_PULLUP_ENABLE;
    ESP_ERROR_CHECK(gpio_config(&buttons));
}

void stopwatch_push(int y, int lines, const uint16_t *pixels) {
    transfer(X0, Y0 + y, LCD_W, lines, pixels);
}

bool stopwatch_poll_battery() {
    // Runs on the input task after touch polling.
    static int64_t next_read;
    const auto now = esp_timer_get_time();
    if (now < next_read) return false;
    next_read = now + 20000000;
    if (!pmic) {
        i2c_master_dev_handle_t device;
        i2c_device_config_t config = {};
        config.device_address = 0x6e;  // M5PM1, as in BSP 1.0.0
        config.scl_speed_hz = 100000;
        if (i2c_master_bus_add_device(bsp_i2c_get_handle(), &config, &device) == ESP_OK)
            pmic = device;
    }
    constexpr uint8_t vbat_register = 0x22;
    uint8_t data[2];
    int percent = -1;
    if (pmic && i2c_master_transmit_receive(pmic, &vbat_register, 1, data, sizeof data, 10) == ESP_OK) {
        const int mv = data[0] | (data[1] << 8);
        // Match the endpoints and rounding in the StopWatch factory V0.5 estimate.
        if (mv >= 2000 && mv <= 4500)
            percent = mv <= 3300 ? 0 : mv >= 4200 ? 100 : (mv - 3300) * 100 / 900;
    }
    if (battery_percent.load(std::memory_order_relaxed) == percent) return false;
    battery_percent.store(percent, std::memory_order_relaxed);
    return true;
}

void stopwatch_draw_battery() {
    // The display task owns all panel transfers after startup, including this tile.
    static int drawn = -2;
    const int percent = battery_percent.load(std::memory_order_relaxed);
    if (drawn == percent) return;
    constexpr int width = 56, height = 12;
    constexpr int x0 = ((BSP_LCD_H_RES - width) / 2) & ~1, y0 = Y0 - 30;
    static_assert(y0 >= 0 && y0 + height <= Y0);
    static_assert((radius - x0) * (radius - x0) + (radius - y0) * (radius - y0) < radius * radius);
    static DMA_ATTR uint16_t pixels[width * height];
    for (auto &pixel : pixels) pixel = 0;

    char text[5] = "--%";
    if (percent >= 0 && percent <= 100) snprintf(text, sizeof text, "%u%%", static_cast<unsigned>(percent));
    const int characters = text[3] ? 4 : text[2] ? 3 : 2;
    const int left = (width - (18 + characters * 8 - 2)) / 2;
    constexpr uint16_t gray = 0xf39c;  // RGB565 0x9cf3 in the panel's wire order.
    for (int y = 1; y < 11; ++y) {
        for (int x = 0; x < 12; ++x) {
            if (x == 0 || x == 11 || y == 1 || y == 10) pixels[y * width + left + x] = gray;
        }
        if (y >= 4 && y <= 7) pixels[y * width + left + 12] = gray;
    }
    constexpr uint16_t glyphs[] = {
        0b111101101101111, 0b010110010010111, 0b111001111100111, 0b111001111001111,
        0b101101111001001, 0b111100111001111, 0b111100111101111, 0b111001010010010,
        0b111101111101111, 0b111101111001111, 0b000000111000000, 0b101001010100101
    };
    for (int i = 0; i < characters; ++i) {
        const char c = text[i];
        const auto glyph = glyphs[c == '%' ? 11 : c == '-' ? 10 : c - '0'];
        for (int y = 0; y < 10; ++y) {
            for (int x = 0; x < 6; ++x) {
                if (glyph & (1 << (14 - (y / 2) * 3 - x / 2)))
                    pixels[(y + 1) * width + left + 18 + i * 8 + x] = gray;
            }
        }
    }
    transfer(x0, y0, width, height, pixels);
    drawn = percent;
}

#if MININAV_M7_SWITCHING
static void switch_to_keychain() {
    const auto *running = esp_ota_get_running_partition();
    const auto *target = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                                  ESP_PARTITION_SUBTYPE_APP_OTA_0, "keychain");
    const auto result = running && running->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1 &&
                        target ? esp_ota_set_boot_partition(target) : ESP_ERR_NOT_FOUND;
    if (result != ESP_OK) {
        ESP_LOGW("stopwatch", "Keychain OS switch rejected: %s", esp_err_to_name(result));
        display_toast("Switch failed");
        return;
    }
    ESP_LOGI("stopwatch", "Owner selected Keychain OS");
    esp_restart();
}
#endif

void stopwatch_poll_buttons() {
    static const gpio_num_t pins[] = {BSP_BUTTON_KEYA_YELLOW_IO, BSP_BUTTON_KEYB_BLUE_IO};
    static bool raw[2], stable[2];
    static int64_t changed[2];
    const auto now = esp_timer_get_time();
#if MININAV_M7_SWITCHING
    const bool was_down[] = {stable[0], stable[1]};
#endif
    for (int i = 0; i < 2; ++i) {
        const bool down = gpio_get_level(pins[i]) == 0;
        if (down != raw[i]) { raw[i] = down; changed[i] = now; }
        if (down != stable[i] && now - changed[i] >= 30000) {
            stable[i] = down;
#if !MININAV_M7_SWITCHING
            if (down && i == 0) app_toggle_demo("Key A");
            if (down && i == 1) app_toggle_night("Key B");
#endif
        }
    }
#if MININAV_M7_SWITCHING
    static bool armed, chord, chord_released, switch_on_release;
    static int64_t chord_start;
    const bool released = !raw[0] && !raw[1] && !stable[0] && !stable[1];
    if (!armed) {
        armed = released;
        return;
    }
    const bool both_down = stable[0] && stable[1];
    if (both_down && !chord_released) {
        if (!chord) {
            chord = true;
            chord_start = now;
        }
    } else if (chord) {
        if (!chord_released) {
            chord_released = true;
            switch_on_release = now - chord_start >= 2000000;
        }
        if (!released) return;
        chord = false;
        chord_released = false;
        const bool confirmed = switch_on_release;
        switch_on_release = false;
        if (confirmed) switch_to_keychain();
    } else {
        if (was_down[0] && !stable[0]) app_toggle_demo("Key A");
        if (was_down[1] && !stable[1]) app_toggle_night("Key B");
    }
#endif
}

void stopwatch_poll_touch(void (*status_tap)(int, int)) {
    static bool contact, forwarding;
    static int last_x, last_y;
    if (!touch) return;
    if (esp_lcd_touch_read_data(touch) != ESP_OK) {
        if (forwarding) aap_send_touch(1, last_x, last_y);
        forwarding = false;
        contact = false;
        return;
    }
    esp_lcd_touch_point_data_t point = {};
    uint8_t count = 0;
    bool pressed = esp_lcd_touch_get_data(touch, &point, &count, 1) == ESP_OK && count;
    bool video = g_app.stage >= STAGE_VIDEO && !g_app.demo;
    bool on_map = pressed && inside_viewport(point.x, point.y);
    if (forwarding && (!on_map || !video || !g_app.touch_enabled)) {
        aap_send_touch(1, last_x, last_y);
        forwarding = false;
    }
    if (on_map) {
        const int lx = frame_x(point.x), ly = frame_y(point.y);
        if (!contact && !video && !g_app.demo) status_tap(lx, ly);
        if (video && g_app.touch_enabled && (!contact || forwarding)) {
            int ax = lx * 2 + g_video_crop_x - g_video_margin_w / 2;
            int ay = ly * 2;
            if (!forwarding || last_x != ax || last_y != ay)
                aap_send_touch(forwarding ? 2 : 0, ax, ay);
            last_x = ax;
            last_y = ay;
            forwarding = true;
        }
    }
    contact = pressed;
}
